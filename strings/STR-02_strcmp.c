/*
 * STR-02: Implement strcmp, strncmp, case-insensitive strcasecmp
 *
 * INTERVIEW QUESTION
 *   "Implement strcmp(a, b), strncmp(a, b, n) and a case-insensitive
 *    strcasecmp(a, b). They return <0, 0 or >0. Why do you compare characters as
 *    unsigned char? What does strcmp("ab", "abc") return and why?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Comparing strings is the basis of command parsing, sorting and lookups.
 *   Compare as unsigned char; return the difference at the first mismatch.
 *    - Walk both strings while the chars are equal and not '\0'.
 *    - The first difference decides the result. If one string ends first, its
 *      '\0' (value 0) compares smaller - so "ab" < "abc".
 *    - unsigned char: with plain (often signed) char, bytes >= 0x80 would be
 *      negative and sort BEFORE 'a'. The C standard says compare as unsigned.
 *    - tolower() must get an unsigned char value (or EOF), otherwise passing a
 *      negative char is undefined.
 */

/**
 * Limitations and how they are worked around
 * 1. Only the SIGN of the result is meaningful:
 *      Callers must test < 0 / == 0 / > 0, never == -1 (libc may return any value).
 * 2. strcasecmp uses the C locale's tolower:
 *      It doesn't handle UTF-8 or other languages' case rules.
 * 3. Not constant-time:
 *      Comparing passwords/MACs with strcmp leaks timing - use a loop that always
 *      checks every byte.
 * 4. Both inputs must be valid, terminated strings:
 *      For buffers that may not be terminated, use strncmp with the buffer size.
 */
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <ctype.h>

int my_strcmp(const char *a, const char *b)
{
    while (*a && *a == *b)                  /* same so far and not at the end */
    {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;   /* first difference (or both '\0') */
}

int my_strncmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++)                /* at most n chars */
    {
        if (*a != *b || !*a)                /* mismatch, or both ended */
        {
            return (unsigned char)*a - (unsigned char)*b;
        }
    }
    return 0;                               /* first n chars equal */
}

int my_strcasecmp(const char *a, const char *b)
{
    int ca;
    int cb;

    do
    {
        ca = tolower((unsigned char)*a++);  /* compare lowercased chars */
        cb = tolower((unsigned char)*b++);
    } while (ca && ca == cb);
    return ca - cb;
}

/* -1, 0 or +1 so results can be compared with libc */
static int sgn(int x)
{
    return (x > 0) - (x < 0);
}

int main(void)
{
    const char *t[][2] = {{"abc", "abc"}, {"abc", "abd"}, {"b", "abc"}, {"", "a"}, {"ab", "abc"}};
    unsigned i;

    for (i = 0; i < 5; i++)
    {
        printf("strcmp(\"%s\",\"%s\") mine=%2d libc=%2d %s\n", t[i][0], t[i][1],
               sgn(my_strcmp(t[i][0], t[i][1])), sgn(strcmp(t[i][0], t[i][1])),
               sgn(my_strcmp(t[i][0], t[i][1])) == sgn(strcmp(t[i][0], t[i][1])) ? "PASS" : "FAIL");
    }
    printf("strncmp(\"abcX\",\"abcY\",3) = %d\n", my_strncmp("abcX", "abcY", 3));
    printf("strcasecmp(\"HeLLo\",\"hello\") = %d\n", my_strcasecmp("HeLLo", "hello"));
    return 0;
}
