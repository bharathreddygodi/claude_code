/*
 * BIT-23: Bitmap / bit array - track N flags using N/8 bytes
 *
 * INTERVIEW QUESTION
 *   "You need one yes/no flag for each of 1000 IDs on an MCU with very little RAM.
 *    Implement set, clear and test on a bit array, use it to find duplicate IDs in a
 *    list, and find the first clear bit quickly."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   An array of bool uses 1 byte per flag; a bitmap uses 1 bit - 8x less memory
 *   (1000 flags in 128 bytes instead of 1000).
 *   Used for: free-block maps in allocators/filesystems, RTOS ready lists,
 *   "find duplicates in a large range with little memory", Bloom filters.
 *   word index = n / 32 (n >> 5), bit index = n % 32 (n & 31).
 *   Duplicate check: test the bit first - if it is already set, we've seen n.
 *   First zero: skip full words (0xFFFFFFFF), then count trailing zeros of ~word.
 */

/**
 * Limitations and how they are worked around
 * 1. No bounds checking:
 *      n >= NBITS writes outside the array. Check n before calling in real code.
 * 2. Each set/clear is a read-modify-write of a whole word:
 *      Not safe if an ISR updates other bits of the same word - use a critical
 *      section, atomics, or Cortex-M3/M4 bit-banding.
 * 3. Only useful for a dense, known range of keys:
 *      For sparse keys (e.g. 32-bit IDs) use a hash set, or a Bloom filter if false
 *      positives are acceptable.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define NBITS 1000u
#define WORDS ((NBITS + 31u) / 32u)         /* 32 words = 128 bytes */

static uint32_t bm[WORDS];

static void bm_set(unsigned n)
{
    bm[n >> 5] |= (1u << (n & 31));
}

static void bm_clear(unsigned n)
{
    bm[n >> 5] &= ~(1u << (n & 31));
}

static int bm_test(unsigned n)
{
    return (bm[n >> 5] >> (n & 31)) & 1u;
}

/* first free slot, e.g. block allocator */
static int bm_first_zero(void)
{
    unsigned w;

    for (w = 0; w < WORDS; w++)
    {
        if (bm[w] != 0xFFFFFFFFu)           /* some bit in this word is 0 */
        {
            int pos = (int)(w * 32u) + __builtin_ctz(~bm[w]);
            return pos < (int)NBITS ? pos : -1;
        }
    }
    return -1;
}

int main(void)
{
    int nums[] = {5, 999, 42, 5, 700, 42, 3};
    unsigned i;

    memset(bm, 0, sizeof bm);
    printf("bitmap for %u flags uses %u bytes\n", NBITS, (unsigned)sizeof bm);
    printf("duplicates: ");
    for (i = 0; i < sizeof nums / sizeof nums[0]; i++)
    {
        if (bm_test((unsigned)nums[i]))     /* already seen */
        {
            printf("%d ", nums[i]);
        }
        bm_set((unsigned)nums[i]);
    }
    printf("\n");

    memset(bm, 0, sizeof bm);
    for (i = 0; i < 40; i++)                /* slots 0..39 used... */
    {
        bm_set(i);
    }
    bm_clear(17);                           /* ...except 17 */
    printf("first free slot = %d (expect 17)\n", bm_first_zero());
    return 0;
}
