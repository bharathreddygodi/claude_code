/*
 * MEM-06: Write your own malloc()/free() on top of a static heap array
 *
 * INTERVIEW QUESTION
 *   "You have a 1 KB static array and no C library. Implement my_malloc(size) and
 *    my_free(ptr). Returned memory must be 8-byte aligned, freed memory must be
 *    reusable for bigger requests later, and a double free must not corrupt the
 *    heap. Compare first-fit and best-fit."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Shows you understand what malloc really does - and why embedded code avoids it.
 *   Every block (used or free) starts with a header; the headers form a doubly
 *   linked list in address order:
 *       [hdr|payload....][hdr|payload..][hdr|free..............]
 *   - First-fit or best-fit search over a linked list of block headers.
 *       first-fit: take the first block big enough - fast, fragments the front of the heap
 *       best-fit : take the smallest block big enough - keeps big holes intact, but scans
 *                  the whole list and tends to leave tiny unusable slivers
 *   - Split a block if it is much bigger than requested.
 *   - On free, coalesce with the next and previous free neighbours to fight fragmentation.
 *     Without merging, freeing 100 + 200 bytes leaves two holes and a 250-byte
 *     request fails even though 300 bytes are free.
 *   Interview points: block header (size + free flag), alignment of returned memory,
 *   internal vs external fragmentation, first-fit vs best-fit, double free detection.
 */

/**
 * Limitations and how they are worked around
 * 1. O(n) search over every block:
 *      Segregated free lists (one list per size class) or a buddy allocator
 *      (MEM-10) make it faster and more predictable.
 * 2. Header overhead (HDR_SIZE per block):
 *      Small allocations waste a lot. Use a fixed-block pool (MEM-05) for them.
 * 3. Double-free check is weak:
 *      It reads the header of whatever pointer is passed; a garbage pointer is
 *      not caught. Add a magic number in the header and range-check the pointer.
 * 4. Not thread safe:
 *      Wrap malloc/free in a mutex (or disable interrupts) - FreeRTOS heap_4 does.
 * 5. Fragmentation still happens over time:
 *      That is why safety-critical firmware allocates only at startup, or uses pools.
 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

#define HEAP_SIZE 1024u
#define ALIGN     8u
#define ALIGN_UP(x) (((x) + (ALIGN - 1)) & ~(size_t)(ALIGN - 1))   /* round up to multiple of 8 */

typedef struct header
{
    size_t size;                            /* payload size in bytes */
    int is_free;
    struct header *next;                    /* next block in address order */
    struct header *prev;                    /* previous block in address order */
} header_t;

#define HDR_SIZE ALIGN_UP(sizeof(header_t)) /* keeps the payload aligned */

static union
{
    uint8_t bytes[HEAP_SIZE];
    uint64_t force_align;                   /* makes the array 8-byte aligned */
} heap;

static header_t *head;                      /* first block; NULL = not initialised */
static int use_best_fit;                    /* 0 = first-fit, 1 = best-fit */

/* the whole heap starts as one free block */
static void heap_init(void)
{
    head = (header_t *)heap.bytes;
    head->size = HEAP_SIZE - HDR_SIZE;
    head->is_free = 1;
    head->next = head->prev = NULL;
}

void *my_malloc(size_t size)
{
    header_t *b;
    header_t *pick = NULL;                  /* chosen free block */

    if (size == 0)
    {
        return NULL;
    }
    if (!head)                              /* lazy init on first call */
    {
        heap_init();
    }
    size = ALIGN_UP(size);

    for (b = head; b; b = b->next)
    {
        if (!b->is_free || b->size < size)  /* used or too small */
        {
            continue;
        }
        if (!use_best_fit)                  /* first fit: stop at the first match */
        {
            pick = b;
            break;
        }
        if (!pick || b->size < pick->size)  /* best fit: keep the tightest */
        {
            pick = b;
        }
        if (pick->size == size)             /* perfect fit, can't do better */
        {
            break;
        }
    }
    if (!pick)
    {
        return NULL;                        /* out of memory */
    }

    b = pick;
    if (b->size >= size + HDR_SIZE + ALIGN) /* split leftover into a new free block */
    {
        header_t *n = (header_t *)((uint8_t *)b + HDR_SIZE + size);   /* right after our payload */
        n->size = b->size - size - HDR_SIZE;
        n->is_free = 1;
        n->next = b->next;                  /* link n after b */
        n->prev = b;
        if (b->next)
        {
            b->next->prev = n;
        }
        b->next = n;
        b->size = size;
    }
    b->is_free = 0;
    return (uint8_t *)b + HDR_SIZE;         /* user gets the memory after the header */
}

void my_free(void *p)
{
    header_t *b;

    if (!p)
    {
        return;
    }
    b = (header_t *)((uint8_t *)p - HDR_SIZE);   /* step back to the header */
    if (b->is_free)
    {
        printf("  [heap] double free detected at %p\n", p);
        return;
    }
    b->is_free = 1;

    if (b->next && b->next->is_free)        /* merge with next */
    {
        b->size += HDR_SIZE + b->next->size;    /* absorb its header + payload */
        b->next = b->next->next;
        if (b->next)
        {
            b->next->prev = b;
        }
    }
    if (b->prev && b->prev->is_free)        /* merge with previous */
    {
        b->prev->size += HDR_SIZE + b->size;    /* previous absorbs us */
        b->prev->next = b->next;
        if (b->next)
        {
            b->next->prev = b->prev;
        }
    }
}

/* print every block as [F size] or [U size] */
static void heap_dump(const char *tag)
{
    header_t *b;

    printf("%-18s:", tag);
    for (b = head; b; b = b->next)
    {
        printf(" [%s %u]", b->is_free ? "F" : "U", (unsigned)b->size);
    }
    printf("\n");
}

int main(void)
{
    void *a = my_malloc(100);
    void *b = my_malloc(200);
    void *c = my_malloc(50);
    heap_dump("after a,b,c");

    my_free(b);
    heap_dump("free b");
    my_free(a);
    heap_dump("free a (merge)");

    void *d = my_malloc(250);               /* fits in merged a+b hole */
    printf("d reused hole -> %s\n", d == a ? "PASS" : "FAIL");
    heap_dump("alloc d=250");

    my_free(d);
    my_free(c);
    heap_dump("free all");
    my_free(c);                             /* double free */
    printf("huge alloc -> %s\n", my_malloc(5000) == NULL ? "NULL (PASS)" : "FAIL");

    printf("\nfirst-fit vs best-fit (holes of 200 and 64, then alloc 50 and 190):\n");
    for (use_best_fit = 0; use_best_fit <= 1; use_best_fit++)
    {
        header_t *t;
        void *h1;
        void *h2;
        void *small;
        void *big;

        head = NULL;                        /* reset the heap */
        h1 = my_malloc(200);                /* will become the 200-byte hole */
        my_malloc(16);                      /* separator so holes can't merge */
        h2 = my_malloc(64);                 /* will become the 64-byte hole */
        my_malloc(16);
        for (t = head; t->next; t = t->next)    /* fill the rest so only the holes remain */
        {
        }
        my_malloc(t->size);
        my_free(h1);
        my_free(h2);
        small = my_malloc(50);
        big = my_malloc(190);
        printf("  %s: 50 went into the %s hole, then 190 -> %s\n",
               use_best_fit ? "best-fit " : "first-fit", small == h1 ? "200" : "64",
               big ? "fits (big hole kept intact)" : "NULL (big hole was split up)");
    }
    return 0;
}
