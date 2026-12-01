/*
 * BIT-13: Subsets via bitmask, and Gray code sequences
 *
 * INTERVIEW QUESTION
 *   "(1) Print every subset of a set of n items using bitmasks. (2) Given a mask,
 *    walk all of its sub-masks efficiently. (3) Generate the n-bit Gray code, where
 *    consecutive values differ in exactly one bit - and say where Gray code is used
 *    in hardware."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Subsets: for n items, every number 0 .. 2^n - 1 is a subset; bit i set = item i included.
 *     - all subsets: for (m = 0; m < (1u << n); m++)
 *     - all subsets OF a given mask (submask walk): for (s = mask; s; s = (s - 1) & mask)
 *       s - 1 turns off the lowest set bit and turns on everything below it;
 *       & mask keeps only bits that belong to the mask. Visits each submask once,
 *       from largest to smallest (the empty set ends the loop).
 *   Gray code: consecutive values differ in exactly one bit.
 *     g(i) = i ^ (i >> 1);  decode by XOR-ing all right shifts (see BIT-20).
 *     Uses: rotary encoders, FIFO pointers crossing clock domains, Karnaugh maps.
 *     (If a counter passes 0111 -> 1000 in binary, a reader in another clock domain
 *      might see any mix of old and new bits; with Gray code only one bit changes,
 *      so it sees either the old or the new value.)
 */

/**
 * Limitations and how they are worked around
 * 1. 2^n subsets:
 *      Only practical for small n (n = 20 is already a million subsets); n must be
 *      < 32 for 1u << n to be defined.
 * 2. The submask loop never yields the empty set (s = 0 ends it):
 *      Handle {} separately, as main does.
 * 3. print_subset uses the global items[] array - n must not exceed its size.
 */
#include <stdio.h>
#include <stdint.h>

static const char *items[] = {"LED", "UART", "SPI", "ADC"};

/* print the items whose bits are set in m */
static void print_subset(uint32_t m, int n)
{
    int i;
    int first = 1;

    printf("{");
    for (i = 0; i < n; i++)
    {
        if (m & (1u << i))                  /* item i is in this subset */
        {
            printf("%s%s", first ? "" : ",", items[i]);
            first = 0;
        }
    }
    printf("}");
}

int main(void)
{
    int n = 3;
    int count = 0;
    int i;
    int ok = 1;
    uint32_t m;
    uint32_t s;
    uint32_t mask = 0xB;                    /* LED, UART, ADC */

    printf("all subsets of 3 items:\n ");
    for (m = 0; m < (1u << n); m++)         /* every number is a subset */
    {
        print_subset(m, n);
        putchar(' ');
        count++;
    }
    printf("\n count = %d (expect 2^3 = 8)\n", count);

    printf("submasks of 0x%X:\n ", (unsigned)mask);
    for (s = mask; s; s = (s - 1) & mask)
    {
        print_subset(s, 4);
        putchar(' ');
    }
    printf("{}\n");

    printf("4-bit Gray code:\n");
    for (i = 0; i < 16; i++)
    {
        uint32_t g = (uint32_t)i ^ ((uint32_t)i >> 1);                      /* Gray code of i */
        uint32_t prev = (uint32_t)(i - 1) ^ ((uint32_t)(i - 1) >> 1);       /* Gray code of i - 1 */

        if (i > 0)
        {
            ok &= (__builtin_popcount(g ^ prev) == 1);   /* exactly one bit changed */
        }
        printf(" %2d -> %u%u%u%u%s", i, (unsigned)(g >> 3 & 1), (unsigned)(g >> 2 & 1),
               (unsigned)(g >> 1 & 1), (unsigned)(g & 1), (i % 4 == 3) ? "\n" : "");
    }
    printf("each step changes exactly one bit -> %s\n", ok ? "PASS" : "FAIL");
    return 0;
}
