/*
 * INT-09: Edge vs level triggering and lost interrupts
 *
 * INTERVIEW QUESTION
 *   "A peripheral raises an edge-triggered interrupt for every received item.
 *    Under load, the firmware handles fewer items than were received, even though
 *    no interrupt is ever disabled for long. Why? And what goes wrong with a
 *    level-triggered interrupt if the ISR forgets to clear the source?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Edge-triggered: an edge sets a pending bit, and that bit is ONE bit, not a
 *     counter. If 3 edges arrive while the ISR is busy or masked, they collapse
 *     into ONE pending interrupt. An ISR that handles exactly one item per
 *     interrupt leaves 2 items behind every time -> they pile up / get lost.
 *     Fix: never assume "one interrupt = one event". The ISR must ask the hardware
 *     how much work there is (FIFO level, status register, counter) and loop until
 *     it is all done.
 *   Level-triggered: the IRQ line stays asserted as long as the condition holds.
 *     Nothing is lost, but if the ISR doesn't clear the SOURCE (read the data,
 *     clear the peripheral flag), the interrupt fires again immediately when the
 *     ISR returns - forever. That is an interrupt storm: main code never runs.
 *
 * Simulation counts events vs ISR runs for both cases.
 */

/**
 * Limitations and how they are worked around
 * 1. A drain loop in the ISR can run long under heavy load:
 *      Bound it (handle at most N items, then return and let the pending bit
 *      bring you back), or move bulk work to DMA.
 * 2. A new edge can arrive just after the loop saw "empty" but before return:
 *      It sets the pending bit again, so the ISR re-runs - nothing is lost as long
 *      as the flag is cleared BEFORE the final check, not after.
 * 3. Shared level-triggered lines (several devices on one IRQ):
 *      The ISR must poll every device and clear each source that is active.
 * 4. Storm protection:
 *      Count ISR entries per time window; if it explodes, disable the source and
 *      report an error instead of locking up the system.
 */
#include <stdio.h>

static int pending;                         /* single pending bit */
static int hw_fifo_count;                   /* what the peripheral really has (e.g. RX FIFO level) */
static int handled_naive;                   /* items handled by the one-per-IRQ ISR */
static int handled_fifo;                    /* items handled by the draining ISR */

/* One hardware event: item goes into the FIFO and the (single) pending bit is set */
static void edge(void)
{
    pending = 1;
    hw_fifo_count++;
}

/* BUG: assumes one interrupt = one item */
static void isr_naive(void)
{
    handled_naive++;
    hw_fifo_count--;
}

/* FIX: handle everything the hardware has */
static void isr_fifo(void)
{
    while (hw_fifo_count)
    {
        hw_fifo_count--;
        handled_fifo++;
    }
}

int main(void)
{
    int round;
    int isr_runs = 0;
    int storm = 0;
    int i;

    /* naive ISR: 3 edges arrive while masked/busy each round */
    for (round = 0; round < 4; round++)
    {
        edge();
        edge();
        edge();
        if (pending)                        /* 3 edges -> only ONE interrupt */
        {
            pending = 0;
            isr_naive();
            isr_runs++;
        }
    }
    printf("naive ISR : 12 events, %d ISR runs, handled %d -> %d LOST (still in FIFO)\n",
           isr_runs, handled_naive, 12 - handled_naive);

    /* draining ISR: same events, every item handled */
    hw_fifo_count = 0;
    isr_runs = 0;
    for (round = 0; round < 4; round++)
    {
        edge();
        edge();
        edge();
        if (pending)
        {
            pending = 0;
            isr_fifo();
            isr_runs++;
        }
    }
    printf("drain ISR : 12 events, %d ISR runs, handled %d -> none lost\n", isr_runs, handled_fifo);

    /* level-triggered: line stays high until the ISR clears the source */
    {
        int line_high = 1;                  /* IRQ line asserted */
        int clears_source = 0;              /* does the ISR clear the peripheral flag? */

        for (i = 0; i < 1000 && line_high; i++)     /* each iteration = one ISR entry (capped at 1000) */
        {
            storm++;
            if (clears_source)
            {
                line_high = 0;
            }
        }
        printf("level IRQ, source NOT cleared: ISR re-entered %d times (storm, main starves)\n", storm);

        storm = 0;
        line_high = 1;
        clears_source = 1;
        for (i = 0; i < 1000 && line_high; i++)
        {
            storm++;
            if (clears_source)
            {
                line_high = 0;
            }
        }
        printf("level IRQ, source cleared    : ISR ran %d time\n", storm);
    }
    return 0;
}
