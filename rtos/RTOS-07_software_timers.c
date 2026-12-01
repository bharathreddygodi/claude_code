/*
 * RTOS-07: Software timers with a DELTA list (one hardware tick drives many timers)
 *
 * INTERVIEW QUESTION
 *   "You have one hardware timer giving a 1 ms tick, but the application needs
 *    many timers: a periodic LED blink, a periodic heartbeat, a one-shot timeout.
 *    Design timer_start() and the tick handler so the work done on EVERY tick is
 *    O(1), no matter how many timers are running."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Naive approach: every timer stores "ticks remaining" and the tick ISR
 *   decrements ALL of them -> O(n) work in an interrupt, every millisecond.
 *   Delta list: keep timers sorted by expiry, and store in each node the ticks
 *   RELATIVE to the node before it.
 *     example: timers expiring at 50, 100, 120 are stored as deltas 50, 50, 20
 *   Now the tick handler only decrements the FIRST node. When it reaches 0, it
 *   fires, and the next node's delta already says how long after that it expires.
 *     tick  : O(1) (plus the timers that actually expire)
 *     insert: O(n) - walk the list subtracting deltas to find the spot
 *   Supports one-shot (period = 0) and auto-reload timers (re-inserted on expiry).
 *
 * FOLLOW-UPS
 *   - Callbacks run in timer-task or ISR context: keep them short, never block.
 *     FreeRTOS runs them in the timer service task (xTimerCreate / xTimerStart).
 *   - Equal expiry times: '<=' in the insert walk puts the new timer AFTER existing
 *     ones with the same expiry, so timers started first fire first.
 */

/**
 * Limitations and how they are worked around
 * 1. Insert is O(n):
 *      With thousands of timers, use a timing wheel (TMR-22, Linux kernel) for
 *      O(1) insert, or a min-heap for O(log n).
 * 2. Auto-reload drift:
 *      Re-inserting with 'period' after the callback is correct here because the
 *      timer fires exactly on its tick. If firing can be late, compute the next
 *      expiry from the scheduled time, not from 'now'.
 * 3. Stopping a timer (not shown) must add its delta to the next node before
 *      unlinking, or every later timer fires early.
 * 4. Called from an ISR and from tasks:
 *      The list is shared, so timer_start() from a task needs a critical section;
 *      or send commands to one timer task through a queue (TMR-23).
 * 5. Tick resolution:
 *      A 1 ms tick means +-1 tick error. Sub-tick precision needs a hardware
 *      compare channel.
 */
#include <stdio.h>
#include <stdint.h>

typedef struct timer
{
    const char *name;
    uint32_t period;                        /* 0 = one-shot */
    uint32_t delta;                         /* ticks after the previous timer in the list */
    void (*cb)(struct timer *);             /* called on expiry */
    struct timer *next;
} timer_t_;

static timer_t_ *active;                    /* head = the timer that expires soonest */
static uint32_t now;                        /* current tick, only used for printing */

/* Insert t so it expires 'ticks' from now. */
static void timer_start(timer_t_ *t, uint32_t ticks)
{
    timer_t_ **pp = &active;                /* pointer to the link we may rewrite */

    while (*pp && (*pp)->delta <= ticks)    /* walk, consuming deltas */
    {
        ticks -= (*pp)->delta;              /* ticks is now relative to *pp */
        pp = &(*pp)->next;
    }
    t->delta = ticks;
    t->next = *pp;
    if (*pp)
    {
        (*pp)->delta -= ticks;              /* keep the next node relative to us */
    }
    *pp = t;                                /* link t in */
}

static void timer_tick(void)                /* called from the tick ISR */
{
    now++;
    if (!active)                            /* no timers running */
    {
        return;
    }
    if (active->delta)
    {
        active->delta--;                    /* the ONLY decrement per tick */
    }
    while (active && active->delta == 0)    /* several may expire on one tick */
    {
        timer_t_ *t = active;

        active = t->next;                   /* unlink before the callback */
        t->cb(t);
        if (t->period)
        {
            timer_start(t, t->period);      /* auto-reload */
        }
    }
}

static void on_expire(timer_t_ *t)
{
    printf("tick %3u: %s fired\n", (unsigned)now, t->name);
}

int main(void)
{
    timer_t_ blink = {"blink(50, periodic)", 50, 0, on_expire, NULL};
    timer_t_ tout  = {"timeout(120, one-shot)", 0, 0, on_expire, NULL};
    timer_t_ hb    = {"heartbeat(100, periodic)", 100, 0, on_expire, NULL};
    int i;

    timer_start(&blink, 50);                /* list: blink(50) */
    timer_start(&tout, 120);                /* list: blink(50) -> tout(70) */
    timer_start(&hb, 100);                  /* list: blink(50) -> hb(50) -> tout(20) */

    for (i = 0; i < 300; i++)               /* simulate 300 ticks */
    {
        timer_tick();
    }
    return 0;
}
