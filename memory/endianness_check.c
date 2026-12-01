/*
 * Detect system endianness
 *
 * INTERVIEW QUESTION
 *   "Write a function that returns 1 if the CPU is little-endian and 0 if it is
 *    big-endian. Give more than one way to do it, including one that is decided at
 *    compile time."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Endianness = the order in which a multi-byte value's bytes are stored in memory.
 *   Little endian: least significant byte at the lowest address (x86, most ARM).
 *   Big endian:    most significant byte at the lowest address (network order).
 *       0x12345678 in memory   little: 78 56 34 12     big: 12 34 56 78
 *   The test: store a known multi-byte value and look at its FIRST byte in memory.
 *   Three common ways: pointer cast, union, compile-time macro.
 */

/**
 * Limitations and how they are worked around
 * 1. Runtime checks for a compile-time fact:
 *      The CPU's endianness never changes; prefer __BYTE_ORDER__ (GCC/Clang) so
 *      the unused branch is removed entirely.
 * 2. You rarely need to know it:
 *      Code that builds values with shifts (MEM-11 read_be32) is correct on every
 *      CPU without asking.
 * 3. Bi-endian CPUs (some ARM, PowerPC, MIPS) are configured at reset:
 *      The compiler target must match the configuration.
 * 4. Mixed systems:
 *      A peripheral or DMA engine may use a different byte order from the CPU -
 *      check the reference manual.
 */
#include <stdio.h>
#include <stdint.h>

int is_little_endian_ptr(void)
{
    uint32_t x = 1;
    return *(uint8_t *)&x == 1;             /* first byte in memory is the low byte? */
}

int is_little_endian_union(void)
{
    union
    {
        uint32_t u32;
        uint8_t u8[4];                      /* the same 4 bytes, viewed one by one */
    } u = { 0x01020304 };

    return u.u8[0] == 0x04;                 /* lowest address holds 0x04 -> little */
}

int main(void)
{
    uint32_t v = 0x12345678;
    uint8_t *p = (uint8_t *)&v;             /* char-type pointer may view any object */
    int i;

    printf("pointer method: %s endian\n", is_little_endian_ptr() ? "Little" : "Big");
    printf("union method  : %s endian\n", is_little_endian_union() ? "Little" : "Big");
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    printf("compile time  : Little endian (__BYTE_ORDER__)\n");
#elif defined(__BYTE_ORDER__)
    printf("compile time  : Big endian (__BYTE_ORDER__)\n");
#endif
    printf("0x12345678 in memory: ");
    for (i = 0; i < 4; i++)                 /* bytes in address order */
    {
        printf("%02X ", p[i]);
    }
    printf("\n");
    return 0;
}
