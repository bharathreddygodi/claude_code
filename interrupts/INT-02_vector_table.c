/*
 * INT-02: Interrupt vector table and dynamic handler registration
 *
 * INTERVIEW QUESTION
 *   "What is an interrupt vector table and how does the CPU use it? What happens
 *    if an interrupt fires that has no handler? Implement irq_register(),
 *    irq_enable() and irq_disable() so drivers can install their handlers at
 *    runtime, with a safe default for unused interrupts."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   When an interrupt fires, the CPU must know WHICH function to jump to. The
 *   vector table is simply an array of function pointers, indexed by interrupt
 *   number. On Cortex-M it sits at address 0 (or wherever SCB->VTOR points):
 *     [0] initial stack pointer, [1] Reset_Handler, [2] NMI, [3] HardFault, ...
 *     [16 + n] handler for IRQ n
 *   The hardware reads the entry and jumps there - no software dispatch.
 *   Unused entries point to Default_Handler (an infinite loop / log + reset), so a
 *   stray interrupt is caught instead of jumping to address 0 or garbage.
 *   Two ways to install handlers:
 *     - link time: startup code declares weak aliases,
 *         void UART_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));
 *       and a driver that defines UART_IRQHandler() overrides it
 *     - run time: copy the table to RAM, point VTOR at it, then write entries
 *       (shown here with irq_register)
 *   Enabling is separate from registering: the NVIC only delivers interrupts whose
 *   enable bit (NVIC->ISER) is set.
 */

/**
 * Limitations and how they are worked around
 * 1. Table in flash is read-only:
 *      For runtime registration, copy it to RAM and set VTOR. The RAM table must be
 *      aligned (to the next power of two >= its size, at least 128 bytes on M3/M4).
 * 2. A masked interrupt is not lost:
 *      On real hardware it stays PENDING and fires as soon as it is enabled. Clear
 *      the pending bit (NVIC->ICPR) first if you don't want that.
 * 3. Changing a handler while that IRQ can fire:
 *      Disable the IRQ, write the entry, then re-enable (and use a barrier: DSB/ISB).
 * 4. Bootloader + application:
 *      Each has its own table; the bootloader sets VTOR to the app's table before
 *      jumping to it.
 */
#include <stdio.h>
#include <stdint.h>

typedef void (*isr_t)(void);                /* a handler: no arguments, no return */

#define NUM_IRQ 8

enum
{
    IRQ_TIMER = 0,
    IRQ_UART  = 1,
    IRQ_GPIO  = 2
};

/* Catch-all for interrupts nobody registered a handler for */
static void Default_Handler(void)
{
    printf("  Default_Handler: unexpected IRQ (real HW: while(1) / log + reset)\n");
}

static isr_t vector_table[NUM_IRQ];         /* RAM copy, like after setting SCB->VTOR */
static volatile uint32_t irq_enabled;       /* like NVIC->ISER: bit n = IRQ n enabled */

/* Point every entry at the default handler so no entry is ever NULL */
void irq_init(void)
{
    int i;

    for (i = 0; i < NUM_IRQ; i++)
    {
        vector_table[i] = Default_Handler;
    }
}

/* Install handler h for irq. Returns 0 on success, -1 on bad arguments. */
int irq_register(int irq, isr_t h)
{
    if (irq < 0 || irq >= NUM_IRQ || !h)    /* validate: out of range or NULL handler */
    {
        return -1;
    }
    vector_table[irq] = h;
    return 0;
}

void irq_enable(int irq)
{
    irq_enabled |= (1u << irq);
}

void irq_disable(int irq)
{
    irq_enabled &= ~(1u << irq);
}

/* What the NVIC does when a peripheral raises an interrupt */
static void hw_raise(int irq)
{
    printf("IRQ %d raised: ", irq);
    if (!(irq_enabled & (1u << irq)))       /* not enabled -> not delivered */
    {
        printf("masked, ignored (stays pending on real HW)\n");
        return;
    }
    printf("\n");
    vector_table[irq]();                    /* jump through the table */
}

static volatile uint32_t ticks;

static void timer_isr(void)
{
    ticks++;
    printf("  timer_isr: ticks=%u\n", (unsigned)ticks);
}

static void uart_isr(void)
{
    printf("  uart_isr: byte received\n");
}

int main(void)
{
    irq_init();
    irq_register(IRQ_TIMER, timer_isr);
    irq_register(IRQ_UART, uart_isr);
    irq_enable(IRQ_TIMER);
    irq_enable(IRQ_GPIO);                   /* enabled but no handler registered */

    hw_raise(IRQ_TIMER);                    /* -> timer_isr */
    hw_raise(IRQ_UART);                     /* not enabled yet */
    irq_enable(IRQ_UART);
    hw_raise(IRQ_UART);                     /* -> uart_isr */
    hw_raise(IRQ_GPIO);                     /* falls to Default_Handler */
    irq_disable(IRQ_TIMER);
    hw_raise(IRQ_TIMER);                    /* masked again */
    return 0;
}
