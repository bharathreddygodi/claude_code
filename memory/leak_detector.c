/*
 * Memory leak / double-free detector with malloc/free wrappers
 *
 * INTERVIEW QUESTION
 *   "Your device's free heap shrinks slowly over days until allocation fails.
 *    Without Valgrind (it doesn't run on the target), write a debug layer around
 *    malloc/free that reports every block still allocated, with the file and line
 *    that allocated it, and catches double frees."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A leak is memory that is allocated and never freed; on a device that runs for
 *   months even a few bytes per hour eventually exhausts the heap.
 *   - Macros capture __FILE__ and __LINE__ of every allocation.
 *     (A function can't know who called it; a macro expands AT the call site.)
 *   - Each allocation is tracked in a list; report what is still alive at the end.
 *   - SAFE_FREE sets the pointer to NULL to prevent dangling pointers / double free.
 *     do { ... } while (0) makes the two statements behave as ONE statement, so the
 *     macro is safe inside an unbraced if/else.
 *   Interview points: dangling pointer, double free, use-after-free, leak,
 *   tools: Valgrind, AddressSanitizer (-fsanitize=address), guard bytes/canaries.
 */

/**
 * Limitations and how they are worked around
 * 1. O(n) free (searches the whole list):
 *      Fine for debugging; a hash table keyed by pointer makes it O(1).
 * 2. Each tracking record is itself a malloc:
 *      Doubles the number of allocations. Put the record in a header in front of
 *      the user block instead (as MEM-13/MEM-14 do).
 * 3. Only catches code that uses the macros:
 *      Library code calling malloc directly isn't tracked. Linker wrapping
 *      (-Wl,--wrap=malloc) intercepts every call.
 * 4. SAFE_FREE only NULLs that one variable:
 *      Other copies of the pointer still dangle.
 * 5. Not thread safe: protect the record list with a mutex.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct rec
{
    void *ptr;                              /* the user's block */
    size_t size;
    const char *file;                       /* where it was allocated */
    int line;
    struct rec *next;
} rec_t;

static rec_t *records;                      /* list of live allocations */
static size_t bytes_in_use;

void *dbg_malloc(size_t size, const char *file, int line)
{
    void *p = malloc(size);
    rec_t *r = malloc(sizeof *r);

    if (!p || !r)                           /* either failed: undo both */
    {
        free(p);
        free(r);
        return NULL;
    }
    r->ptr = p;
    r->size = size;
    r->file = file;
    r->line = line;
    r->next = records;                      /* push on the list */
    records = r;
    bytes_in_use += size;
    return p;
}

void dbg_free(void *p, const char *file, int line)
{
    rec_t **pp;

    if (!p)
    {
        return;
    }
    for (pp = &records; *pp; pp = &(*pp)->next)
    {
        if ((*pp)->ptr == p)                /* found it: unlink, free both */
        {
            rec_t *dead = *pp;
            *pp = dead->next;
            bytes_in_use -= dead->size;
            free(dead);
            free(p);
            return;
        }
    }
    printf("  ERROR: invalid/double free of %p at %s:%d\n", p, file, line);   /* not in the list */
}

void dbg_report(void)
{
    rec_t *r;

    printf("---- leak report: %u bytes still allocated ----\n", (unsigned)bytes_in_use);
    for (r = records; r; r = r->next)
    {
        printf("  LEAK %u bytes at %p, allocated %s:%d\n", (unsigned)r->size, r->ptr, r->file, r->line);
    }
}

#define MALLOC(n)    dbg_malloc((n), __FILE__, __LINE__)
#define FREE(p)      dbg_free((p), __FILE__, __LINE__)
#define SAFE_FREE(p) do { FREE(p); (p) = NULL; } while (0)

int main(void)
{
    char *a = MALLOC(32);
    int *b = MALLOC(10 * sizeof *b);
    char *c = MALLOC(64);                   /* leaked on purpose */
    char *d;

    strcpy(a, "tracked");
    FREE(a);
    FREE(a);                                /* double free -> detected */

    SAFE_FREE(b);
    SAFE_FREE(b);                           /* harmless: b is NULL now */
    printf("b after SAFE_FREE = %p\n", (void *)b);

    d = MALLOC(16);                         /* leaked on purpose */
    (void)c;
    (void)d;
    dbg_report();
    return 0;
}
