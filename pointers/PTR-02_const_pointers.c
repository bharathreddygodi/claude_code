/*
 * PTR-02: const and pointers - read declarations RIGHT TO LEFT
 *
 * INTERVIEW QUESTION
 *   "Explain the difference between  const int *p,  int const *p,  int *const p
 *    and  const int *const p.  For each, which of  *p = 5  and  p = &b  compiles?
 *    Why should a function that only prints a buffer take  const char * ?
 *    Can a variable be both const and volatile?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   const lets the compiler catch accidental writes and, on MCUs, lets const data
 *   live in flash instead of scarce RAM.
 *     const int *p;        p is a pointer to const int  -> *p read-only, p can move
 *     int const *p;        same as above
 *     int *const p;        p is a const pointer to int  -> p fixed, *p writable
 *     const int *const p;  both fixed
 *   Rule: const applies to whatever is immediately to its LEFT (or to the right
 *   if nothing is on the left). Reading right to left: "p is a const pointer to int".
 *   Embedded: const data goes to flash; "volatile const" = read-only HW status register.
 *   Uncomment the ERROR lines to see the compiler errors.
 */

/**
 * Limitations and how they are worked around
 * 1. const is a promise about THIS access path, not about the object:
 *      Another non-const pointer (or hardware) may still change it - that is why a
 *      status register is 'volatile const'.
 * 2. Casting away const and writing is undefined if the object was defined const:
 *      It may sit in flash and the write faults or is ignored.
 * 3. const int and #define:
 *      A const int is not a compile-time constant in C (can't size a global
 *      array with it); use enum or #define for that.
 * 4. char ** does not convert to const char ** automatically:
 *      It would open a hole in const safety - this surprises people with argv.
 */
#include <stdio.h>

static void print_buf(const char *buf)      /* promise: function won't modify data */
{
    printf("%s\n", buf);
}

int main(void)
{
    int a = 1;
    int b = 2;

    const int *p1 = &a;                     /* pointer to const */
    p1 = &b;                                /* OK  */
    /* *p1 = 5; */                          /* ERROR: assignment of read-only location */

    int *const p2 = &a;                     /* const pointer */
    *p2 = 5;                                /* OK  */
    /* p2 = &b; */                          /* ERROR: assignment of read-only variable */

    const int *const p3 = &b;
    /* *p3 = 1; p3 = &a; */                 /* both ERROR */

    printf("*p1=%d *p2=%d (a=%d) *p3=%d\n", *p1, *p2, a, *p3);
    print_buf("const char* param accepts any string");

    /* Casting away const and writing is UB if the object was really defined const */
    return 0;
}
