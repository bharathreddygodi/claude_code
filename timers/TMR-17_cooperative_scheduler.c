/*
 * TMR-17: Cooperative (time-triggered) scheduler with a task table
 *
 * INTERVIEW QUESTION
 *   "Write a cooperative scheduler for four periodic tasks with different periods
 *    and priorities. When several tasks are due at once, run the most important
 *    one first. Make the periods drift-free, and detect two kinds of trouble: a
 *    task that runs longer than its time budget, and a task that missed one or
 *    more of its releases."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A step up from RTOS-05: the same "task table + tick" idea, plus the things a
 *   real product needs to stay healthy and debuggable.
 *     task = { name, period, next_run, fn, priority, budget }
 *     Each loop: among tasks that are due, run the highest priority one; one task at a
 *     time, each runs to completion (no preemption).
 *     next_run += period          -> no drift (TMR-07): the schedule stays on the
 *                                    original grid even if a run started late
 *     if we fall a whole period behind -> count a MISSED deadline and skip ahead
 *     if a task runs longer than its budget -> count an OVERRUN (it delays everyone)
 *   The counters turn "the motor sometimes stutters" into "comms overran by 20 ms
 *   at t=60 and motor missed 4 releases".
 *
 * Simulated: a task "takes" some ms by advancing the clock.
 */

/**
 * Limitations and how they are worked around
 * 1. No preemption:
 *      One long task (comms here) delays every other task, whatever its priority.
 *      Fix: split long work into short steps (state machine), move it to an
 *      ISR/DMA, or use a preemptive RTOS.
 * 2. Priority only decides the order among tasks that are ALREADY due:
 *      A high-priority task still waits for the current task to finish.
 * 3. Skipping missed releases loses work:
 *      Fine for "latest value" tasks (control loops); for "every event counts"
 *      work, queue the events instead of relying on periodic releases.
 * 4. Budget checks need a fine clock:
 *      Measure with a microsecond timer (DWT->CYCCNT), not the 1 ms tick.
 */
#include <stdio.h>
#include <stdint.h>

static uint32_t g_ms;                       /* simulated millisecond clock */

#define time_due(now, t) ((int32_t)((now) - (t)) >= 0)   /* wrap-safe "now >= t" */

typedef struct
{
    const char *name;
    uint32_t period;                        /* ms between releases */
    uint32_t next_run;                      /* absolute time of the next release */
    uint32_t budget;                        /* max ms one run may take */
    int priority;                           /* higher = more important */
    void (*fn)(void);
    unsigned runs;                          /* statistics */
    unsigned missed;
    unsigned overruns;
} task_t;

static int comms_slow;                      /* 1 = next comms run takes 25 ms */

/* Each task "takes" time by advancing the simulated clock */
static void motor(void)
{
    g_ms += 1;
}

static void sensor(void)
{
    g_ms += 2;
}

static void comms(void)                     /* occasionally very slow */
{
    g_ms += comms_slow ? 25 : 3;
}

static void logger(void)
{
    g_ms += 4;
}

static task_t tasks[] =
{
    /* name     period next budget prio fn      runs missed overruns */
    {"motor",  5,  0, 2, 3, motor,  0, 0, 0},
    {"sensor", 10, 0, 3, 2, sensor, 0, 0, 0},
    {"comms",  20, 0, 5, 1, comms,  0, 0, 0},
    {"logger", 50, 0, 6, 0, logger, 0, 0, 0},
};
#define NT (sizeof tasks / sizeof tasks[0])

static void scheduler_step(void)
{
    task_t *pick = NULL;
    unsigned i;
    uint32_t now = g_ms;
    uint32_t start;

    /* pick the highest-priority task that is due */
    for (i = 0; i < NT; i++)
    {
        if (time_due(now, tasks[i].next_run) && (!pick || tasks[i].priority > pick->priority))
        {
            pick = &tasks[i];
        }
    }
    if (!pick)                              /* idle: real code would __WFI() */
    {
        g_ms++;
        return;
    }

    if ((uint32_t)(now - pick->next_run) >= pick->period)   /* a whole period late */
    {
        uint32_t late = (now - pick->next_run) / pick->period;   /* releases missed */
        pick->missed += late;
        pick->next_run += late * pick->period;      /* skip the missed releases */
        printf("  t=%3u %-6s MISSED %u release(s)\n", (unsigned)now, pick->name, (unsigned)late);
    }

    start = g_ms;
    pick->fn();                             /* runs to completion */
    pick->runs++;
    if (g_ms - start > pick->budget)        /* took longer than allowed */
    {
        pick->overruns++;
        printf("  t=%3u %-6s OVERRUN: took %u ms, budget %u ms\n", (unsigned)start, pick->name,
               (unsigned)(g_ms - start), (unsigned)pick->budget);
    }
    pick->next_run += pick->period;         /* no drift */
}

int main(void)
{
    unsigned i;

    while (g_ms < 200)
    {
        comms_slow = (g_ms >= 60 && g_ms < 70);     /* one slow comms run around t=60 */
        scheduler_step();
    }

    printf("\n%-7s %6s %5s %6s %8s\n", "task", "period", "runs", "missed", "overruns");
    for (i = 0; i < NT; i++)
    {
        printf("%-7s %6u %5u %6u %8u\n", tasks[i].name, (unsigned)tasks[i].period, tasks[i].runs,
               tasks[i].missed, tasks[i].overruns);
    }
    printf("\nOne 25 ms comms run made motor (5 ms period) miss releases: no preemption.\n"
           "Fixes: split long work into steps (state machine), move it to an ISR/DMA, or use an RTOS.\n");
    return 0;
}
