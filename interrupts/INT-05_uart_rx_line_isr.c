/*
 * INT-05: UART RX interrupt -> ring buffer -> command line assembly in main
 *
 * INTERVIEW QUESTION
 *   "Characters arrive on a UART, one interrupt per byte. Build a simple command
 *    shell: commands end with '\n', '\r' is ignored, backspace deletes the last
 *    character, and a line that is too long must not overflow your buffer. What
 *    goes in the ISR, what goes in the main loop, and how do you share the bytes
 *    between them without a lock?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   At 115200 baud a byte arrives every ~87 us. If the main loop is busy for a
 *   millisecond, bytes are lost unless something buffers them. Split the work:
 *     ISR  : read the data register (this also clears the RXNE flag), push the byte
 *            into a ring buffer, count overflows. Never block, never print.
 *     main : pop bytes, assemble a line, handle '\r', backspace and length limits,
 *            run the command when '\n' arrives.
 *   The ring buffer is lock-free because it is single-producer / single-consumer:
 *     - only the ISR writes rb_head, only main writes rb_tail
 *     - the byte is stored BEFORE rb_head++ publishes it
 *     - head/tail are free-running counters: count = head - tail (unsigned wrap is
 *       fine), index = counter & (RB_SIZE - 1) with RB_SIZE a power of two
 *
 * Also on real hardware: handle UART error flags (overrun ORE, framing FE, noise NE)
 * by reading SR then DR, or the error flag stays set.
 */

/**
 * Limitations and how they are worked around
 * 1. Buffer full -> bytes dropped:
 *      Size RB_SIZE for the longest burst between main-loop polls, or use hardware
 *      flow control (RTS/CTS) so the sender pauses.
 * 2. One interrupt per byte is costly at high baud rates:
 *      Use the UART FIFO with a threshold interrupt, or DMA + IDLE-line interrupt
 *      to receive whole messages.
 * 3. volatile is enough only on a single core:
 *      On multi-core, or with weakly ordered memory, use C11 atomics with
 *      release (ISR, on head++) / acquire (main, reading head) ordering.
 * 4. Too-long lines are silently truncated here:
 *      A real shell would discard the whole line and report an error.
 * 5. Polling in main:
 *      With an RTOS, the ISR notifies the shell task (xTaskNotifyFromISR) on '\n'
 *      so the task sleeps until a full line is ready.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define RB_SIZE 16u                         /* must be a power of 2 */

static uint8_t rb[RB_SIZE];
static volatile uint32_t rb_head;           /* ISR writes head (producer) */
static volatile uint32_t rb_tail;           /* main writes tail (consumer) */
static volatile uint32_t rx_overflow;       /* bytes dropped because the buffer was full */

static volatile uint32_t USART_DR;          /* simulated data register */

void USART1_IRQHandler(void)
{
    uint8_t b = (uint8_t)USART_DR;          /* reading DR clears RXNE */

    if (rb_head - rb_tail == RB_SIZE)       /* full: drop byte */
    {
        rx_overflow++;
        return;
    }
    rb[rb_head & (RB_SIZE - 1)] = b;        /* store first... */
    rb_head++;                              /* ...then publish it to main */
}

/* Returns 1 and the oldest byte in *b, or 0 if the buffer is empty */
static int rb_pop(uint8_t *b)
{
    if (rb_head == rb_tail)                 /* empty */
    {
        return 0;
    }
    *b = rb[rb_tail & (RB_SIZE - 1)];
    rb_tail++;                              /* free the slot for the ISR */
    return 1;
}

/* simulated wire: one IRQ per byte */
static void uart_receive_burst(const char *s)
{
    for (; *s; s++)
    {
        USART_DR = (uint8_t)*s;
        USART1_IRQHandler();
    }
}

#define LINE_MAX 20

static char line[LINE_MAX + 1];             /* +1 for the '\0' */
static int line_len;

static void handle_command(const char *cmd)
{
    printf("  command: \"%s\"\n", cmd);
}

/* Drain the ring buffer and build lines */
static void main_loop_poll(void)
{
    uint8_t b;

    while (rb_pop(&b))
    {
        if (b == '\r')                      /* ignore CR (Windows terminals send CR LF) */
        {
            continue;
        }
        if (b == '\b')                      /* backspace: delete last char if any */
        {
            if (line_len)
            {
                line_len--;
            }
            continue;
        }
        if (b == '\n')                      /* end of line: terminate and run it */
        {
            line[line_len] = '\0';
            handle_command(line);
            line_len = 0;
            continue;
        }
        if (line_len < LINE_MAX)            /* room left? (else silently truncate) */
        {
            line[line_len++] = (char)b;
        }
    }
}

int main(void)
{
    uart_receive_burst("LED ON\r\n");
    main_loop_poll();
    uart_receive_burst("SPEDD\b\bED 50\n");     /* backspace editing -> "SPEED 50" */
    main_loop_poll();
    uart_receive_burst("THIS LINE IS WAY TOO LONG FOR BUF\n");  /* > 16 bytes before main runs */
    main_loop_poll();
    printf("rx overflow count = %u (ring buffer filled before main polled)\n", (unsigned)rx_overflow);
    return 0;
}
