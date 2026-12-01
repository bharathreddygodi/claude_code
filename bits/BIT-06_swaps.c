/*
 * BIT-06: Swap tricks
 *
 * INTERVIEW QUESTION
 *   "(1) Swap two integers without a temporary variable - and explain when the
 *    XOR trick breaks. (2) Swap the two nibbles of a byte. (3) Swap every pair of
 *    adjacent bits (bit 0 <-> 1, 2 <-> 3, ...). (4) Swap the bits at positions i
 *    and j of a word."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Classic warm-ups that test whether you understand XOR and masks:
 *    - swap two variables with XOR (no temp) - and why it FAILS if a and b alias
 *      a ^= b; b ^= a; a ^= b;  but if a and b are the SAME variable the first step
 *      makes it 0 and the value is lost
 *    - swap nibbles of a byte: (x << 4) | (x >> 4)
 *    - swap odd and even bits: mask the odd bits (0xAA..) and shift right, mask the
 *      even bits (0x55..) and shift left, then OR
 *    - swap bits at positions i and j: only if they differ, flip both with XOR
 */

/**
 * Limitations and how they are worked around
 * 1. XOR swap is NOT faster than a temp variable on modern CPUs:
 *      The three dependent XORs are slower than two moves; compilers optimise the
 *      temp version into registers. It is an interview trick, not an optimisation.
 * 2. Arithmetic swap (a = a + b; b = a - b; a = a - b) can overflow signed ints:
 *      Prefer XOR or, better, a temp.
 * 3. swap_bits needs 0 <= i, j < 32 - larger shifts are undefined.
 * 4. swap_nibbles relies on integer promotion: x << 4 happens in int, the cast drops
 *      the extra bits.
 */
#include <stdio.h>
#include <stdint.h>

void xor_swap(int *a, int *b)
{
    if (a == b)                             /* without this, *a ^= *a makes it 0 */
    {
        return;
    }
    *a ^= *b;                               /* a = a ^ b */
    *b ^= *a;                               /* b = b ^ (a ^ b) = a */
    *a ^= *b;                               /* a = (a ^ b) ^ a = b */
}

uint8_t swap_nibbles(uint8_t x)
{
    return (uint8_t)((x << 4) | (x >> 4));  /* 0xAB -> 0xBA */
}

uint32_t swap_odd_even(uint32_t x)
{
    return ((x & 0xAAAAAAAAu) >> 1) | ((x & 0x55555555u) << 1);   /* odd bits down, even bits up */
}

uint32_t swap_bits(uint32_t x, int i, int j)
{
    if (((x >> i) & 1) != ((x >> j) & 1))   /* only act if the bits differ */
    {
        x ^= (1u << i) | (1u << j);         /* flipping both = swapping them */
    }
    return x;
}

int main(void)
{
    int a = 5;
    int b = 9;

    xor_swap(&a, &b);
    printf("xor_swap: a=%d b=%d %s\n", a, b, (a == 9 && b == 5) ? "PASS" : "FAIL");
    xor_swap(&a, &a);
    printf("xor_swap same var: a=%d %s\n", a, a == 9 ? "PASS" : "FAIL");

    printf("swap_nibbles(0xAB) = 0x%02X\n", swap_nibbles(0xAB));
    printf("swap_odd_even(0x17) = 0x%02X (expect 0x2B)\n", (unsigned)swap_odd_even(0x17));
    printf("swap_bits(0x01, 0, 4) = 0x%02X (expect 0x10)\n", (unsigned)swap_bits(0x01, 0, 4));
    return 0;
}
