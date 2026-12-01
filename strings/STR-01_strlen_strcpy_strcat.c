/*
 * STR-01: Implement strlen, strcpy, strncpy, strcat, strncat
 *
 * INTERVIEW QUESTION
 *   "Implement strlen, strcpy, strncpy, strcat and strncat without the C library.
 *    What happens with strcpy if the destination is too small? Does strncpy
 *    always null-terminate? Why is calling strcat in a loop slow? Write a safe
 *    copy function you'd actually use in firmware."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   C strings are just char arrays ended by '\0' - no length is stored, so every
 *   function must walk to the terminator, and nothing checks the buffer size.
 *   Interview points: '\0' terminator, strcpy has no bounds check (overflow!),
 *   strncpy does NOT null-terminate if src is too long and pads with zeros,
 *   strcat is O(len(dst)+len(src)) - repeated strcat in a loop is O(n^2)
 *   (each call re-scans dst from the start to find its end).
 *   strlcpy-style copy: always terminates, and returns len(src) so the caller can
 *   detect truncation (return value >= size).
 */

/**
 * Limitations and how they are worked around
 * 1. my_strcpy / my_strcat can overflow the destination:
 *      Only use them when the sizes are known to fit; otherwise my_strlcpy /
 *      snprintf with the buffer size.
 * 2. my_strncat's n limits the bytes COPIED, not the destination size:
 *      The caller must still ensure strlen(d) + n + 1 fits.
 * 3. Overlapping source and destination is undefined for all of these:
 *      Use memmove for overlapping copies.
 * 4. Byte-at-a-time loops:
 *      Optimised libcs check a word at a time for a zero byte - fine to mention.
 */
#include <stdio.h>
#include <stddef.h>
#include <string.h>

size_t my_strlen(const char *s)
{
    const char *p = s;

    while (*p)                              /* walk to the '\0' */
    {
        p++;
    }
    return (size_t)(p - s);                 /* distance = number of chars */
}

char *my_strcpy(char *d, const char *s)
{
    char *r = d;                            /* strcpy returns the destination */

    while ((*d++ = *s++) != '\0')           /* copy each char, including the '\0' */
    {
    }
    return r;
}

/* standard semantics */
char *my_strncpy(char *d, const char *s, size_t n)
{
    size_t i = 0;

    for (; i < n && s[i]; i++)              /* copy up to n chars */
    {
        d[i] = s[i];
    }
    for (; i < n; i++)                      /* pad the rest with '\0' (no '\0' if src was too long!) */
    {
        d[i] = '\0';
    }
    return d;
}

char *my_strcat(char *d, const char *s)
{
    my_strcpy(d + my_strlen(d), s);         /* copy onto the end of d */
    return d;
}

/* always terminates */
char *my_strncat(char *d, const char *s, size_t n)
{
    char *p = d + my_strlen(d);

    while (n-- && *s)
    {
        *p++ = *s++;
    }
    *p = '\0';
    return d;
}

/* Safe copy: always terminates, returns length of src (like BSD strlcpy) */
size_t my_strlcpy(char *d, const char *s, size_t size)
{
    size_t len = my_strlen(s);

    if (size)                               /* size 0: copy nothing */
    {
        size_t n = len < size - 1 ? len : size - 1;   /* leave room for '\0' */
        memcpy(d, s, n);
        d[n] = '\0';
    }
    return len;                             /* >= size means it was truncated */
}

int main(void)
{
    char buf[32];
    char small[5];

    printf("strlen(\"hello\") = %u\n", (unsigned)my_strlen("hello"));
    my_strcpy(buf, "Hello");
    my_strcat(buf, ", ");
    my_strncat(buf, "World!!!", 6);         /* only "World!" */
    printf("strcpy+strcat+strncat = \"%s\" %s\n", buf, strcmp(buf, "Hello, World!") ? "FAIL" : "PASS");

    my_strncpy(small, "truncate", sizeof small);   /* NOT terminated! */
    small[sizeof small - 1] = '\0';                /* must do this yourself */
    printf("strncpy then manual terminate = \"%s\"\n", small);

    printf("strlcpy returns %u, copied \"%s\"\n", (unsigned)my_strlcpy(small, "truncate", sizeof small), small);
    return 0;
}
