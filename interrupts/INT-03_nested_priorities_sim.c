/*
 * INT-03: Interrupt priorities, nesting (preemption) and tail-chaining - simulation
 *
 * INTERVIEW QUESTION
 *   "On a Cortex-M, an ADC interrupt is running when a UART interrupt and then a
 *    SysTick interrupt arrive, followed by a second ADC interrupt. Given their
 *    priorities, walk through which ISR runs when. When does one ISR preempt
 *    another, what happens to an interrupt of EQUAL priority, and what is
 *    tail-chaining?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Priorities decide which interrupt is urgent enough to interrupt another one.
 *   Rules of the Cortex-M NVIC:
 *     - LOWER number = HIGHER priority (0 is the most urgent)
 *     - a pending IRQ preempts the running ISR only if its priority is STRICTLY
 *       higher -> nesting (an ISR inside an ISR)
 *     - equal or lower priority waits until the running ISR finishes
 *     - when an ISR ends and another is pending that may run, the CPU jumps
 *       straight into it WITHOUT restoring and re-saving the main context:
 *       tail-chaining (saves ~12 cycles of unstack + stack)
 *   This decides worst-case latency: a high-priority ISR waits for nothing (except
 *   critical sections), a low-priority one can be delayed by every ISR above it.
 *
 * Simulation: each ISR takes 'duration' cycles; events arrive at given cycles.
 * A stack holds the active ISRs: the top is the one running, the rest are
 * preempted (nested) ones.
 */

/**
 * Limitations and how they are worked around
 * 1. Deep nesting uses stack:
 *      Each nesting level pushes another exception frame (8 words, 26 with FPU).
 *      Size the main stack (MSP) for the worst-case nesting depth.
 * 2. Low-priority ISRs can starve:
 *      If high-priority interrupts come continuously, low ones never run - keep
 *      high-priority ISRs very short.
 * 3. Priority grouping (preempt priority vs sub-priority):
 *      Sub-priority only decides the order among PENDING IRQs with the same
 *      preempt priority; it never causes preemption (NVIC_SetPriorityGrouping).
 * 4. RTOS rule:
 *      ISRs that call RTOS ...FromISR APIs must have a priority numerically >=
 *      configMAX_SYSCALL_INTERRUPT_PRIORITY, or the kernel's data can be corrupted.
 * 5. Fewer priority bits than 8:
 *      STM32 implements 4 bits, so only the TOP 4 bits of the priority byte count.
 */
#include <stdio.h>

typedef struct
{
    const char *name;
    int prio;                               /* lower number = more urgent */
    int duration;                           /* cycles the ISR needs */
} irq_t;

static irq_t irqs[] =
{
    {"SysTick", 1, 2},
    {"UART",    2, 3},
    {"ADC",     3, 4},
};
#define N 3

typedef struct
{
    int cycle;                              /* when the interrupt request arrives */
    int irq;                                /* index into irqs[] */
} event_t;

int main(void)
{
    event_t ev[] = {{1, 2}, {3, 1}, {4, 0}, {5, 2}};   /* ADC@1, UART@3, SysTick@4, ADC@5 */
    int nev = 4;
    int e = 0;                              /* next event to deliver */
    int pending[N] = {0};                   /* NVIC pending bits */
    int remaining[N] = {0};                 /* cycles left for each active ISR */
    int stack[N];                           /* active ISR stack (nesting) */
    int sp = 0;                             /* number of active ISRs */
    int cycle;
    int i;

    for (cycle = 0; cycle < 20; cycle++)
    {
        /* 1) deliver all interrupt requests that arrive this cycle */
        while (e < nev && ev[e].cycle == cycle)
        {
            printf("cycle %2d: %s pending\n", cycle, irqs[ev[e].irq].name);
            pending[ev[e].irq] = 1;
            e++;
        }

        /* 2) find the highest-priority pending IRQ */
        int best = -1;
        for (i = 0; i < N; i++)
        {
            if (pending[i] && (best < 0 || irqs[i].prio < irqs[best].prio))
            {
                best = i;
            }
        }

        /* 3) start it if nothing runs, or if it is STRICTLY more urgent than the running ISR */
        int cur = sp ? stack[sp - 1] : -1;  /* running ISR, -1 = main code */
        if (best >= 0 && (cur < 0 || irqs[best].prio < irqs[cur].prio))
        {
            if (cur >= 0)
            {
                printf("cycle %2d:   %s PREEMPTS %s (nesting depth %d)\n", cycle, irqs[best].name, irqs[cur].name, sp + 1);
            }
            else
            {
                printf("cycle %2d:   enter %s\n", cycle, irqs[best].name);
            }
            pending[best] = 0;
            remaining[best] = irqs[best].duration;
            stack[sp++] = best;             /* push: it is now the running ISR */
            cur = best;
        }

        if (cur < 0)                        /* main code runs */
        {
            if (e >= nev)                   /* no more events: simulation done */
            {
                break;
            }
            continue;
        }

        /* 4) run the current ISR for one cycle; on finish decide where to go next */
        if (--remaining[cur] == 0)
        {
            sp--;                           /* pop the finished ISR */

            int next = -1;                  /* highest pending IRQ */
            for (i = 0; i < N; i++)
            {
                if (pending[i] && (next < 0 || irqs[i].prio < irqs[next].prio))
                {
                    next = i;
                }
            }

            int under = sp ? stack[sp - 1] : -1;   /* what we'd return to: preempted ISR or main */
            if (next >= 0 && (under < 0 || irqs[next].prio < irqs[under].prio))
            {
                /* the pending one may run: go straight into it (it starts next cycle) */
                printf("cycle %2d:   exit %s -> TAIL-CHAIN to %s\n", cycle, irqs[cur].name, irqs[next].name);
            }
            else
            {
                printf("cycle %2d:   exit %s -> return to %s\n", cycle, irqs[cur].name, under < 0 ? "main" : irqs[under].name);
            }
        }
    }
    printf("\nKey: the 2nd ADC (same priority as the running ADC) could not preempt it - it waited.\n");
    return 0;
}
