/*
 * INT-08: Watchdog timer with per-task health check-in
 *
 * INTERVIEW QUESTION
 *   "Your system has three tasks: sensor, comms and control. How do you use the
 *    hardware watchdog so that the MCU resets if ANY one of them hangs - not just
 *    if the whole CPU locks up? Where is the wrong place to kick the watchdog?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A hardware watchdog is a counter that resets the MCU if software doesn't
 *   "kick" (reload) it before it reaches zero. It recovers from hangs in the field
 *   where no one can press reset.
 *   WRONG: kick it from a periodic timer ISR. The ISR keeps running even when a task
 *          is stuck in a deadlock or infinite loop, so the watchdog never fires.
 *   RIGHT: every task sets its own bit in a check-in mask each time it completes
 *          its loop. A supervisor kicks the watchdog only when ALL bits are set,
 *          then clears the mask for the next period. One silent task -> no kick ->
 *          reset.
 *   Here the comms task stops checking in at period 6; the watchdog fires
 *   WDT_TIMEOUT periods later.
 *
 * FOLLOW-UPS
 *   - Window watchdog: kicking too EARLY is also a fault (catches a task stuck in a
 *     tight loop that kicks constantly).
 *   - At boot, read the reset-cause register (e.g. RCC->CSR on STM32) and log
 *     watchdog resets, so field failures are visible.
 */

/**
 * Limitations and how they are worked around
 * 1. Tasks that run rarely or block for long:
 *      Their check-in period must fit inside the watchdog timeout; otherwise give
 *      them a separate, longer software deadline (TMR-20 per-task watchdog).
 * 2. The check-in mask is shared by tasks:
 *      checkin |= bit is a read-modify-write - use an atomic OR, or a critical
 *      section, or one variable per task.
 * 3. The watchdog can't be stopped once started (on most MCUs):
 *      Debuggers halt the CPU but not the IWDG - set the "freeze in debug" bit
 *      (DBGMCU) during development.
 * 4. A reset loop:
 *      If the fault happens right after boot, the device resets forever. Count
 *      consecutive watchdog resets and enter a safe / recovery mode.
 * 5. Low-power modes:
 *      The independent watchdog keeps running in STOP mode on many MCUs - wake up
 *      to kick it, or pick a timeout longer than the sleep.
 */
#include <stdio.h>
#include <stdint.h>

#define WDT_TIMEOUT 5                       /* supervisor periods until reset */
#define TASK_SENSOR (1u << 0)
#define TASK_COMMS  (1u << 1)
#define TASK_CTRL   (1u << 2)
#define ALL_TASKS   (TASK_SENSOR | TASK_COMMS | TASK_CTRL)

static volatile uint32_t checkin;           /* bit set = that task checked in this period */
static int wdt_counter = WDT_TIMEOUT;       /* simulated hardware down-counter */

static void wdt_kick(void)                  /* reload the counter */
{
    wdt_counter = WDT_TIMEOUT;
}

static int wdt_tick(void)                   /* 1 = reset fires */
{
    return --wdt_counter <= 0;
}

static void task_checkin(uint32_t bit)      /* atomic OR on real HW */
{
    checkin |= bit;
}

/* Kick only if EVERY task checked in since the last kick */
static void supervisor(int period)
{
    if ((checkin & ALL_TASKS) == ALL_TASKS)
    {
        wdt_kick();
        checkin = 0;                        /* start a fresh period */
        printf("period %2d: all tasks alive -> kick\n", period);
    }
    else
    {
        printf("period %2d: missing check-in mask 0x%X -> NO kick (wdt=%d)\n",
               period, (unsigned)(ALL_TASKS & ~checkin), wdt_counter - 1);
    }
}

int main(void)
{
    int period;

    for (period = 0; period < 20; period++)
    {
        task_checkin(TASK_SENSOR);
        if (period < 6)                     /* comms task hangs at period 6 */
        {
            task_checkin(TASK_COMMS);
        }
        task_checkin(TASK_CTRL);

        supervisor(period);
        if (wdt_tick())
        {
            printf("*** WATCHDOG RESET at period %d (comms task hung) ***\n", period);
            break;
        }
    }
    return 0;
}
