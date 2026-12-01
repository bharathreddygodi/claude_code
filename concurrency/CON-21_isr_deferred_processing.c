/*
 * CON-21: ISR basics - flag + deferred processing (top half / bottom half)
 *
 * INTERVIEW QUESTION
 *   "Write the interrupt handler for an ADC 'end of conversion' interrupt. The
 *    sample must be converted to millivolts, checked against an alarm threshold
 *    and logged. What do you do inside the ISR, what do you move out of it, and
 *    how do you find out if the main loop is too slow to keep up?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   While an ISR runs, the main code (and lower-priority interrupts) is stopped.
 *   A slow ISR raises latency for everything else and can miss the next interrupt.
 *   So work is split in two:
 *     TOP HALF (ISR, microseconds): read the hardware, clear the interrupt flag,
 *                                   store the data, set a flag / signal, return.
 *     BOTTOM HALF (main loop/task): the slow part - math, printing, logging.
 *   If a second interrupt arrives before main consumed the first sample, the
 *   sample is overwritten; the ISR counts this as an overrun so it is visible.
 *
 * ISR RULES (say these in the interview)
 *   - keep it SHORT: read HW, clear the pending flag, save data, signal, return
 *   - no blocking calls, no printf, no malloc, no floating point
 *     (unless the FPU context is saved - lazy stacking on Cortex-M4F)
 *   - shared variables are volatile; multi-byte shared data needs a critical section
 *   - clear the peripheral's pending flag or the ISR re-fires forever
 *   - no return value, no parameters (void ISR(void))
 *
 * Hardware is simulated: hw_event() plays the role of the NVIC calling the ISR.
 */

/**
 * Limitations and how they are worked around
 * 1. A single flag + single variable holds only ONE pending sample:
 *      Bursts lose data (that is the overrun shown here). Workaround: a ring buffer
 *      (MEM-07 / INT-05) so the ISR can queue several samples.
 * 2. Polling the flag in a super-loop wastes CPU and adds latency:
 *      With an RTOS, the ISR gives a semaphore / task notification
 *      (vTaskNotifyGiveFromISR) and the task sleeps until then.
 * 3. Reading latest_sample and clearing sample_ready in main is not one step:
 *      If the ISR fires between them, a new sample is marked as consumed. Read the
 *      sample and clear the flag inside a short critical section if that matters.
 * 4. Very high sample rates:
 *      One interrupt per sample is too many. Use DMA with half/complete interrupts
 *      (CON-12) so the CPU is interrupted once per block instead.
 */
#include <stdio.h>
#include <stdint.h>

/* --- simulated peripheral registers --- */
static volatile uint32_t ADC_DR;            /* data register: the converted value */
static volatile uint32_t ADC_SR;            /* status register: bit0 = EOC (end of conversion) */
#define ADC_SR_EOC (1u << 0)

/* --- shared between ISR and main (volatile: changed behind main's back) --- */
static volatile uint8_t  sample_ready;      /* 1 = ISR stored a sample main hasn't taken yet */
static volatile uint16_t latest_sample;     /* the sample itself */
static volatile uint32_t overrun_count;     /* samples overwritten before main read them */

/* TOP HALF: only fast, essential work. */
void ADC_IRQHandler(void)
{
    if (ADC_SR & ADC_SR_EOC)                /* is it really our interrupt source? */
    {
        if (sample_ready)                   /* main loop didn't keep up */
        {
            overrun_count++;
        }
        latest_sample = (uint16_t)ADC_DR;   /* reading DR also clears EOC on many MCUs */
        ADC_SR &= ~ADC_SR_EOC;              /* clear the flag explicitly */
        sample_ready = 1;                   /* signal main: work is waiting */
    }
}

/* Simulate the ADC finishing a conversion and the NVIC calling the ISR. */
static void hw_event(uint16_t value)
{
    ADC_DR = value;
    ADC_SR |= ADC_SR_EOC;
    ADC_IRQHandler();
}

/* BOTTOM HALF: slow work is fine here. */
static void process_sample(uint16_t s)
{
    uint32_t mv = (uint32_t)s * 3300u / 4095u;   /* 12-bit ADC, 3.3 V reference */
    printf("  main: raw=%4u -> %4u mV%s\n", s, (unsigned)mv, mv > 3000 ? "  (ALARM)" : "");
}

int main(void)
{
    uint16_t inputs[] = {100, 2048, 4000, 3900, 512};
    unsigned i;

    for (i = 0; i < sizeof inputs / sizeof inputs[0]; i++)
    {
        hw_event(inputs[i]);
        if (i == 2)                         /* two interrupts before main runs -> overrun */
        {
            hw_event(4095);
        }

        if (sample_ready)                   /* main loop polls the flag */
        {
            uint16_t s = latest_sample;     /* take the sample... */
            sample_ready = 0;               /* ...then mark it consumed */
            process_sample(s);
        }
    }
    printf("overruns: %u (one sample was overwritten before main read it)\n", (unsigned)overrun_count);
    return 0;
}
