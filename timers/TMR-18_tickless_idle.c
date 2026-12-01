/*
 * TMR-18: Tickless idle - compute earliest deadline, program compare, sleep
 *
 * INTERVIEW QUESTION
 *   "A battery device spends 99% of its time idle, but the 1 ms SysTick still
 *    wakes the CPU 1000 times a second. How would you let it sleep until the next
 *    timer actually needs to fire? What if the hardware compare can't reach that
 *    far, or another interrupt wakes the CPU early?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Each wake-up costs energy (wake from deep sleep, run the tick ISR, go back to
 *   sleep). With nothing to do, those 1000 wake-ups a second are pure waste.
 *   Ticked idle: the 1 ms SysTick wakes the CPU 1000 times a second even with nothing to do.
 *   Tickless: when idle,
 *     1) next = earliest timer deadline (sorted list head / heap top)
 *     2) sleep_ticks = min(next - now, max the hardware compare can reach)
 *     3) program the compare register (LPTIM/RTC), stop the tick, enter low-power sleep
 *     4) on wake (compare OR any other interrupt), read the real elapsed time from the
 *        free-running counter and advance the tick count by that much
 *   Here: 5 timer deadlines over 4 s -> a handful of wake-ups instead of 4000.
 *
 * FreeRTOS: configUSE_TICKLESS_IDLE + portSUPPRESS_TICKS_AND_SLEEP().
 */

/**
 * Limitations and how they are worked around
 * 1. Wake-up latency from deep sleep:
 *      Clocks/PLL take time to restart - wake slightly before the deadline, and
 *      only enter deep sleep when the idle time is long enough to be worth it.
 * 2. Compare register range (MAX_SLEEP):
 *      A 16-bit LPTIM can't sleep for minutes - wake at the limit and sleep again
 *      (shown as "compare limit, sleep again"), or use a slower prescaler.
 * 3. Accuracy:
 *      The low-power clock (LSI/LSE) may drift; use a 32.768 kHz crystal (LSE) and
 *      correct the tick count from the free-running counter on every wake.
 * 4. Early wake by another interrupt (UART here):
 *      Must still read the elapsed time and fix the tick count, then recompute the
 *      next sleep - otherwise all timers drift.
 * 5. Periodic work that polls (instead of using timers) defeats tickless idle.
 */
#include <stdio.h>
#include <stdint.h>

#define MAX_SLEEP 1000u                     /* compare register range, in ticks */

static uint32_t deadlines[] = {30, 250, 260, 1900, 4000};   /* pending timer expiries (ms) */
#define ND (sizeof deadlines / sizeof deadlines[0])
static unsigned next_idx;                   /* first deadline not yet handled */

/* Earliest pending deadline; returns 0 when no timers are left */
static int next_deadline(uint32_t *d)
{
    if (next_idx >= ND)
    {
        return 0;
    }
    *d = deadlines[next_idx];
    return 1;
}

int main(void)
{
    uint32_t now = 0;
    uint32_t d;                             /* next deadline */
    uint32_t wakeups_tickless = 0;
    uint32_t wakeups_ticked = 4000;         /* one per ms for 4000 ms */
    uint32_t early_irq_at = 1200;           /* a UART byte arrives while sleeping */

    printf("tickless run until t=4000 ms:\n");
    while (next_deadline(&d))
    {
        uint32_t sleep = d - now;           /* ideal: sleep right up to the deadline */
        if (sleep > MAX_SLEEP)              /* compare can't reach further */
        {
            sleep = MAX_SLEEP;
        }
        /* LPTIM->CMP = LPTIM->CNT + sleep; stop SysTick; __WFI(); */

        uint32_t woke = now + sleep;
        const char *why = (woke == d) ? "timer due" : "compare limit, sleep again";
        if (now < early_irq_at && early_irq_at < woke)   /* another IRQ during the sleep */
        {
            woke = early_irq_at;
            why = "UART IRQ (early wake)";
        }
        printf("  t=%4u sleep %4u ticks -> woke at %4u (%s)\n", (unsigned)now, (unsigned)(woke - now), (unsigned)woke, why);

        now = woke;                         /* advance tick count by real elapsed time */
        wakeups_tickless++;
        if (now == d)                       /* run the expired timer */
        {
            next_idx++;
        }
        if (now == early_irq_at)            /* the UART event has been handled */
        {
            early_irq_at = 0xFFFFFFFFu;
        }
    }
    printf("wake-ups: ticked idle = %u, tickless = %u\n", (unsigned)wakeups_ticked, (unsigned)wakeups_tickless);
    return 0;
}
