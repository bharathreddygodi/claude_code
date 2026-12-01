/*
 * DRV-09: ADC processing with integer / fixed-point math (no FPU)
 *
 * INTERVIEW QUESTION
 *   "A 12-bit ADC (3.3 V reference) samples a noisy sensor on a Cortex-M0 with no
 *    FPU. Convert raw counts to millivolts, smooth the signal two different ways,
 *    and apply a calibration  y = 1.02 * x - 15  - all without floating point at
 *    runtime. Where can integer overflow bite you?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Floating point on an MCU without an FPU is emulated in software: slow and big.
 *   Fixed point stores fractions in ordinary integers with an agreed scale.
 *    - raw -> millivolts: mv = raw * VREF_MV / 4095  (multiply BEFORE divide, watch overflow)
 *      Dividing first throws away the fraction (2048 / 4095 = 0 in integers).
 *    - Q15/Q16 fixed point: store x * 2^16 in an int; multiply then shift back
 *      (the product of two Q16 numbers is Q32 -> needs 64 bits, then >> 16)
 *    - moving average (ring of N samples, running sum: O(1) per sample)
 *      Every sample has equal weight; a spike moves the output by spike/N.
 *    - exponential (IIR) filter: y += (x - y) >> k   (alpha = 1/2^k, one shift, no buffer)
 *      Older samples fade out; the state keeps 4 extra fraction bits so small
 *      differences aren't rounded away.
 *    - linear calibration: y = gain * x + offset in Q16
 */

/**
 * Limitations and how they are worked around
 * 1. Overflow:
 *      raw * 3300 fits in 32 bits, but on a 16-bit int it does not - cast to
 *      uint32_t BEFORE multiplying. Q16 multiplies need an int64_t intermediate.
 * 2. Q16 range is only +-32767:
 *      Pick the Q format for the value range (Q15 for -1..1 signals, Q8.8 for
 *      small values, Q24.8 for large ones).
 * 3. Right shift of a negative number:
 *      Implementation-defined in C (arithmetic shift on all common compilers).
 *      The IIR's (xs - f->y) can be negative.
 * 4. Moving average start-up:
 *      Divides by 'count' until the buffer is full, so early outputs are correct
 *      averages of fewer samples. A power-of-two N lets you use a shift instead.
 * 5. Filters add delay:
 *      Larger N or k = smoother but slower to follow real changes.
 */
#include <stdio.h>
#include <stdint.h>

#define VREF_MV  3300                       /* ADC reference voltage */
#define ADC_MAX  4095                       /* 12-bit full scale */

/* rounded */
static uint32_t raw_to_mv(uint16_t raw)
{
    return ((uint32_t)raw * VREF_MV + ADC_MAX / 2) / ADC_MAX;   /* + half divisor rounds */
}

typedef int32_t q16_t;                      /* 16 integer bits . 16 fraction bits */
#define Q16(x)        ((q16_t)((x) * 65536.0))                   /* compile-time constant */
#define Q16_MUL(a, b) ((q16_t)(((int64_t)(a) * (b)) >> 16))     /* 64-bit product, rescale */
#define Q16_TO_INT(a) ((a) >> 16)

#define MA_N 4                              /* moving-average window */

typedef struct
{
    uint16_t buf[MA_N];                     /* last N samples */
    uint32_t sum;                           /* running sum of buf */
    int idx;                                /* oldest sample = next to overwrite */
    int count;                              /* samples so far, up to N */
} movavg_t;

static uint16_t movavg(movavg_t *m, uint16_t x)
{
    m->sum -= m->buf[m->idx];               /* drop the oldest from the sum... */
    m->buf[m->idx] = x;
    m->sum += x;                            /* ...and add the newest: O(1) */
    m->idx = (m->idx + 1) % MA_N;
    if (m->count < MA_N)
    {
        m->count++;
    }
    return (uint16_t)(m->sum / m->count);
}

/* y kept with 4 extra fraction bits */
typedef struct
{
    int32_t y;                              /* filter state, scaled by 16 */
    int init;                               /* 0 = first sample not seen yet */
} iir_t;

static uint16_t iir(iir_t *f, uint16_t x, int k)
{
    int32_t xs = (int32_t)x << 4;           /* scale input to the state's format */

    if (!f->init)                           /* start at the first sample, not at 0 */
    {
        f->y = xs;
        f->init = 1;
    }
    f->y += (xs - f->y) >> k;               /* y += alpha * (x - y), alpha = 1/2^k */
    return (uint16_t)((f->y + 8) >> 4);     /* round back to integer counts */
}

int main(void)
{
    uint16_t samples[] = {2000, 2010, 1990, 3500 /* spike */, 2005, 1995, 2000, 2002};
    movavg_t ma = {{0}, 0, 0, 0};
    iir_t f = {0, 0};
    q16_t gain = Q16(1.02);                 /* calibration from production test */
    q16_t offset = Q16(-15.0);
    unsigned i;

    printf("raw 4095 -> %u mV, raw 2048 -> %u mV\n", (unsigned)raw_to_mv(4095), (unsigned)raw_to_mv(2048));
    printf(" raw   mavg  iir(k=2)  calibrated\n");
    for (i = 0; i < sizeof samples / sizeof samples[0]; i++)
    {
        q16_t cal = Q16_MUL(gain, (q16_t)samples[i] << 16) + offset;   /* gain * x + offset, all Q16 */
        printf("%5u %6u %8u %11d\n", samples[i], movavg(&ma, samples[i]), iir(&f, samples[i], 2), (int)Q16_TO_INT(cal));
    }
    printf("note: 4095 * 3300 fits in 32 bits; with 16-bit ints it would overflow -> cast first.\n");
    return 0;
}
