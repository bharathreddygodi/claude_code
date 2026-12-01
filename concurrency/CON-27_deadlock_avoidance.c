/*
 * CON-27: Deadlock and how to avoid it
 *
 * INTERVIEW QUESTION
 *   "Two tasks share resources A and B, each protected by its own mutex.
 *    Task 1 does lock(A); lock(B). Task 2 does lock(B); lock(A). Every few days
 *    the system freezes. Explain exactly what happens, name the conditions for
 *    deadlock, and show two different fixes."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Task 1 holds A and waits for B. Task 2 holds B and waits for A. Neither will
 *   ever release what it holds, so both wait forever. It is rare because it needs
 *   an unlucky context switch between the two lock() calls, which makes it hard to
 *   reproduce in testing.
 *   Coffman conditions - deadlock needs ALL four, so breaking ANY one prevents it:
 *     1) mutual exclusion  - a resource is held by one task at a time
 *     2) hold-and-wait     - a task holds one lock while waiting for another
 *     3) no preemption     - a lock can't be taken away from its holder
 *     4) circular wait     - T1 waits for T2 waits for ... waits for T1
 *   Fixes shown here:
 *     Fix 1: lock ordering - everyone takes A before B. A cycle can't form
 *            (breaks circular wait). This is the best/standard answer.
 *     Fix 2: try-lock + back-off - take B, TRY A; if A is busy, release B and retry
 *            (breaks hold-and-wait).
 *   Fix 3 (not shown): take everything at once / one coarse lock.
 *
 * The deadlocking version is NOT run (it would hang):
 *   task1: lock(A); lock(B)     task2: lock(B); lock(A)   -> each waits forever.
 */

/**
 * Limitations and how they are worked around
 * 1. Lock ordering needs discipline across the whole codebase:
 *      Document the order, or order by address (lock the lower address first).
 *      Linux "lockdep" checks the order at runtime and warns on violations.
 * 2. Try-lock + back-off can LIVELOCK:
 *      Both tasks keep grabbing and releasing without progress. Add a random /
 *      growing delay before retrying, or a retry limit.
 * 3. One coarse lock:
 *      Simple and deadlock-free, but kills parallelism.
 * 4. In an RTOS, use a timeout on mutex take (xSemaphoreTake(m, pdMS_TO_TICKS(100)))
 *      so a deadlock becomes a detectable error, and a watchdog to recover if it
 *      still happens. Also: never call a blocking API while holding a lock if you can.
 */
#include <stdio.h>
#include <pthread.h>
#include <sched.h>

static pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t B = PTHREAD_MUTEX_INITIALIZER;
static int shared_a;                        /* protected by A */
static int shared_b;                        /* protected by B */

/* Fix 1: both tasks use the same global order A -> B */
static void *ordered_task(void *arg)
{
    int i;
    int id = *(int *)arg;

    for (i = 0; i < 100000; i++)
    {
        pthread_mutex_lock(&A);             /* always A first...  */
        pthread_mutex_lock(&B);             /* ...then B          */
        shared_a++;
        shared_b += id;
        pthread_mutex_unlock(&B);           /* release in reverse order */
        pthread_mutex_unlock(&A);
    }
    return NULL;
}

/* Fix 2: task takes in "wrong" order but backs off if second lock is busy */
static int backoffs;                        /* how often we had to release and retry */

static void *trylock_task(void *arg)
{
    int i;
    (void)arg;

    for (i = 0; i < 100000; i++)
    {
        for (;;)
        {
            pthread_mutex_lock(&B);
            if (pthread_mutex_trylock(&A) == 0)     /* got both */
            {
                break;
            }
            pthread_mutex_unlock(&B);       /* A is busy: give B back so the other task can finish */
            backoffs++;
            sched_yield();                  /* let the other task run before retrying */
        }
        shared_a++;
        shared_b++;
        pthread_mutex_unlock(&A);
        pthread_mutex_unlock(&B);
    }
    return NULL;
}

int main(void)
{
    pthread_t t1;
    pthread_t t2;
    int id1 = 1;
    int id2 = 2;

    /* Run 1: both tasks follow the A -> B order */
    pthread_create(&t1, NULL, ordered_task, &id1);
    pthread_create(&t2, NULL, ordered_task, &id2);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    printf("lock ordering : finished, shared_a=%d -> PASS (no deadlock)\n", shared_a);

    /* Run 2: opposite orders, made safe by try-lock + back-off */
    shared_a = shared_b = 0;
    pthread_create(&t1, NULL, ordered_task, &id1);   /* A then B */
    pthread_create(&t2, NULL, trylock_task, NULL);   /* B then try A */
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    printf("trylock+backoff: finished, shared_a=%d, backoffs=%d -> PASS\n", shared_a, backoffs);
    return 0;
}
