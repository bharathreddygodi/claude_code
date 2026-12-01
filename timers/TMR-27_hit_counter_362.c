/*
 * TMR-27: Design Hit Counter (LeetCode 362) - hits in the past 5 minutes (300 s)
 *
 * INTERVIEW QUESTION
 *   "Design a hit counter. hit(t) records a hit at second t, and get_hits(t)
 *    returns the number of hits in the past 300 seconds, i.e. in (t - 300, t].
 *    Timestamps never go backwards. Follow-up: what if there are millions of hits
 *    per second - can your memory stay constant?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A queue of every hit's timestamp is simple but grows with the hit RATE.
 *   Fixed-memory design: 300 buckets, bucket = t % 300, each stores {time, count}.
 *     hit: if bucket's time != t, the bucket is stale -> reset it to {t, 0}; then count++
 *     get: sum buckets whose time is within the window.  O(300) per get, O(1) per hit,
 *     memory O(300) no matter how many hits (a queue of timestamps would grow without bound).
 *   Storing the time in each bucket is what tells "this second" apart from "the
 *   same slot 300 s ago".
 *   Embedded link: "packets/errors per second over the last N seconds" counters.
 */

/**
 * Limitations and how they are worked around
 * 1. Concurrent hits:
 *      Per-bucket atomics or a lock; the "reset stale bucket" step must be atomic
 *      with the increment.
 * 2. get() is O(WINDOW):
 *      Keep a running total updated as buckets expire to make get O(1).
 * 3. Resolution is 1 second:
 *      Finer resolution -> more buckets (memory grows with window / resolution).
 * 4. Timestamps must be non-decreasing:
 *      An out-of-order hit for an older second would reset a newer bucket.
 * 5. uint32_t counts per bucket:
 *      Overflow after ~4 billion hits in one second - fine, but say it.
 */
#include <stdio.h>
#include <stdint.h>

#define WINDOW 300                          /* seconds */

typedef struct
{
    int time[WINDOW];                       /* second this bucket currently counts */
    uint32_t count[WINDOW];                 /* hits in that second */
} hit_counter_t;

void hc_init(hit_counter_t *h)
{
    int i;

    for (i = 0; i < WINDOW; i++)
    {
        h->time[i] = -WINDOW;               /* "long ago": outside any window */
        h->count[i] = 0;
    }
}

void hc_hit(hit_counter_t *h, int t)
{
    int b = t % WINDOW;                     /* bucket for this second */

    if (h->time[b] != t)                    /* recycle stale bucket */
    {
        h->time[b] = t;
        h->count[b] = 0;
    }
    h->count[b]++;
}

uint32_t hc_get(const hit_counter_t *h, int t)
{
    uint32_t sum = 0;
    int i;

    for (i = 0; i < WINDOW; i++)
    {
        if (t - h->time[i] < WINDOW)        /* bucket is within (t - 300, t] */
        {
            sum += h->count[i];
        }
    }
    return sum;
}

int main(void)
{
    hit_counter_t h;
    int t;
    struct
    {
        int t;
        uint32_t expect;
    } q[] = {{4, 3}, {300, 4}, {301, 3}};
    unsigned i;

    hc_init(&h);
    hc_hit(&h, 1);                          /* LeetCode example */
    hc_hit(&h, 2);
    hc_hit(&h, 3);
    printf("get(4)   = %u (expect 3) %s\n", (unsigned)hc_get(&h, 4), hc_get(&h, 4) == q[0].expect ? "PASS" : "FAIL");
    hc_hit(&h, 300);
    for (i = 1; i < 3; i++)                 /* get(301): the hit at t=1 has left the window */
    {
        printf("get(%d) = %u (expect %u) %s\n", q[i].t, (unsigned)hc_get(&h, q[i].t), (unsigned)q[i].expect,
               hc_get(&h, q[i].t) == q[i].expect ? "PASS" : "FAIL");
    }

    hc_init(&h);
    for (t = 0; t < 1000; t++)              /* 2 hits/s for 1000 s */
    {
        hc_hit(&h, t);
        hc_hit(&h, t);
    }
    printf("2 hits/s for 1000 s: get(999) = %u (expect 600), memory = %u bytes regardless of hit count\n",
           (unsigned)hc_get(&h, 999), (unsigned)sizeof h);
    return 0;
}
