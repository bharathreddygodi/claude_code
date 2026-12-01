/*
 * BIT-12: Branchless integer tricks
 *
 * INTERVIEW QUESTION
 *   "Without using if or the ?: operator, compute sign(x), abs(x), min(a, b) and
 *    max(a, b). Multiply and divide by 8 and take x % 4 without * / %. Add two
 *    integers without using '+'. Which of these tricks are actually portable?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Branches can stall a pipeline or make timing data-dependent (bad for real-time
 *   and crypto code). These tricks replace them with bit operations.
 *    sign, abs, min, max without if, multiply/divide by 2^n, odd/even,
 *    add 1 without '+', add two numbers without '+'.
 *     abs : m = x >> 31 is 0 for x >= 0 and -1 (all ones) for x < 0;
 *           (x ^ m) - m is then x, or ~x + 1 = -x
 *     min : -(a < b) is all ones when a < b, else 0 - it selects between a and b
 *     add : a ^ b is the sum without carries, (a & b) << 1 is the carries;
 *           repeat until there are no carries left
 *     -~x : ~x = -x - 1, so -~x = x + 1
 *   Assumes two's complement and arithmetic right shift (true for gcc/ARM/x86).
 */

/**
 * Limitations and how they are worked around
 * 1. x >> 31 on a negative int is implementation-defined (arithmetic shift on every
 *      mainstream compiler, but not guaranteed by C before C23's two's-complement rule).
 * 2. abs_bl(INT_MIN) overflows, exactly like abs(INT_MIN).
 * 3. Compilers already emit branchless code (CMOV, CSEL, IT blocks) for plain
 *      min/max/abs - write the clear version first and measure before using tricks.
 * 4. Shifting negative numbers right is NOT division: -13 >> 2 = -4, but -13 / 4 = -3.
 *      The shift trick is exact only for non-negative values.
 */
#include <stdio.h>
#include <stdint.h>

/* -1, 0, 1 */
int sign_of(int x)
{
    return (x > 0) - (x < 0);               /* comparisons give 0 or 1, no branch */
}

/* INT_MIN still overflows */
int abs_bl(int x)
{
    int m = x >> 31;                        /* 0 if x >= 0, -1 (all ones) if x < 0 */
    return (x ^ m) - m;                     /* x, or ~x + 1 = -x */
}

int min_bl(int a, int b)
{
    return b ^ ((a ^ b) & -(a < b));        /* a < b: b ^ a ^ b = a; else b */
}

int max_bl(int a, int b)
{
    return a ^ ((a ^ b) & -(a < b));        /* a < b: a ^ a ^ b = b; else a */
}

int add_no_plus(int a, int b)
{
    while (b)                               /* until no carries remain */
    {
        unsigned carry = ((unsigned)a & (unsigned)b) << 1;   /* positions that carry */
        a ^= b;                             /* sum without the carries */
        b = (int)carry;
    }
    return a;
}

int main(void)
{
    printf("sign(-7)=%d sign(0)=%d sign(9)=%d\n", sign_of(-7), sign_of(0), sign_of(9));
    printf("abs(-42)=%d abs(42)=%d\n", abs_bl(-42), abs_bl(42));
    printf("min(3,-8)=%d max(3,-8)=%d\n", min_bl(3, -8), max_bl(3, -8));
    printf("13 is %s, 13*8=%d, 13/4=%d, 13%%4=%d\n", (13 & 1) ? "odd" : "even", 13 << 3, 13 >> 2, 13 & 3);
    printf("add_no_plus(25, 17)=%d add_no_plus(-5, 3)=%d\n", add_no_plus(25, 17), add_no_plus(-5, 3));
    printf("x+1 without '+': -~5 = %d\n", -~5);
    return 0;
}
