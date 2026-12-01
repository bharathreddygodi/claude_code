/*
 * RTOS-01: Race condition and mutex (critical section)
 *
 * INTERVIEW QUESTION
 *   "Two tasks each increment a shared global counter one million times. The
 *    result is not two million and changes from run to run. Explain why, and fix
 *    it. Then: what is the difference between a mutex and a binary semaphore, and
 *    when would you use each?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   counter++ is NOT atomic. The CPU does three steps: load -> add -> store.
 *   If task A loads 41, gets preempted, task B loads 41, adds and stores 42, then
 *   A resumes, adds and stores 42 -> one increment is lost ("lost update").
 *   Any read-modify-write on shared data has this problem.
 *   Fixes, depending on who shares the data:
 *     - task vs task      : mutex around the critical section (shown here)
 *     - task vs ISR       : disable interrupts for a very short section
 *                           (an ISR can't wait on a mutex)
 *     - single variable   : atomic operation (C11 atomic_fetch_add, LDREX/STREX)
 *
 * MUTEX vs BINARY SEMAPHORE (top interview question)
 *   mutex     : has an OWNER, only the owner unlocks, supports priority inheritance,
 *               can be recursive; used for MUTUAL EXCLUSION. Never from an ISR.
 *   binary sem: no owner, anyone can give; used for SIGNALLING (ISR -> task).
 *
 * pthreads stand in for RTOS tasks here; FreeRTOS equivalents are in the comments.
 */

/**
 * Limitations and how they are worked around
 * 1. volatile is NOT a fix:
 *      It only stops the compiler caching the value; load/add/store can still be
 *      interleaved. unsafe_counter is volatile on purpose to show this.
 * 2. Mutex cost:
 *      Locking 1,000,000 times is slow; each lock/unlock may enter the kernel.
 *      Workaround: keep a local count and add it to the shared one once, under the
 *      lock - or use one atomic add.
 * 3. Mutex + priorities -> priority inversion (see CON-26):
 *      Use a real mutex (with inheritance), not a binary semaphore, for locking.
 * 4. Locking from an ISR is not allowed (it can't block):
 *      Use a critical section (taskENTER_CRITICAL_FROM_ISR) or defer the work
 *      to a task through a queue.
 * 5. The race may not show up on a single core with a long time slice:
 *      "got lucky" is possible - absence of a symptom is not proof of safety.
 */
#include <stdio.h>
#include <pthread.h>

#define ITER 1000000                        /* increments per task */

static volatile long unsafe_counter;        /* volatile does NOT make it safe */
static long safe_counter;                   /* only touched with 'lock' held */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;   /* xSemaphoreCreateMutex() */

/* BUG: unprotected read-modify-write */
static void *unsafe_task(void *arg)
{
    int i;
    (void)arg;

    for (i = 0; i < ITER; i++)
    {
        unsafe_counter++;                   /* load -> add -> store, can interleave */
    }
    return NULL;
}

/* FIX: the increment is done by one task at a time */
static void *safe_task(void *arg)
{
    int i;
    (void)arg;

    for (i = 0; i < ITER; i++)
    {
        pthread_mutex_lock(&lock);          /* xSemaphoreTake(mutex, portMAX_DELAY) */
        safe_counter++;                     /* critical section: keep it SHORT */
        pthread_mutex_unlock(&lock);        /* xSemaphoreGive(mutex) */
    }
    return NULL;
}

int main(void)
{
    pthread_t a;
    pthread_t b;

    /* Run 1: two tasks race on the unprotected counter */
    pthread_create(&a, NULL, unsafe_task, NULL);
    pthread_create(&b, NULL, unsafe_task, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("without mutex: %ld (expected %d) -> %s\n", unsafe_counter, 2 * ITER,
           unsafe_counter == 2 * ITER ? "got lucky" : "LOST UPDATES (race)");

    /* Run 2: same work, protected by the mutex */
    pthread_create(&a, NULL, safe_task, NULL);
    pthread_create(&b, NULL, safe_task, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("with mutex   : %ld (expected %d) -> %s\n", safe_counter, 2 * ITER,
           safe_counter == 2 * ITER ? "PASS" : "FAIL");
    return 0;
}
