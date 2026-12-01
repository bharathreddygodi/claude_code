/*
 * STR-09: Anagram check and string rotation check
 *
 * INTERVIEW QUESTION
 *   "(1) Are two strings anagrams of each other ('listen' / 'silent')?
 *    (2) Is string b a rotation of string a ('waterbottle' / 'erbottlewat'),
 *    using only one call to a substring-search function?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Anagram: same character counts -> one int[256] table, ++ for a, -- for b. O(n).
 *     If every count ends at zero, both strings used exactly the same letters.
 *     (Sorting both and comparing also works, but is O(n log n).)
 *   Rotation: b is a rotation of a  <=>  same length AND b is a substring of a+a.
 *     Every rotation of a appears somewhere inside a+a:
 *       a = "waterbottle", a+a = "waterbottlewaterbottle" contains "erbottlewat"
 *     The length check stops "bot" from matching.
 */

/**
 * Limitations and how they are worked around
 * 1. is_rotation allocates 2n+1 bytes:
 *      Avoid malloc on an MCU: check every rotation offset k by comparing
 *      a[(k + i) % n] with b[i] - O(n^2) time, O(1) memory.
 * 2. Anagram check is case- and space-sensitive:
 *      "Dormitory" vs "dirty room" fails - normalise (tolower, skip spaces) first.
 * 3. strstr on a+a is O(n^2) worst case with a naive strstr:
 *      KMP (STR-06) makes it O(n).
 * 4. is_rotation returns 0 on allocation failure, which looks like "not a rotation":
 *      Return an error code if that difference matters.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int is_anagram(const char *a, const char *b)
{
    int cnt[256] = {0};
    int i;

    if (strlen(a) != strlen(b))             /* different lengths can't be anagrams */
    {
        return 0;
    }
    for (; *a; a++, b++)
    {
        cnt[(unsigned char)*a]++;           /* letters of a add */
        cnt[(unsigned char)*b]--;           /* letters of b subtract */
    }
    for (i = 0; i < 256; i++)               /* any leftover = different letters */
    {
        if (cnt[i])
        {
            return 0;
        }
    }
    return 1;
}

int is_rotation(const char *a, const char *b)
{
    size_t n = strlen(a);
    char *aa;                               /* a concatenated with itself */
    int r;

    if (n != strlen(b))
    {
        return 0;
    }
    aa = malloc(2 * n + 1);
    if (!aa)
    {
        return 0;
    }
    memcpy(aa, a, n);
    memcpy(aa + n, a, n + 1);               /* second copy includes the '\0' */
    r = strstr(aa, b) != NULL;
    free(aa);
    return r;
}

int main(void)
{
    printf("is_anagram(listen, silent)=%d (hello, world)=%d\n", is_anagram("listen", "silent"), is_anagram("hello", "world"));
    printf("is_rotation(waterbottle, erbottlewat)=%d (abc, acb)=%d\n",
           is_rotation("waterbottle", "erbottlewat"), is_rotation("abc", "acb"));
    return 0;
}
