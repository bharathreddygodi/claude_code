/*
 * LL-11: Intrusive circular doubly linked list (Linux kernel list_head / RTOS style)
 *
 * INTERVIEW QUESTION
 *   "In an RTOS, a task must be on the 'all tasks' list and, when runnable, also
 *    on the ready list - without allocating list nodes at runtime. Design a
 *    generic list that works for any struct type and lets one object sit on
 *    several lists. How do you get from a list node back to its task?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   The list node lives INSIDE the user struct; container_of gets the struct back.
 *     struct task { ...; struct list_head ready; struct list_head all; };
 *     container_of(node_ptr, task_t, ready) = node address - offsetof(task_t, ready)
 *   Advantages: no separate allocation per node, one object can sit on several lists
 *   (e.g. a task on the ready list AND a timer list), generic code for all types.
 *   Sentinel head that points to itself = empty list -> no NULL checks anywhere.
 *     Every node always has a valid prev and next, so add/delete are 4 pointer
 *     writes with no special cases (compare LL-08's head/tail checks).
 */

/**
 * Limitations and how they are worked around
 * 1. No type checking in container_of:
 *      Passing the wrong member name or type silently gives a bad pointer. The
 *      Linux version adds a typeof() check.
 * 2. Deleting while iterating with list_for_each breaks the walk (pos->next is
 *      reset): use a 'safe' variant that saves next first (list_for_each_safe).
 * 3. Names starting with __ are reserved for the implementation in standard C:
 *      Fine in the kernel; in application code call it list_add_between().
 * 4. Not thread safe: protect each list with a lock (or the scheduler lock).
 */
#include <stdio.h>
#include <stddef.h>

struct list_head
{
    struct list_head *next;
    struct list_head *prev;
};

#define LIST_HEAD_INIT(name) { &(name), &(name) }      /* empty list: points to itself */
#define container_of(ptr, type, member) ((type *)((char *)(ptr) - offsetof(type, member)))
#define list_entry(ptr, type, member) container_of(ptr, type, member)
#define list_for_each(pos, head) for (pos = (head)->next; pos != (head); pos = pos->next)

/* insert n between two neighbours */
static void __list_add(struct list_head *n, struct list_head *prev, struct list_head *next)
{
    next->prev = n;
    n->next = next;
    n->prev = prev;
    prev->next = n;
}

/* front */
static void list_add(struct list_head *n, struct list_head *h)
{
    __list_add(n, h, h->next);              /* right after the sentinel */
}

/* back */
static void list_add_tail(struct list_head *n, struct list_head *h)
{
    __list_add(n, h->prev, h);              /* right before the sentinel */
}

static void list_del(struct list_head *e)
{
    e->prev->next = e->next;                /* neighbours skip e */
    e->next->prev = e->prev;
    e->next = e->prev = e;                  /* leave e as an empty, safe node */
}

static int list_empty(const struct list_head *h)
{
    return h->next == h;
}

typedef struct
{
    int id;
    int priority;
    struct list_head ready;                 /* node for the ready list */
    struct list_head all;                   /* node for the "all tasks" list */
} task_t;

int main(void)
{
    struct list_head ready_q = LIST_HEAD_INIT(ready_q);
    struct list_head all_q = LIST_HEAD_INIT(all_q);
    task_t t[4] = {{1, 5, {0}, {0}}, {2, 3, {0}, {0}}, {3, 7, {0}, {0}}, {4, 1, {0}, {0}}};
    struct list_head *pos;
    int i;

    for (i = 0; i < 4; i++)
    {
        list_add_tail(&t[i].all, &all_q);   /* every task is on all_q */
        if (i != 2)                         /* task 3 is blocked */
        {
            list_add_tail(&t[i].ready, &ready_q);
        }
    }
    list_add(&t[2].ready, &ready_q);        /* now unblocked -> front */

    printf("all tasks  :");
    list_for_each(pos, &all_q)
    {
        printf(" T%d", list_entry(pos, task_t, all)->id);   /* node -> task */
    }
    printf("\nready queue:");
    list_for_each(pos, &ready_q)
    {
        task_t *tk = list_entry(pos, task_t, ready);
        printf(" T%d(p%d)", tk->id, tk->priority);
    }
    list_del(&t[0].ready);                  /* T1 leaves ready_q but stays on all_q */
    printf("\nafter T1 blocks:");
    list_for_each(pos, &ready_q)
    {
        printf(" T%d", list_entry(pos, task_t, ready)->id);
    }
    printf("\nempty? %d\n", list_empty(&ready_q));
    return 0;
}
