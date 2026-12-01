/*
 * PTR-01: Pointer basics and arithmetic
 *
 * INTERVIEW QUESTION
 *   "Given  int arr[5] = {10,20,30,40,50}; int *p = arr;  how many bytes does
 *    p + 1 move? Is arr[2] the same as *(arr + 2)? Why does 2[arr] compile? What
 *    is &arr[4] - &arr[1]? And what do *p++, (*p)++, ++*p and *++p each return
 *    and change?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Every buffer walk, register map and packet parser relies on these rules:
 *    - p + 1 advances by sizeof(*p) bytes, not 1 byte
 *      (the compiler scales by the element size; cast to char* to move in bytes)
 *    - p[i] is exactly *(p + i)  (so i[p] also works!  addition is commutative)
 *    - subtracting two pointers gives an element count (ptrdiff_t), same array only
 *    - *p++ vs (*p)++ vs ++*p precedence:
 *        postfix ++ binds tighter than *, prefix ++ and * bind right-to-left
 *        *p++   = *(p++)  : read *p, then move p
 *        (*p)++ = read *p, then increment the VALUE
 *        ++*p   = ++(*p)  : increment the value, return the new value
 *        *++p   = *(++p)  : move p first, then read
 */

/**
 * Limitations and how they are worked around
 * 1. Pointer arithmetic is only defined inside one array (plus one past the end):
 *      Going further, or subtracting pointers into different arrays, is undefined
 *      even if it "works". Compare as uintptr_t if you really must.
 * 2. Pointer sizes are not always equal:
 *      All the same on x86/ARM, but some DSPs/8051 have different code/data pointer
 *      sizes. Don't store a function pointer in a void*.
 * 3. %p output differs between runs (ASLR) and needs a (void *) cast.
 * 4. Mixing ++ and * in one expression is hard to read:
 *      Fine in idioms like *dst++ = *src++, otherwise split it into two lines.
 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

int main(void)
{
    int arr[5] = {10, 20, 30, 40, 50};
    int *p = arr;                           /* arr decays to &arr[0] */
    char *c = (char *)arr;                  /* same address, 1-byte steps */
    double d[2];
    ptrdiff_t diff;

    printf("sizeof(int*)=%u sizeof(char*)=%u sizeof(double*)=%u (all pointers same size here)\n",
           (unsigned)sizeof(int *), (unsigned)sizeof(char *), (unsigned)sizeof(double *));
    printf("int*:    p=%p p+1=%p (+%u bytes)\n", (void *)p, (void *)(p + 1), (unsigned)sizeof(int));
    printf("char*:   c=%p c+1=%p (+1 byte)\n", (void *)c, (void *)(c + 1));
    printf("double*: d=%p d+1=%p (+%u bytes)\n", (void *)d, (void *)(d + 1), (unsigned)sizeof(double));

    printf("arr[2]=%d *(arr+2)=%d 2[arr]=%d\n", arr[2], *(arr + 2), 2[arr]);   /* all *(arr + 2) */

    diff = &arr[4] - &arr[1];               /* elements, not bytes */
    printf("&arr[4] - &arr[1] = %d elements\n", (int)diff);

    p = arr;
    printf("*p++   = %d (returns 10, p moves to 20)\n", *p++);
    printf("(*p)++ = %d (returns 20, arr[1] becomes 21)\n", (*p)++);
    printf("++*p   = %d (arr[1] becomes 22)\n", ++*p);
    printf("*++p   = %d (p moves to 30)\n", *++p);
    return 0;
}
