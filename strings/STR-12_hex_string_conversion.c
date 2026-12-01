/*
 * STR-12: Hex string <-> bytes, plus a hex dump (very common in firmware/protocol work)
 *
 * INTERVIEW QUESTION
 *   "Convert a hex string like 'DEADBEEF' into bytes {0xDE, 0xAD, 0xBE, 0xEF} and
 *    back. Reject invalid characters and odd lengths, accept upper and lower case.
 *    Then write a hex_dump() that prints a buffer as offset, hex bytes and
 *    printable ASCII, 16 bytes per line."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Keys, MAC addresses, firmware hashes and debug traces are all exchanged as
 *   hex text. Each byte = two hex digits: high nibble then low nibble.
 *    "DEADBEEF" -> {0xDE,0xAD,0xBE,0xEF} and back
 *    validate characters, odd length, upper/lower case
 *    - hexval: map '0'-'9', 'a'-'f', 'A'-'F' to 0..15, anything else to -1
 *    - byte = (hi << 4) | lo
 *    - to hex: look up b >> 4 and b & 0xF in a "0123456789ABCDEF" table
 *    - hex dump: non-printable bytes are shown as '.' in the ASCII column
 */

/**
 * Limitations and how they are worked around
 * 1. bytes_to_hex trusts the caller's buffer size (needs 2n + 1):
 *      Pass the output capacity in production code.
 * 2. No separators or "0x" prefix accepted:
 *      "DE:AD:BE:EF" or "0xDEAD" fail - skip them explicitly if the format allows.
 * 3. hex_dump uses printf for every byte:
 *      Slow over a UART; format a whole line into a buffer and send it once.
 * 4. Returns int byte count:
 *      Fine for small buffers; use size_t + a separate error flag for large ones.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* value of one hex digit, -1 if invalid */
static int hexval(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

/* returns byte count or -1 */
int hex_to_bytes(const char *hex, uint8_t *out, size_t cap)
{
    size_t len = strlen(hex);
    size_t i;

    if (len % 2 || len / 2 > cap)           /* odd length, or doesn't fit */
    {
        return -1;
    }
    for (i = 0; i < len; i += 2)            /* two hex digits per byte */
    {
        int hi = hexval(hex[i]);
        int lo = hexval(hex[i + 1]);

        if (hi < 0 || lo < 0)               /* invalid character */
        {
            return -1;
        }
        out[i / 2] = (uint8_t)(hi << 4 | lo);
    }
    return (int)(len / 2);
}

/* out needs 2n+1 */
void bytes_to_hex(const uint8_t *b, size_t n, char *out)
{
    static const char d[] = "0123456789ABCDEF";
    size_t i;

    for (i = 0; i < n; i++)
    {
        out[2 * i] = d[b[i] >> 4];          /* high nibble */
        out[2 * i + 1] = d[b[i] & 0xF];     /* low nibble */
    }
    out[2 * n] = '\0';
}

void hex_dump(const void *data, size_t n)
{
    const uint8_t *p = data;
    size_t i;
    size_t j;

    for (i = 0; i < n; i += 16)             /* one line per 16 bytes */
    {
        printf("%04X  ", (unsigned)i);      /* offset */
        for (j = 0; j < 16; j++)            /* hex column (padded on the last line) */
        {
            j + i < n ? printf("%02X ", p[i + j]) : printf("   ");
        }
        printf(" |");
        for (j = 0; j < 16 && i + j < n; j++)   /* ASCII column */
        {
            putchar(p[i + j] >= 32 && p[i + j] < 127 ? p[i + j] : '.');
        }
        printf("|\n");
    }
}

int main(void)
{
    uint8_t buf[16];
    char back[40];
    int n = hex_to_bytes("DeadBeef0042", buf, sizeof buf);  /* mixed case on purpose */

    bytes_to_hex(buf, (size_t)n, back);
    printf("hex_to_bytes -> %d bytes, back to hex: %s\n", n, back);
    printf("invalid \"XYZ1\" -> %d, odd \"ABC\" -> %d\n", hex_to_bytes("XYZ1", buf, 16), hex_to_bytes("ABC", buf, 16));
    hex_dump("Hello, embedded interview!\x01\x02", 28);
    return 0;
}
