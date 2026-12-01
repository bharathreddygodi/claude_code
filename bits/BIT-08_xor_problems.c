/*
 * BIT-08: XOR classics
 *
 * INTERVIEW QUESTION
 *   "(1) Every number in an array appears twice except one - find it in O(n) time
 *    and O(1) memory. (2) Two numbers appear once, all others twice - find both.
 *    (3) Every number appears THREE times except one - find it. (4) One number
 *    from 0..n is missing - find it. (5) Do two ints have opposite signs?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   XOR has three properties that make pairs cancel out: a ^ a = 0, a ^ 0 = a,
 *   and the order doesn't matter.
 *    - every number appears twice except one -> XOR all       (a^a = 0, a^0 = a)
 *    - two numbers appear once -> split by any set bit of their XOR
 *      XOR of everything = p ^ q, which is non-zero, so p and q differ in some bit.
 *      Split all numbers into two groups by that bit - each group has one single.
 *    - every number appears THREE times except one -> XOR alone fails; either
 *        a) count each bit position mod 3 (easy to explain), or
 *        b) ones/twos state machine: each bit counts 0 -> 1 -> 2 -> 0 (O(n), O(1))
 *    - missing number in 0..n -> XOR indices with values (BIT-09)
 *      every present value cancels with its index; the missing one is left
 *    - check if two ints have opposite signs -> (a ^ b) < 0
 *      the sign bits differ, so the XOR's sign bit is 1
 */

/**
 * Limitations and how they are worked around
 * 1. Wrong input = silently wrong answer:
 *      If the "twice" assumption doesn't hold, XOR returns garbage without any
 *      error. Validate input if it comes from outside.
 * 2. single_of_three_bitcount is O(32 * n):
 *      Still linear, but the ones/twos version is a single pass.
 * 3. Bit tricks on signed ints:
 *      The code casts to unsigned before shifting/masking to avoid
 *      implementation-defined behaviour with negative numbers.
 * 4. missing_number alternative: n(n+1)/2 - sum, but the sum can overflow; XOR can't.
 */
#include <stdio.h>

int single_number(const int *a, int n)
{
    int x = 0;
    int i;

    for (i = 0; i < n; i++)
    {
        x ^= a[i];                          /* pairs cancel, the single remains */
    }
    return x;
}

void two_singles(const int *a, int n, int *p, int *q)
{
    int x = 0;
    int i;
    unsigned low;

    for (i = 0; i < n; i++)                 /* x = p ^ q */
    {
        x ^= a[i];
    }
    low = (unsigned)x & (0u - (unsigned)x); /* lowest set bit of x */
    *p = *q = 0;
    for (i = 0; i < n; i++)                 /* split by that bit; pairs still cancel */
    {
        if ((unsigned)a[i] & low)
        {
            *p ^= a[i];
        }
        else
        {
            *q ^= a[i];
        }
    }
}

int single_of_three_bitcount(const int *a, int n)
{
    unsigned r = 0;
    int bit;
    int i;

    for (bit = 0; bit < 32; bit++)
    {
        unsigned cnt = 0;

        for (i = 0; i < n; i++)             /* how many numbers have this bit set */
        {
            cnt += ((unsigned)a[i] >> bit) & 1u;
        }
        if (cnt % 3)                        /* leftover bit belongs to the single number */
        {
            r |= 1u << bit;
        }
    }
    return (int)r;
}

int single_of_three_states(const int *a, int n)
{
    unsigned ones = 0;
    unsigned twos = 0;
    int i;

    for (i = 0; i < n; i++)
    {
        unsigned x = (unsigned)a[i];
        ones = (ones ^ x) & ~twos;          /* bit seen once (mod 3) */
        twos = (twos ^ x) & ~ones;          /* bit seen twice (mod 3) */
    }
    return (int)ones;                       /* bits seen 3 times reset to 0 in both */
}

/* a holds n distinct values from 0..n */
int missing_number(const int *a, int n)
{
    int x = n;                              /* index n has no array slot: start with it */
    int i;

    for (i = 0; i < n; i++)
    {
        x ^= i ^ a[i];
    }
    return x;
}

int main(void)
{
    int a[] = {4, 1, 2, 1, 2};
    int b[] = {1, 2, 1, 3, 2, 5};
    int c[] = {3, 0, 1, 5, 4};
    int d[] = {5, 9, 5, -7, 9, 5, 9};       /* -7 appears once, others three times */
    int p;
    int q;

    printf("single_number = %d (expect 4)\n", single_number(a, 5));
    two_singles(b, 6, &p, &q);
    printf("two_singles   = %d, %d (expect 3 and 5)\n", p, q);
    printf("single of 3x  = %d (bit count) %d (ones/twos) (expect -7)\n",
           single_of_three_bitcount(d, 7), single_of_three_states(d, 7));
    printf("missing       = %d (expect 2)\n", missing_number(c, 5));
    printf("opposite signs(5,-3)=%d (5,3)=%d\n", (5 ^ -3) < 0, (5 ^ 3) < 0);
    return 0;
}
