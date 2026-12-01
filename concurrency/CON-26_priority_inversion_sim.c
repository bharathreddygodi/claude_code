/*
 * CON-26: Priority inversion and priority inheritance (Mars Pathfinder, 1997)
 *
 * INTERVIEW QUESTION
 *   "Three tasks: Low (L), Medium (M), High (H). L takes a mutex; then H wakes up
 *    and needs the same mutex; then M wakes up and needs only the CPU. Draw the
 *    timeline. Why does H end up waiting for M, a task that never touches the
 *    mutex? How does priority inheritance fix it?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Blocking H on a mutex held by L is normal and BOUNDED: H waits at most as long
 *   as L's critical section. The problem is M:
 *     - H blocks on the mutex, so L should run and release it soon
 *     - but M has higher priority than L, so M preempts L
 *     - L can't release the mutex while M runs, so H also waits for M
 *     - with many M-level tasks the wait has NO bound -> "unbounded inversion"
 *   On Mars Pathfinder this made a high-priority bus task miss its deadline and the
 *   watchdog kept resetting the lander, until inheritance was enabled remotely.
 *   Priority inheritance: while H is blocked on L's mutex, L runs at H's priority.
 *   M can no longer preempt L, L finishes its critical section, drops back to its
 *   own priority, and H gets the mutex.
 *
 * This is a tick-by-tick simulation of a preemptive priority scheduler: each tick
 * the highest-priority ready, unblocked task runs one unit of work, and its name
 * is appended to the timeline string.
 */

/**
 * Limitations and how they are worked around
 * 1. Inheritance only helps MUTEXES:
 *      A binary semaphore has no owner, so the kernel can't know whom to boost.
 *      FreeRTOS xSemaphoreCreateMutex() inherits; xSemaphoreCreateBinary() does not.
 * 2. Chained / nested locks:
 *      L may itself wait on another mutex held by an even lower task; inheritance
 *      must be transitive, which makes the kernel more complex and slower.
 * 3. Inheritance does not prevent deadlock and does not shorten L's critical
 *      section - H still waits for L's whole section.
 * 4. Alternative: Priority Ceiling Protocol (immediate ceiling):
 *      each mutex gets the priority of its highest user; whoever locks it runs at
 *      that priority immediately. Bounds blocking to one critical section and
 *      avoids deadlock, but needs the ceiling worked out at design time.
 * 5. Simplest fix in practice: keep critical sections short, or don't share the
 *      resource - give it to one task and talk to it through a queue.
 */
#include <stdio.h>
#include <string.h>

typedef struct
{
    const char *name;
    int base_prio;      /* own priority (higher number = more important) */
    int prio;           /* current priority: base_prio, or boosted by inheritance */
    int arrive;         /* tick it becomes ready */
    int work;           /* ticks of work remaining */
    int cs_start;       /* work remaining when it wants the mutex (-1 = never) */
    int cs_len;         /* ticks inside the critical section */
    int in_cs;          /* ticks left inside the critical section (0 = not inside) */
    int done;           /* 1 = finished */
    int finish;         /* tick at which it finished */
} task_t;

static void run(int inherit)
{
    task_t t[3] =
    {
        {"L", 1, 1, 0, 6, 6, 4, 0, 0, 0},   /* takes mutex immediately, holds for 4 ticks */
        {"H", 3, 3, 2, 3, 3, 1, 0, 0, 0},   /* arrives at 2, needs mutex */
        {"M", 2, 2, 3, 5, -1, 0, 0, 0, 0},  /* arrives at 3, CPU hog */
    };
    int owner = -1;                         /* index of the task holding the mutex, -1 = free */
    int tick;
    int i;
    char timeline[64] = "";                 /* one letter per tick: who ran */

    for (tick = 0; tick < 40; tick++)
    {
        int run_i = -1;                     /* task chosen to run this tick */

        /* Scheduler: pick the highest-priority task that is ready and not blocked */
        for (i = 0; i < 3; i++)
        {
            task_t *k = &t[i];
            int wants_mutex = !k->in_cs && k->work == k->cs_start;   /* about to lock */

            if (k->done || tick < k->arrive)        /* finished or not arrived yet */
            {
                continue;
            }
            if (wants_mutex && owner != -1 && owner != i)   /* mutex held by someone else */
            {
                if (inherit && t[owner].prio < k->prio)
                {
                    t[owner].prio = k->prio;        /* boost owner to the waiter's priority */
                }
                continue;                           /* blocked */
            }
            if (run_i < 0 || k->prio > t[run_i].prio)
            {
                run_i = i;
            }
        }

        if (run_i < 0)                      /* nobody can run: idle tick */
        {
            strcat(timeline, ".");
            if (t[0].done && t[1].done && t[2].done)
            {
                break;
            }
            continue;
        }

        /* Run the chosen task for one tick */
        task_t *k = &t[run_i];
        if (!k->in_cs && k->work == k->cs_start)    /* lock the mutex now */
        {
            owner = run_i;
            k->in_cs = k->cs_len;
        }
        strncat(timeline, k->name, 1);
        k->work--;
        if (k->in_cs && --k->in_cs == 0)    /* left the critical section */
        {
            owner = -1;                     /* release */
            k->prio = k->base_prio;         /* unboost */
        }
        if (k->work == 0)
        {
            k->done = 1;
            k->finish = tick + 1;
        }
    }

    printf("%-22s timeline: %s\n", inherit ? "WITH inheritance" : "WITHOUT inheritance", timeline);
    printf("%-22s H finished at tick %d (arrived at 2)\n", "", t[1].finish);
}

int main(void)
{
    run(0);
    run(1);
    printf("-> without inheritance M runs before H even though H has higher priority.\n");
    printf("   FreeRTOS mutexes (xSemaphoreCreateMutex) have inheritance; binary semaphores do NOT.\n");
    return 0;
}
