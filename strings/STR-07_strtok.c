/*
 * STR-07: Implement strtok and a reentrant strtok_r
 * strtok keeps hidden static state -> NOT thread-safe / not reentrant (can't nest).
 * It modifies the input (writes '\0' over delimiters) -> can't use on literals.
 * Typical embedded use: parsing AT commands / CLI input "SET,LED,1".
 */
#include <stdio.h>
#include <string.h>

static int is_delim(char c, const char *d)
{
    for (; *d; d++) if (c == *d) return 1;
    return 0;
}

/*
 * my_strtok_r - split a string into tokens, one token per call.
 *
 * Think of it like a bookmark reader: each call hands you the next "word"
 * (token) and leaves a bookmark so the next call knows where to pick up.
 *
 * Parameters:
 *   s     - The string to split. Pass it on the FIRST call only.
 *           On every later call pass NULL, meaning "keep going from
 *           where you stopped last time".
 *   delim - The set of separator characters, e.g. ", " means
 *           "a comma OR a space separates tokens".
 *   save  - YOUR bookmark. The caller owns this char* variable and we
 *           update it on every call. Because the bookmark lives with the
 *           caller (not in a hidden static), two parsers can run at the
 *           same time without stepping on each other. That is what makes
 *           this version "reentrant" and thread-safe.
 *
 * Returns:
 *   A pointer to the next token (a proper '\0'-terminated string),
 *   or NULL when there are no tokens left.
 *
 * Heads up: the input string is MODIFIED - we write '\0' over the
 * delimiter that ends each token. So pass a writable buffer
 * (char buf[] = "..."), never a string literal.
 *
 * Example walk-through with s = "  SET,LED" and delim = ", ":
 *
 *   call 1:  "  SET,LED"      skip "  ", token starts at 'S',
 *              ^^             stop at ',', overwrite it with '\0'
 *            -> returns "SET", bookmark now points at 'L'
 *
 *   call 2:  (NULL) continue at "LED"
 *            -> returns "LED", bookmark now points at the final '\0'
 *
 *   call 3:  (NULL) nothing left
 *            -> returns NULL
 */
char *my_strtok_r(char *s, const char *delim, char **save)
{
    char *token_start;

    /*
     * Step 1: Figure out where to start reading.
     * A non-NULL 's' means "fresh string, start from the beginning".
     * NULL means "resume from the bookmark we left last time".
     */
    if (s == NULL)
        s = *save;

    /*
     * Step 2: Skip any delimiters sitting in front of the next token.
     * This is why "a,,b" gives "a" and "b" - the empty spot between
     * the two commas is simply skipped, never returned as "".
     */
    while (*s != '\0' && is_delim(*s, delim))
        s++;

    /*
     * Step 3: Did we run out of string?
     * If all that's left was delimiters (or nothing at all), there are
     * no more tokens. Park the bookmark on the '\0' so any further
     * calls also return NULL safely, then report "done".
     */
    if (*s == '\0') {
        *save = s;
        return NULL;
    }

    /*
     * Step 4: We're standing on the first character of a real token.
     * Remember this spot - it's what we'll hand back to the caller.
     */
    token_start = s;

    /*
     * Step 5: Walk forward until we hit a delimiter or the end of the
     * string. Everything we pass over belongs to this token.
     */
    while (*s != '\0' && !is_delim(*s, delim))
        s++;

    /*
     * Step 6: Cut the token off so it becomes its own C string.
     * If we stopped on a delimiter, overwrite it with '\0' (this ends
     * the token) and step past it so the next call starts fresh.
     * If we stopped on the string's own '\0', the token is already
     * terminated and we stay put - the next call will see the end.
     */
    if (*s != '\0') {
        *s = '\0';
        s++;
    }

    /*
     * Step 7: Save the bookmark for next time and return the token.
     */
    *save = s;
    return token_start;
}

char *my_strtok(char *s, const char *delim)
{
    static char *save;                         /* the hidden state */
    return my_strtok_r(s, delim, &save);
}

int main(void)
{
    char cmd[] = "  SET,LED,,1  ";
    char csv[] = "a=1;b=2;c=3";
    char *t, *outer, *inner;

    printf("tokens of \"  SET,LED,,1  \":");
    for (t = my_strtok(cmd, ", "); t; t = my_strtok(NULL, ", "))
        printf(" [%s]", t);
    printf("\n");

    /* nested parsing - only possible with the reentrant version */
    for (t = my_strtok_r(csv, ";", &outer); t; t = my_strtok_r(NULL, ";", &outer)) {
        char *k = my_strtok_r(t, "=", &inner);
        char *v = my_strtok_r(NULL, "=", &inner);
        printf("key=%s value=%s\n", k, v);
    }
    return 0;
}
