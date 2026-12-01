/*
 * TMR-19: Button debounce with an edge interrupt + one-shot timer + state machine
 *
 * INTERVIEW QUESTION
 *   "Debounce a button WITHOUT polling it every millisecond, so the CPU can sleep
 *    between presses. Use the pin's edge interrupt and a one-shot timer. Report
 *    PRESS, RELEASE and LONG PRESS (held for 1 s), and ignore short noise
 *    spikes. Draw the state machine."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   INT-06 shows the "sample every 1 ms" method; this is the interrupt-driven
 *   version, which lets the CPU sleep between presses. The edge interrupt only
 *   says "something happened"; the TIMER decides what it was, after the contacts
 *   have settled.
 *     IDLE --edge IRQ--> disable pin IRQ, start 20 ms timer --> WAIT_PRESS
 *     WAIT_PRESS --timer: pin still pressed?--> PRESSED (report press, start long-press timer)
 *                                      else --> IDLE (it was noise)
 *     PRESSED --edge IRQ (release)--> start 20 ms timer --> WAIT_RELEASE
 *     PRESSED --long-press timer (1 s)--> report LONG PRESS
 *     WAIT_RELEASE --timer: pin released?--> IDLE (report release)
 *   Key points: never busy-wait in the ISR; disable the pin IRQ while debouncing so the
 *   bounce doesn't flood the CPU with interrupts; act on the timer, not the edges.
 */

/**
 * Limitations and how they are worked around
 * 1. A press shorter than DEBOUNCE_MS is treated as noise:
 *      That is the intent, but pick the value from the switch datasheet (bounce
 *      time) - too long feels sluggish, too short lets bounce through.
 * 2. The pin IRQ is off during the 20 ms window:
 *      Any real change in that window is only seen when the timer samples the pin.
 * 3. Needs a timer per button:
 *      For many buttons, share one periodic timer (or use a software timer module,
 *      TMR-13) instead of one hardware timer each.
 * 4. Double-click / multi-click:
 *      Extend the state machine with a "wait for second press" state and a timer.
 * 5. Wake from deep sleep:
 *      Some sleep modes only wake on certain pins (EXTI / wake-up pins) - check the
 *      button is wired to one.
 */
#include <stdio.h>
#include <stdint.h>

#define DEBOUNCE_MS 20                      /* settle time after an edge */
#define LONG_MS     1000                    /* hold time for a long press */

typedef enum
{
    IDLE,
    WAIT_PRESS,
    PRESSED,
    WAIT_RELEASE
} bstate_t;

static const char *names[] = {"IDLE", "WAIT_PRESS", "PRESSED", "WAIT_RELEASE"};

static bstate_t st = IDLE;
static int pin;                             /* 1 = pressed (after inversion) */
static int irq_enabled = 1;                 /* pin edge interrupt enabled? */
static int32_t timer_left = -1;             /* one-shot timer, -1 = stopped */
static int32_t long_left = -1;              /* long-press timer, -1 = stopped */
static uint32_t now;                        /* simulated time in ms */
static unsigned edge_irqs;                  /* edges seen by the hardware */
static unsigned ignored_edges;              /* edges that arrived while the IRQ was off */

static void goto_state(bstate_t s)
{
    if (s != st)
    {
        printf("  t=%4u %s -> %s\n", (unsigned)now, names[st], names[s]);
    }
    st = s;
}

static void pin_edge_isr(void)
{
    edge_irqs++;
    if (!irq_enabled)                       /* real HW: IRQ masked, never fires */
    {
        ignored_edges++;
        return;
    }
    irq_enabled = 0;                        /* ignore the bounce that follows */
    timer_left = DEBOUNCE_MS;               /* look again once it has settled */
    goto_state(st == PRESSED ? WAIT_RELEASE : WAIT_PRESS);
}

/* Debounce window over: the pin level now is the real one */
static void debounce_timer_cb(void)
{
    if (st == WAIT_PRESS)
    {
        if (pin)                            /* still pressed: a real press */
        {
            printf("  t=%4u >>> PRESS\n", (unsigned)now);
            long_left = LONG_MS;
            goto_state(PRESSED);
        }
        else                                /* glitch */
        {
            goto_state(IDLE);
        }
    }
    else if (st == WAIT_RELEASE)
    {
        if (!pin)                           /* still released: a real release */
        {
            printf("  t=%4u >>> RELEASE\n", (unsigned)now);
            long_left = -1;                 /* cancel the long-press timer */
            goto_state(IDLE);
        }
        else                                /* bounce while held */
        {
            goto_state(PRESSED);
        }
    }
    irq_enabled = 1;                        /* listen for the next edge */
}

static void long_timer_cb(void)
{
    printf("  t=%4u >>> LONG PRESS\n", (unsigned)now);
}

/* 1 ms tick: run the two one-shot timers */
static void tick_1ms(void)
{
    if (timer_left > 0 && --timer_left == 0)
    {
        timer_left = -1;
        debounce_timer_cb();
    }
    if (long_left > 0 && --long_left == 0)
    {
        long_left = -1;
        long_timer_cb();
    }
}

/* Simulated hardware: changing the pin level raises an edge interrupt */
static void set_pin(int v)
{
    if (v != pin)
    {
        pin = v;
        pin_edge_isr();
    }
}

int main(void)
{
    /* press at 100 with 6 bounces, held 1.5 s, release at 1600 with bounces; noise spike at 2000 */
    for (now = 0; now < 2200; now++)
    {
        if (now >= 100 && now < 106)        /* bouncy press */
        {
            set_pin(now % 2 == 0);
        }
        if (now == 106)
        {
            set_pin(1);
        }
        if (now >= 1600 && now < 1605)      /* bouncy release */
        {
            set_pin(now % 2);
        }
        if (now == 1605)
        {
            set_pin(0);
        }
        if (now == 2000)
        {
            set_pin(1);
        }
        if (now == 2002)                    /* 2 ms spike = noise */
        {
            set_pin(0);
        }
        tick_1ms();
    }
    printf("edge interrupts: %u, ignored while debouncing: %u\n", edge_irqs, ignored_edges);
    return 0;
}
