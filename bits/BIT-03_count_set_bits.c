/*
 * BIT-03: Count set bits (population count / Hamming weight)
 *
 * INTERVIEW QUESTION
 *   "Count the number of 1 bits in a 32-bit integer. Start simple, then make it
 *    faster. What is Brian Kernighan's trick and why is it faster for sparse
 *    values? How would you do it with no loops and no branches?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Popcount is used for parity, Hamming distance (BIT-11), counting free slots
 *   in a bitmap, and checking how many flags are set.
 *    1) loop over every bit           O(32)
 *    2) Brian Kernighan: x &= x - 1   O(number of set bits)  <- the expected answer
 *       x & (x - 1) clears the lowest set bit, so the loop runs once per 1 bit
 *    3) 4-bit lookup table            O(8)
 *    4) SWAR parallel bit count       O(1), no branches
 *       (SIMD Within A Register: count bits in pairs, then nibbles, then bytes,
 *        and finally add the four byte counts with one multiply)
 *    5) __builtin_popcount            single instruction on most CPUs
 */

/**
 * Limitations and how they are worked around
 * 1. __builtin_popcount is GCC/Clang only:
 *      Without a POPCNT instruction (Cortex-M) it becomes a library call - SWAR is
 *      often as fast and fully portable.
 * 2. These functions take uint32_t:
 *      For 64-bit values, split into two halves or use __builtin_popcountll.
 * 3. Lookup tables cost flash and cache misses:
 *      The 16-entry nibble table is a good compromise on small MCUs; a 256-entry
 *      byte table is faster but bigger.
 * 4. Pass signed values as unsigned:
 *      Right-shifting a negative int fills with 1s and pop_naive would never end.
 */
#include <stdio.h>
#include <stdint.h>

int pop_naive(uint32_t x)
{
    int c = 0;

    while (x)                               /* test the low bit, shift, repeat */
    {
        c += x & 1;
        x >>= 1;
    }
    return c;
}

int pop_kernighan(uint32_t x)
{
    int c = 0;

    while (x)
    {
        x &= x - 1;                         /* clears the lowest set bit each time */
        c++;
    }
    return c;
}

int pop_table(uint32_t x)
{
    static const uint8_t nib[16] = {0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4};   /* bits in 0..15 */
    int c = 0;

    while (x)                               /* 4 bits per step */
    {
        c += nib[x & 0xF];
        x >>= 4;
    }
    return c;
}

int pop_swar(uint32_t x)
{
    x = x - ((x >> 1) & 0x55555555u);                       /* count per 2-bit pair */
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);       /* sum pairs -> per nibble */
    x = (x + (x >> 4)) & 0x0F0F0F0Fu;                       /* sum nibbles -> per byte */
    return (int)((x * 0x01010101u) >> 24);                  /* add all 4 bytes into the top byte */
}

int main(void)
{
    uint32_t t[] = {0, 1, 7, 0x80000000u, 0xFFFFFFFFu, 0xA5A5A5A5u, 12345678};
    unsigned i;

    for (i = 0; i < sizeof t / sizeof t[0]; i++)
    {
        int a = pop_naive(t[i]);
        int b = pop_kernighan(t[i]);
        int c = pop_table(t[i]);
        int d = pop_swar(t[i]);
        int e = __builtin_popcount(t[i]);   /* reference */
        printf("0x%08X -> %2d %2d %2d %2d %2d %s\n", (unsigned)t[i], a, b, c, d, e,
               (a == b && b == c && c == d && d == e) ? "PASS" : "FAIL");
    }
    return 0;
}
