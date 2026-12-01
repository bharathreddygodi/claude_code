/*
 * PTR-10: Bad pointers and how to avoid them
 *
 * INTERVIEW QUESTION
 *   "What is a wild pointer, a dangling pointer and a NULL pointer dereference?
 *    What is wrong with  char *get_name(void) { char buf[16] = "sensor"; return buf; } ?
 *    Show four correct ways to return a string from a function and say which one
 *    you'd use in firmware. What does 'restrict' promise?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Pointer bugs often "work" in testing and fail in the field, because the bad
 *   memory still holds the old value until something reuses it.
 *    - wild pointer:     uninitialised pointer -> initialise to NULL
 *    - dangling pointer: points to freed memory or a dead stack frame
 *    - returning address of a local variable (classic bug) vs static vs malloc
 *      (the local dies when the function returns; the next call overwrites it)
 *    - NULL dereference, use-after-free, double free
 *    - restrict: promise that pointers don't alias -> lets compiler optimise
 *   The buggy code is shown in comments only so this file runs cleanly.
 *
 *   Four ways to return a string, and their trade-offs:
 *     literal       : always valid, read-only
 *     static buffer : valid, but shared - not reentrant / thread-safe
 *     malloc        : valid, but the caller must remember to free
 *     caller buffer : caller owns the memory and its size - best for embedded
 */

/**
 * Limitations and how they are worked around
 * 1. Setting a pointer to NULL after free only protects THAT variable:
 *      Other copies still dangle. Keep one clear owner per allocation.
 * 2. get_name_heap() returns NULL on failure:
 *      The caller must check before printing/using it.
 * 3. restrict is not checked by the compiler:
 *      Calling add_arrays(a, a, b, n) with overlapping buffers is undefined.
 * 4. These bugs are invisible without tools:
 *      -fsanitize=address, Valgrind, or on an MCU an MPU region that faults on
 *      NULL (address 0) access.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* WRONG: returns pointer to stack memory that dies when the function returns
char *get_name_bad(void) { char buf[16] = "sensor"; return buf; }
*/

/* OK: literal lives forever */
const char *get_name_literal(void)
{
    return "sensor";
}

/* OK, not reentrant */
char *get_name_static(void)
{
    static char buf[16] = "sensor";         /* one shared buffer for every caller */
    return buf;
}

/* OK, caller frees */
char *get_name_heap(void)
{
    char *p = malloc(16);

    if (p)
    {
        strcpy(p, "sensor");
    }
    return p;
}

/* best for embedded */
void get_name_caller_buf(char *out, size_t n)
{
    snprintf(out, n, "sensor");             /* never writes more than n bytes */
}

void add_arrays(int *restrict dst, const int *restrict a, const int *restrict b, int n)
{
    int i;

    for (i = 0; i < n; i++)                 /* restrict: compiler may vectorise freely */
    {
        dst[i] = a[i] + b[i];
    }
}

int main(void)
{
    int *wild = NULL;                       /* never leave a pointer uninitialised */
    char buf[16];
    char *h;
    int x[3] = {1, 2, 3};
    int y[3] = {10, 20, 30};
    int z[3];

    printf("literal: %s, static: %s\n", get_name_literal(), get_name_static());
    h = get_name_heap();
    printf("heap: %s\n", h);
    free(h);
    h = NULL;                               /* prevent dangling use / double free */
    get_name_caller_buf(buf, sizeof buf);
    printf("caller buffer: %s\n", buf);

    if (wild == NULL)
    {
        printf("wild is NULL - checked before use\n");
    }
    free(h);                                /* free(NULL) is safe - no double free */

    add_arrays(z, x, y, 3);
    printf("restrict add: %d %d %d\n", z[0], z[1], z[2]);

    /* Detect these bugs: gcc -fsanitize=address -g file.c  (Linux/Clang), or valgrind */
    return 0;
}
