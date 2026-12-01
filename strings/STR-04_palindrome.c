/*
 * STR-04: Palindrome checks
 *
 * INTERVIEW QUESTION
 *   "(1) Is a string a palindrome? (2) Is 'A man, a plan, a canal: Panama' a
 *    palindrome if you ignore case and punctuation? (3) Is the integer 12321 a
 *    palindrome - without converting it to a string and without overflow?
 *    (4) Find the longest palindromic substring of a string."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Four variations of the two-pointer idea:
 *    - plain string palindrome (two pointers): compare from both ends inward
 *    - ignoring case and non-alphanumerics ("A man, a plan, a canal: Panama"):
 *      skip characters that don't count, compare the rest lowercased
 *    - integer palindrome without converting to a string:
 *      build the reverse of only the LOWER half of the digits and compare it with
 *      the upper half. Reversing all digits could overflow int.
 *      Numbers ending in 0 (except 0) can't be palindromes - no leading zeros.
 *    - longest palindromic substring (expand around centre, O(n^2)):
 *      every palindrome has a centre - a char (odd length) or a gap between two
 *      chars (even length). Expand outward from each of the 2n-1 centres.
 */

/**
 * Limitations and how they are worked around
 * 1. Longest palindrome is O(n^2):
 *      Manacher's algorithm does it in O(n) - mention it, rarely asked to code.
 * 2. is_pal_clean on an empty string computes s + strlen(s) - 1 = s - 1:
 *      Forming a pointer before the array is technically undefined; check for an
 *      empty string first in production code.
 * 3. ASCII only:
 *      isalnum/tolower don't handle UTF-8; accented letters would be skipped.
 * 4. Negative numbers are not palindromes here (the '-' sign) - say so.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>

int is_pal(const char *s)
{
    size_t i = 0;
    size_t j = strlen(s);

    if (j == 0)                             /* empty string is a palindrome */
    {
        return 1;
    }
    for (j--; i < j; i++, j--)              /* i from the left, j from the right */
    {
        if (s[i] != s[j])
        {
            return 0;
        }
    }
    return 1;
}

int is_pal_clean(const char *s)
{
    const char *a = s;
    const char *b = s + strlen(s) - 1;

    while (a < b)
    {
        if (!isalnum((unsigned char)*a))    /* skip punctuation/spaces on the left */
        {
            a++;
            continue;
        }
        if (!isalnum((unsigned char)*b))    /* ...and on the right */
        {
            b--;
            continue;
        }
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
        {
            return 0;
        }
        a++;
        b--;
    }
    return 1;
}

int is_pal_int(int x)
{
    int rev = 0;                            /* reversed lower half */

    if (x < 0 || (x % 10 == 0 && x != 0))   /* negative, or ends in 0 */
    {
        return 0;
    }
    while (x > rev)                         /* reverse only half -> no overflow */
    {
        rev = rev * 10 + x % 10;            /* move the last digit of x onto rev */
        x /= 10;
    }
    return x == rev || x == rev / 10;       /* even length, or odd (drop middle digit) */
}

void longest_pal(const char *s, int *start, int *len)
{
    int n = (int)strlen(s);
    int c;
    int best = 0;                           /* best length so far */
    int bs = 0;                             /* its start index */

    for (c = 0; c < n; c++)
    {
        int k;

        for (k = 0; k < 2; k++)             /* odd (c,c) and even (c,c+1) centres */
        {
            int l = c;
            int r = c + k;

            while (l >= 0 && r < n && s[l] == s[r])   /* expand while the ends match */
            {
                l--;
                r++;
            }
            if (r - l - 1 > best)           /* palindrome is s[l+1 .. r-1] */
            {
                best = r - l - 1;
                bs = l + 1;
            }
        }
    }
    *start = bs;
    *len = best;
}

int main(void)
{
    int st;
    int ln;

    printf("is_pal(\"racecar\")=%d is_pal(\"abca\")=%d\n", is_pal("racecar"), is_pal("abca"));
    printf("is_pal_clean(\"A man, a plan, a canal: Panama\")=%d\n", is_pal_clean("A man, a plan, a canal: Panama"));
    printf("is_pal_int(12321)=%d is_pal_int(1221)=%d is_pal_int(123)=%d\n",
           is_pal_int(12321), is_pal_int(1221), is_pal_int(123));
    longest_pal("forgeeksskeegfor", &st, &ln);
    printf("longest palindrome in forgeeksskeegfor = %.*s\n", ln, "forgeeksskeegfor" + st);
    return 0;
}
