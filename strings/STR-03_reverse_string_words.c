/*
 * STR-03: Reverse a string in place, reverse it recursively, reverse words
 *
 * INTERVIEW QUESTION
 *   "Reverse a string in place, first iteratively and then recursively. Then
 *    reverse the order of the WORDS in a sentence in place:
 *    'the sky is blue' -> 'blue is sky the', using O(1) extra memory."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   In-place reversal with two pointers is a building block for many string and
 *   array problems (rotation, palindromes, word order).
 *    - reverse: swap the first and last chars, move both pointers inward
 *    - reverse words: "the sky is blue" -> "blue is sky the"
 *      trick: reverse the whole string, then reverse each word. O(n), O(1) space.
 *        "the sky is blue" -> "eulb si yks eht" -> "blue is sky the"
 *   Gotcha: char *s = "literal"; s[0] = 'x'; -> UB (literal is read-only).
 *           Use char s[] = "literal"; instead.
 */

/**
 * Limitations and how they are worked around
 * 1. Recursion uses O(n) stack:
 *      reverse_rec on a long string can overflow a small MCU stack - prefer the
 *      loop.
 * 2. reverse_words treats only ' ' as a separator:
 *      Multiple spaces are kept as-is (in reversed positions); tabs are part of
 *      words. Use isspace() and collapse spaces (STR-10) if needed.
 * 3. Byte-wise reversal breaks multi-byte UTF-8 characters:
 *      Reverse code points, not bytes, for non-ASCII text.
 * 4. reverse_rec takes int indices:
 *      Strings longer than INT_MAX are not handled (irrelevant on an MCU).
 */
#include <stdio.h>
#include <string.h>

/* reverse [a, b] inclusive */
void reverse_range(char *a, char *b)
{
    while (a < b)                           /* swap ends, move inward */
    {
        char t = *a;
        *a++ = *b;
        *b-- = t;
    }
}

void reverse(char *s)
{
    size_t n = strlen(s);

    if (n)                                  /* empty string: nothing to do (and s + n - 1 would be invalid) */
    {
        reverse_range(s, s + n - 1);
    }
}

void reverse_rec(char *s, int lo, int hi)
{
    if (lo >= hi)                           /* base case: met in the middle */
    {
        return;
    }
    char t = s[lo];
    s[lo] = s[hi];
    s[hi] = t;
    reverse_rec(s, lo + 1, hi - 1);
}

void reverse_words(char *s)
{
    char *start = s;                        /* start of the current word */
    char *p = s;

    reverse(s);                             /* step 1: reverse everything */
    for (;; p++)                            /* step 2: reverse each word back */
    {
        if (*p == ' ' || *p == '\0')        /* end of a word */
        {
            if (p > start)
            {
                reverse_range(start, p - 1);
            }
            if (*p == '\0')
            {
                break;
            }
            start = p + 1;
        }
    }
}

int main(void)
{
    char a[] = "embedded";                  /* arrays: writable copies */
    char b[] = "recursion";
    char c[] = "the sky is blue";

    reverse(a);
    printf("reverse        : %s\n", a);
    reverse_rec(b, 0, (int)strlen(b) - 1);
    printf("reverse_rec    : %s\n", b);
    reverse_words(c);
    printf("reverse_words  : %s %s\n", c, strcmp(c, "blue is sky the") ? "FAIL" : "PASS");
    return 0;
}
