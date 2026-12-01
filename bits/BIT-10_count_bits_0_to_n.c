/*
 * BIT-10: Count set bits for every number 0..n  (LeetCode "Counting Bits")
 *
 * INTERVIEW QUESTION
 *   "Return an array where entry i is the number of 1 bits in i, for every i from
 *    0 to n. Popcounting each number is O(n * 32) - do it in O(n) by reusing
 *    answers you already have."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A small dynamic-programming problem: each answer is built from an earlier one.
 *   Naive: popcount each number -> O(n * 32).
 *   DP O(n):  bits[i] = bits[i >> 1] + (i & 1)      i without its last bit, plus that bit
 *     or      bits[i] = bits[i & (i - 1)] + 1       i without its lowest set bit, plus 1
 *   Both i >> 1 and i & (i - 1) are smaller than i, so their answers are ready.
 *   Embedded angle: this IS how you build a popcount lookup table at startup
 *   (256 entries for a byte LUT) instead of hard-coding it.
 */

/**
 * Limitations and how they are worked around
 * 1. uint8_t entries:
 *      Fine for counts up to 255 (any 32-bit value has at most 32 bits set), but the
 *      caller must provide n + 1 entries.
 * 2. Building the table at startup costs RAM (256 bytes) and boot time:
 *      A const table in flash costs nothing at runtime - generate it with a script
 *      or at compile time.
 * 3. __builtin_popcount is only used as the reference check (GCC/Clang).
 */
#include <stdio.h>
#include <stdint.h>

void count_bits_shift(uint8_t *bits, unsigned n)
{
    unsigned i;

    bits[0] = 0;
    for (i = 1; i <= n; i++)
    {
        bits[i] = (uint8_t)(bits[i >> 1] + (i & 1));    /* drop the last bit, add it back */
    }
}

void count_bits_lowbit(uint8_t *bits, unsigned n)
{
    unsigned i;

    bits[0] = 0;
    for (i = 1; i <= n; i++)
    {
        bits[i] = (uint8_t)(bits[i & (i - 1)] + 1);     /* drop the lowest 1, add 1 */
    }
}

int main(void)
{
    uint8_t a[256];
    uint8_t b[256];
    unsigned i;
    int ok = 1;

    count_bits_shift(a, 255);
    count_bits_lowbit(b, 255);
    for (i = 0; i <= 255; i++)              /* both methods agree with the built-in */
    {
        ok &= (a[i] == b[i]) && (a[i] == (uint8_t)__builtin_popcount(i));
    }

    printf("bits[0..16] :");
    for (i = 0; i <= 16; i++)
    {
        printf(" %u", a[i]);
    }
    printf("\nboth DP methods match __builtin_popcount for 0..255 -> %s\n", ok ? "PASS" : "FAIL");

    /* use the table as a byte LUT to popcount a 32-bit value */
    {
        uint32_t x = 0xDEADBEEFu;
        unsigned c = a[x & 0xFF] + a[(x >> 8) & 0xFF] + a[(x >> 16) & 0xFF] + a[x >> 24];   /* one lookup per byte */
        printf("LUT popcount(0x%08X) = %u (builtin %d)\n", (unsigned)x, c, __builtin_popcount(x));
    }
    return 0;
}
