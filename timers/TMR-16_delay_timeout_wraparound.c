/*
 * TMR-16: delay_ms() and timeout loops that survive tick-counter wraparound
 *
 * INTERVIEW QUESTION
 *   "Write delay_ms(ms) using a free-running 32-bit millisecond counter, and a
 *    wait_ready(timeout_ms) that polls a status bit but returns an error instead
 *    of hanging if the device never becomes ready. Both must work when the
 *    counter wraps around in the middle of the wait."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Busy-wait delays and hardware polling loops are everywhere in drivers. Two
 *   classic bugs:
 *     - the end time is computed as now + ms, which wraps to a small number near
 *       the top of the counter, so the loop exits immediately (or never)
 *     - a poll loop has no timeout, so a dead peripheral hangs the whole system
 *   RIGHT:  start = now(); while ((uint32_t)(now() - start) < ms) { }
 *     Elapsed time is computed with unsigned subtraction, which is correct across a wrap.
 *   WRONG:  end = now() + ms; while (now() < end) { }
 *     If end wraps past 0, the loop exits immediately (or hangs forever in other cases).
 *   Timeout pattern for polling hardware: return an error instead of hanging.
 *
 * Notes: delay_ms(1) may wait 0..1 ms of real time (tick granularity) -> wait ms+1
 * if you need "at least"; busy-wait burns power -> in an RTOS use vTaskDelay.
 * The tick counter is simulated: each call to now() advances time by 1 ms.
 */

/**
 * Limitations and how they are worked around
 * 1. Resolution is one tick:
 *      For microsecond delays use a hardware cycle counter (DWT->CYCCNT on Cortex-M)
 *      or a dedicated timer, with the same (now - start) pattern.
 * 2. Busy-waiting blocks everything else on bare metal:
 *      Use a non-blocking state machine that checks elapsed time each loop pass,
 *      or an RTOS delay that lets other tasks run.
 * 3. Delays can't exceed 2^32 ticks (49.7 days at 1 kHz):
 *      Fine for delays; long scheduling needs 64-bit time.
 * 4. g_ms must be read atomically:
 *      A 32-bit aligned read is atomic on a 32-bit MCU; on an 8/16-bit MCU read it
 *      with interrupts disabled (or the hi/lo/hi trick, TMR-15).
 */
#include <stdio.h>
#include <stdint.h>

static volatile uint32_t g_ms;              /* SysTick increments this every 1 ms */

static uint32_t now(void)                   /* simulated: every read advances 1 ms */
{
    return g_ms++;
}

/* returns real ticks waited */
static uint32_t delay_ms_good(uint32_t ms)
{
    uint32_t start = now();
    uint32_t t;

    while ((uint32_t)((t = now()) - start) < ms)   /* elapsed = now - start: wrap-safe */
    {
        /* busy-wait */
    }
    return t - start;
}

/* BUG: compares against an absolute end time that may have wrapped */
static uint32_t delay_ms_bad(uint32_t ms)
{
    uint32_t start = now();
    uint32_t end = start + ms;              /* may wrap to a tiny number */
    uint32_t t;

    while ((t = now()) < end)
    {
        if (t - start > 1000)               /* guard for the demo */
        {
            return 9999;
        }
    }
    return t - start;
}

/* poll a status bit with a timeout */
static volatile uint32_t STATUS;            /* simulated device status register */

/* Returns 0 when ready, -1 on timeout */
static int wait_ready(uint32_t timeout_ms)
{
    uint32_t start = now();

    while (!(STATUS & 1u))                  /* not ready yet */
    {
        if ((uint32_t)(now() - start) >= timeout_ms)   /* timed out */
        {
            return -1;
        }
        if (g_ms == 0x00000005u)            /* simulated: device becomes ready */
        {
            STATUS = 1;
        }
    }
    return 0;
}

int main(void)
{
    g_ms = 1000;
    printf("normal      : good waited %u ms, bad waited %u ms\n", (unsigned)delay_ms_good(50), (unsigned)delay_ms_bad(50));

    g_ms = 0xFFFFFFF0u;                     /* 16 ms before the wrap */
    printf("across wrap : good waited %u ms\n", (unsigned)delay_ms_good(50));
    g_ms = 0xFFFFFFF0u;
    printf("across wrap : bad  waited %u ms  <- exited at once, end wrapped to a small number\n",
           (unsigned)delay_ms_bad(50));

    g_ms = 0xFFFFFFF0u;
    STATUS = 0;
    printf("wait_ready across wrap, device ready at t=5 -> %d (0 = ready)\n", wait_ready(100));

    g_ms = 100;
    STATUS = 0;
    printf("wait_ready, device never ready            -> %d (-1 = timeout, no hang)\n", wait_ready(20));
    return 0;
}
