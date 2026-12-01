/*
 * TMR-23: timer_start() from an ISR via a command queue drained by the timer task
 *
 * INTERVIEW QUESTION
 *   "Your software timer list is owned by a timer task. A UART interrupt needs to
 *    start or restart a receive timeout on every byte, and another ISR needs to
 *    stop a timer. How do you let ISRs control timers without corrupting the list
 *    and without disabling interrupts for a long time? What happens when the ISRs
 *    send commands faster than the task can handle them?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   (FreeRTOS xTimerStartFromISR / xTimerStopFromISR work exactly like this.)
 *   Problem: the timer list belongs to the timer task. If an ISR edits it while the task
 *   is halfway through an insert, the list is corrupted. Masking interrupts around every
 *   list operation works but makes IRQ latency depend on how many timers exist.
 *   Solution: the ISR only pushes a small command {op, timer, ms} into a lock-free SPSC
 *   queue (O(1), no locks). The timer task is the ONLY code that touches the list:
 *     loop: drain all commands -> apply them -> run expired timers -> sleep until next
 *   If the queue is full the ISR gets an error back (like pdFAIL) and must handle it:
 *   count it, retry on the next interrupt, or size the queue for the worst burst.
 *   Note: the deadline is computed from the tick when the ISR ran (stamped in the
 *   command), so queueing delay doesn't stretch the timeout.
 */

/**
 * Limitations and how they are worked around
 * 1. Commands take effect later (when the task runs):
 *      A STOP queued just before expiry may arrive too late - the callback can still
 *      fire once. Callbacks must tolerate that (check a state flag).
 * 2. SPSC means ONE producer:
 *      Several ISRs at different priorities writing q_head can race. Use a short
 *      critical section around the push, or one queue per ISR.
 * 3. volatile + ordering:
 *      On multi-core / weakly ordered CPUs, publish head with a release store and
 *      read it with an acquire load (C11 atomics).
 * 4. Queue full:
 *      The command is lost. Size QSIZE for the worst-case burst between two task
 *      runs; QSIZE = 4 here on purpose to show the error.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct stimer
{
    struct stimer *next;
    uint32_t deadline;                      /* absolute tick */
    bool linked;                            /* currently in the list */
    const char *name;
} stimer_t;

typedef enum
{
    CMD_START,
    CMD_STOP
} op_t;

typedef struct
{
    op_t op;
    stimer_t *t;
    uint32_t ms;                            /* timeout for START */
    uint32_t stamp;                         /* tick when the ISR queued it */
} cmd_t;

#define QSIZE 4u                            /* power of 2 */

static cmd_t q[QSIZE];
static volatile uint32_t q_head;            /* ISR writes head (producer) */
static volatile uint32_t q_tail;            /* task writes tail (consumer) */
static volatile uint32_t g_ticks;
static unsigned q_full_errors;

/* Called from an ISR: O(1), never touches the timer list. 0 = queued, -1 = queue full */
int timer_start_from_isr(stimer_t *t, uint32_t ms)
{
    if (q_head - q_tail == QSIZE)           /* full */
    {
        q_full_errors++;
        return -1;
    }
    q[q_head & (QSIZE - 1)] = (cmd_t){CMD_START, t, ms, g_ticks};
    q_head++;                               /* publish after writing (barrier on multi-core) */
    return 0;
}

int timer_stop_from_isr(stimer_t *t)
{
    if (q_head - q_tail == QSIZE)
    {
        q_full_errors++;
        return -1;
    }
    q[q_head & (QSIZE - 1)] = (cmd_t){CMD_STOP, t, 0, g_ticks};
    q_head++;
    return 0;
}

/* ---- everything below runs only in the timer task ---- */
static stimer_t *list;                      /* sorted by deadline */

static void list_remove(stimer_t *t)
{
    stimer_t **pp = &list;                  /* pointer to the link that points at t */

    while (*pp && *pp != t)
    {
        pp = &(*pp)->next;
    }
    if (*pp)
    {
        *pp = t->next;                      /* bypass t */
    }
    t->linked = false;
}

static void list_insert(stimer_t *t)
{
    stimer_t **pp = &list;

    while (*pp && (int32_t)((*pp)->deadline - t->deadline) <= 0)   /* wrap-safe: skip earlier/equal */
    {
        pp = &(*pp)->next;
    }
    t->next = *pp;
    *pp = t;
    t->linked = true;
}

static void timer_task_iteration(void)
{
    uint32_t now = g_ticks;

    /* 1) drain commands */
    while (q_tail != q_head)
    {
        cmd_t c = q[q_tail & (QSIZE - 1)];  /* copy out, then free the slot */
        q_tail++;

        if (c.t->linked)                    /* START = restart, STOP = remove */
        {
            list_remove(c.t);
        }
        if (c.op == CMD_START)
        {
            c.t->deadline = c.stamp + c.ms; /* from the ISR's time, not now */
            list_insert(c.t);
        }
        printf("  t=%3u task: applied %s %s (queued at t=%u)\n", (unsigned)now,
               c.op == CMD_START ? "START" : "STOP ", c.t->name, (unsigned)c.stamp);
    }

    /* 2) run expired */
    while (list && (int32_t)(now - list->deadline) >= 0)
    {
        stimer_t *t = list;

        list_remove(t);
        printf("  t=%3u task: %s EXPIRED (deadline %u)\n", (unsigned)now, t->name, (unsigned)t->deadline);
    }
}

int main(void)
{
    stimer_t rx_timeout = {0, 0, 0, "rx_timeout"};
    stimer_t led = {0, 0, 0, "led_off"};
    stimer_t burst[6];
    int i;

    for (i = 0; i < 6; i++)
    {
        burst[i] = (stimer_t){0, 0, 0, "burst"};
    }

    for (g_ticks = 0; g_ticks < 120; g_ticks++)
    {
        if (g_ticks == 10)                  /* UART ISR: byte arrived */
        {
            timer_start_from_isr(&rx_timeout, 50);
        }
        if (g_ticks == 30)                  /* next byte: restart */
        {
            timer_start_from_isr(&rx_timeout, 50);
        }
        if (g_ticks == 31)
        {
            timer_start_from_isr(&led, 20);
        }
        if (g_ticks == 40)                  /* cancelled from ISR */
        {
            timer_stop_from_isr(&led);
        }
        if (g_ticks == 90)                  /* IRQ storm: 6 starts, queue holds 4 */
        {
            for (i = 0; i < 6; i++)
            {
                if (timer_start_from_isr(&burst[i], 5) < 0)
                {
                    printf("  t=%3u ISR : queue FULL, start %d failed\n", (unsigned)g_ticks, i);
                }
            }
        }
        if (g_ticks % 5 == 0 || g_ticks == 31)      /* task runs when it gets CPU */
        {
            timer_task_iteration();
        }
    }
    printf("queue-full errors reported to the ISR: %u\n", q_full_errors);
    return 0;
}
