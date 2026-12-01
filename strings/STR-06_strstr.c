/*
 * STR-06: Implement strstr (find substring)
 *
 * INTERVIEW QUESTION
 *   "Implement strstr(haystack, needle): return a pointer to the first occurrence
 *    of needle in haystack, or NULL. What is its time complexity? Can you do it in
 *    O(n + m)? What should an empty needle return?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Searching for a token in a received buffer ("OK\r\n" in a modem reply, a
 *   header in a packet) is everyday firmware work.
 *    - brute force O(n*m) - expected first answer:
 *      try every start position, compare char by char until a mismatch
 *    - KMP O(n+m) - mention it, implement if asked (prefix/failure table):
 *      lps[i] = length of the longest proper prefix of pattern[0..i] that is also
 *      a suffix of it. On a mismatch, instead of restarting the pattern, jump to
 *      lps[k-1] - the text pointer never moves backwards.
 *        "aaaab" / "aab": brute force re-checks the 'a's; KMP reuses them.
 *   Edge case: empty needle returns haystack.
 */

/**
 * Limitations and how they are worked around
 * 1. KMP allocates its table with malloc:
 *      Not acceptable in many firmware builds - use a fixed-size table with a
 *      maximum pattern length, or stay with brute force for short patterns.
 * 2. KMP returns an index and my_strstr a pointer:
 *      Different conventions on purpose (pointer like libc, index for the demo).
 * 3. Brute force is often fastest in practice for short needles:
 *      Fewer branches and no setup; libcs use Two-Way or SIMD for long ones.
 * 4. Searching a NON-terminated buffer (e.g. a DMA RX buffer) needs a length-
 *      bounded version (memmem), not strstr.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

char *my_strstr(const char *h, const char *n)
{
    if (!*n)                                /* empty needle matches at the start */
    {
        return (char *)h;
    }
    for (; *h; h++)                         /* every possible start */
    {
        const char *a = h;
        const char *b = n;

        while (*a && *b && *a == *b)        /* compare as far as it matches */
        {
            a++;
            b++;
        }
        if (!*b)                            /* reached the end of the needle: found */
        {
            return (char *)h;
        }
    }
    return NULL;
}

/* returns index or -1 */
int kmp_search(const char *t, const char *p)
{
    int n = (int)strlen(t);
    int m = (int)strlen(p);
    int i;
    int k = 0;                              /* chars of p matched so far */
    int res = -1;
    int *lps;

    if (m == 0)
    {
        return 0;
    }
    lps = malloc(m * sizeof *lps);
    if (!lps)
    {
        return -1;
    }
    lps[0] = 0;
    for (i = 1; i < m; i++)                 /* longest proper prefix that is also suffix */
    {
        while (k && p[i] != p[k])           /* fall back to a shorter prefix */
        {
            k = lps[k - 1];
        }
        if (p[i] == p[k])
        {
            k++;
        }
        lps[i] = k;
    }
    for (i = 0, k = 0; i < n; i++)          /* scan the text once */
    {
        while (k && t[i] != p[k])           /* mismatch: reuse what already matched */
        {
            k = lps[k - 1];
        }
        if (t[i] == p[k])
        {
            k++;
        }
        if (k == m)                         /* whole pattern matched */
        {
            res = i - m + 1;
            break;
        }
    }
    free(lps);
    return res;
}

int main(void)
{
    const char *h = "embedded systems interview";
    const char *needles[] = {"systems", "inter", "xyz", "", "w"};
    unsigned i;

    for (i = 0; i < 5; i++)
    {
        char *r = my_strstr(h, needles[i]);
        printf("strstr(\"%s\") -> %s | kmp idx=%d | libc %s\n", needles[i], r ? r : "NULL",
               kmp_search(h, needles[i]), r == strstr(h, needles[i]) ? "PASS" : "FAIL");
    }
    printf("kmp(\"aaaab\",\"aab\") = %d (expect 2)\n", kmp_search("aaaab", "aab"));
    return 0;
}
