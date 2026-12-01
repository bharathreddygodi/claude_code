/*
 * TMR-20: Task watchdog - each task checks in, kick the HW watchdog only if all did
 *
 * INTERVIEW QUESTION
 *   "You have a 10 ms control loop, a comms task that runs every 200 ms and a
 *    logger that runs every 5 s. One hardware watchdog with a 300 ms timeout.
 *    Design a software layer so the device resets if ANY task stops running, and
 *    after the reset you can tell which task it was."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   INT-08 shows the check-in bitmask, which only works if all tasks run within one
 *   watchdog window. A 10 ms control loop and a 5 s logger can't share one window,
 *   so this version gives every task its OWN deadline:
 *     task_checkin(id)       -> last_seen[id] = now
 *     supervisor (every 100 ms, lowest-priority task or timer):
 *         for each task: if now - last_seen > max_interval -> that task is stuck
 *         all healthy  -> kick HW watchdog (IWDG->KR = 0xAAAA)
 *         any stuck    -> DON'T kick; log the task id to no-init RAM so you know why after reset
 *   Never kick from an ISR: interrupts keep running when every task is deadlocked.
 *   HW watchdog timeout must exceed the supervisor period + worst-case jitter.
 */

/**
 * Limitations and how they are worked around
 * 1. The supervisor itself can hang:
 *      Then nobody kicks and the HW watchdog resets - that is the desired fallback.
 *      Run it at the LOWEST priority so it also proves the CPU isn't starved.
 * 2. A task that checks in but does no useful work (stuck in a loop that still
 *      calls task_checkin) isn't caught:
 *      Check in only at the end of a successful iteration, or add sanity checks.
 * 3. max_interval must include the task's worst-case jitter:
 *      Too tight -> false resets under load; too loose -> slow detection.
 * 4. No-init RAM:
 *      Put the variable in a section the startup code doesn't zero
 *      (__attribute__((section(".noinit")))), and validate it with a magic number.
 */
#include <stdio.h>
#include <stdint.h>

#define HW_WDT_TIMEOUT 300                  /* ms */
#define SUPERVISOR_MS  100                  /* supervisor check period */

typedef struct
{
    const char *name;
    uint32_t max_interval;                  /* longest allowed gap between check-ins */
    uint32_t last_seen;                     /* time of the last check-in */
    uint32_t period;                        /* how often the task normally checks in */
    int alive;                              /* simulation: 0 = task is deadlocked */
} wtask_t;

static wtask_t tasks[] =
{
    /* name      limit   last period alive */
    {"control", 50,   0, 10,   1},
    {"comms",   500,  0, 200,  1},
    {"logger",  6000, 0, 5000, 1},
};
#define NT (sizeof tasks / sizeof tasks[0])

static uint32_t now;                        /* simulated time in ms */
static uint32_t hw_wdt_deadline = HW_WDT_TIMEOUT;   /* HW watchdog resets at this time */
static uint32_t noinit_reset_reason = 0xFFFFFFFFu;  /* survives reset in real HW */

static void task_checkin(unsigned id)
{
    tasks[id].last_seen = now;
}

static void hw_wdt_kick(void)
{
    hw_wdt_deadline = now + HW_WDT_TIMEOUT;
}

static void supervisor(void)
{
    unsigned i;
    unsigned healthy = 1;

    for (i = 0; i < NT; i++)
    {
        if (now - tasks[i].last_seen > tasks[i].max_interval)   /* silent too long */
        {
            if (healthy)                    /* print only the first stuck task */
            {
                printf("  t=%5u supervisor: '%s' silent for %u ms (limit %u) -> no kick\n", (unsigned)now,
                       tasks[i].name, (unsigned)(now - tasks[i].last_seen), (unsigned)tasks[i].max_interval);
            }
            noinit_reset_reason = i;        /* remember who, for after the reset */
            healthy = 0;
        }
    }
    if (healthy)
    {
        hw_wdt_kick();
    }
}

int main(void)
{
    unsigned i;

    for (now = 0; now < 20000; now++)
    {
        if (now == 7000)
        {
            tasks[1].alive = 0;
            printf("  t=%5u comms task deadlocks\n", (unsigned)now);
        }

        /* each live task checks in on its own period */
        for (i = 0; i < NT; i++)
        {
            if (tasks[i].alive && now % tasks[i].period == 0)
            {
                task_checkin(i);
            }
        }

        if (now % SUPERVISOR_MS == 0)
        {
            supervisor();
        }

        if ((int32_t)(now - hw_wdt_deadline) >= 0)   /* wrap-safe: deadline reached */
        {
            printf("  t=%5u *** HW WATCHDOG RESET ***\n", (unsigned)now);
            break;
        }
    }
    printf("after reboot: reset reason in no-init RAM = task %u (%s)\n", (unsigned)noinit_reset_reason,
           noinit_reset_reason < NT ? tasks[noinit_reset_reason].name : "none");
    printf("the logger's 5 s check-in never tripped the watchdog: it has its own 6 s limit\n");
    return 0;
}
