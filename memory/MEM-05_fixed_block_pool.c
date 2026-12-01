/*
 * MEM-05: Fixed-size block memory pool allocator (classic embedded question)
 *
 * INTERVIEW QUESTION
 *   "malloc is banned in your firmware. Tasks still need to grab and release
 *    32-byte message buffers at runtime. Design pool_alloc() and pool_free() over
 *    a static array so both run in constant time, never fragment, and reject
 *    pointers that didn't come from the pool."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Why not malloc in embedded: its run time depends on heap state (bad for
 *   real-time), the heap fragments over months of uptime, and failure shows up late.
 *   A pool of EQUAL blocks avoids all three:
 *   - Static array split into N equal blocks; free blocks form a linked list
 *     stored INSIDE the free blocks themselves (zero overhead).
 *       free block     : first bytes hold 'next' pointer
 *       allocated block: all bytes belong to the user
 *     (the union in block_t expresses exactly that)
 *   - alloc = pop the head of the free list, free = push onto it.
 *   - alloc and free are O(1), deterministic, no fragmentation -> RTOS friendly.
 *   Interview points: block size >= sizeof(void*), alignment, validating the pointer
 *   on free, make it thread/ISR safe by disabling interrupts or using a mutex
 *   around alloc/free.
 */

/**
 * Limitations and how they are worked around
 * 1. One block size for everything:
 *      Small requests waste space. Use several pools (32, 128, 512 bytes) and pick
 *      the smallest that fits - FreeRTOS/Zephyr memory slabs work this way.
 * 2. Double free isn't detected:
 *      Freeing the same block twice puts it in the list twice and two users get it
 *      later. Keep an 'allocated' bitmap, or a magic value in each block (MEM-14).
 * 3. Not thread/ISR safe as written:
 *      Uncomment the critical sections, or use a lock-free stack (CAS on the head,
 *      watch for the ABA problem).
 * 4. Use after free:
 *      The 'next' pointer overwrites the first bytes of a freed block; a stale user
 *      writing there corrupts the free list. Poison freed blocks in debug builds.
 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

#define BLOCK_SIZE   32u
#define BLOCK_COUNT  8u

typedef union block
{
    union block *next;                      /* used while the block is free */
    uint8_t data[BLOCK_SIZE];               /* used while the block is allocated */
} block_t;

static block_t pool[BLOCK_COUNT];           /* the memory itself (static, no heap) */
static block_t *free_list;                  /* head of the list of free blocks */
static unsigned free_count;

void pool_init(void)
{
    unsigned i;

    for (i = 0; i < BLOCK_COUNT - 1; i++)   /* chain every block to the next one */
    {
        pool[i].next = &pool[i + 1];
    }
    pool[BLOCK_COUNT - 1].next = NULL;
    free_list = &pool[0];
    free_count = BLOCK_COUNT;
}

void *pool_alloc(void)
{
    /* ENTER_CRITICAL(); */
    block_t *b = free_list;                 /* pop the head */
    if (b)
    {
        free_list = b->next;
        free_count--;
    }
    /* EXIT_CRITICAL(); */
    return b;                               /* NULL when the pool is empty */
}

int pool_free(void *p)
{
    block_t *b = (block_t *)p;

    if (!p)                                 /* like free(NULL): no-op */
    {
        return 0;
    }
    /* reject pointers that are outside the pool or not on a block boundary */
    if (b < &pool[0] || b > &pool[BLOCK_COUNT - 1] ||
        ((uintptr_t)b - (uintptr_t)pool) % sizeof(block_t) != 0)
    {
        return -1;
    }
    /* ENTER_CRITICAL(); */
    b->next = free_list;                    /* push on the head */
    free_list = b;
    free_count++;
    /* EXIT_CRITICAL(); */
    return 0;
}

int main(void)
{
    void *p[BLOCK_COUNT + 1];
    unsigned i;
    int bad = 0;                            /* a variable that is NOT in the pool */

    pool_init();
    for (i = 0; i < BLOCK_COUNT; i++)
    {
        p[i] = pool_alloc();
    }
    p[BLOCK_COUNT] = pool_alloc();          /* one more than exists */
    printf("allocated %u blocks, free=%u, extra alloc -> %s\n",
           BLOCK_COUNT, free_count, p[BLOCK_COUNT] == NULL ? "NULL (PASS)" : "FAIL");

    pool_free(p[3]);
    pool_free(p[5]);
    printf("after 2 frees free=%u -> %s\n", free_count, free_count == 2 ? "PASS" : "FAIL");
    printf("next alloc reuses last freed block -> %s\n", pool_alloc() == p[5] ? "PASS" : "FAIL");   /* LIFO */

    printf("free(invalid ptr) -> %s\n", pool_free((uint8_t *)p[0] + 1) == -1 ? "rejected (PASS)" : "FAIL");
    printf("free(&bad)        -> %s\n", pool_free(&bad) == -1 ? "rejected (PASS)" : "FAIL");
    return 0;
}
