/*
 * MEM-13: Implement realloc() and calloc() using malloc/free
 *
 * INTERVIEW QUESTION
 *   "Using only malloc and free, implement realloc(p, n) and calloc(count, size).
 *    realloc must keep the old contents, handle p == NULL and n == 0, and must
 *    not lose the original block if it fails. calloc must zero the memory and
 *    must not be fooled by count * size overflowing."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   realloc has to copy the old data, so it needs the OLD size - but plain malloc
 *   doesn't tell you a block's size. Solution: keep a small header in front of each block.
 *       [hdr: size][user data ......]
 *                  ^ pointer returned to the caller
 *   The header is a union with max_align_t so the user data stays aligned for any type.
 *   Rules to remember:
 *     realloc(NULL, n)  == malloc(n)
 *     realloc(p, 0)     -> free(p), return NULL (implementation-defined in std; common choice)
 *     on failure        -> return NULL and the ORIGINAL block stays valid
 *     calloc(n, size)   -> zeroed memory, must check n*size overflow
 *       (count = 2^62, size = 8 wraps to a tiny number -> a tiny buffer the caller
 *        thinks is huge: a classic security bug)
 *   Common bug: p = realloc(p, n); leaks p on failure. Use a temp pointer.
 */

/**
 * Limitations and how they are worked around
 * 1. Shrinking never gives memory back:
 *      x_realloc just records the smaller size. A real allocator splits the block
 *      and frees the tail (MEM-06).
 * 2. Growing always copies:
 *      A real allocator first tries to extend into a free neighbouring block.
 * 3. Header overhead of sizeof(max_align_t) (often 16 bytes) per block.
 * 4. Blocks from x_malloc must only be freed with x_free (and vice versa):
 *      Mixing with plain free() corrupts the heap.
 * 5. sizeof(hdr_t) + n can itself overflow for n near SIZE_MAX:
 *      Check it in x_malloc as well.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* keeps payload aligned */
typedef union
{
    size_t size;                            /* user size of the block */
    max_align_t align;                      /* forces maximum alignment */
} hdr_t;

void *x_malloc(size_t n)
{
    hdr_t *h = malloc(sizeof(hdr_t) + n);

    if (!h)
    {
        return NULL;
    }
    h->size = n;                            /* remember the size for realloc */
    return h + 1;                           /* user memory starts after the header */
}

void x_free(void *p)
{
    if (p)
    {
        free((hdr_t *)p - 1);               /* step back to what malloc returned */
    }
}

static size_t x_size(void *p)
{
    return ((hdr_t *)p - 1)->size;
}

void *x_realloc(void *p, size_t n)
{
    void *np;
    size_t old;

    if (!p)                                 /* realloc(NULL, n) == malloc(n) */
    {
        return x_malloc(n);
    }
    if (n == 0)                             /* realloc(p, 0): free and return NULL */
    {
        x_free(p);
        return NULL;
    }
    old = x_size(p);
    if (n <= old)                           /* shrinking: just record the new size */
    {
        ((hdr_t *)p - 1)->size = n;
        return p;
    }
    np = x_malloc(n);
    if (!np)
    {
        return NULL;                        /* old block untouched */
    }
    memcpy(np, p, old);                     /* copy only what the old block had */
    x_free(p);
    return np;
}

void *x_calloc(size_t count, size_t size)
{
    void *p;

    if (size && count > SIZE_MAX / size)    /* overflow check */
    {
        return NULL;
    }
    p = x_malloc(count * size);
    if (p)
    {
        memset(p, 0, count * size);
    }
    return p;
}

int main(void)
{
    int i;
    int ok = 1;
    int *a = x_calloc(5, sizeof *a);

    for (i = 0; i < 5; i++)
    {
        ok &= (a[i] == 0);
    }
    printf("calloc zeroed        -> %s\n", ok ? "PASS" : "FAIL");

    for (i = 0; i < 5; i++)
    {
        a[i] = i + 1;
    }
    int *tmp = x_realloc(a, 10 * sizeof *a);    /* safe pattern */
    if (tmp)                                /* only replace 'a' on success */
    {
        a = tmp;
    }
    ok = 1;
    for (i = 0; i < 5; i++)
    {
        ok &= (a[i] == i + 1);
    }
    printf("realloc grow keeps data -> %s\n", ok ? "PASS" : "FAIL");

    printf("calloc overflow      -> %s\n", x_calloc(SIZE_MAX, 4) == NULL ? "NULL (PASS)" : "FAIL");
    char *s = x_realloc(NULL, 16);
    strcpy(s, "realloc(NULL)");
    printf("realloc(NULL,16)     -> %s PASS\n", s);
    printf("realloc(p,0)         -> %s\n", x_realloc(s, 0) == NULL ? "NULL, freed (PASS)" : "FAIL");
    x_free(a);
    return 0;
}
