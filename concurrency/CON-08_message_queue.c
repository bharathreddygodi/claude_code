/*
 * CON-08: Blocking message queue (fixed-size messages copied by value)
 *
 * INTERVIEW QUESTION
 *   "Implement an RTOS-style message queue: q_send() blocks while the queue is
 *    full, q_receive() blocks while it is empty but gives up after a timeout.
 *    Messages are small structs copied into the queue. Show a sensor 'ISR'
 *    sending samples to a processing task."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A queue is the #1 way tasks talk to each other in an RTOS
 *   (FreeRTOS xQueueSend / xQueueReceive). It combines three things in one object:
 *     - a ring buffer that holds the data
 *     - a lock so only one side changes head/tail/count at a time
 *     - blocking: the receiver sleeps (no CPU) until data arrives, the sender
 *       sleeps until there is space
 *   Two condition variables, one per "reason to wait":
 *     not_empty -> receivers wait here,  senders signal it after putting
 *     not_full  -> senders wait here,    receivers signal it after taking
 *   The timeout lets a task notice "no data for 200 ms" (sensor dead, link down)
 *   instead of hanging forever. Here the program uses it to finish.
 *
 * FOLLOW-UPS
 *   - Copy by value: the sender's local msg can be reused right after q_send().
 *     For big data, send a POINTER to a buffer from a memory pool instead, and
 *     define who frees it (ownership passes with the message).
 *   - ISRs never block: they use xQueueSendFromISR, which fails immediately if full.
 *   - Why timedwait uses an ABSOLUTE time: spurious wakeups re-enter the loop
 *     without restarting the timeout.
 */

/**
 * Limitations and how they are worked around
 * 1. Queue full in a producer that must not block (ISR):
 *      Send fails -> count it as an overrun, or size QLEN for the worst burst,
 *      or use "overwrite" (xQueueOverwrite) for a latest-value-only mailbox.
 * 2. Copy cost for large messages:
 *      Copy a pointer + length instead, from a fixed-size block pool (no malloc).
 * 3. CLOCK_REALTIME can jump (NTP / user sets the clock), stretching or cutting
 *      the timeout. Workaround on Linux: pthread_condattr_setclock(CLOCK_MONOTONIC).
 *      RTOSes use the tick count, which never jumps.
 * 4. One queue per consumer:
 *      To wait on several queues at once use a queue set (FreeRTOS xQueueSelect...)
 *      or event groups (CON-22).
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>

#define QLEN 4                              /* queue capacity in messages */

typedef struct
{
    int id;
    int value;
} msg_t;

typedef struct
{
    msg_t buf[QLEN];                        /* message storage (ring buffer) */
    int head;                               /* next message to receive */
    int tail;                               /* next free slot to send into */
    int count;                              /* messages currently stored */
    pthread_mutex_t m;                      /* protects everything above */
    pthread_cond_t not_empty;               /* receivers sleep here */
    pthread_cond_t not_full;                /* senders sleep here */
} queue_t;

static void q_init(queue_t *q)
{
    memset(q, 0, sizeof *q);
    pthread_mutex_init(&q->m, NULL);
    pthread_cond_init(&q->not_empty, NULL);
    pthread_cond_init(&q->not_full, NULL);
}

/* Blocks forever while full (like xQueueSend with portMAX_DELAY). */
static void q_send(queue_t *q, const msg_t *msg)
{
    pthread_mutex_lock(&q->m);
    while (q->count == QLEN)                /* full -> sleep until a receive frees a slot */
    {
        pthread_cond_wait(&q->not_full, &q->m);
    }
    q->buf[q->tail] = *msg;                 /* copy in (by value) */
    q->tail = (q->tail + 1) % QLEN;
    q->count++;
    pthread_cond_signal(&q->not_empty);     /* wake a waiting receiver */
    pthread_mutex_unlock(&q->m);
}

/* Returns 0 = got a message, -1 = timeout with queue still empty. */
static int q_receive(queue_t *q, msg_t *out, int timeout_ms)
{
    struct timespec ts;
    int rc = 0;

    /* Build the ABSOLUTE deadline = now + timeout_ms */
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += timeout_ms / 1000;
    ts.tv_nsec += (long)(timeout_ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L)          /* carry nanoseconds into seconds */
    {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
    }

    pthread_mutex_lock(&q->m);
    while (q->count == 0 && rc != ETIMEDOUT)   /* empty -> sleep until data or deadline */
    {
        rc = pthread_cond_timedwait(&q->not_empty, &q->m, &ts);
    }
    if (q->count == 0)                      /* woke up because of the timeout */
    {
        pthread_mutex_unlock(&q->m);
        return -1;
    }
    *out = q->buf[q->head];                 /* copy out (by value) */
    q->head = (q->head + 1) % QLEN;
    q->count--;
    pthread_cond_signal(&q->not_full);      /* wake a waiting sender */
    pthread_mutex_unlock(&q->m);
    return 0;
}

static queue_t q;

/* Plays the role of a sensor interrupt pushing 8 samples. */
static void *sensor_isr_sim(void *arg)
{
    int i;
    (void)arg;

    for (i = 1; i <= 8; i++)
    {
        msg_t m = {i, i * 10};              /* id = i, value = 10, 20, ... 80 */
        q_send(&q, &m);                     /* blocks when 4 are already waiting */
    }
    return NULL;
}

int main(void)
{
    pthread_t prod;
    msg_t m;
    int total = 0;

    q_init(&q);
    pthread_create(&prod, NULL, sensor_isr_sim, NULL);

    /* The "task": process messages until none arrive for 200 ms */
    while (q_receive(&q, &m, 200) == 0)
    {
        printf("task got msg id=%d value=%d\n", m.id, m.value);
        total += m.value;
    }
    pthread_join(prod, NULL);

    /* 10 + 20 + ... + 80 = 360 if every message arrived once */
    printf("receive timed out (queue empty) -> total=%d %s\n", total, total == 360 ? "PASS" : "FAIL");
    return 0;
}
