/*
 * DRV-02: UART driver - baud rate calculation, polled TX with timeout, interrupt TX queue
 *
 * INTERVIEW QUESTION
 *   "Write the transmit side of a UART driver. 1) Compute the baud-rate register
 *    for a 16 MHz clock and check the error is acceptable. 2) Write a polled
 *    putc() that can't hang if the peripheral is dead. 3) Write a non-blocking
 *    uart_write_async() that queues a string and lets the TX interrupt send it.
 *    How does the ISR know when to stop?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   UART is the first peripheral everyone brings up (debug prints, modems, GPS).
 *    - BRR = f_clk / baud  (oversampling by 16: mantissa/fraction); error % should be < ~2%
 *      Both ends sample in the middle of each bit; a clock mismatch adds up over the
 *      10 bits of a frame, so too much error -> framing errors.
 *    - polled TX: wait for TXE (transmit data register empty) then write DR
 *      ALWAYS use a timeout in polling loops - a dead peripheral must not hang the system
 *    - interrupt TX: put bytes in a TX ring buffer, enable TXE interrupt, ISR feeds DR,
 *      disables TXE interrupt when the buffer is empty (else it fires forever,
 *      because TXE stays set while there is nothing to send)
 *   Frame: start bit + 8 data (LSB first) + optional parity + stop -> 10 bits per byte at 8N1.
 */

/**
 * Limitations and how they are worked around
 * 1. Polled TX burns CPU at low baud rates:
 *      At 9600 baud each byte takes ~1 ms of busy-waiting. Use the interrupt or
 *      DMA version for anything longer than a few bytes.
 * 2. The TX ring is shared between the task (writes head) and the ISR (writes tail):
 *      Safe as SPSC on a single core; on multi-core use atomics with release/acquire.
 * 3. uart_write_async() fails halfway if the queue fills:
 *      Part of the string is queued. Return how many bytes were queued, or check
 *      free space first, or block on a semaphore.
 * 4. Several tasks printing at once interleave characters:
 *      Protect uart_write with a mutex, or give each message to one logger task.
 * 5. Baud error > 2% (921600 here):
 *      Change f_clk, use oversampling by 8, or pick a baud rate the clock divides well.
 */
#include <stdio.h>
#include <stdint.h>

typedef struct
{
    volatile uint32_t SR;                   /* bit7 TXE, bit5 RXNE */
    volatile uint32_t DR;                   /* data register: write = send a byte */
    volatile uint32_t BRR;                  /* baud rate divider */
    volatile uint32_t CR1;                  /* bit7 TXEIE (TXE interrupt enable) */
} uart_regs_t;

#define SR_TXE    (1u << 7)
#define CR1_TXEIE (1u << 7)

static uart_regs_t fake_uart = {SR_TXE, 0, 0, 0};
#define UART1 (&fake_uart)

static char wire[128];                      /* what went out on the TX pin */
static int wire_len;

/* simulate the shifter finishing a byte */
static void hw_shift_out(void)
{
    wire[wire_len++] = (char)UART1->DR;
    UART1->SR |= SR_TXE;                    /* data register is empty again */
}

/* rounded */
uint32_t uart_brr(uint32_t fclk, uint32_t baud)
{
    return (fclk + baud / 2) / baud;        /* + baud/2 rounds to nearest */
}

int uart_putc_polled(char c, uint32_t timeout)
{
    while (!(UART1->SR & SR_TXE))           /* previous byte still in DR */
    {
        if (timeout-- == 0)                 /* error instead of hanging */
        {
            return -1;
        }
    }
    UART1->DR = (uint8_t)c;
    UART1->SR &= ~SR_TXE;                   /* simulated: HW clears TXE on write */
    hw_shift_out();
    return 0;
}

/* interrupt-driven TX */
#define TXQ 32u                             /* power of 2 */

static char txq[TXQ];
static volatile uint32_t tx_head;           /* task writes head */
static volatile uint32_t tx_tail;           /* ISR writes tail */

void USART1_IRQHandler(void)
{
    if ((UART1->SR & SR_TXE) && (UART1->CR1 & CR1_TXEIE))   /* TX empty and we asked for it */
    {
        if (tx_head != tx_tail)             /* more to send: feed the next byte */
        {
            UART1->DR = (uint8_t)txq[tx_tail++ & (TXQ - 1)];
            UART1->SR &= ~SR_TXE;
        }
        else
        {
            UART1->CR1 &= ~CR1_TXEIE;       /* nothing left: stop the interrupt */
        }
    }
}

int uart_write_async(const char *s)
{
    for (; *s; s++)
    {
        if (tx_head - tx_tail == TXQ)       /* full */
        {
            return -1;
        }
        txq[tx_head++ & (TXQ - 1)] = *s;
    }
    UART1->CR1 |= CR1_TXEIE;                /* kick off transmission */
    return 0;
}

int main(void)
{
    uint32_t fclk = 16000000u;
    uint32_t bauds[] = {9600, 115200, 921600};
    unsigned i;

    for (i = 0; i < 3; i++)
    {
        uint32_t brr = uart_brr(fclk, bauds[i]);
        double actual = (double)fclk / brr;                     /* baud we really get */
        double err = (actual - bauds[i]) * 100.0 / bauds[i];    /* error in percent */
        printf("baud %6u: BRR=%4u actual=%9.1f error=%+.2f%% %s\n", (unsigned)bauds[i], (unsigned)brr,
               actual, err, (err < 2 && err > -2) ? "OK" : "TOO HIGH");
    }
    printf("115200 8N1 -> %u bytes/s max\n", 115200u / 10u);   /* 10 bits per byte */

    for (const char *p = "polled\n"; *p; p++)
    {
        uart_putc_polled(*p, 1000);
    }
    UART1->SR &= ~SR_TXE;                   /* simulate a stuck peripheral */
    printf("putc with stuck TXE -> %d (timeout, no hang)\n", uart_putc_polled('x', 1000));
    UART1->SR |= SR_TXE;

    uart_write_async("async!\n");
    while (UART1->CR1 & CR1_TXEIE)          /* hardware keeps firing the ISR */
    {
        USART1_IRQHandler();
        if (!(UART1->SR & SR_TXE))
        {
            hw_shift_out();
        }
    }
    printf("wire: %.*s", wire_len, wire);
    return 0;
}
