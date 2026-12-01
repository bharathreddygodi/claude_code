/*
 * INT-06: Button debouncing
 *
 * INTERVIEW QUESTION
 *   "A push button is wired to a GPIO with an edge interrupt. Users press it once,
 *    but the firmware counts 3 or 4 presses. Why? Write a debounce routine that
 *    reports exactly one PRESS and one RELEASE per physical press, without
 *    blocking delays."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Mechanical contacts physically bounce for ~1-20 ms when they close or open, so
 *   the pin toggles several times -> one press looks like many edges.
 *   Wrong fix: delay_ms(20) inside the edge ISR - blocks every other interrupt and
 *   task. Good approaches:
 *     1) Periodic sampling + counter (shown, debounce_tick):
 *        sample the pin every 1 ms; accept a new state only after it has been the
 *        same for STABLE_MS consecutive samples. Any bounce resets the count.
 *     2) Shift-register method (shown, shift_debounce):
 *        hist = (hist << 1) | pin; the last 8 samples are in one byte.
 *        hist == 0x7F (one 0 followed by seven 1s) = a clean rising edge, true
 *        exactly once per press.
 *     3) Hybrid: the edge IRQ starts a timer and disables itself; the timer
 *        callback reads the pin after it settles and re-enables the IRQ.
 */

/**
 * Limitations and how they are worked around
 * 1. Added latency:
 *      A press is reported STABLE_MS after it settles. 5-20 ms is invisible to a
 *      human but matters for fast signals - those need hardware filtering.
 * 2. Polling every 1 ms costs CPU and prevents deep sleep:
 *      Use the hybrid method: sleep, wake on the edge IRQ, then poll only briefly.
 * 3. Many buttons:
 *      Debounce a whole GPIO port at once with "vertical counters" (bitwise counter
 *      per pin), or a shift register per pin.
 * 4. Hardware alternatives:
 *      RC filter + Schmitt-trigger input, or the MCU's built-in glitch filter.
 * 5. Long press / double click:
 *      Build on the debounced events with a small state machine with timers (TMR-19).
 */
#include <stdio.h>
#include <stdint.h>

#define STABLE_MS 5                         /* samples (ms) a new level must hold */

typedef struct
{
    uint8_t stable;                         /* debounced state the app sees */
    uint8_t last_raw;                       /* previous raw sample */
    uint8_t count;                          /* consecutive samples equal to last_raw */
} debounce_t;

/* call every 1 ms; returns +1 on press, -1 on release, 0 otherwise */
int debounce_tick(debounce_t *d, uint8_t raw)
{
    if (raw != d->last_raw)                 /* pin changed: still bouncing, restart count */
    {
        d->last_raw = raw;
        d->count = 0;
        return 0;
    }
    if (raw == d->stable)                   /* steady and already accepted: nothing new */
    {
        return 0;
    }
    if (++d->count >= STABLE_MS)            /* new level held long enough: accept it */
    {
        d->stable = raw;
        d->count = 0;
        return raw ? +1 : -1;
    }
    return 0;
}

/* returns 1 once per press */
int shift_debounce(uint8_t *hist, uint8_t raw)
{
    *hist = (uint8_t)((*hist << 1) | raw);  /* newest sample in bit 0 */
    return *hist == 0x7F;                   /* 0 then seven 1s: clean rising edge */
}

int main(void)
{
    /* 1 = pressed. Bouncy press around t=3..8, held, bouncy release around t=20..24 */
    const char *signal = "000101101111111111110100100000000";
    debounce_t d = {0, 0, 0};
    uint8_t hist = 0;
    int t;
    int raw_edges = 0;                      /* what a naive edge ISR would count */
    int presses = 0;                        /* counter method */
    int shift_presses = 0;                  /* shift-register method */
    char prev = '0';

    for (t = 0; signal[t]; t++)             /* one character = one 1 ms sample */
    {
        uint8_t raw = (uint8_t)(signal[t] - '0');
        int ev;

        if (signal[t] == '1' && prev == '0')
        {
            raw_edges++;
        }
        prev = signal[t];

        ev = debounce_tick(&d, raw);
        if (ev == 1)
        {
            presses++;
            printf("t=%2d ms: PRESS\n", t);
        }
        if (ev == -1)
        {
            printf("t=%2d ms: RELEASE\n", t);
        }
        shift_presses += shift_debounce(&hist, raw);
    }
    printf("raw rising edges = %d, debounced presses = %d, shift method presses = %d\n",
           raw_edges, presses, shift_presses);
    return 0;
}
