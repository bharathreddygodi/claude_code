/*
 * INT-07: Reentrancy - why some functions must never be called from an ISR
 *
 * INTERVIEW QUESTION
 *   "What does it mean for a function to be reentrant? The main loop calls a
 *    helper that formats a temperature into a string, and an ISR calls the same
 *    helper. Occasionally the main loop prints the ISR's value. Find the bug and
 *    fix it. Is 'thread-safe' the same as 'reentrant'?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A function is REENTRANT if it can be interrupted half-way, called again (from
 *   an ISR or another task), and both calls still produce correct results.
 *   Things that break reentrancy:
 *     - static/global state: static buffers, strtok, rand, asctime
 *     - non-atomic access to shared hardware or data
 *     - calling non-reentrant functions: printf, malloc (they use globals/locks)
 *   Here fmt_temp_bad() returns a pointer to its static buffer. The ISR interrupts
 *   it after main's value is written, calls it again, and overwrites the SAME
 *   buffer with its own value -> main returns the ISR's string.
 *   Fixes: use only locals and parameters, let the CALLER provide the buffer
 *   (fmt_temp_good, like strtok_r / asctime_r), or protect the state with a
 *   critical section.
 *   Thread-safe != reentrant: a function protected by a mutex is thread-safe, but
 *   if an ISR re-enters it while the mutex is held, the ISR can never get the
 *   mutex -> deadlock.
 *
 * Simulation: a hook fires the "ISR" in the middle of the function.
 */

/**
 * Limitations and how they are worked around
 * 1. Some library functions can't be made reentrant by the caller:
 *      Use the _r variants (strtok_r, rand_r), or newlib's reentrant mode
 *      (struct _reent per task, configUSE_NEWLIB_REENTRANT in FreeRTOS).
 * 2. Caller-provided buffers move the responsibility:
 *      The caller must keep the buffer alive (not return a pointer to a local)
 *      and large enough - pass its size.
 * 3. Critical sections make a function safe but increase interrupt latency:
 *      Keep them short, or redesign so the ISR doesn't call the function at all
 *      (defer to a task).
 * 4. Hardware state is shared too:
 *      A driver that writes an address register and then a data register is not
 *      reentrant; an ISR using the same peripheral in between breaks it.
 */
#include <stdio.h>
#include <string.h>

static void (*interrupt_hook)(void);        /* "ISR" to fire mid-function (simulation) */

/* NOT reentrant: result lives in a static buffer */
static char *fmt_temp_bad(int t)
{
    static char buf[32];                    /* ONE buffer shared by every caller */

    snprintf(buf, sizeof buf, "temp=%d", t);
    if (interrupt_hook)                     /* ISR hits here */
    {
        void (*h)(void) = interrupt_hook;
        interrupt_hook = NULL;              /* fire only once */
        h();
    }
    return buf;                             /* may now contain the ISR's text */
}

/* Reentrant: caller provides the storage */
static char *fmt_temp_good(int t, char *buf, size_t n)
{
    snprintf(buf, n, "temp=%d", t);
    if (interrupt_hook)                     /* ISR hits here too, but uses its own buffer */
    {
        void (*h)(void) = interrupt_hook;
        interrupt_hook = NULL;
        h();
    }
    return buf;
}

static char isr_result[32];

static void isr_bad(void)
{
    strcpy(isr_result, fmt_temp_bad(99));   /* overwrites main's static buffer */
}

static void isr_good(void)
{
    char b[32];                             /* ISR's own buffer on its stack */
    strcpy(isr_result, fmt_temp_good(99, b, sizeof b));
}

int main(void)
{
    char mine[32];                          /* main's own buffer */
    char *r;

    interrupt_hook = isr_bad;
    r = fmt_temp_bad(25);
    printf("non-reentrant: main expected \"temp=25\", got \"%s\" -> %s\n", r, strcmp(r, "temp=25") ? "CORRUPTED" : "ok");

    interrupt_hook = isr_good;
    r = fmt_temp_good(25, mine, sizeof mine);
    printf("reentrant    : main expected \"temp=25\", got \"%s\" -> %s (isr got \"%s\")\n",
           r, strcmp(r, "temp=25") ? "CORRUPTED" : "PASS", isr_result);
    return 0;
}
