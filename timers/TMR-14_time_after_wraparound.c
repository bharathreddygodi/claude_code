/*
 * TMR-14: time_after() with wraparound (Linux jiffies style)
 *
 * INTERVIEW QUESTION
 *   "A 32-bit millisecond tick counter wraps to 0 after ~49.7 days. Write
 *    time_after(a, b) that returns true if time a is later than time b, and keeps
 *    working across the wrap. Why does  a > b  fail? Is there any case where your
 *    version gives the wrong answer?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Devices run for months, so the tick counter WILL wrap. A deadline set just
 *   before the wrap (0xFFFFFFF0 + 0x20 = 0x00000010) looks SMALLER than 'now', so
 *   a plain  now > deadline  says "expired" 32 ms early - or never, in other cases.
 *     #define time_after(a, b)   ((int32_t)((b) - (a)) < 0)     a is later than b
 *     #define time_before(a, b)  time_after(b, a)
 *   Why the signed cast works: unsigned subtraction is modulo 2^32, so (a - b) is the
 *   real forward distance from b to a even across a wrap. Interpreting that distance as
 *   signed means "less than half the ring ahead" = positive = later.
 *   Where it breaks: if the two times are 2^31 or more ticks apart, the sign flips and
 *   the answer is wrong. At 1 kHz, 2^31 ms = 24.9 days. So: never compare times further
 *   apart than that (keep a 64-bit time for long spans), and never use a plain  a > b.
 *   (Casting an out-of-range unsigned to int32_t is implementation-defined in C,
 *    but two's-complement wrap on every real compiler; C23 makes it defined.)
 */

/**
 * Work around for the limitation of delay being less than 24.9 days at 1Khz
 * 1. Using a bigger register like 64-bit, which will have 1million days
 * 2. Chaining shorter timers: It is a hardware or software technique where two or more
 *    smaller-bit timers (such as two 16-bit timers) are linked together so the overflow
 *    of one drives the clock or count of the next, creating a
 *    single wider timer (such as a 32-bit timer).
 *
 * This approach allows microcontrollers with limited timer bit-widths to measure long
 *    time intervals or count large numbers of events without frequent CPU interrupts.
 *
 * Timer Chaining Works as following ways
 * Cascade Mode (Hardware Chaining):
 *      Many microcontrollers (like STM32, AVR, or TI C2000) have internal interconnect
 *      routing. Timer A (the master) is configured to generate a trigger output (TRGO)
 *      every time it overflows. Timer B (the slave) is configured to use that trigger
 *      as its external clock source. Every 2¹⁶ ticks of Timer A increments Timer B by 1.
 * Software Chaining:
 *      If hardware routing isn't available, Timer A triggers an Interrupt Service Routine (ISR)
 *      on overflow, which increments a software counter variable in RAM (e.g., uint32_t overflow_count).
 */

#include <stdio.h>
#include <stdint.h>

/* distance from a to b, read as signed: negative means b is before a, so a is later */
#define time_after(a, b)     ((int32_t)((uint32_t)(b) - (uint32_t)(a)) < 0)
#define time_before(a, b)    time_after(b, a)
#define time_after_eq(a, b)  ((int32_t)((uint32_t)(a) - (uint32_t)(b)) >= 0)

/* WRONG near the wrap: a plain unsigned compare */
static int naive_after(uint32_t a, uint32_t b)
{
    return a > b;
}

static void show(const char *what, uint32_t a, uint32_t b)
{
    printf("%-34s a=0x%08X b=0x%08X  naive a>b=%d  time_after(a,b)=%d  time_after(b,a)=%d\n",
           what, (unsigned)a, (unsigned)b, naive_after(a, b), time_after(a, b), time_after(b, a));
}

int main(void)
{
    uint32_t now = 0xFFFFFFF0u;             /* 16 ticks before the wrap */
    uint32_t deadline = now + 0x20;         /* wraps to 0x00000010 */

    show("normal: 200 is after 100", 200, 100);
    show("deadline wrapped past 0", deadline, now);
    show("now (after wrap) vs old deadline", 0x00000015u, deadline);
    show("2^31 - 1 apart (still correct)", 0x7FFFFFFFu, 0u);
    show("2^31 apart (BREAKS: both say 1)", 0x80000000u, 0u);
    show("2^31 + 5 apart (wrong answer)", 0x80000005u, 0u);

    /* Walk 'now' across the wrap and stop at the first tick that counts as expired */
    printf("\ntime_after_eq(now, deadline) loop near the wrap:\n");
    for (now = 0xFFFFFFFDu; now != 0x00000013u; now++)
    {
        if (time_after_eq(now, deadline))
        {
            printf("  expired at now=0x%08X (deadline 0x%08X) -> PASS\n",
                   (unsigned)now, (unsigned)deadline);
            break;
        }
    }
    printf("max safe span at 1 kHz tick = %.1f days\n", 2147483648.0 / 1000 / 86400);
    return 0;
}
