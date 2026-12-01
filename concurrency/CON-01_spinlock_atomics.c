/*
 * CON-01: Atomics and spinlocks (C11 <stdatomic.h>)
 *
 * INTERVIEW QUESTION
 *   "Four threads each increment a shared counter 500,000 times. The final value is
 *    less than 2,000,000. Why? Fix it two ways: once with a lock-free atomic and once
 *    with a spinlock you write yourself. Then, using compare-and-swap, write a
 *    function that safely keeps the maximum value seen across all threads."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   counter++ is not a single operation. The CPU does LOAD -> ADD -> STORE. If two
 *   threads both LOAD 41, both ADD 1 and both STORE 42, one increment is lost (a
 *   "lost update" race). Every shared read-modify-write has this problem.
 *   Three tools, from smallest to most general:
 *     1) atomic_fetch_add : the hardware does the whole read-modify-write as one
 *                           step (LOCK XADD on x86, LDREX/STREX retry loop on ARM).
 *                           Lock-free: nobody ever waits for anybody.
 *     2) spinlock         : a tiny lock built on atomic test-and-set. A thread that
 *                           can't get it busy-waits ("spins") instead of sleeping.
 *                           Good for very short sections on MULTI-core. On a SINGLE
 *                           core it is useless: the holder can't run while you spin,
 *                           so disable interrupts instead.
 *     3) CAS loop         : "write my new value only if the value is still what I
 *                           last read; otherwise re-read and try again". This is the
 *                           building block of every lock-free data structure.
 *
 * MEMORY ORDERING
 *   Lock = acquire (later reads/writes can't move above it).
 *   Unlock = release (earlier writes are visible before the lock is seen free).
 *   Without this the CPU/compiler could move counter++ outside the lock.
 *
 * FOLLOW-UPS
 *   - volatile vs atomic: volatile only stops the compiler caching the value in a
 *     register. atomic = indivisible AND ordered. volatile is NOT a fix for races.
 *   - Spinlock is NOT lock-free: if the holder is preempted, everyone else stalls.
 *   - compare_exchange_weak may fail spuriously, which is fine inside a retry loop.
 */

/**
 * Limitations and how they are worked around
 * 1. Spinlock on a single-core MCU:
 *      The spinning task burns its whole time slice while the holder can't run.
 *      Workaround: protect short sections by disabling interrupts
 *      (__disable_irq / taskENTER_CRITICAL), or use an RTOS mutex that SLEEPS.
 * 2. Spinlock held too long / holder preempted:
 *      Every waiter wastes CPU. Workaround: keep the section a few instructions long;
 *      in kernels, spin_lock_irqsave() also disables local interrupts so an ISR
 *      on the same core can't try to take the same lock (instant deadlock).
 * 3. Atomics only cover ONE variable:
 *      Updating two related variables "together" needs a lock (or a cleverer
 *      lock-free structure). Atomic a + atomic b != atomic (a, b).
 * 4. Cortex-M0/M0+ have no LDREX/STREX:
 *      C11 atomics there fall back to disabling interrupts (or library calls).
 * 5. CAS loop starvation / ABA problem:
 *      Under heavy contention a thread can keep losing the CAS. For pointers, a value
 *      can change A -> B -> A and the CAS wrongly succeeds (ABA). Workaround: version
 *      counter / tagged pointer next to the value.
 */
#include <stdio.h>
#include <stdatomic.h>
#include <pthread.h>

#define ITER 500000                         /* increments per thread */

static atomic_int  atomic_counter;          /* protected by atomic hardware ops   */
static int         spin_counter;            /* plain int, protected by spinlock   */
static atomic_flag spin = ATOMIC_FLAG_INIT; /* the spinlock itself: clear = free  */
static atomic_int  max_seen;                /* updated with a CAS loop            */

/* Acquire the lock: keep setting the flag until we are the one who set it. */
static void spin_lock(void)
{
    /* test_and_set returns the OLD value: true -> someone else holds it, spin again */
    while (atomic_flag_test_and_set_explicit(&spin, memory_order_acquire))
    {
        /* busy-wait */
    }
}

/* Release the lock: clear the flag so the next spinner can get it. */
static void spin_unlock(void)
{
    atomic_flag_clear_explicit(&spin, memory_order_release);
}

// Following are written by Bharath to show the other way to implement
/* Same lock without explicit ordering: defaults to memory_order_seq_cst
   (strongest, always correct, slightly slower). */
static void spin_lock_v2(void)
{
    while (atomic_flag_test_and_set(&spin))
    {
        /* busy-wait */
    }
}

static void spin_unlock_v2(void)
{
    atomic_flag_clear(&spin);
}

/* Lock-free "max": only store v if it is bigger than what's there. */
static void atomic_max(atomic_int *m, int v)
{
    int cur = atomic_load(m);               /* snapshot of the current max */

    /* Try to swap cur -> v. If another thread changed *m since our snapshot, the CAS
       fails and writes the NEW value into cur, so the loop re-checks v > cur. */
    while (v > cur && !atomic_compare_exchange_weak(m, &cur, v))
    {
        /* retry with the refreshed cur */
    }
}

static void *worker(void *arg)
{
    int i;
    int base = *(int *)arg;                 /* 0..3, makes each thread's values differ */

    for (i = 0; i < ITER; i++)
    {
        atomic_fetch_add(&atomic_counter, 1);   /* way 1: lock-free increment */

        spin_lock();                            /* way 2: lock around a plain ++ */
        spin_counter++;
        spin_unlock();

        if (i % 1000 == 0)
        {
            atomic_max(&max_seen, base + i);    /* way 3: CAS loop */
        }
    }
    return NULL;
}

int main(void)
{
    pthread_t t[4];
    int base[4] = {0, 1, 2, 3};
    int i;

    for (i = 0; i < 4; i++)
    {
        pthread_create(&t[i], NULL, worker, &base[i]);
    }
    for (i = 0; i < 4; i++)
    {
        pthread_join(t[i], NULL);
    }

    printf("atomic counter  = %d (expect %d) %s\n", atomic_load(&atomic_counter), 4 * ITER,
           atomic_load(&atomic_counter) == 4 * ITER ? "PASS" : "FAIL");
    printf("spinlock counter= %d (expect %d) %s\n", spin_counter, 4 * ITER,
           spin_counter == 4 * ITER ? "PASS" : "FAIL");
    /* largest value written: thread base 3, last i that is a multiple of 1000 */
    printf("CAS max         = %d (expect %d)\n", atomic_load(&max_seen), 3 + ITER - 1000);
    return 0;
}
