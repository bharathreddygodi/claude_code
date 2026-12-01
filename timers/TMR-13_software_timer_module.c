/*
 * TMR-13: Software timer module - timer_start / timer_cancel / tick  (Appendix G)
 *
 * INTERVIEW QUESTION
 *   "Design a software timer module on top of a 1 ms tick interrupt. The API is
 *    timer_start(timer, ms, periodic), timer_cancel(timer) and a tick function.
 *    Callbacks must be able to cancel or restart any timer, including themselves.
 *    Start with the simplest version, explain its weaknesses, then improve it.
 *    How do you handle tick wraparound and a main loop that runs late?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Products need many timeouts (LED blink, retry, protocol timeout, debounce) but
 *   have few hardware timers. One hardware tick drives any number of software
 *   timers. This file shows two designs side by side.
 *
 *   v1 simple: fixed table, countdown decremented in the tick ISR.
 *     Weak: O(N) work every tick inside the ISR, callbacks run in ISR context,
 *     fixed number of timers, integer ids can go stale (ABA: id reused by a new
 *     timer after cancel), start/cancel need IRQ masking.
 *
 *   v2 improved: ISR only does ticks++ (O(1)); timers are caller-owned nodes in a
 *     doubly linked list SORTED by absolute deadline; timer_run() is called from the
 *     main loop / timer task, so callbacks run in task context and may block
 *     briefly or call any API.
 *     - unlink BEFORE calling the callback -> the callback can cancel/restart itself
 *       or any other timer safely
 *     - periodic re-arm with deadline += period (no drift; see TMR-07)
 *     - wraparound-safe compares (TMR-14)
 *     - late main loop: CATCH_UP (fire every missed period) or SKIP (fire once, realign)
 *     - timer_next_deadline() lets the idle loop sleep until the next expiry (TMR-18)
 *
 * FOLLOW-UPS
 *   10k timers -> timing wheel (TMR-22); start from ISR -> command queue (TMR-23).
 */

/**
 * Limitations and how they are worked around
 * 1. v2 insert is O(n) in the number of running timers:
 *      Fine for tens of timers. For thousands use a timing wheel (O(1)) or a
 *      min-heap (O(log n)).
 * 2. v2 list is shared between the main loop and anyone calling timer_start():
 *      Calling it from an ISR would corrupt the list. Send a command through a
 *      lock-free queue to the code that owns the list (TMR-23).
 * 3. Deadlines must stay within 2^31 ticks of 'now' (24.9 days at 1 kHz):
 *      time_before() breaks beyond that (TMR-14). Use 64-bit ticks for longer spans.
 * 4. Accuracy is limited to one tick and to how often timer_run() is called:
 *      A busy main loop fires callbacks late; the late policy only decides what
 *      happens to the missed periods.
 * 5. Caller-owned nodes:
 *      The caller must not free/reuse a timer that is still linked - cancel first.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

typedef void (*timer_cb_t)(void *arg);

/* ============================== v1 ============================== */
#define MAX_TIMERS 4

typedef struct
{
    volatile bool active;                   /* slot in use (read by the ISR) */
    uint32_t remaining;                     /* ticks until it fires */
    uint32_t period;                        /* 0 = one-shot */
    timer_cb_t cb;
    void *arg;
} v1_timer_t;

static v1_timer_t g_v1[MAX_TIMERS];         /* fixed table: at most MAX_TIMERS timers */

/* returns id or -1 */
int v1_start(uint32_t ms, timer_cb_t cb, void *arg, bool periodic)
{
    int i;

    for (i = 0; i < MAX_TIMERS; i++)        /* find a free slot */
    {
        if (!g_v1[i].active)
        {
            /* __disable_irq(); */
            g_v1[i].remaining = ms ? ms : 1;    /* 0 ms would never fire: use 1 */
            g_v1[i].period = periodic ? ms : 0;
            g_v1[i].cb = cb;
            g_v1[i].arg = arg;
            g_v1[i].active = true;          /* set last: ISR sees a complete entry */
            /* __enable_irq(); */
            return i;
        }
    }
    return -1;                              /* table full */
}

void v1_cancel(int id)
{
    if (id >= 0 && id < MAX_TIMERS)
    {
        g_v1[id].active = false;
    }
}

/* 1 ms ISR: O(MAX_TIMERS) every tick */
void v1_tick(void)
{
    int i;

    for (i = 0; i < MAX_TIMERS; i++)
    {
        v1_timer_t *t = &g_v1[i];

        if (t->active && --t->remaining == 0)
        {
            if (t->period)                  /* periodic: reload */
            {
                t->remaining = t->period;
            }
            else                            /* one-shot: free the slot */
            {
                t->active = false;
            }
            t->cb(t->arg);                  /* runs in ISR context! */
        }
    }
}

/* ============================== v2 ============================== */
typedef enum
{
    CATCH_UP,                               /* late loop: fire once per missed period */
    SKIP                                    /* late loop: fire once, jump to the next future period */
} late_policy_t;

typedef struct sw_timer
{
    struct sw_timer *prev;                  /* doubly linked: O(1) remove */
    struct sw_timer *next;
    uint32_t deadline;                      /* absolute tick when it fires */
    uint32_t period;                        /* 0 = one-shot */
    timer_cb_t cb;
    void *arg;
    bool armed;                             /* user wants it running */
    bool linked;                            /* currently in the list */
    const char *name;
} sw_timer_t;                               /* caller-owned: no malloc, no limit */

static volatile uint32_t g_ticks;           /* only thing the ISR touches */
static sw_timer_t *g_head;                  /* earliest deadline first */
static late_policy_t g_policy = CATCH_UP;

/* wrap-safe "a is earlier than b" */
static inline bool time_before(uint32_t a, uint32_t b)
{
    return (int32_t)(a - b) < 0;
}

static void list_remove(sw_timer_t *t)
{
    if (t->prev)                            /* bypass t from the left... */
    {
        t->prev->next = t->next;
    }
    else                                    /* ...or t was the head */
    {
        g_head = t->next;
    }
    if (t->next)                            /* bypass t from the right */
    {
        t->next->prev = t->prev;
    }
    t->prev = t->next = NULL;
    t->linked = false;
}

/* O(n); FIFO among equal deadlines */
static void list_insert(sw_timer_t *t)
{
    sw_timer_t *cur = g_head;
    sw_timer_t *prev = NULL;

    while (cur && !time_before(t->deadline, cur->deadline))   /* skip all with deadline <= ours */
    {
        prev = cur;
        cur = cur->next;
    }
    t->prev = prev;                         /* link between prev and cur */
    t->next = cur;
    if (prev)
    {
        prev->next = t;
    }
    else
    {
        g_head = t;
    }
    if (cur)
    {
        cur->prev = t;
    }
    t->linked = true;
}

/* O(1) ISR */
void timer_isr_tick(void)
{
    g_ticks++;
}

void timer_init(sw_timer_t *t, const char *name, timer_cb_t cb, void *arg)
{
    memset(t, 0, sizeof *t);
    t->name = name;
    t->cb = cb;
    t->arg = arg;
}

void timer_start(sw_timer_t *t, uint32_t ms, bool periodic)
{
    if (t->linked)                          /* restart semantics */
    {
        list_remove(t);
    }
    t->deadline = g_ticks + ms;             /* 1 tick = 1 ms here */
    t->period = periodic ? ms : 0;
    t->armed = true;
    list_insert(t);
}

void timer_cancel(sw_timer_t *t)
{
    t->armed = false;
    if (t->linked)
    {
        list_remove(t);
    }
}

/* main loop / timer task: fire every timer whose deadline has passed */
void timer_run(void)
{
    uint32_t now = g_ticks;                 /* snapshot once */

    while (g_head && !time_before(now, g_head->deadline))   /* head is due */
    {
        sw_timer_t *t = g_head;

        list_remove(t);                     /* unlink BEFORE callback */
        if (!t->period)
        {
            t->armed = false;               /* one-shot is done */
        }
        t->cb(t->arg);                      /* may cancel/restart anything */

        /* re-arm a periodic timer, unless the callback cancelled or restarted it */
        if (t->period && t->armed && !t->linked)
        {
            t->deadline += t->period;       /* no drift */
            if (g_policy == SKIP && !time_before(now, t->deadline))   /* still in the past */
            {
                uint32_t missed = (now - t->deadline) / t->period + 1;
                t->deadline += missed * t->period;   /* jump past now, fire once */
            }
            list_insert(t);
        }
    }
}

/* For tickless idle: earliest deadline, false if no timer is running */
bool timer_next_deadline(uint32_t *out)
{
    if (!g_head)
    {
        return false;
    }
    *out = g_head->deadline;
    return true;
}

/* ============================== tests ============================== */
static char g_log[512];                     /* "name@tick " for every callback */

static void log_event(const char *s)
{
    char buf[48];

    snprintf(buf, sizeof buf, "%s@%u ", s, (unsigned)g_ticks);
    strncat(g_log, buf, sizeof g_log - strlen(g_log) - 1);
}

static void reset(void)
{
    g_head = NULL;
    g_ticks = 0;
    g_log[0] = 0;
    g_policy = CATCH_UP;
}

/* simulate n ticks: ISR, then main loop */
static void run_ticks(int n)
{
    while (n--)
    {
        timer_isr_tick();
        timer_run();
    }
}

static void check(const char *test, const char *expect)
{
    printf("%-30s %s\n   got:    %s\n", test, strcmp(g_log, expect) ? "FAIL" : "PASS", g_log);
    if (strcmp(g_log, expect))
    {
        printf("   expect: %s\n", expect);
    }
}

static sw_timer_t A;
static sw_timer_t B;
static sw_timer_t C;

static void cb_log(void *arg)
{
    log_event(((sw_timer_t *)arg)->name);
}

static void cb_cancel_self(void *arg)
{
    sw_timer_t *t = arg;

    log_event(t->name);
    if (g_ticks >= 6)
    {
        timer_cancel(t);
    }
}

static void cb_cancel_other(void *arg)
{
    log_event(((sw_timer_t *)arg)->name);
    timer_cancel(&B);
}

static int restarts;

static void cb_restart_self(void *arg)
{
    sw_timer_t *t = arg;

    log_event(t->name);
    if (++restarts < 3)
    {
        timer_start(t, 5, false);
    }
}

static void v1_cb(void *arg)
{
    printf("  v1 %s fired (inside the ISR)\n", (const char *)arg);
}

int main(void)
{
    uint32_t nd = 0;
    int i;

    printf("=== v1: table + countdown in ISR ===\n");
    v1_start(3, v1_cb, "T3 one-shot", false);
    v1_start(4, v1_cb, "T4 periodic", true);
    for (i = 0; i < 8; i++)
    {
        v1_tick();
    }
    {
        int x = v1_start(1, v1_cb, "x", 0);
        int y = v1_start(1, v1_cb, "y", 0);
        int z = v1_start(1, v1_cb, "z", 0);
        int w = v1_start(1, v1_cb, "w", 0);
        printf("  4 more starts -> ids %d %d %d %d (-1 = table full, fixed size)\n", x, y, z, w);
    }

    printf("\n=== v2: sorted list, callbacks in task context ===\n");

    reset();
    timer_init(&A, "A", cb_log, &A);
    timer_start(&A, 5, false);
    run_ticks(10);
    check("one-shot 5ms", "A@5 ");

    reset();
    timer_init(&A, "P", cb_log, &A);
    timer_start(&A, 3, true);
    run_ticks(10);
    timer_cancel(&A);
    run_ticks(10);
    check("periodic 3ms, cancel at 10", "P@3 P@6 P@9 ");

    reset();
    timer_init(&A, "A", cb_log, &A);
    timer_init(&B, "B", cb_log, &B);
    timer_init(&C, "C", cb_log, &C);
    timer_start(&A, 4, false);
    timer_start(&B, 4, false);
    timer_start(&C, 4, false);
    run_ticks(5);
    check("equal deadlines keep FIFO", "A@4 B@4 C@4 ");

    reset();
    timer_init(&A, "S", cb_cancel_self, &A);
    timer_start(&A, 2, true);
    run_ticks(12);
    check("cancel self inside callback", "S@2 S@4 S@6 ");

    reset();
    timer_init(&A, "A", cb_cancel_other, &A);
    timer_init(&B, "B", cb_log, &B);
    timer_start(&A, 3, false);
    timer_start(&B, 3, false);
    run_ticks(5);
    check("A cancels B due same tick", "A@3 ");

    reset();
    restarts = 0;
    timer_init(&A, "R", cb_restart_self, &A);
    timer_start(&A, 5, false);
    run_ticks(20);
    check("one-shot restarts itself", "R@5 R@10 R@15 ");

    reset();
    g_ticks = UINT32_MAX - 3;               /* deadline will wrap past 0 */
    timer_init(&A, "W", cb_log, &A);
    timer_start(&A, 6, false);
    run_ticks(4);
    log_event("wrap");
    run_ticks(3);
    check("wraparound near UINT32_MAX", "wrap@0 W@2 ");

    reset();
    timer_init(&A, "L", cb_log, &A);
    timer_start(&A, 2, true);
    g_ticks = 7;                            /* main loop was late */
    timer_run();
    check("late loop, CATCH_UP policy", "L@7 L@7 L@7 ");

    reset();
    g_policy = SKIP;
    timer_init(&A, "L", cb_log, &A);
    timer_start(&A, 2, true);
    g_ticks = 7;
    timer_run();
    run_ticks(1);
    check("late loop, SKIP policy", "L@7 L@8 ");

    reset();
    timer_init(&A, "A", cb_log, &A);
    timer_init(&B, "B", cb_log, &B);
    timer_start(&B, 50, false);
    timer_start(&A, 20, false);
    {
        bool have = timer_next_deadline(&nd);
        printf("%-30s %s (next deadline = %u, idle can sleep %u ticks)\n", "timer_next_deadline()",
               (have && nd == 20) ? "PASS" : "FAIL", (unsigned)nd, (unsigned)(nd - g_ticks));
    }
    return 0;
}
