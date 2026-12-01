/*
 * MEM-01: Implement aligned_malloc(size, align) and aligned_free(ptr)
 *
 * INTERVIEW QUESTION
 *   "Implement aligned_malloc(size, align), which returns a block whose address is
 *    a multiple of 'align' (a power of two), and aligned_free(ptr), which releases
 *    it. You may only use the standard malloc() and free()."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   malloc() only guarantees alignment for ordinary types (8 or 16 bytes). Hardware
 *   often needs more: DMA buffers aligned to 32/64 bytes, cache-line aligned data
 *   (to avoid false sharing / cache maintenance on neighbours), MPU regions, or
 *   4 KB pages.
 *   Trick: over-allocate (size + align - 1 + sizeof(void*)), round the address up,
 *   and store the ORIGINAL pointer just before the aligned block so free can find it.
 *       raw                       aligned (returned)
 *        |<-- padding -->|[raw ptr]|<------- size bytes ------->|
 *   Rounding up to a power of two: (x + a-1) & ~(a-1)
 *     adding a-1 pushes x past the next boundary (unless already on one), and the
 *     mask clears the low bits to land exactly on it.
 *   Interview points: align must be a power of 2, why the original pointer is
 *   stashed, used for DMA / cache-line aligned buffers.
 */

/**
 * Limitations and how they are worked around
 * 1. Wastes up to align - 1 + sizeof(void*) bytes per allocation:
 *      Large alignments (4096) waste a lot - use a dedicated aligned pool, or
 *      C11 aligned_alloc / POSIX posix_memalign when available.
 * 2. Must free with aligned_free(), never free():
 *      free() on the aligned pointer corrupts the heap. Name the pair clearly.
 * 3. size + align - 1 + sizeof(void*) can overflow for huge sizes:
 *      Check size > SIZE_MAX - align - sizeof(void*) first.
 * 4. Alignment smaller than sizeof(void*):
 *      Works because we always reserve room for the pointer, but the stashed pointer
 *      may itself be misaligned on strict CPUs if align < sizeof(void*) - use memcpy
 *      to store/load it, or enforce align >= sizeof(void*).
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

void *aligned_malloc(size_t size, size_t align)
{
    if (align == 0 || (align & (align - 1)))    /* must be a power of two */
    {
        return NULL;
    }

    void *raw = malloc(size + align - 1 + sizeof(void *));   /* room for padding + stashed pointer */
    if (!raw)
    {
        return NULL;
    }

    uintptr_t start = (uintptr_t)raw + sizeof(void *);       /* leave space for the stash */
    uintptr_t aligned = (start + align - 1) & ~(uintptr_t)(align - 1);   /* round up */

    ((void **)aligned)[-1] = raw;           /* stash the original pointer */
    return (void *)aligned;
}

void aligned_free(void *p)
{
    if (p)
    {
        free(((void **)p)[-1]);             /* free what malloc actually returned */
    }
}

int main(void)
{
    size_t aligns[] = {1, 2, 8, 16, 32, 64, 256, 4096};
    size_t i;

    for (i = 0; i < sizeof aligns / sizeof aligns[0]; i++)
    {
        void *p = aligned_malloc(100, aligns[i]);
        int ok = p && ((uintptr_t)p % aligns[i] == 0);
        printf("align %4u -> %p %s\n", (unsigned)aligns[i], p, ok ? "PASS" : "FAIL");
        aligned_free(p);
    }
    printf("align 3 (invalid) -> %s\n", aligned_malloc(10, 3) == NULL ? "PASS (NULL)" : "FAIL");
    return 0;
}
