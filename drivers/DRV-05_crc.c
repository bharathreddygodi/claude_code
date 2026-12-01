/*
 * DRV-05: CRC - bitwise and table-driven (CRC-8, CRC-16/CCITT-FALSE, CRC-32)
 *
 * INTERVIEW QUESTION
 *   "Packets sent over a noisy UART link need error detection. Implement CRC-8,
 *    CRC-16/CCITT and CRC-32, first bit by bit, then CRC-32 with a lookup table.
 *    How do you know your implementation is right? Why use a CRC instead of a
 *    simple checksum?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   CRC = remainder of polynomial division over GF(2) = shift + XOR.
 *   The sender appends the CRC; the receiver recomputes it and drops the packet on
 *   a mismatch. Used in UART protocols, CAN, Ethernet, flash images, SD cards.
 *     bitwise: 8 iterations per byte, no table (tiny flash)
 *     table  : 256-entry table, one lookup per byte (8x faster, 256/512/1024 bytes)
 *   Know the parameters: width, poly, init, reflect in/out, xorout. Two "CRC-16"s
 *   with different init values give different results and won't interoperate.
 *   Check values below are the standard ones for the string "123456789" - always
 *   test against them.
 *   MSB-first (CRC-8, CRC-16 here): test the top bit, shift left.
 *   Reflected (CRC-32): bits processed LSB first, so test bit 0, shift right, and
 *   use the bit-reversed polynomial (0x04C11DB7 -> 0xEDB88320).
 *   Checksum vs CRC: a simple sum misses swapped bytes; CRC catches all burst errors <= width.
 */

/**
 * Limitations and how they are worked around
 * 1. CRC detects accidental errors, not tampering:
 *      Anyone can recompute it. Use a MAC (HMAC/CMAC) or signature for security.
 * 2. Table costs RAM/flash (1 KB for CRC-32):
 *      Use a 16-entry nibble table (64 bytes, 2 lookups per byte) as a middle
 *      ground, or the MCU's hardware CRC unit (STM32 CRC peripheral).
 * 3. crc32_table must be initialised before use:
 *      Generate it at compile time as a const array to keep it in flash.
 * 4. Long messages:
 *      Error-detection guarantees weaken beyond a certain length per polynomial;
 *      pick the width for the packet size (CRC-8 for short frames, CRC-32 for KBs).
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* poly 0x07, init 0 (CRC-8/SMBUS) */
uint8_t crc8(const uint8_t *d, size_t n)
{
    uint8_t crc = 0;

    while (n--)
    {
        int i;

        crc ^= *d++;                        /* bring the next byte into the register */
        for (i = 0; i < 8; i++)             /* top bit set -> "subtract" (XOR) the poly */
        {
            crc = (uint8_t)((crc & 0x80) ? (crc << 1) ^ 0x07 : crc << 1);
        }
    }
    return crc;
}

/* poly 0x1021, init 0xFFFF */
uint16_t crc16_ccitt(const uint8_t *d, size_t n)
{
    uint16_t crc = 0xFFFF;

    while (n--)
    {
        int i;

        crc ^= (uint16_t)(*d++ << 8);       /* byte goes into the TOP of a 16-bit register */
        for (i = 0; i < 8; i++)
        {
            crc = (uint16_t)((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
        }
    }
    return crc;
}

/* reflected poly 0xEDB88320 (Ethernet/zip) */
uint32_t crc32_bitwise(const uint8_t *d, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;             /* init */

    while (n--)
    {
        int i;

        crc ^= *d++;                        /* reflected: byte goes into the BOTTOM */
        for (i = 0; i < 8; i++)
        {
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
    }
    return ~crc;                            /* xorout 0xFFFFFFFF */
}

static uint32_t crc32_table[256];           /* CRC of every possible byte value */

static void crc32_init(void)
{
    uint32_t i;
    uint32_t c;
    int k;

    for (i = 0; i < 256; i++)
    {
        c = i;
        for (k = 0; k < 8; k++)             /* same 8 steps as the bitwise version */
        {
            c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
        }
        crc32_table[i] = c;
    }
}

uint32_t crc32_table_fn(const uint8_t *d, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;

    while (n--)
    {
        crc = (crc >> 8) ^ crc32_table[(crc ^ *d++) & 0xFF];   /* 8 bit-steps in one lookup */
    }
    return ~crc;
}

int main(void)
{
    const uint8_t *s = (const uint8_t *)"123456789";    /* standard check string */
    uint8_t pkt[] = {0x01, 0x02, 0x03, 0x04};
    uint32_t good;

    crc32_init();
    printf("CRC-8/SMBUS      = 0x%02X   (expect 0xF4)\n", crc8(s, 9));
    printf("CRC-16/CCITT     = 0x%04X (expect 0x29B1)\n", crc16_ccitt(s, 9));
    printf("CRC-32 bitwise   = 0x%08X (expect 0xCBF43926)\n", (unsigned)crc32_bitwise(s, 9));
    printf("CRC-32 table     = 0x%08X (expect 0xCBF43926)\n", (unsigned)crc32_table_fn(s, 9));

    good = crc32_table_fn(pkt, 4);
    pkt[2] ^= 0x10;                         /* flip one bit "in transit" */
    printf("1-bit error detected: %s\n", crc32_table_fn(pkt, 4) != good ? "YES" : "no");
    return 0;
}
