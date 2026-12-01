/*
 * LL-09: Circular linked list
 *
 * INTERVIEW QUESTION
 *   "Implement a circular singly linked list that supports O(1) insert at both the
 *    front and the back, and delete by value. Then solve the Josephus problem:
 *    n people stand in a circle and every k-th one is eliminated - who survives?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   The last node points back to the first, so there is no NULL end.
 *    - keep a TAIL pointer: tail->next is the head, so insert at both ends is O(1)
 *      insert_front: link the new node right after tail
 *      append      : do the same, then call the new node the tail
 *    - traversal must stop when you get back to the start (do-while)
 *      a plain while loop would stop immediately or never
 *    - Josephus problem: every k-th person is eliminated, who survives?
 *      walk k-1 steps, unlink the next node, repeat until one node points at itself
 *   Used for: round-robin task scheduling, circular playlists.
 */

/**
 * Limitations and how they are worked around
 * 1. insert_front doesn't check malloc for NULL (it would crash on n->val):
 *      Check and return the unchanged tail on failure.
 * 2. Any bug that loses the "back to start" check loops forever:
 *      Always use the do/while pattern, or count nodes.
 * 3. Josephus by simulation is O(n*k):
 *      The closed-form recurrence J(n) = (J(n-1) + k) % n gives the answer in O(n)
 *      without a list.
 * 4. delete_value removes only the first match.
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct node
{
    int val;
    struct node *next;
} node_t;

/* returns tail */
node_t *insert_front(node_t *tail, int v)
{
    node_t *n = malloc(sizeof *n);

    n->val = v;
    if (!tail)                              /* first node points at itself */
    {
        n->next = n;
        return n;
    }
    n->next = tail->next;                   /* n -> old head */
    tail->next = n;                         /* tail -> n: n is the new head */
    return tail;
}

/* insert at back, O(1) */
node_t *append(node_t *tail, int v)
{
    tail = insert_front(tail, v);           /* new node sits right after tail... */
    return tail->next;                      /* ...so just make it the new tail */
}

node_t *delete_value(node_t *tail, int v)
{
    node_t *prev = tail;                    /* node before cur */
    node_t *cur;

    if (!tail)
    {
        return NULL;
    }
    do
    {
        cur = prev->next;
        if (cur->val == v)
        {
            if (cur == prev)                /* only node */
            {
                free(cur);
                return NULL;
            }
            prev->next = cur->next;
            if (cur == tail)                /* deleted the tail: prev takes over */
            {
                tail = prev;
            }
            free(cur);
            return tail;
        }
        prev = cur;
    } while (prev != tail);                 /* one full lap */
    return tail;
}

static void print(const char *s, const node_t *tail)
{
    const node_t *p;

    printf("%-14s:", s);
    if (!tail)
    {
        printf(" (empty)\n");
        return;
    }
    p = tail->next;                         /* start at the head */
    do
    {
        printf(" %d", p->val);
        p = p->next;
    } while (p != tail->next);              /* stop when we are back at the head */
    printf("\n");
}

int josephus(int n, int k)
{
    node_t *tail = NULL;
    node_t *prev;
    int i;
    int survivor;

    for (i = 1; i <= n; i++)                /* circle of people 1..n */
    {
        tail = append(tail, i);
    }
    prev = tail;
    while (prev->next != prev)              /* more than one left */
    {
        node_t *dead;

        for (i = 1; i < k; i++)             /* count k-1 people */
        {
            prev = prev->next;
        }
        dead = prev->next;                  /* the k-th is eliminated */
        prev->next = dead->next;
        free(dead);
    }
    survivor = prev->val;
    free(prev);
    return survivor;
}

int main(void)
{
    node_t *t = NULL;

    t = append(t, 1);
    t = append(t, 2);
    t = append(t, 3);
    t = insert_front(t, 0);
    print("0 | 1 2 3", t);
    t = delete_value(t, 0);
    print("delete head 0", t);
    t = delete_value(t, 3);
    print("delete tail 3", t);
    t = delete_value(t, 1);
    t = delete_value(t, 2);
    print("delete all", t);
    printf("josephus(7, 3) survivor = %d (expect 4)\n", josephus(7, 3));
    printf("josephus(5, 2) survivor = %d (expect 3)\n", josephus(5, 2));
    return 0;
}
