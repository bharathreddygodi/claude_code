/*
 * CON-12: DMA with circular double buffering (ping-pong) - e.g. ADC or audio stream
 *
 * INTERVIEW QUESTION
 *   "An ADC samples continuously and DMA copies every sample into RAM with no CPU
 *    involvement. How do you process the samples without ever reading a buffer
 *    the DMA is writing at the same moment? How do you detect that the CPU fell
 *    behind and data was lost?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   With ONE buffer the CPU and the DMA fight over the same memory: while you
 *   process sample 3, the DMA may overwrite sample 0 with new data. Ping-pong
 *   splits one circular buffer of 2*N samples into two halves:
 *     Half-Transfer (HT) interrupt     -> 1st half is full: CPU processes it
 *                                         while DMA fills the 2nd half
 *     Transfer-Complete (TC) interrupt -> 2nd half is full: CPU processes it
 *                                         while DMA wraps around to the 1st half
 *   The CPU always works on the half the DMA is NOT writing. The only rule is
 *   timing: processing one half must finish before the DMA fills the other half.
 *   If not -> overrun: the interrupt fires again before the last half was handled,
 *   and that data is overwritten. The ISR detects this and counts it.
 *
 * FOLLOW-UPS
 *   - Why is half_ready volatile? It is written in the ISR and read in main; without
 *     volatile the compiler may keep it in a register and never see the change.
 *   - Time budget: at 48 kHz with HALF = 256 samples, you have 256/48000 = 5.3 ms
 *     to process each half.
 *   - Triple buffering: adds slack when processing time jitters.
 */

/**
 * Limitations and how they are worked around
 * 1. Data cache (Cortex-M7 / Cortex-A):
 *      DMA writes RAM directly, but the CPU may read stale values from its D-cache.
 *      Workaround: SCB_InvalidateDCache_by_Addr() on the half before reading it
 *      (buffer aligned to and sized in 32-byte cache lines), or place the buffers
 *      in a non-cacheable MPU region. For TX DMA: clean the cache before starting.
 * 2. Processing slower than the sample rate on average:
 *      No buffering scheme fixes this. Make the processing cheaper, raise the
 *      clock, or use a bigger HALF (fewer interrupts, more latency).
 * 3. Shared flag between ISR and main loop:
 *      half_ready is a single int, so reads/writes are atomic on a 32-bit MCU. The
 *      check-then-clear in main is safe here because only main clears it.
 * 4. Simulation only:
 *      dma_hw_step() stands in for the DMA controller; on real hardware the
 *      DMA runs in parallel and the IRQ handler is called by the NVIC.
 */
#include <stdio.h>
#include <stdint.h>

#define HALF 4                              /* samples per half-buffer */

static uint16_t dma_buf[2 * HALF];          /* [0..HALF-1] = ping, [HALF..2*HALF-1] = pong */
static volatile int half_ready = -1;        /* -1 = nothing ready, 0 = 1st half, 1 = 2nd half */
static volatile int overrun;                /* times a half was overwritten unprocessed */
static int dma_pos;                         /* where the DMA writes next (DMA's own counter) */
static uint16_t next_sample = 100;          /* fake ADC values: 100, 101, 102, ... */

/* ISR: tc = 0 for Half-Transfer, 1 for Transfer-Complete */
static void DMA_IRQHandler(int tc)
{
    if (half_ready != -1)                   /* previous half still not processed by main */
    {
        overrun++;
    }
    half_ready = tc;                        /* HT -> 0 (1st half), TC -> 1 (2nd half) */
}

/* Simulated DMA hardware: moves one sample from the ADC into memory. */
static void dma_hw_step(void)
{
    dma_buf[dma_pos++] = next_sample++;
    if (dma_pos == HALF)                    /* 1st half just filled */
    {
        DMA_IRQHandler(0);
    }
    if (dma_pos == 2 * HALF)                /* 2nd half just filled: circular mode wraps */
    {
        dma_pos = 0;
        DMA_IRQHandler(1);
    }
}

/* Main-loop work on the half the DMA is NOT writing. */
static void process(int half)
{
    const uint16_t *p = &dma_buf[half * HALF];   /* start of the ready half */
    uint32_t sum = 0;
    int i;

    for (i = 0; i < HALF; i++)
    {
        sum += p[i];
    }
    printf("  process %s half: %u %u %u %u avg=%u\n", half ? "2nd" : "1st",
           p[0], p[1], p[2], p[3], (unsigned)(sum / HALF));
}

int main(void)
{
    int step;

    /* Case 1: main checks after every sample -> always in time */
    printf("CPU keeps up:\n");
    for (step = 0; step < 16; step++)
    {
        dma_hw_step();
        if (half_ready != -1)
        {
            int h = half_ready;             /* take a copy, then mark as handled */
            half_ready = -1;
            process(h);
        }
    }

    /* Case 2: main only checks every 10 samples -> a half (4 samples) gets skipped */
    printf("overruns=%d\n\nCPU too slow (only checks every 10 samples):\n", overrun);
    for (step = 0; step < 24; step++)
    {
        dma_hw_step();
        if (step % 10 == 9 && half_ready != -1)
        {
            int h = half_ready;
            half_ready = -1;
            process(h);
        }
    }
    printf("overruns=%d -> buffers were overwritten before processing\n", overrun);
    return 0;
}
