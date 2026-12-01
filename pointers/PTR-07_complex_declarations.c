/*
 * PTR-07: Reading complex declarations (clockwise / right-left rule)
 *
 * INTERVIEW QUESTION
 *   "Read these out loud:  int *a[5];  int (*b)[5];  int (*d)(void);
 *    int (*e[3])(int);  int (*(*f)(void))[5];  and the prototype of signal():
 *    void (*signal(int, void (*)(int)))(int);  Then rewrite signal() with a
 *    typedef so a human can read it."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Real code (callbacks, vector tables, OS APIs) uses these types, and the
 *   syntax is confusing because C declarations mirror how the variable is USED.
 *   Right-left rule: start at the name, go right until ')' or the end, then left
 *   until '(', jump out of the parentheses and repeat.
 *   [] and () on the right bind tighter than * on the left, so parentheses are
 *   needed to make "pointer to array" or "pointer to function".
 *
 *     int *a[5];             a is an array of 5 pointers to int
 *     int (*b)[5];           b is a pointer to an array of 5 ints
 *     int *c(void);          c is a function returning pointer to int
 *     int (*d)(void);        d is a pointer to a function returning int
 *     int (*e[3])(int);      e is an array of 3 pointers to functions(int) returning int
 *     int (*(*f)(void))[5];  f is a pointer to a function returning pointer to array of 5 ints
 *     void (*signal(int, void (*)(int)))(int);   the famous signal() prototype
 *   Use typedef to make these readable - shown below for signal().
 */

/**
 * Limitations and how they are worked around
 * 1. Readability:
 *      Nobody should have to decode  int (*(*f)(void))[5]  during a code review.
 *      Build complex types step by step with typedefs.
 * 2. typedef of a pointer type hides the '*':
 *      'handler_t h' doesn't look like a pointer. Some style guides typedef the
 *      FUNCTION type instead (typedef void handler_fn(int);) and write handler_fn *h.
 * 3. The cdecl tool (cdecl.org) translates declarations to English and back -
 *      useful when reviewing unfamiliar code.
 */
#include <stdio.h>

static int g_arr[5] = {1, 2, 3, 4, 5};

static int sq(int x)
{
    return x * x;
}

static int neg(int x)
{
    return -x;
}

static int dbl(int x)
{
    return 2 * x;
}

static int *get_ptr(void)                   /* function returning int* */
{
    return &g_arr[0];
}

static int get_one(void)
{
    return 1;
}

static int (*get_arr(void))[5]              /* function returning pointer to array of 5 ints */
{
    return &g_arr;
}

typedef void (*handler_t)(int);             /* readable signal() */

static void my_handler(int s)
{
    printf("  handler got %d\n", s);
}

static handler_t my_signal(int sig, handler_t h)   /* same type as signal(), now readable */
{
    h(sig);
    return h;
}

int main(void)
{
    int x = 7;
    int y = 8;
    int *a[5] = {&x, &y};                   /* array of 5 int* */
    int (*b)[5] = &g_arr;                   /* pointer to int[5] */
    int *(*c)(void) = get_ptr;              /* pointer to function returning int* */
    int (*d)(void) = get_one;               /* pointer to function returning int */
    int (*e[3])(int) = {sq, neg, dbl};      /* array of 3 function pointers */
    int (*(*f)(void))[5] = get_arr;         /* pointer to get_arr */

    printf("*a[1]=%d  (*b)[2]=%d  *c()=%d  d()=%d\n", *a[1], (*b)[2], *c(), d());
    printf("e[0](4)=%d e[1](4)=%d e[2](4)=%d\n", e[0](4), e[1](4), e[2](4));
    printf("(*f())[4]=%d\n", (*f())[4]);
    my_signal(11, my_handler);
    return 0;
}
