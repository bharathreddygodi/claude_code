/*
 * PTR-05: void* and generic programming
 *
 * INTERVIEW QUESTION
 *   "Write one swap() that works for ints, doubles and structs, and a find()
 *    that searches any array with a caller-supplied comparison - like qsort does.
 *    Why can't you dereference a void*? Should you cast the result of malloc in C?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   C has no templates. Generic code is written with void* (address of anything)
 *   plus the element SIZE, and a function pointer for type-specific work.
 *    - void* holds any object pointer; must cast before dereference; no arithmetic in std C
 *      (the compiler doesn't know how big the object is)
 *    - generic swap with size parameter: swap byte by byte through unsigned char*
 *    - qsort with comparator, and a generic linear search: step through the array
 *      'size' bytes at a time and let cmp() compare elements
 *    - malloc returns void* -> no cast needed in C (cast hides a missing #include)
 *   Comparator rule: return <0, 0, >0. Use (x > y) - (x < y), not x - y, which can
 *   overflow for large values of opposite sign.
 */

/**
 * Limitations and how they are worked around
 * 1. No type safety:
 *      Passing the wrong size or the wrong comparator compiles fine and corrupts
 *      memory. Wrap generic functions in small typed helpers or macros.
 * 2. Byte-by-byte swap is slow for big elements:
 *      Swap in word-sized chunks, or use a temp buffer + memcpy.
 * 3. gfind casts away const on return (like the standard bsearch/strchr):
 *      The caller must not write through it if the array was const.
 * 4. Calls through cmp() can't be inlined:
 *      qsort is slower than a hand-written typed sort; fine for most uses.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void gswap(void *a, void *b, size_t size)
{
    unsigned char *p = a;                   /* bytes: the only way to touch "anything" */
    unsigned char *q = b;
    unsigned char t;

    while (size--)
    {
        t = *p;
        *p++ = *q;
        *q++ = t;
    }
}

void *gfind(const void *base, size_t n, size_t size, const void *key,
            int (*cmp)(const void *, const void *))
{
    const unsigned char *p = base;
    size_t i;

    for (i = 0; i < n; i++, p += size)      /* step one ELEMENT (size bytes) at a time */
    {
        if (cmp(p, key) == 0)
        {
            return (void *)p;
        }
    }
    return NULL;
}

static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a;                /* cast back to the real type */
    int y = *(const int *)b;

    return (x > y) - (x < y);               /* not x - y: that can overflow */
}

typedef struct
{
    const char *name;
    int age;
} person_t;

static int cmp_name(const void *a, const void *b)
{
    return strcmp(((const person_t *)a)->name, ((const person_t *)b)->name);
}

int main(void)
{
    int a = 1;
    int b = 2;
    int key = 7;
    int i;
    double x = 1.5;
    double y = 2.5;
    int arr[] = {5, -2, 9, 7, 0};
    person_t ppl[] = {{"Ravi", 30}, {"Anu", 25}, {"Kiran", 28}};

    gswap(&a, &b, sizeof a);                /* same function, different types */
    gswap(&x, &y, sizeof x);
    printf("gswap int: a=%d b=%d | double: x=%.1f y=%.1f\n", a, b, x, y);

    int *f = gfind(arr, 5, sizeof arr[0], &key, cmp_int);  /* void* -> int*: no cast needed */
    printf("gfind 7 -> index %d\n", f ? (int)(f - arr) : -1);

    qsort(arr, 5, sizeof arr[0], cmp_int);
    printf("qsort ints:");
    for (i = 0; i < 5; i++)
    {
        printf(" %d", arr[i]);
    }
    qsort(ppl, 3, sizeof ppl[0], cmp_name);
    printf("\nqsort structs by name: %s %s %s\n", ppl[0].name, ppl[1].name, ppl[2].name);
    return 0;
}
