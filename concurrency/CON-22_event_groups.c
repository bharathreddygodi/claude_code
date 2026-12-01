/*
 * CON-22: Event flags / event groups - wait for ANY or ALL of several bits
 *
 * INTERVIEW QUESTION
 *   "A network task may only start MQTT once Wi-Fi is up AND an IP address is
 *    assigned AND the clock is synced - these happen in any order, in different
 *    tasks. A UI task must wake when EITHER a button is pressed OR Wi-Fi comes up.
 *    Implement an event group with set_bits() and wait_bits(want, wait_all,
 *    clear_on_exit) that supports both."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   A semaphore signals ONE event to ONE waiter. Real tasks often depend on a
 *   COMBINATION of conditions. Using one semaphore per condition and taking them
 *   in sequence is clumsy, and "any of" is impossible that way.
 *   An event group is a word of bits (one bit per event) plus a way to sleep:
 *     set_bits  : OR bits in, then wake ALL waiters (broadcast) - each re-checks
 *                 its own condition, so one event can release many tasks
 *     wait_bits : sleep until (bits & want) == want   (wait for ALL)
 *                         or  (bits & want) != 0      (wait for ANY)
 *                 and optionally clear the bits you consumed on the way out
 *   Status bits (WIFI_UP) are usually left set; one-shot events (BUTTON) are cleared.
 *
 * FOLLOW-UPS
 *   - Why broadcast and not signal? Waiters wait for DIFFERENT bit patterns; a
 *     single signal may wake a task whose condition is still false while the one
 *     that could proceed keeps sleeping.
 *   - FreeRTOS: xEventGroupSetBits / xEventGroupWaitBits(..., clearOnExit,
 *     waitForAllBits, timeout). xEventGroupSync() = barrier for several tasks.
 */

/**
 * Limitations and how they are worked around
 * 1. Clearing a shared status bit:
 *      If one task clears a bit (e.g. WIFI_UP) that another task is still waiting
 *      for, that task waits forever. Only clear one-shot event bits, and only in
 *      the task that owns the event.
 * 2. Bits don't count:
 *      Setting BUTTON twice before anyone waits = one event. If every occurrence
 *      matters, use a counting semaphore or queue instead.
 * 3. Limited number of bits:
 *      FreeRTOS gives 24 usable bits (8 reserved) with 32-bit ticks.
 * 4. Setting bits from an ISR:
 *      Waking many tasks is not deterministic, so FreeRTOS defers it to the timer
 *      task (xEventGroupSetBitsFromISR) - the bits are set slightly later.
 */
#include <stdio.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>

#define WIFI_UP     (1u << 0)               /* status: Wi-Fi associated */
#define IP_ASSIGNED (1u << 1)               /* status: DHCP done */
#define TIME_SYNCED (1u << 2)               /* status: SNTP done */
#define BUTTON      (1u << 3)               /* one-shot event: user pressed a button */

typedef struct
{
    uint32_t bits;                          /* the event flags */
    pthread_mutex_t m;                      /* protects bits */
    pthread_cond_t cv;                      /* every waiter sleeps here */
} event_group_t;

static event_group_t eg = {0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER};

static void eg_set(event_group_t *e, uint32_t b)
{
    pthread_mutex_lock(&e->m);
    e->bits |= b;
    pthread_cond_broadcast(&e->cv);         /* wake ALL waiters, each re-checks */
    pthread_mutex_unlock(&e->m);
}

/* clear_mask: bits to clear on exit. Careful: clearing a bit another task is still
   waiting for (e.g. WIFI_UP) makes that task wait forever - a real bug class.
   Returns which of the wanted bits were set when the wait ended. */
static uint32_t eg_wait(event_group_t *e, uint32_t want, int wait_all, uint32_t clear_mask)
{
    uint32_t got;

    pthread_mutex_lock(&e->m);
    for (;;)
    {
        got = e->bits & want;               /* wanted bits that are set right now */
        if (wait_all ? got == want : got != 0)   /* ALL: every wanted bit; ANY: at least one */
        {
            break;
        }
        pthread_cond_wait(&e->cv, &e->m);
    }
    e->bits &= ~(got & clear_mask);         /* consume only the bits we asked to clear */
    pthread_mutex_unlock(&e->m);
    return got;
}

static void *net_task(void *arg)
{
    (void)arg;
    eg_wait(&eg, WIFI_UP | IP_ASSIGNED | TIME_SYNCED, 1, 0);   /* ALL, clear nothing */
    printf("  net_task : ALL of WIFI|IP|TIME set -> start MQTT\n");
    return NULL;
}

static void *ui_task(void *arg)
{
    uint32_t got;
    (void)arg;

    got = eg_wait(&eg, BUTTON | WIFI_UP, 0, BUTTON);   /* ANY, consume only BUTTON */
    printf("  ui_task  : ANY of BUTTON|WIFI -> woke with 0x%X\n", (unsigned)got);
    return NULL;
}

int main(void)
{
    pthread_t a;
    pthread_t b;

    pthread_create(&a, NULL, net_task, NULL);
    pthread_create(&b, NULL, ui_task, NULL);
    usleep(50000);                          /* let both tasks start waiting */

    /* Events arrive one by one; the sleeps make the print order deterministic */
    printf("set BUTTON\n");      eg_set(&eg, BUTTON);      usleep(50000);   /* wakes ui_task */
    printf("set WIFI_UP\n");     eg_set(&eg, WIFI_UP);     usleep(50000);
    printf("set IP_ASSIGNED\n"); eg_set(&eg, IP_ASSIGNED); usleep(50000);
    printf("set TIME_SYNCED\n"); eg_set(&eg, TIME_SYNCED);                  /* wakes net_task */

    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("final bits = 0x%X %s\n", (unsigned)eg.bits,
           (eg.bits & BUTTON) ? "(BUTTON still set)" : "(BUTTON consumed by ui_task)");
    return 0;
}
