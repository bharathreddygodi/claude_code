/*
 * CON-18: Critical sections and torn reads  (also covers CON-19: torn 64-bit read)
 *
 * INTERVIEW QUESTION
 *   "Part 1: Write enter_critical()/exit_critical() so they can be NESTED: a
 *    function that disables interrupts may call another function that also does.
 *    Part 2: A 64-bit tick counter is incremented in a timer ISR on a 32-bit CPU.
 *    The main code sometimes reads a value that is ~4 billion ticks wrong. Why,
 *    and how do you read it safely, ideally without disabling interrupts?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Part 1 - nesting:
 *     A naive pair is  disable_irq() ... enable_irq().  If outer() disables, then
 *     calls inner() which also disables and then ENABLES, interrupts are back on
 *     while outer() is still in its critical section -> outer is unprotected.
 *     Fix: save the current state, disable, and at exit restore the SAVED state.
 *       Cortex-M:  uint32_t s = __get_PRIMASK(); __disable_irq(); ... __set_PRIMASK(s);
 *     inner() then restores "disabled" and only the outermost exit re-enables.
 *   Part 2 - torn read:
 *     A 32-bit CPU reads a 64-bit value as two 32-bit loads. If the ISR fires
 *     between them and the low word rolls over (0xFFFFFFFF -> 0, high += 1), you
 *     combine the OLD low with the NEW high (or vice versa) = a value that never
 *     existed.
 *     Fix A: read both halves inside a critical section.
 *     Fix B (lock-free): read high, read low, read high again; if the two highs
 *            differ, a rollover happened in between -> retry.
 *
 * In this program interrupt masking is simulated with a PRIMASK variable, and the
 * "ISR" is injected exactly between the two reads to force the bug.
 */

/**
 * Limitations and how they are worked around
 * 1. Disabling interrupts only protects against ISRs on THIS core:
 *      On multi-core, another core keeps running. Use a spinlock + IRQ disable
 *      (spin_lock_irqsave) or atomics.
 * 2. Long critical sections increase interrupt latency for EVERY interrupt:
 *      Keep them a few instructions long. On Cortex-M3+ use BASEPRI to mask only
 *      lower-priority interrupts and leave urgent ones running (FreeRTOS does this
 *      with configMAX_SYSCALL_INTERRUPT_PRIORITY).
 * 3. The hi/lo/hi retry works only with ONE writer that changes high only on
 *      low-word rollover. For general multi-word data use a sequence counter
 *      (seqlock): writer increments seq before and after writing, reader retries
 *      if seq was odd or changed.
 * 4. Hardware fix: many MCUs offer 64-bit timer reads with a latched high word, or
 *      LDRD on Cortex-M (still not atomic against interrupts on all cores).
 */
#include <stdio.h>
#include <stdint.h>

static volatile uint32_t PRIMASK;           /* simulated: 1 = interrupts disabled */

/* Save the current mask, then disable. Caller keeps the saved value. */
static uint32_t enter_critical(void)
{
    uint32_t s = PRIMASK;
    PRIMASK = 1;
    return s;
}

/* Restore what it was before OUR enter - not blindly "enable". */
static void exit_critical(uint32_t s)
{
    PRIMASK = s;
}

static void inner(void)
{
    uint32_t s = enter_critical();          /* s = 1, because outer already disabled */
    printf("    inner: PRIMASK=%u\n", (unsigned)PRIMASK);
    exit_critical(s);                       /* restores 1, NOT 0 -> outer still protected */
}

static void outer(void)
{
    uint32_t s = enter_critical();          /* s = 0, interrupts were enabled */
    inner();
    printf("  outer after inner: PRIMASK=%u (still disabled -> correct)\n", (unsigned)PRIMASK);
    exit_critical(s);                       /* restores 0 -> interrupts enabled again */
}

/* ---- 64-bit counter split into two 32-bit words (as a 32-bit CPU sees it) ---- */
static volatile uint32_t tick_hi;
static volatile uint32_t tick_lo;

/* Timer ISR: 64-bit increment = low++, and carry into high on rollover. */
static void tick_isr(void)
{
    if (++tick_lo == 0)
    {
        tick_hi++;
    }
}

static int inject_at;                       /* 1 = fire the ISR right after the next low read */

/* Read the low word; optionally let the "ISR" fire right after it. */
static uint32_t read_lo(void)
{
    uint32_t v = tick_lo;
    if (inject_at == 1)
    {
        tick_isr();
        inject_at = 0;
    }
    return v;
}

static uint32_t read_hi(void)
{
    return tick_hi;
}

/* BUG: low and high may come from different moments in time. */
static uint64_t read_naive(void)
{
    uint32_t lo = read_lo();                /* ISR fires right after this read */
    uint32_t hi = read_hi();                /* ...so this is the NEW high with OLD low */
    return ((uint64_t)hi << 32) | lo;
}

/* FIX: lock-free retry - accept the pair only if high didn't change around low. */
static uint64_t read_safe(void)
{
    uint32_t hi;
    uint32_t lo;
    uint32_t hi2;

    do
    {
        hi  = read_hi();
        lo  = read_lo();
        hi2 = read_hi();
    } while (hi != hi2);                    /* high word changed -> lo may be stale, retry */

    return ((uint64_t)hi << 32) | lo;
}

int main(void)
{
    uint64_t v;

    printf("nested critical sections:\n");
    outer();
    printf("  after outer: PRIMASK=%u\n\n", (unsigned)PRIMASK);

    /* Counter is at 0x00000000_FFFFFFFF; the ISR will roll it to 0x00000001_00000000 */
    tick_hi = 0;
    tick_lo = 0xFFFFFFFFu;
    inject_at = 1;
    v = read_naive();
    printf("naive read : 0x%08X%08X  (true value is now 0x0000000100000000) -> TORN\n",
           (unsigned)(v >> 32), (unsigned)v);

    /* Same situation, safe reader */
    tick_hi = 0;
    tick_lo = 0xFFFFFFFFu;
    inject_at = 1;
    v = read_safe();
    printf("safe read  : 0x%08X%08X  -> consistent\n", (unsigned)(v >> 32), (unsigned)v);
    return 0;
}
