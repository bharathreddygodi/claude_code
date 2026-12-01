/*
 * RTOS-06: O(1) priority scheduler - ready bitmap + per-priority FIFO lists
 *
 * INTERVIEW QUESTION
 *   "An RTOS has 32 priority levels and several tasks per level. Every tick (and
 *    after every interrupt) it must find the highest-priority ready task. Design the
 *    data structure so this takes constant time no matter how many tasks exist,
 *    and tasks of equal priority share the CPU round-robin."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Scanning a list of all tasks on every tick is O(n) and makes scheduling time
 *   depend on the number of tasks - bad for real-time guarantees. FreeRTOS,
 *   uC/OS and ThreadX use:
 *     - one FIFO list of ready tasks PER priority level
 *     - a 32-bit ready_bitmap: bit p = 1 if list p is not empty
 *     - highest ready priority = 31 - clz(bitmap)
 *       (CLZ = count leading zeros, ONE instruction on Cortex-M3+)
 *     - equal priorities: on each tick take the task from the front of its list
 *       and put it at the back (round-robin time slicing)
 *   Both "find highest" and "make ready" are O(1).
 *
 * Simulated: no real context switch, we just show the scheduling decisions.
 */

/**
 * Limitations and how they are worked around
 * 1. Starvation:
 *      A lower-priority task never runs while a higher one is always ready (the
 *      'logger' at the end of this demo). Workaround: make high-priority tasks
 *      block (wait for events) instead of polling; or priority aging.
 * 2. More than 32 priorities:
 *      Two-level bitmap: one bit per group of 32, then a bitmap per group
 *      (uC/OS-III, Linux O(1) scheduler with 140 levels).
 * 3. No CLZ instruction (Cortex-M0):
 *      Use a 256-entry lookup table per byte, or a de Bruijn multiply.
 * 4. __builtin_clz(0) is undefined:
 *      highest_ready() checks for an empty bitmap first (the idle task case).
 */
#include <stdio.h>
#include <stdint.h>

#define MAX_PRIO  32                        /* priorities 0..31, higher = more important */
#define MAX_TASKS 8

typedef struct task
{
    const char *name;
    int prio;
    struct task *next;                      /* next task in the same priority list */
} task_t;

static uint32_t ready_bitmap;               /* bit p set = ready_head[p] is not empty */
static task_t *ready_head[MAX_PRIO];        /* front of each priority's FIFO */
static task_t *ready_tail[MAX_PRIO];        /* back of each priority's FIFO */

/* Append t to the back of its priority list and mark that priority ready: O(1) */
static void make_ready(task_t *t)
{
    t->next = NULL;
    if (ready_tail[t->prio])                /* list not empty: link after the tail */
    {
        ready_tail[t->prio]->next = t;
    }
    else                                    /* list empty: t is also the head */
    {
        ready_head[t->prio] = t;
    }
    ready_tail[t->prio] = t;
    ready_bitmap |= 1u << t->prio;
}

/* Remove the front task of priority p; clear the bit if the list becomes empty */
static task_t *pop_ready(int p)
{
    task_t *t = ready_head[p];

    ready_head[p] = t->next;
    if (!ready_head[p])                     /* that was the last one at this level */
    {
        ready_tail[p] = NULL;
        ready_bitmap &= ~(1u << p);
    }
    return t;
}

/* Highest set bit = highest ready priority; -1 if nothing is ready */
static int highest_ready(void)
{
    return ready_bitmap ? 31 - __builtin_clz(ready_bitmap) : -1;
}

/* one tick: run highest-priority task, then rotate it to the back (time slicing) */
static task_t *schedule_tick(void)
{
    int p = highest_ready();
    task_t *t;

    if (p < 0)                              /* would run the idle task */
    {
        return NULL;
    }
    t = pop_ready(p);
    make_ready(t);                          /* back of the line -> round-robin */
    return t;
}

int main(void)
{
    task_t idle_like = {"logger", 1, NULL};
    task_t a = {"motorA", 5, NULL};
    task_t b = {"motorB", 5, NULL};
    task_t h = {"estop", 9, NULL};
    int tick;

    make_ready(&idle_like);
    make_ready(&a);
    make_ready(&b);
    printf("bitmap=0x%08X highest=%d\n", (unsigned)ready_bitmap, highest_ready());

    for (tick = 0; tick < 10; tick++)
    {
        task_t *t;

        if (tick == 4)                      /* an ISR wakes the emergency-stop task */
        {
            make_ready(&h);
            printf("   -- estop becomes ready (ISR) --\n");
        }
        if (tick == 6)                      /* estop waits for the next event */
        {
            pop_ready(9);
            printf("   -- estop blocks again --\n");
        }
        t = schedule_tick();
        printf("tick %d: run %-7s (prio %d)\n", tick, t->name, t->prio);
    }
    printf("note: 'logger' (prio 1) never runs while prio 5 tasks are always ready -> starvation.\n");
    return 0;
}
