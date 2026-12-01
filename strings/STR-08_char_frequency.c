/*
 * STR-08: Character frequency problems (256-entry count table, O(n))
 *
 * INTERVIEW QUESTION
 *   "Given a string: (1) find the first character that appears only once,
 *    (2) remove duplicate characters in place keeping the first occurrence,
 *    (3) check whether all characters are unique, (4) find the most frequent
 *    character. Each in O(n) time."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   All four use the same trick: a char has only 256 possible values, so a
 *   256-entry array indexed by the char replaces a hash map - O(1) lookup, no
 *   allocation. Index with (unsigned char) so bytes >= 0x80 don't go negative.
 *    - first non-repeating character: pass 1 counts, pass 2 finds the first count == 1
 *    - remove duplicate characters in place (keep first occurrence):
 *      read pointer + write pointer; copy a char only the first time it is seen
 *    - check if all characters are unique (bitmap / table)
 *    - most frequent character: track the best count while counting
 */

/**
 * Limitations and how they are worked around
 * 1. 256 ints = 1 KB of stack per call:
 *      Significant on an MCU - use uint8_t/uint16_t counts, a 32-byte bitmap for
 *      "seen", or make the table static.
 * 2. Bytes, not characters:
 *      UTF-8 letters are several bytes; count code points for real text.
 * 3. most_frequent returns the FIRST char to reach the top count:
 *      Ties are resolved by position; say so or define a different rule.
 * 4. Counts can overflow for huge inputs (uint8_t at 256) - size the counter type
 *      for the maximum string length.
 */
#include <stdio.h>
#include <string.h>

/* returns index or -1 */
int first_unique(const char *s)
{
    int cnt[256] = {0};
    int i;

    for (i = 0; s[i]; i++)                  /* pass 1: count every char */
    {
        cnt[(unsigned char)s[i]]++;
    }
    for (i = 0; s[i]; i++)                  /* pass 2: first with count 1, in string order */
    {
        if (cnt[(unsigned char)s[i]] == 1)
        {
            return i;
        }
    }
    return -1;
}

void remove_dups(char *s)
{
    unsigned char seen[256] = {0};
    char *w = s;                            /* write pointer (s is the read pointer) */

    for (; *s; s++)
    {
        if (!seen[(unsigned char)*s])       /* first time: keep it */
        {
            seen[(unsigned char)*s] = 1;
            *w++ = *s;
        }
    }
    *w = '\0';
}

int all_unique(const char *s)
{
    unsigned char seen[256] = {0};

    for (; *s; s++)
    {
        if (seen[(unsigned char)*s]++)      /* already seen before this increment */
        {
            return 0;
        }
    }
    return 1;
}

char most_frequent(const char *s)
{
    int cnt[256] = {0};
    int best = 0;
    int i;
    char c = 0;

    for (i = 0; s[i]; i++)
    {
        if (++cnt[(unsigned char)s[i]] > best)   /* new leader */
        {
            best = cnt[(unsigned char)s[i]];
            c = s[i];
        }
    }
    return c;
}

int main(void)
{
    char s[] = "programming";
    int i = first_unique("swiss");

    printf("first unique in \"swiss\" = '%c' at %d\n", "swiss"[i], i);
    printf("all_unique(\"abcde\")=%d all_unique(\"hello\")=%d\n", all_unique("abcde"), all_unique("hello"));
    printf("most frequent in \"mississippi\" = '%c'\n", most_frequent("mississippi"));
    remove_dups(s);
    printf("remove_dups(\"programming\") = \"%s\" %s\n", s, strcmp(s, "progamin") ? "FAIL" : "PASS");
    return 0;
}
