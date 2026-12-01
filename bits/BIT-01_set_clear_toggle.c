/*
 * BIT-01: Set, clear, toggle, check a bit + read/modify/write a register field
 *
 * INTERVIEW QUESTION
 *   "Write macros to set, clear, toggle and test bit n of a variable. Then write
 *    FIELD_GET / FIELD_SET to read and write a multi-bit field, e.g. the 2-bit
 *    mode of GPIO pin 5 at bits [11:10]. What can go wrong with  1 << 31 ,
 *    with macro arguments, and with doing this on a hardware register?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Every peripheral register is a bundle of bits and bit fields - this is the
 *   most-used code in firmware.
 *     set    : x |=  (1 << n)      OR forces the bit to 1
 *     clear  : x &= ~(1 << n)      AND with a mask that has only bit n at 0
 *     toggle : x ^=  (1 << n)      XOR flips the bit
 *     check  : (x >> n) & 1
 *     field  : clear the field with ~mask, then OR in the new value shifted to pos
 *   Interview points: use 1U (unsigned) not 1, wrap macro args in (), never shift
 *   by >= width (UB), read-modify-write on HW registers is not atomic (ISR race).
 *     1 << 31 on a 32-bit signed int overflows (undefined); 1U << 31 is fine.
 *     Without parentheses, BIT(a + 1) would expand wrongly.
 */

/**
 * Limitations and how they are worked around
 * 1. 1UL is 32 bits on 32-bit ARM / Windows but 64 bits on 64-bit Linux:
 *      Fine for 32-bit registers; for 64-bit values use 1ULL or UINT64_C(1).
 * 2. Macros evaluate their arguments more than once:
 *      SET_BIT(reg[i++], 3) would increment i twice in FIELD_SET. Use inline
 *      functions when arguments have side effects.
 * 3. Read-modify-write races:
 *      An ISR changing the same register between the read and the write loses its
 *      change - use set/clear registers (BSRR), bit-banding, or a critical section.
 * 4. FIELD_MASK with width 32 shifts by 32 (undefined):
 *      Special-case full-width fields.
 * 5. Some status registers are "write 1 to clear" - |= would clear OTHER flags too;
 *      write only the bit you mean.
 */
#include <stdio.h>
#include <stdint.h>

#define BIT(n)              (1UL << (n))
#define SET_BIT(x, n)       ((x) |=  BIT(n))
#define CLEAR_BIT(x, n)     ((x) &= ~BIT(n))
#define TOGGLE_BIT(x, n)    ((x) ^=  BIT(n))
#define CHECK_BIT(x, n)     (((x) >> (n)) & 1UL)

/* Field helpers: mask of 'width' bits starting at 'pos' */
#define FIELD_MASK(pos, width)   (((1UL << (width)) - 1UL) << (pos))    /* e.g. (pos 10, width 2) -> 0xC00 */
#define FIELD_GET(x, pos, width) (((x) & FIELD_MASK(pos, width)) >> (pos))
#define FIELD_SET(x, pos, width, v) \
    ((x) = ((x) & ~FIELD_MASK(pos, width)) | (((uint32_t)(v) << (pos)) & FIELD_MASK(pos, width)))

/* print the value in hex and its low 16 bits in groups of 4 */
static void print_bin(const char *tag, uint32_t x)
{
    int i;

    printf("%-14s 0x%08X  ", tag, (unsigned)x);
    for (i = 15; i >= 0; i--)
    {
        putchar(((x >> i) & 1) ? '1' : '0');
        if (i % 4 == 0)
        {
            putchar(' ');
        }
    }
    putchar('\n');
}

int main(void)
{
    uint32_t reg = 0;

    SET_BIT(reg, 3);
    print_bin("set bit 3", reg);
    SET_BIT(reg, 7);
    print_bin("set bit 7", reg);
    TOGGLE_BIT(reg, 0);
    print_bin("toggle bit 0", reg);
    CLEAR_BIT(reg, 3);
    print_bin("clear bit 3", reg);
    printf("check bit 7 = %lu, bit 3 = %lu\n", CHECK_BIT(reg, 7), CHECK_BIT(reg, 3));

    /* e.g. GPIO MODER-style: 2-bit mode field for pin 5 at bits [11:10] */
    FIELD_SET(reg, 10, 2, 2);
    print_bin("field[11:10]=2", reg);
    printf("field[11:10] read back = %lu -> %s\n", FIELD_GET(reg, 10, 2),
           FIELD_GET(reg, 10, 2) == 2 ? "PASS" : "FAIL");
    return 0;
}
