/*
 * MEM-02: Implement memmove() - overlap-safe copy
 *
 * INTERVIEW QUESTION
 *   "Implement memmove(dst, src, n). Unlike memcpy, the source and destination
 *    may overlap and the result must still be correct. Don't use a temporary
 *    buffer. What is the difference between memcpy and memmove?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Shifting data inside the same buffer (removing bytes from the front of a
 *   receive buffer, inserting into an array) means src and dst overlap.
 *   Copying forward when dst is AFTER src overwrites source bytes before they are
 *   read:  "12345" moved right by 2 with a forward copy gives "1212121".
 *   If dst is before src (or there is no overlap) copy forward, otherwise copy backward.
 *     d < s : forward is safe - we always read ahead of where we write
 *     d > s : start from the END, so each byte is read before it is overwritten
 *   Interview points: difference vs memcpy, why direction matters,
 *   no temp buffer needed (O(1) extra space).
 */

/**
 * Limitations and how they are worked around
 * 1. Byte-at-a-time is slow for big copies:
 *      Use word copies in each direction when both pointers share alignment
 *      (same idea as MEM-03, mirrored for the backward case).
 * 2. Comparing pointers into different objects (d < s) is technically undefined
 *      in ISO C:
 *      Real libcs compare as uintptr_t; it works on every flat-memory MCU.
 * 3. Overlap check is not needed when the regions don't overlap:
 *      Then memcpy is allowed and may be faster - but memmove is always correct.
 */
#include <stdio.h>
#include <stddef.h>
#include <string.h>

void *my_memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;        /* no arithmetic on void* */
    const unsigned char *s = (const unsigned char *)src;

    if (d == s || n == 0)                   /* nothing to do */
    {
        return dst;
    }

    if (d < s)                              /* forward copy is safe */
    {
        while (n--)
        {
            *d++ = *s++;
        }
    }
    else                                    /* dst after src: copy from the end */
    {
        d += n;                             /* one past the last byte */
        s += n;
        while (n--)
        {
            *--d = *--s;
        }
    }
    return dst;
}

int main(void)
{
    char a[32] = "1234567890";
    char b[32] = "1234567890";              /* reference result from libc */

    my_memmove(a + 2, a, 5);                /* overlap, dst > src */
    memmove(b + 2, b, 5);
    printf("dst>src : %s (expected %s) -> %s\n", a, b, strcmp(a, b) ? "FAIL" : "PASS");

    strcpy(a, "1234567890");
    strcpy(b, "1234567890");
    my_memmove(a, a + 3, 5);                /* overlap, dst < src */
    memmove(b, b + 3, 5);
    printf("dst<src : %s (expected %s) -> %s\n", a, b, strcmp(a, b) ? "FAIL" : "PASS");
    return 0;
}
