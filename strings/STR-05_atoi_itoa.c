/*
 * STR-05: Implement atoi (with whitespace, sign and overflow handling) and itoa (any base)
 *
 * INTERVIEW QUESTION
 *   "Implement atoi(s): skip leading spaces, accept an optional sign, stop at the
 *    first non-digit, and clamp to INT_MAX / INT_MIN instead of overflowing.
 *    Then implement itoa(value, buf, base) for bases 2..16, including negative
 *    numbers and INT_MIN."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Parsing numbers from a UART command line or config file, and printing numbers
 *   without printf (which is large on small MCUs).
 *   atoi edge cases: leading spaces, '+'/'-', stop at first non-digit, clamp on overflow,
 *   INT_MIN. Accumulate in a wider type (long long) and check the limit after
 *   every digit, so the value can never wrap.
 *   itoa edge cases: 0, negative numbers, INT_MIN (negate as unsigned!).
 *     -INT_MIN doesn't fit in int; 0u - (unsigned)value is well defined and gives
 *     the magnitude. Digits come out least-significant first (value % base), so
 *     the result is reversed at the end. do/while makes 0 print as "0".
 */

/**
 * Limitations and how they are worked around
 * 1. atoi can't report errors:
 *      "abc" and "0" both give 0. Real code uses strtol(s, &end, 10) and checks
 *      end and errno, or returns a status + value.
 * 2. Uses long long to detect overflow:
 *      On an 8/16-bit MCU without fast 64-bit math, check before multiplying
 *      instead:  if (v > (INT_MAX - digit) / 10) -> overflow.
 * 3. my_itoa writes a '-' only for base 10:
 *      Negative numbers in other bases print their two's-complement bit pattern.
 * 4. buf must be big enough:
 *      33 bytes for base 2 (32 digits + '\0'), 12 for base 10 with sign. Pass the
 *      size in production code.
 */
#include <stdio.h>
#include <limits.h>
#include <ctype.h>
#include <string.h>

int my_atoi(const char *s)
{
    int sign = 1;
    long long v = 0;                        /* wider than int, so we can detect overflow */

    while (isspace((unsigned char)*s))      /* skip leading whitespace */
    {
        s++;
    }
    if (*s == '+' || *s == '-')             /* optional sign */
    {
        sign = (*s++ == '-') ? -1 : 1;
    }
    while (isdigit((unsigned char)*s))      /* stop at the first non-digit */
    {
        v = v * 10 + (*s++ - '0');          /* '7' - '0' = 7 */
        if (sign * v > INT_MAX)             /* clamp instead of overflowing */
        {
            return INT_MAX;
        }
        if (sign * v < INT_MIN)
        {
            return INT_MIN;
        }
    }
    return (int)(sign * v);
}

char *my_itoa(int value, char *buf, int base)
{
    static const char digits[] = "0123456789ABCDEF";
    char *p = buf;                          /* write position */
    char *a;
    char *b;
    unsigned int u;                         /* magnitude, as unsigned */

    if (base < 2 || base > 16)              /* unsupported base: empty string */
    {
        *buf = '\0';
        return buf;
    }
    if (value < 0 && base == 10)
    {
        *p++ = '-';
        u = 0u - (unsigned)value;           /* safe for INT_MIN */
    }
    else
    {
        u = (unsigned)value;
    }
    a = p;                                  /* first digit position (after any '-') */
    do                                      /* do/while: 0 still produces "0" */
    {
        *p++ = digits[u % (unsigned)base];  /* lowest digit first */
        u /= (unsigned)base;
    } while (u);
    *p = '\0';
    for (b = p - 1; a < b; a++, b--)        /* digits came out reversed */
    {
        char t = *a;
        *a = *b;
        *b = t;
    }
    return buf;
}

int main(void)
{
    const char *in[] = {"42", "   -123abc", "+7", "2147483648", "-2147483649", "abc", "  0012"};
    char buf[40];
    unsigned i;

    for (i = 0; i < sizeof in / sizeof in[0]; i++)
    {
        printf("my_atoi(\"%s\") = %d\n", in[i], my_atoi(in[i]));
    }

    printf("itoa(255,16)=%s ", my_itoa(255, buf, 16));
    printf("itoa(10,2)=%s ", my_itoa(10, buf, 2));
    printf("itoa(-450,10)=%s ", my_itoa(-450, buf, 10));
    printf("itoa(INT_MIN)=%s\n", my_itoa(INT_MIN, buf, 10));
    return 0;
}
