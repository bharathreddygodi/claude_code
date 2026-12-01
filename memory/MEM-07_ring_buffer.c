/*
 * MEM-07: Circular (ring) buffer - UART/ISR producer, main-loop consumer
 *
 * INTERVIEW QUESTION
 *   "Implement a ring buffer of bytes that a UART RX interrupt writes into and the
 *    main loop reads from, without disabling interrupts. Explain how you tell
 *    'full' from 'empty', what happens when it overflows, and why it is safe with
 *    one producer and one consumer."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   The standard way to pass a stream of data between an ISR and the main code
 *   (or two tasks) with a fixed amount of memory.
 *   - Power-of-2 size so wrap-around is a cheap mask instead of a modulo.
 *   - head/tail are free-running counters: count = head - tail (unsigned wrap is safe),
 *     so all N slots are usable (no "waste one slot" trick needed).
 *       empty: head == tail          full: head - tail == N
 *     (With indices kept in 0..N-1 instead, head == tail would mean BOTH empty
 *      and full, which is why that version leaves one slot unused.)
 *   - Single producer / single consumer is lock-free: ISR only writes head,
 *     main only writes tail; mark them volatile (and use barriers on multi-core).
 *     The data is written BEFORE head++ publishes it.
 *   Interview points: full vs empty detection, overwrite-oldest vs reject policy,
 *   why volatile, race conditions, memory barriers.
 */

/**
 * Limitations and how they are worked around
 * 1. Only ONE producer and ONE consumer:
 *      Two writers both read head, write the same slot and increment once -> a
 *      byte is lost. Use a lock, or one ring per producer.
 * 2. rb_put_overwrite() writes tail from the PRODUCER side:
 *      That breaks the single-writer rule - only safe when the consumer can't run
 *      at the same time (e.g. both in the same context, or inside a critical section).
 * 3. Multi-core / weakly ordered memory:
 *      volatile isn't enough; use C11 atomics (release on head++, acquire on read).
 * 4. Size must be a power of two:
 *      Otherwise the mask is wrong and the free-running counters break at wrap.
 *      Enforce with a static_assert.
 * 5. Byte-at-a-time:
 *      For blocks, copy in at most two memcpy chunks (before and after the wrap).
 */
#include <stdio.h>
#include <stdint.h>

#define RB_SIZE 8u                          /* must be a power of 2 */
#define RB_MASK (RB_SIZE - 1u)              /* counter & MASK = array index */

typedef struct
{
    uint8_t buf[RB_SIZE];
    volatile uint32_t head;                 /* written by producer */
    volatile uint32_t tail;                 /* written by consumer */
} ring_t;

static void rb_init(ring_t *r)
{
    r->head = r->tail = 0;
}

static uint32_t rb_count(const ring_t *r)
{
    return r->head - r->tail;               /* correct even after the counters wrap */
}

static int rb_empty(const ring_t *r)
{
    return r->head == r->tail;
}

static int rb_full(const ring_t *r)
{
    return rb_count(r) == RB_SIZE;
}

/* returns 0 ok, -1 full */
int rb_put(ring_t *r, uint8_t v)
{
    if (rb_full(r))                         /* reject policy: keep old data */
    {
        return -1;
    }
    r->buf[r->head & RB_MASK] = v;
    r->head++;                              /* publish AFTER writing data */
    return 0;
}

/* returns 0 ok, -1 empty */
int rb_get(ring_t *r, uint8_t *v)
{
    if (rb_empty(r))
    {
        return -1;
    }
    *v = r->buf[r->tail & RB_MASK];
    r->tail++;                              /* free the slot after reading */
    return 0;
}

/* logger style: drop oldest */
void rb_put_overwrite(ring_t *r, uint8_t v)
{
    if (rb_full(r))
    {
        r->tail++;                          /* discard the oldest byte */
    }
    r->buf[r->head & RB_MASK] = v;
    r->head++;
}

int main(void)
{
    ring_t r;
    uint8_t v = 0;
    uint8_t i;

    rb_init(&r);
    for (i = 0; i < 10; i++)                /* 10 puts into 8 slots */
    {
        if (rb_put(&r, i) < 0)
        {
            printf("put %u -> FULL (rejected)\n", i);
        }
    }
    printf("count=%u full=%d\n", (unsigned)rb_count(&r), rb_full(&r));

    printf("get 3: ");
    for (i = 0; i < 3; i++)
    {
        rb_get(&r, &v);
        printf("%u ", v);
    }
    printf("\n");

    for (i = 100; i < 103; i++)             /* wraps around the array end */
    {
        rb_put(&r, i);
    }
    printf("drain: ");
    while (rb_get(&r, &v) == 0)
    {
        printf("%u ", v);
    }
    printf("\nempty=%d\n", rb_empty(&r));

    for (i = 0; i < 12; i++)
    {
        rb_put_overwrite(&r, i);
    }
    printf("overwrite mode keeps newest 8: ");
    while (rb_get(&r, &v) == 0)
    {
        printf("%u ", v);
    }
    printf("\n");

    r.head = r.tail = 0xFFFFFFFEu;          /* counter wrap-around test */
    for (i = 0; i < 4; i++)
    {
        rb_put(&r, i);
    }
    printf("counter wrap: count=%u -> %s\n", (unsigned)rb_count(&r), rb_count(&r) == 4 ? "PASS" : "FAIL");
    return 0;
}
