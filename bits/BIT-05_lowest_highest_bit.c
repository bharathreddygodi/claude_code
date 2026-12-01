/*
 * BIT-05: Find lowest / highest set bit
 *
 * INTERVIEW QUESTION
 *   "Given a 32-bit value, (1) isolate its lowest set bit, (2) clear its lowest
 *    set bit, (3) return the POSITION of the lowest set bit and (4) the position of
 *    the highest set bit. Do (4) in O(log 32) steps without built-ins, then show the
 *    one-instruction version. What happens for x = 0?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   An RTOS keeps one bit per ready priority and must find the highest one on
 *   every tick (RTOS-06); interrupt controllers report pending IRQs as bits.
 *    x & -x            isolates the lowest set bit
 *                      (-x = ~x + 1: everything above the lowest 1 is inverted)
 *    x & (x - 1)       clears the lowest set bit
 *    position of lowest set bit  (count trailing zeros, __builtin_ctz)
 *    position of highest set bit (floor(log2 x), 31 - __builtin_clz)
 *      binary search: is the top bit in the upper 16? then upper 8 of that? ...
 *   Used for: priority schedulers (RTOS ready bitmap), interrupt pending registers.
 *   Note: __builtin_ctz/clz(0) is undefined -> check for 0 first.
 */

/**
 * Limitations and how they are worked around
 * 1. Undefined for 0 in the built-ins:
 *      The demo never passes 0 to them; the hand-written versions return -1.
 * 2. lowest_bit_pos loops up to 31 times:
 *      Use __builtin_ctz, a de Bruijn multiply + 32-entry table, or ARM's
 *      RBIT + CLZ when speed matters.
 * 3. Cortex-M0 has no CLZ instruction:
 *      The compiler emits a library call - the binary-search version is a good
 *      replacement.
 * 4. 0u - x is used instead of -x to avoid signed overflow on unsigned-to-signed
 *      conversions - same bits, defined behaviour.
 */
#include <stdio.h>
#include <stdint.h>

int lowest_bit_pos(uint32_t x)
{
    int pos = 0;

    if (!x)                                 /* no bits set */
    {
        return -1;
    }
    while (!(x & 1))                        /* shift until bit 0 is the set bit */
    {
        x >>= 1;
        pos++;
    }
    return pos;
}

/* binary search, O(log 32) */
int highest_bit_pos(uint32_t x)
{
    int pos = 0;

    if (!x)
    {
        return -1;
    }
    if (x >= 1u << 16)                      /* top bit in the upper half? */
    {
        x >>= 16;
        pos += 16;
    }
    if (x >= 1u << 8)
    {
        x >>= 8;
        pos += 8;
    }
    if (x >= 1u << 4)
    {
        x >>= 4;
        pos += 4;
    }
    if (x >= 1u << 2)
    {
        x >>= 2;
        pos += 2;
    }
    if (x >= 1u << 1)
    {
        pos += 1;
    }
    return pos;
}

int main(void)
{
    uint32_t t[] = {1, 12, 0x80, 0x00F00000u, 0x80000001u};
    unsigned i;

    for (i = 0; i < sizeof t / sizeof t[0]; i++)
    {
        uint32_t x = t[i];
        /* (built-in results in parentheses for comparison) */
        printf("x=0x%08X lowbit=0x%08X clear_low=0x%08X lowpos=%2d(%2d) highpos=%2d(%2d)\n",
               (unsigned)x, (unsigned)(x & (0u - x)), (unsigned)(x & (x - 1)),
               lowest_bit_pos(x), __builtin_ctz(x), highest_bit_pos(x), 31 - __builtin_clz(x));
    }
    printf("zero -> lowpos=%d highpos=%d\n", lowest_bit_pos(0), highest_bit_pos(0));
    return 0;
}
