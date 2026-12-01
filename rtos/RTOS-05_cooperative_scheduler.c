/*
 * RTOS-05: Cooperative (time-triggered) scheduler - "super loop with a task table"
 *
 * INTERVIEW QUESTION
 *   "You have no RTOS, only a 1 ms SysTick interrupt. Write a scheduler that runs
 *    an LED task every 500 ms, a sensor task every 200 ms and a comms task every
 *    1000 ms. Adding a task should only need a new table entry. Make it keep
 *    working when the tick counter wraps around."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A plain super loop with delays (led(); delay(500); ...) blocks everything during
 *   each delay. Instead:
 *     - a 1 ms tick ISR only increments a counter (g_ticks)
 *     - a table lists every task with its period and the tick it last ran
 *     - the main loop checks the table and runs every task whose period has
 *       elapsed; each task does a little work and RETURNS (no blocking)
 *   This is how most small bare-metal products are structured.
 *   Pros: simple, no races between tasks (only one runs at a time), tiny RAM, easy
 *         to reason about.
 *   Cons: no preemption - one slow task delays all others, so the worst-case
 *         latency = sum of all task run times.
 *
 * WRAP-SAFE CHECK
 *   (uint32_t)(now - last_run) >= period  stays correct when g_ticks wraps from
 *   0xFFFFFFFF to 0, because unsigned subtraction is modulo 2^32.
 *   Comparing  now >= last_run + period  is WRONG near the wrap.
 *
 * The tick ISR is simulated by calling SysTick_Handler() in the loop.
 */

/**
 * Limitations and how they are worked around
 * 1. A long task breaks every other task's timing:
 *      Split long work into a state machine that does one step per call, or move
 *      it to an RTOS task with preemption.
 * 2. Drift: last_run = now (not last_run + period):
 *      If the loop is late, the next run is late too and the error accumulates.
 *      Use last_run += period when a fixed long-term rate matters (and decide what
 *      to do after a big overrun: catch up or skip).
 * 3. Jitter:
 *      A task runs "on or after" its time, never exactly on it. Hard real-time
 *      work goes into an ISR or a hardware timer.
 * 4. Power:
 *      Busy-looping wastes energy - call __WFI() to sleep until the next tick,
 *      or use tickless idle (TMR-18) to skip ticks entirely.
 */
#include <stdio.h>
#include <stdint.h>

typedef struct
{
    const char *name;
    void (*fn)(void);                       /* the work; must return quickly */
    uint32_t period_ms;                     /* how often to run */
    uint32_t last_run;                      /* tick at which it last ran */
} task_t;

static volatile uint32_t g_ticks;           /* incremented by SysTick_Handler */

void SysTick_Handler(void)                  /* 1 ms tick ISR: only count */
{
    g_ticks++;
}

static void led_task(void)
{
    printf("[%4u] led toggle\n", (unsigned)g_ticks);
}

static void sensor_task(void)
{
    printf("[%4u]   sensor read\n", (unsigned)g_ticks);
}

static void comms_task(void)
{
    printf("[%4u]     comms send\n", (unsigned)g_ticks);
}

/* The task table: adding a task = adding a line here */
static task_t tasks[] =
{
    {"led",    led_task,    500, 0},
    {"sensor", sensor_task, 200, 0},
    {"comms",  comms_task,  1000, 0},
};
#define NTASKS (sizeof tasks / sizeof tasks[0])

/* One pass over the table: run every task that is due. */
static void scheduler_run_once(void)
{
    unsigned i;
    uint32_t now = g_ticks;                 /* read the volatile once */

    for (i = 0; i < NTASKS; i++)
    {
        if ((uint32_t)(now - tasks[i].last_run) >= tasks[i].period_ms)   /* wrap-safe */
        {
            tasks[i].last_run = now;
            tasks[i].fn();
        }
    }
}

int main(void)
{
    while (g_ticks < 2000)                  /* real firmware: for (;;) */
    {
        SysTick_Handler();                  /* simulated 1 ms tick */
        scheduler_run_once();
        /* __WFI();  sleep until next interrupt to save power */
    }
    printf("note: (now - last) >= period works even when the tick counter wraps.\n");
    return 0;
}
