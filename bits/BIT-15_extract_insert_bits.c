/*
 * BIT-15: Extract n bits from position p, insert bits of M into N between i..j
 *
 * INTERVIEW QUESTION
 *   "(1) Extract n bits starting at bit p from a 32-bit value. (2) Given 32-bit
 *    numbers N and M and positions i <= j, insert M into N so that M occupies bits
 *    i..j of N and every other bit of N is unchanged. Handle n = 32 correctly."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Reading and writing a field inside a register or a packed protocol header
 *   (BIT-01 does it with macros, this is the function version).
 *    extract: (x >> p) & ((1 << n) - 1)
 *             shift the field down to bit 0, then keep only its n bits
 *    insert (CTCI classic): clear bits i..j in N, then OR in (M << i)
 *             mask = n ones shifted to position i; N & ~mask clears the field
 *    careful: (1 << 32) is UB -> handle full-width masks separately.
 */

/**
 * Limitations and how they are worked around
 * 1. No range checking:
 *      p >= 32 or j >= 32 shift by too much (undefined). Assert the ranges.
 * 2. insert_bits silently drops bits of M that don't fit in i..j (the & m):
 *      That is usually wanted; report an error if M is too big for the field.
 * 3. Shift by p == 32 in extract_bits is still undefined, even with n = 0.
 */
#include <stdio.h>
#include <stdint.h>

/* n ones in the low bits; safe for n = 32 */
static uint32_t mask_n(unsigned n)
{
    return n >= 32 ? 0xFFFFFFFFu : ((1u << n) - 1u);
}

uint32_t extract_bits(uint32_t x, unsigned p, unsigned n)
{
    return (x >> p) & mask_n(n);            /* move the field to bit 0, keep n bits */
}

/* i <= j */
uint32_t insert_bits(uint32_t N, uint32_t M, unsigned i, unsigned j)
{
    uint32_t m = mask_n(j - i + 1) << i;    /* ones exactly at bits i..j */
    return (N & ~m) | ((M << i) & m);       /* clear the field, then fill it with M */
}

int main(void)
{
    uint32_t x = 0xABCD1234u;

    printf("extract nibble at 8 of 0x%08X = 0x%X (expect 0x2)\n", (unsigned)x, (unsigned)extract_bits(x, 8, 4));
    printf("extract byte at 24            = 0x%X (expect 0xAB)\n", (unsigned)extract_bits(x, 24, 8));
    printf("extract all 32                = 0x%08X\n", (unsigned)extract_bits(x, 0, 32));

    /* N = 10000000000, M = 10011, i=2, j=6 -> 10001001100 */
    uint32_t r = insert_bits(0x400, 0x13, 2, 6);
    printf("insert_bits = 0x%X (expect 0x44C) %s\n", (unsigned)r, r == 0x44C ? "PASS" : "FAIL");
    return 0;
}
