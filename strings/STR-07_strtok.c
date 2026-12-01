/*
 * STR-07: Implement strtok and a reentrant strtok_r
 *
 * INTERVIEW QUESTION
 *   "Implement strtok(s, delim) and the reentrant strtok_r(s, delim, &save).
 *    Why is strtok unsafe in multi-threaded code or when parsing nested
 *    structures like 'a=1;b=2'? Why can't you call it on a string literal?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Splitting a command line into fields is the first step of every CLI or AT
 *   command parser. Typical embedded use: parsing AT commands / CLI input "SET,LED,1".
 *   How it works, one token per call:
 *     1) skip leading delimiters
 *     2) remember where the token starts
 *     3) walk to the next delimiter and overwrite it with '\0' (ends the token)
 *     4) remember the position after it for the next call
 *   strtok keeps that position in hidden static state -> NOT thread-safe / not
 *   reentrant (can't nest: an inner strtok call overwrites the outer one's position).
 *   strtok_r keeps it in a variable the CALLER owns (save), so two parses can run
 *   at once.
 *   It modifies the input (writes '\0' over delimiters) -> can't use on literals.
 *   Empty fields are skipped: "LED,,1" gives "LED", "1" - not an empty token.
 */

/**
 * Limitations and how they are worked around
 * 1. Consecutive delimiters are merged, so empty fields disappear:
 *      CSV like "a,,c" needs a parser that returns "" for the middle field
 *      (strsep does this).
 * 2. The input buffer is destroyed:
 *      Copy it first if the original is still needed.
 * 3. No quoting:
 *      'SAY "hello, world"' splits inside the quotes - write a small state machine
 *      for quoted fields.
 * 4. Even strtok_r is not safe if two threads share the same 'save' or buffer.
 */
#include <stdio.h>
#include <string.h>

/* 1 if c is one of the delimiter characters */
static int is_delim(char c, const char *d)
{
    for (; *d; d++)
    {
        if (c == *d)
        {
            return 1;
        }
    }
    return 0;
}

char *my_strtok_r(char *s, const char *delim, char **save)
{
    char *tok;

    if (!s)                                 /* NULL = continue where we stopped */
    {
        s = *save;
    }
    while (*s && is_delim(*s, delim))       /* skip leading delimiters */
    {
        s++;
    }
    if (!*s)                                /* nothing left: no more tokens */
    {
        *save = s;
        return NULL;
    }
    tok = s;                                /* token starts here */
    while (*s && !is_delim(*s, delim))      /* walk to the end of the token */
    {
        s++;
    }
    if (*s)                                 /* cut the token off with '\0', step past it */
    {
        *s++ = '\0';
    }
    *save = s;                              /* bookmark for the next call */
    return tok;
}

char *my_strtok(char *s, const char *delim)
{
    static char *save;                      /* the hidden state */
    return my_strtok_r(s, delim, &save);
}

int main(void)
{
    char cmd[] = "  SET,LED,,1  ";          /* writable array, not a literal */
    char csv[] = "a=1;b=2;c=3";
    char *t;
    char *outer;                            /* bookmark for the ';' level */
    char *inner;                            /* bookmark for the '=' level */

    printf("tokens of \"  SET,LED,,1  \":");
    for (t = my_strtok(cmd, ", "); t; t = my_strtok(NULL, ", "))
    {
        printf(" [%s]", t);
    }
    printf("\n");

    /* nested parsing - only possible with the reentrant version */
    for (t = my_strtok_r(csv, ";", &outer); t; t = my_strtok_r(NULL, ";", &outer))
    {
        char *k = my_strtok_r(t, "=", &inner);
        char *v = my_strtok_r(NULL, "=", &inner);
        printf("key=%s value=%s\n", k, v);
    }
    return 0;
}
