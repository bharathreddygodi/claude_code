/*
 * STR-10: Trim whitespace, remove all spaces, collapse multiple spaces, remove a char
 *
 * INTERVIEW QUESTION
 *   "Write in-place functions that (1) trim leading and trailing whitespace,
 *    (2) remove every occurrence of a character, and (3) collapse runs of spaces
 *    into a single space with no leading or trailing space. O(n) time, O(1) memory."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Cleaning up user / UART input before parsing it is routine.
 *   Pattern for all in-place filters: read pointer + write pointer, O(n), O(1) space.
 *     The read pointer visits every char; the write pointer only advances for
 *     chars we keep. Since write never gets ahead of read, nothing is overwritten
 *     before it has been read.
 *   trim: move the START pointer forward past leading spaces (returns a pointer
 *   into the same buffer), and write a '\0' after the last non-space char.
 */

/**
 * Limitations and how they are worked around
 * 1. trim() returns a pointer INTO the buffer, not the buffer start:
 *      If the caller must free the original pointer, keep it - or memmove the
 *      trimmed text to the front instead.
 * 2. collapse_spaces only handles ' ':
 *      Tabs and newlines are kept; use isspace() for all whitespace.
 * 3. All functions need a writable buffer:
 *      Passing a string literal is undefined.
 * 4. remove_char removes one char value:
 *      To remove a set of chars, test membership with a 256-entry table (STR-08).
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* returns pointer into s, modifies the end */
char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s))      /* skip leading whitespace */
    {
        s++;
    }
    if (!*s)                                /* all whitespace */
    {
        return s;
    }
    end = s + strlen(s) - 1;                /* last char */
    while (end > s && isspace((unsigned char)*end))   /* back over trailing whitespace */
    {
        end--;
    }
    end[1] = '\0';                          /* cut right after the last real char */
    return s;
}

void remove_char(char *s, char c)
{
    char *w = s;                            /* write pointer */

    for (; *s; s++)                         /* s is the read pointer */
    {
        if (*s != c)                        /* keep everything except c */
        {
            *w++ = *s;
        }
    }
    *w = '\0';
}

void collapse_spaces(char *s)
{
    char *start = s;
    char *w = s;
    int prev_space = 1;                     /* also drops leading spaces */

    for (; *s; s++)
    {
        if (*s == ' ')
        {
            if (!prev_space)                /* first space of a run: keep one */
            {
                *w++ = ' ';
            }
            prev_space = 1;
        }
        else
        {
            *w++ = *s;
            prev_space = 0;
        }
    }
    if (w > start && w[-1] == ' ')          /* drop trailing space */
    {
        w--;
    }
    *w = '\0';
}

int main(void)
{
    char a[] = "   hello world \t\n";
    char b[] = " r e m o v e   s p a c e s ";
    char c[] = "   too    many   spaces  ";

    printf("trim            : [%s]\n", trim(a));
    remove_char(b, ' ');
    printf("remove spaces   : [%s]\n", b);
    collapse_spaces(c);
    printf("collapse spaces : [%s] %s\n", c, strcmp(c, "too many spaces") ? "FAIL" : "PASS");
    return 0;
}
