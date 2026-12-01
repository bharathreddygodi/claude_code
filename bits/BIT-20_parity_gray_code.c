/*
 * BIT-20: Parity and Gray code
 *
 * INTERVIEW QUESTION
 *   "(1) Compute the parity of a 32-bit word (1 if it has an odd number of 1 bits)
 *    in O(log n) steps. (2) Convert a binary number to Gray code and back."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Parity = 1 if the number of set bits is odd (UART parity bit, simple error check).
 *     fold with XOR: x ^= x >> 16; x ^= x >> 8; ... ; return x & 1   O(log n)
 *     Each fold XORs the top half onto the bottom half; XOR keeps the parity, so
 *     after 5 folds bit 0 holds the parity of all 32 bits.
 *   Gray code: consecutive values differ by one bit (rotary encoders, FIFO pointers
 *   crossing clock domains).  gray = b ^ (b >> 1);  decode by XOR-ing prefixes.
 *     Decoding: binary bit i = XOR of all Gray bits from i upwards; the same
 *     5 folds compute every prefix XOR at once.
 */

/**
 * Limitations and how they are worked around
 * 1. Parity detects only an ODD number of bit errors:
 *      Two flipped bits cancel out. Use a CRC (DRV-05) or ECC for real protection.
 * 2. Hardware alternatives:
 *      __builtin_parity on GCC/Clang; many UARTs compute the parity bit themselves.
 * 3. from_gray is written for 32 bits - for narrower codes it still works (upper
 *      bits are 0), but wider codes need an extra >> 32 step.
 */
#include <stdio.h>
#include <stdint.h>

int parity(uint32_t x)
{
    x ^= x >> 16;                           /* fold 32 -> 16 bits */
    x ^= x >> 8;                            /* 16 -> 8 */
    x ^= x >> 4;
    x ^= x >> 2;
    x ^= x >> 1;                            /* bit 0 = XOR of all bits */
    return (int)(x & 1);
}

uint32_t to_gray(uint32_t b)
{
    return b ^ (b >> 1);                    /* each bit XOR the bit above it */
}

uint32_t from_gray(uint32_t g)
{
    g ^= g >> 16;                           /* prefix XOR from the top down */
    g ^= g >> 8;
    g ^= g >> 4;
    g ^= g >> 2;
    g ^= g >> 1;
    return g;
}

int main(void)
{
    uint32_t i;

    printf("parity(0x7)=%d parity(0xF)=%d parity(0x80000001)=%d\n",
           parity(0x7), parity(0xF), parity(0x80000001u));
    printf(" n  gray  decode\n");
    for (i = 0; i < 8; i++)                 /* encode, print 3 bits, decode back */
    {
        printf("%2u  %u%u%u   %u %s\n", (unsigned)i, (unsigned)(to_gray(i) >> 2 & 1),
               (unsigned)(to_gray(i) >> 1 & 1), (unsigned)(to_gray(i) & 1),
               (unsigned)from_gray(to_gray(i)), from_gray(to_gray(i)) == i ? "PASS" : "FAIL");
    }
    return 0;
}
