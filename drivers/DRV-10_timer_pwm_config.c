/*
 * DRV-10: Timer / PWM configuration math
 *
 * INTERVIEW QUESTION
 *   "A 16-bit timer runs from a 72 MHz clock. Compute the prescaler (PSC) and
 *    auto-reload (ARR) values for a 50 Hz servo PWM, a 1 kHz LED PWM and a 20 kHz
 *    motor PWM, and the compare value for 25% duty. Which frequencies can't you
 *    reach? Then: measure an unknown frequency with input capture, even when the
 *    counter wraps between the two captures."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Configuring a timer is the same calculation every time, and getting it wrong
 *   means wrong frequency or poor duty resolution.
 *     f_out = f_clk / ((PSC + 1) * (ARR + 1))
 *     duty  = CCR / (ARR + 1)
 *   (The +1s are there because the hardware counts 0..PSC and 0..ARR.)
 *   Pick the smallest prescaler that lets ARR fit in the timer width (16-bit -> 65535):
 *   larger ARR = finer duty-cycle resolution. Resolution in bits = log2(ARR + 1).
 *   Also: input capture to measure a frequency = f_timer / (capture2 - capture1),
 *   with unsigned subtraction handling counter wrap-around.
 */

/**
 * Limitations and how they are worked around
 * 1. Integer division makes f_out approximate:
 *      fclk / f_out truncates, so actual_hz can differ slightly - print and check
 *      it. A nearest-value search over PSC gives the exact best pair.
 * 2. Lowest reachable frequency = f_clk / (65536 * 65536) (~0.017 Hz at 72 MHz):
 *      1 Hz still works (PSC=1098), but slower than the limit needs a 32-bit timer,
 *      a slower timer clock, or chained timers (TMR-14 notes).
 * 3. High frequencies lose resolution:
 *      At 20 kHz, ARR = 3599 -> ~11 bits; at 1 MHz only 72 steps.
 * 4. Input capture across MORE than one wrap is ambiguous:
 *      The 16-bit subtraction only works if the period is < 65536 ticks. Count
 *      overflows, or lower the timer clock, for slow signals.
 * 5. duty_to_ccr() multiplies before dividing:
 *      (ARR + 1) * percent stays well inside 32 bits here, but would need 64-bit
 *      math with a 32-bit ARR.
 */
#include <stdio.h>
#include <stdint.h>

typedef struct
{
    uint32_t psc;                           /* prescaler register value */
    uint32_t arr;                           /* auto-reload register value */
    double actual_hz;                       /* frequency we really get */
} timer_cfg_t;

int pwm_calc(uint32_t fclk, uint32_t f_out, uint32_t max_arr, timer_cfg_t *c)
{
    uint32_t ticks;
    uint32_t psc;

    if (f_out == 0 || f_out > fclk)         /* impossible request */
    {
        return -1;
    }
    ticks = fclk / f_out;                   /* (PSC+1)*(ARR+1) */
    psc = (ticks + max_arr) / (max_arr + 1);    /* ceil(ticks / (max_arr+1)) */
    if (psc == 0)
    {
        psc = 1;
    }
    if (psc > 65536)                        /* can't reach that low a frequency */
    {
        return -1;
    }
    c->psc = psc - 1;                       /* registers hold "divider - 1" */
    c->arr = ticks / psc - 1;
    c->actual_hz = (double)fclk / ((c->psc + 1.0) * (c->arr + 1.0));
    return 0;
}

uint32_t duty_to_ccr(const timer_cfg_t *c, unsigned percent)
{
    return (c->arr + 1) * percent / 100;    /* multiply before divide */
}

/* floor(log2(n)) */
static int bits_of(uint32_t n)
{
    int b = 0;

    while (n > 1)
    {
        n >>= 1;
        b++;
    }
    return b;
}

int main(void)
{
    uint32_t fclk = 72000000u;
    uint32_t freqs[] = {50, 1000, 20000, 1};
    unsigned i;
    timer_cfg_t c;

    for (i = 0; i < 4; i++)
    {
        if (pwm_calc(fclk, freqs[i], 0xFFFF, &c) == 0)
        {
            printf("%6u Hz: PSC=%5u ARR=%5u actual=%.3f Hz resolution=%d bits CCR(25%%)=%u\n",
                   (unsigned)freqs[i], (unsigned)c.psc, (unsigned)c.arr, c.actual_hz,
                   bits_of(c.arr + 1), (unsigned)duty_to_ccr(&c, 25));
        }
        else
        {
            printf("%6u Hz: not reachable with a 16-bit prescaler\n", (unsigned)freqs[i]);
        }
    }

    {   /* input capture across a 16-bit counter wrap */
        uint16_t cap1 = 65000;              /* first rising edge */
        uint16_t cap2 = 1464;               /* counter wrapped between captures */
        uint16_t period = (uint16_t)(cap2 - cap1);   /* modulo 2^16: 2000 ticks */
        uint32_t f_timer = 1000000u;        /* 1 MHz timer clock */
        printf("input capture: cap1=%u cap2=%u period=%u ticks -> %u Hz\n",
               cap1, cap2, period, (unsigned)(f_timer / period));
    }
    return 0;
}
