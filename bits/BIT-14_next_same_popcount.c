/*
 * BIT-14: Next higher number with the same number of set bits (Gosper's hack)
 *
 * INTERVIEW QUESTION
 *   "Given x, return the smallest number greater than x that has the same number
 *    of 1 bits (e.g. 6 = 0b110 -> 9 = 0b1001). Do it in O(1) with bit operations.
 *    Then use it to list every way to choose k items out of n."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Generating all k-of-n combinations in order without recursion - e.g. trying
 *   every 3-of-8 channel combination, or every k-sensor subset.
 *     x = 0b0110_0  ->  0b1000_1  (6<<1=12 -> 17)
 *   Steps:
 *     c = x & -x              lowest set bit
 *     r = x + c               ripple: the rightmost block of 1s becomes a single higher 1
 *     ones = ((r ^ x) >> 2) / c   the leftover 1s, moved to the bottom
 *     next = r | ones
 *   Intuition: to get the next larger number with the same count, move the lowest
 *   "movable" 1 up by one place and push all 1s below it as far down as possible.
 *   Also shown: the slow obvious method (count up until popcount matches) to verify,
 *   and the classic use: iterate over all k-bit subsets of n items in increasing order.
 */

/**
 * Limitations and how they are worked around
 * 1. x must not be 0 (c would be 0 and the division by c is undefined).
 * 2. Returns 0 when there is no larger value (all 1s already at the top).
 * 3. Uses a division:
 *      Slow on MCUs without a divider (Cortex-M0). Replace / c with >> ctz(x)
 *      (c is a power of two).
 * 4. next_slow can loop billions of times for some inputs - only for verification.
 */
#include <stdio.h>
#include <stdint.h>

/* x != 0; returns 0 on overflow */
uint32_t next_same_popcount(uint32_t x)
{
    uint32_t c = x & (0u - x);              /* lowest set bit */
    uint32_t r = x + c;                     /* carry through the lowest block of 1s */

    if (r == 0)                             /* the 1s were already at the top */
    {
        return 0;
    }
    return r | (((r ^ x) >> 2) / c);        /* put the remaining 1s at the bottom */
}

/* reference: try every larger number */
static uint32_t next_slow(uint32_t x)
{
    int p = __builtin_popcount(x);
    uint32_t y = x + 1;

    while (y && __builtin_popcount(y) != p)
    {
        y++;
    }
    return y;
}

static void print_bin(uint32_t x, int w)
{
    int i;

    for (i = w - 1; i >= 0; i--)
    {
        putchar(((x >> i) & 1) ? '1' : '0');
    }
}

int main(void)
{
    uint32_t t[] = {1, 6, 7, 12, 0x2C, 0x0F0, 0x7FFF0000u};
    uint32_t s;
    unsigned i;
    int ok = 1;
    int count = 0;

    for (i = 0; i < sizeof t / sizeof t[0]; i++)
    {
        uint32_t a = next_same_popcount(t[i]);
        uint32_t b = next_slow(t[i]);
        ok &= (a == b);
        printf("%10u -> %10u %s\n", (unsigned)t[i], (unsigned)a, a == b ? "PASS" : "FAIL");
    }
    printf("0xF0000000 (top bits full) -> %u (no larger value)\n", (unsigned)next_same_popcount(0xF0000000u));

    printf("all 3-of-5 subsets in order:\n ");
    for (s = 0x7; s < (1u << 5); s = next_same_popcount(s))   /* start with the lowest 3 bits */
    {
        print_bin(s, 5);
        putchar(' ');
        count++;
    }
    printf("\n count = %d (expect C(5,3) = 10) %s\n", count, (count == 10 && ok) ? "PASS" : "FAIL");
    return 0;
}
