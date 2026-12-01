/*
 * BIT-02: Is x a power of 2? Next power of 2? Round up to a multiple of 2^k?
 *
 * INTERVIEW QUESTION
 *   "Write is_pow2(x) in one expression without a loop. Then next_pow2(x): the
 *    smallest power of two >= x, without a loop over bits. Finally, round an
 *    address up / down to a multiple of 8 and compute x % 8 without division."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Power-of-two sizes turn expensive division and modulo into single AND/shift
 *   instructions - which is why ring buffers, hash tables, caches and DMA
 *   alignments use them.
 *   Power of 2 has exactly one bit set -> x & (x - 1) == 0 (and x != 0!).
 *     x - 1 flips the lowest set bit and every bit below it, so AND clears that
 *     bit; if nothing is left, there was only one.
 *   Next power of 2: smear the highest bit down, then add 1.
 *     x-- (so an exact power stays the same), OR in shifted copies until every bit
 *     below the top one is 1 (0b0100_1000 -> 0b0111_1111), then +1 -> 0b1000_0000.
 *   ALIGN_UP(x, a) = (x + a - 1) & ~(a - 1);  x % a = x & (a - 1)  when a = 2^k.
 *   Used for: buffer sizes, alignment, hash table sizes, ring buffer masks.
 */

/**
 * Limitations and how they are worked around
 * 1. next_pow2 overflows for x > 2^31:
 *      The result 2^32 doesn't fit in uint32_t and wraps to 0 (0x80000001 -> 0).
 *      Check x <= 0x80000000 first.
 * 2. The ALIGN / MOD macros silently give wrong answers if 'a' is not a power of 2:
 *      Assert is_pow2(a), or use a compile-time check for constants.
 * 3. ALIGN_UP can overflow near the top of the address range.
 * 4. Many compilers already turn  x % 8  (unsigned) into  x & 7  - the macro matters
 *      for variables the compiler can't prove are powers of two.
 */
#include <stdio.h>
#include <stdint.h>

int is_pow2(uint32_t x)
{
    return x && !(x & (x - 1));             /* exactly one bit set (and not zero) */
}

/* smallest power of 2 >= x (x>0) */
uint32_t next_pow2(uint32_t x)
{
    if (x == 0)
    {
        return 1;
    }
    x--;                                    /* so exact powers of 2 map to themselves */
    x |= x >> 1;                            /* copy the top bit into every lower bit */
    x |= x >> 2;
    x |= x >> 4;
    x |= x >> 8;
    x |= x >> 16;
    return x + 1;                           /* 0b0111..1 + 1 = 0b1000..0 */
}

/* align must be a power of 2 */
#define ALIGN_UP(x, a)   (((x) + ((a) - 1)) & ~((a) - 1))
#define ALIGN_DOWN(x, a) ((x) & ~((a) - 1))
#define MOD_POW2(x, a)   ((x) & ((a) - 1))  /* x % a without division */

int main(void)
{
    uint32_t t[] = {0, 1, 2, 3, 16, 17, 100, 1024, 0x80000000u};
    unsigned i;

    for (i = 0; i < sizeof t / sizeof t[0]; i++)
    {
        printf("%10u: is_pow2=%d next_pow2=%u\n", (unsigned)t[i], is_pow2(t[i]), (unsigned)next_pow2(t[i]));
    }

    printf("ALIGN_UP(13, 8)=%u ALIGN_DOWN(13, 8)=%u 13%%8=%u\n",
           ALIGN_UP(13u, 8u), ALIGN_DOWN(13u, 8u), MOD_POW2(13u, 8u));
    return 0;
}
