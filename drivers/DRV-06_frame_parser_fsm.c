/*
 * DRV-06: Byte-by-byte packet parser state machine (UART / RS-485 protocols)
 *
 * INTERVIEW QUESTION
 *   "Bytes arrive one at a time from a UART. Frames look like
 *        0xAA | LEN | CMD | PAYLOAD[LEN] | CHK     (CHK = XOR of LEN, CMD, PAYLOAD)
 *    Write parser_feed(byte) that calls on_frame() for every valid frame. The
 *    stream can start in the middle of a frame, contain noise, have a corrupted
 *    length or a wrong checksum - the parser must never crash or get stuck."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A serial link delivers a stream of bytes, not messages. Bytes arrive in any
 *   chunk size (one per interrupt, a few per DMA idle event), so the parser keeps
 *   its position in a STATE between calls and handles exactly one byte per call:
 *     WAIT_SOF -> GET_LEN -> GET_CMD -> GET_PAYLOAD (LEN times) -> GET_CHK -> WAIT_SOF
 *   Feed one byte at a time (from the RX ring buffer); never assume a whole frame arrives.
 *   Robustness:
 *     - resync on garbage: anything that isn't 0xAA while waiting is skipped
 *     - reject LEN > max BEFORE writing the payload (otherwise a corrupt length
 *       byte overflows the buffer)
 *     - bad checksum: count it and drop the frame
 *     - add an inter-byte timeout in real code to drop half-received frames
 */

/**
 * Limitations and how they are worked around
 * 1. 0xAA can also appear inside the payload:
 *      After an error the parser may lock onto a payload byte as a false start.
 *      The length check and checksum reject most such frames; protocols that need
 *      certainty use byte stuffing (SLIP, COBS, HDLC) so 0xAA never appears inside.
 * 2. No inter-byte timeout here:
 *      If the sender dies mid-frame, the parser waits forever and then mis-parses
 *      the next frame's start as payload. Reset to WAIT_SOF if no byte arrives for
 *      a few character times.
 * 3. XOR checksum is weak:
 *      Two flipped bits in the same position cancel out. Use a CRC (DRV-05).
 * 4. After a bad length/checksum the parser only looks forward:
 *      A real frame that started inside the rejected bytes is lost; re-scanning
 *      the dropped bytes needs a buffer.
 */
#include <stdio.h>
#include <stdint.h>

#define SOF 0xAA                            /* start-of-frame marker */
#define MAX_PAYLOAD 16

typedef enum
{
    WAIT_SOF,                               /* hunting for 0xAA */
    GET_LEN,
    GET_CMD,
    GET_PAYLOAD,
    GET_CHK
} pstate_t;

typedef struct
{
    pstate_t st;
    uint8_t len;                            /* payload length of the current frame */
    uint8_t cmd;
    uint8_t idx;                            /* payload bytes received so far */
    uint8_t chk;                            /* running XOR */
    uint8_t payload[MAX_PAYLOAD];
    unsigned ok;                            /* statistics */
    unsigned bad_chk;
    unsigned bad_len;
} parser_t;

static void on_frame(const parser_t *p)
{
    int i;

    printf("  FRAME cmd=0x%02X len=%u payload:", p->cmd, p->len);
    for (i = 0; i < p->len; i++)
    {
        printf(" %02X", p->payload[i]);
    }
    printf("\n");
}

void parser_feed(parser_t *p, uint8_t b)
{
    switch (p->st)
    {
    case WAIT_SOF:
        if (b == SOF)                       /* anything else = garbage, skip */
        {
            p->st = GET_LEN;
        }
        break;

    case GET_LEN:
        if (b > MAX_PAYLOAD)                /* would overflow payload[]: drop frame */
        {
            p->bad_len++;
            p->st = WAIT_SOF;
            break;
        }
        p->len = b;
        p->chk = b;                         /* checksum starts with LEN */
        p->st = GET_CMD;
        break;

    case GET_CMD:
        p->cmd = b;
        p->chk ^= b;
        p->idx = 0;
        p->st = p->len ? GET_PAYLOAD : GET_CHK;   /* empty payload: straight to CHK */
        break;

    case GET_PAYLOAD:
        p->payload[p->idx++] = b;
        p->chk ^= b;
        if (p->idx == p->len)               /* got all of it */
        {
            p->st = GET_CHK;
        }
        break;

    case GET_CHK:
        if (b == p->chk)
        {
            p->ok++;
            on_frame(p);
        }
        else
        {
            p->bad_chk++;
            printf("  checksum error (got %02X want %02X)\n", b, p->chk);
        }
        p->st = WAIT_SOF;                   /* either way, look for the next frame */
        break;
    }
}

int main(void)
{
    uint8_t stream[] =
    {
        0x00, 0x13,                         /* line noise */
        0xAA, 0x02, 0x10, 0x01, 0x02, 0x11, /* good: chk = 02^10^01^02 = 0x11 */
        0xAA, 0x01, 0x20, 0x05, 0x99,       /* bad checksum */
        0xAA, 0x40,                         /* bad length */
        0xAA, 0x00, 0x30, 0x30,             /* good, empty payload */
    };
    parser_t p = {0};
    unsigned i;

    for (i = 0; i < sizeof stream; i++)     /* one byte at a time, like an RX ISR */
    {
        parser_feed(&p, stream[i]);
    }
    printf("ok=%u bad_chk=%u bad_len=%u\n", p.ok, p.bad_chk, p.bad_len);
    return 0;
}
