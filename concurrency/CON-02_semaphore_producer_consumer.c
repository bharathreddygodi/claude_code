/*
 * CON-02: Counting semaphore + bounded-buffer producer/consumer
 *
 * INTERVIEW QUESTION
 *   "You only have a mutex and a condition variable. Build a counting semaphore
 *    with wait() and post(). Then use it to solve producer/consumer on a fixed
 *    4-slot buffer: the producer must block when the buffer is full and the
 *    consumer must block when it is empty. No item may be lost or read twice."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A producer (e.g. a sensor task) and a consumer (e.g. a logging task) run at
 *   different speeds. A small buffer between them absorbs bursts, but you need:
 *     - the producer to STOP when there is no free slot (or it overwrites data)
 *     - the consumer to STOP when there is nothing to read (or it reads garbage)
 *     - the buffer indices to be updated by one thread at a time
 *   A counting semaphore is a counter of "available things" that sleeps when the
 *   count is 0. Two of them track the two resources:
 *     empty_slots starts at N  -> how many slots the producer may still fill
 *     full_slots  starts at 0  -> how many items the consumer may still take
 *   Pattern:
 *     producer: wait(empty) -> lock -> put -> unlock -> post(full)
 *     consumer: wait(full)  -> lock -> get -> unlock -> post(empty)
 *
 * FOLLOW-UPS
 *   - Why wait() BEFORE lock? If you lock first and then sleep in wait(), you sleep
 *     holding the buffer lock, so the other side can never post -> deadlock.
 *   - Why 'while' and not 'if' around cond_wait? Spurious wakeups exist, and another
 *     thread may have taken the count between the signal and our wakeup.
 *   - Semaphore vs mutex: a mutex has an OWNER (only the locker unlocks it, and it
 *     can do priority inheritance). A semaphore is a signal anyone can post.
 *   - FreeRTOS: xSemaphoreCreateCounting(max, initial), xSemaphoreTake / Give.
 *     In practice you usually just use a queue (see CON-08).
 */

/**
 * Limitations and how they are worked around
 * 1. Fixed buffer size N:
 *      If the producer is faster on average (not just in bursts), the buffer
 *      always fills and the producer blocks. Size N for the worst burst, or drop /
 *      overwrite the oldest when blocking is not allowed (e.g. in an ISR).
 * 2. A producer in an ISR can't block:
 *      Use the non-blocking variant (xSemaphoreGiveFromISR / a lock-free SPSC ring)
 *      and count overflows instead of waiting.
 * 3. Multiple producers/consumers:
 *      This code still works because buf_lock protects in_idx/out_idx, but order
 *      across producers is no longer guaranteed.
 * 4. Single producer + single consumer only:
 *      Then the mutex can be dropped entirely: a lock-free ring buffer where the
 *      producer only writes 'in' and the consumer only writes 'out' (MEM-07).
 */
#include <stdio.h>
#include <pthread.h>

/* Counting semaphore made from a mutex (protects count) + condvar (sleep/wake). */
typedef struct
{
    int count;              /* number of available "things" */
    pthread_mutex_t m;      /* protects count */
    pthread_cond_t cv;      /* waiters sleep here while count == 0 */
} sem_t_;

static void sem_init_(sem_t_ *s, int n)
{
    s->count = n;
    pthread_mutex_init(&s->m, NULL);
    pthread_cond_init(&s->cv, NULL);
}

/* "take" / P(): block until count > 0, then consume one */
static void sem_wait_(sem_t_ *s)
{
    pthread_mutex_lock(&s->m);
    while (s->count == 0)                   /* 'while': re-check after every wakeup */
    {
        pthread_cond_wait(&s->cv, &s->m);   /* atomically unlocks m and sleeps */
    }
    s->count--;
    pthread_mutex_unlock(&s->m);
}

/* "give" / V(): add one and wake one waiter */
static void sem_post_(sem_t_ *s)
{
    pthread_mutex_lock(&s->m);
    s->count++;
    pthread_cond_signal(&s->cv);
    pthread_mutex_unlock(&s->m);
}

#define N      4                            /* buffer slots */
#define ITEMS 20                            /* items to send: 1..20 */

static int buf[N];
static int in_idx;                          /* next slot the producer writes */
static int out_idx;                         /* next slot the consumer reads  */
static sem_t_ empty_slots;                  /* free slots  (starts at N) */
static sem_t_ full_slots;                   /* filled slots (starts at 0) */
static pthread_mutex_t buf_lock = PTHREAD_MUTEX_INITIALIZER;   /* protects buf + indices */
static long consumed_sum;                   /* used to verify nothing was lost */

static void *producer(void *arg)
{
    int i;
    (void)arg;

    for (i = 1; i <= ITEMS; i++)
    {
        sem_wait_(&empty_slots);            /* 1) reserve a free slot (blocks if full) */

        pthread_mutex_lock(&buf_lock);      /* 2) touch the buffer alone */
        buf[in_idx] = i;
        in_idx = (in_idx + 1) % N;          /* circular wrap */
        pthread_mutex_unlock(&buf_lock);

        sem_post_(&full_slots);             /* 3) announce one more item */
    }
    return NULL;
}

static void *consumer(void *arg)
{
    int i;
    int v;
    (void)arg;

    for (i = 0; i < ITEMS; i++)
    {
        sem_wait_(&full_slots);             /* 1) wait for an item (blocks if empty) */

        pthread_mutex_lock(&buf_lock);      /* 2) take it out alone */
        v = buf[out_idx];
        out_idx = (out_idx + 1) % N;
        pthread_mutex_unlock(&buf_lock);

        sem_post_(&empty_slots);            /* 3) give the slot back to the producer */

        consumed_sum += v;
        printf("%d ", v);
    }
    printf("\n");
    return NULL;
}

int main(void)
{
    pthread_t p;
    pthread_t c;

    sem_init_(&empty_slots, N);             /* all N slots free at start */
    sem_init_(&full_slots, 0);              /* nothing to consume yet */

    printf("consumed in order: ");
    pthread_create(&c, NULL, consumer, NULL);
    pthread_create(&p, NULL, producer, NULL);
    pthread_join(p, NULL);
    pthread_join(c, NULL);

    /* 1 + 2 + ... + 20 = 210 if every item arrived exactly once */
    printf("sum = %ld (expect %d) -> %s\n", consumed_sum, ITEMS * (ITEMS + 1) / 2,
           consumed_sum == ITEMS * (ITEMS + 1) / 2 ? "PASS" : "FAIL");
    return 0;
}
