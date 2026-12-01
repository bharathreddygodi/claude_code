/*
 * MEM-15: Structure padding, alignment and packing
 *
 * INTERVIEW QUESTION
 *   "What is sizeof this struct:  { char a; int b; char c; double d; } ?
 *    Work it out by hand, explain where every padding byte comes from, then
 *    rearrange the members to make it smaller. When would you use
 *    #pragma pack(1), and what does it cost? Are bit-fields a good way to map
 *    hardware registers?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   RAM is scarce on MCUs, and structs are often sent over a wire or stored in
 *   flash - so their exact layout matters.
 *   - Each member is aligned to its natural alignment; struct size is rounded up to
 *     the largest member alignment (so arrays of the struct stay aligned).
 *   - Reorder members largest -> smallest to minimise padding.
 *   - #pragma pack(1) / __attribute__((packed)) removes padding: smaller, but
 *     unaligned access is slower or even faults on some CPUs (Cortex-M0, old ARM).
 *   - Bit-fields: compact flags, but layout is implementation-defined (avoid for HW regs
 *     or wire formats if portability matters).
 *   Interview points: predict sizeof() by hand, why memcmp on structs is unsafe
 *   (padding bytes hold garbage), when packing is needed (protocol headers, file formats).
 */

/**
 * Limitations and how they are worked around
 * 1. Sizes depend on the ABI:
 *      double is 4-aligned on 32-bit x86 Linux but 8-aligned on ARM/Windows, so
 *      'bad' is 20 or 24. Never hard-code sizes - use sizeof / offsetof, and
 *      _Static_assert the layout you rely on.
 * 2. Packed structs and pointers:
 *      Taking &packed.b gives an int* that may be misaligned - dereferencing it can
 *      fault. Copy the field out with memcpy instead.
 * 3. Wire formats:
 *      Even a packed struct has HOST endianness. Serialize field by field with
 *      shifts (MEM-11) for portable protocols.
 * 4. Bit-field order (LSB-first or MSB-first) and unit size are compiler choices:
 *      Use explicit masks and shifts for registers and protocols.
 */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>

/* char(1)+pad(3) int(4) char(1)+pad(7) double(8) = 24 */
struct bad
{
    char a;
    int b;                                  /* needs a 4-aligned offset -> 3 pad bytes before */
    char c;
    double d;                               /* needs an 8-aligned offset -> 7 pad bytes before */
};

/* double(8) int(4) char char + pad(2) = 16 */
struct good
{
    double d;
    int b;
    char a;
    char c;                                 /* 2 tail pad bytes keep arrays 8-aligned */
};

#pragma pack(push, 1)
/* 1 + 4 + 1 + 8 = 14, no padding */
struct packed
{
    char a;
    int b;                                  /* at offset 1: misaligned */
    char c;
    double d;
};
#pragma pack(pop)

/* bit-fields fit in one 32-bit unit */
struct flags
{
    uint32_t enable : 1;
    uint32_t mode   : 3;
    uint32_t speed  : 4;
    uint32_t rsvd   : 24;
};

#define SHOW(T, m) printf("  %-8s offset %2u\n", #m, (unsigned)offsetof(T, m))

int main(void)
{
    printf("struct bad    sizeof = %u\n", (unsigned)sizeof(struct bad));
    SHOW(struct bad, a);
    SHOW(struct bad, b);
    SHOW(struct bad, c);
    SHOW(struct bad, d);

    printf("struct good   sizeof = %u (reordered)\n", (unsigned)sizeof(struct good));
    SHOW(struct good, d);
    SHOW(struct good, b);
    SHOW(struct good, a);
    SHOW(struct good, c);

    printf("struct packed sizeof = %u (pack(1))\n", (unsigned)sizeof(struct packed));
    SHOW(struct packed, a);
    SHOW(struct packed, b);
    SHOW(struct packed, c);
    SHOW(struct packed, d);

    printf("struct flags  sizeof = %u (bit-fields)\n", (unsigned)sizeof(struct flags));
    struct flags f = {1, 5, 9, 0};
    printf("  enable=%u mode=%u speed=%u\n", f.enable, f.mode, f.speed);

    /* Note: double alignment is 4 on 32-bit x86 Linux but 8 on Windows/ARM,
       so 'bad' may print 20 or 24 depending on ABI - good talking point. */
    return 0;
}
