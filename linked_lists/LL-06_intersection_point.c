/*
 * LL-06: Find where two lists intersect (Y-shaped lists share a tail)
 *
 * INTERVIEW QUESTION
 *   "Two singly linked lists merge at some node and share every node after it
 *    (a Y shape). Find the first shared node in O(n + m) time and O(1) memory,
 *    or return NULL if they never meet."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   After the merge point both lists are the SAME nodes, so both tails are the
 *   same length. Any difference in length is before the merge point.
 *    1) length difference: advance the longer by |la - lb|, then walk together
 *       until the two pointers are equal
 *    2) two-pointer switch: when a pointer hits the end, jump to the OTHER head;
 *       both travel la + lb steps and meet at the intersection (or both NULL).
 *       (a's private part + shared + b's private part = b's private + shared + a's private)
 *   Intersection is by node ADDRESS, not value - two different nodes may hold 8.
 */

/**
 * Limitations and how they are worked around
 * 1. Lists with a loop break both methods (len() never ends):
 *      Check for loops first (Floyd, PTR-09).
 * 2. Freeing Y-shaped lists:
 *      Freeing both lists frees the shared tail twice. Free one list fully, and
 *      the other only up to the intersection (the demo doesn't free at all).
 * 3. mk() doesn't check malloc (demo code).
 * 4. Alternative with O(n) memory: put every node address of list a in a hash
 *      set and look up b's nodes - simpler, but uses memory.
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct node
{
    int val;
    struct node *next;
} node_t;

/* new node v -> next */
static node_t *mk(int v, node_t *next)
{
    node_t *n = malloc(sizeof *n);

    n->val = v;
    n->next = next;
    return n;
}

static int len(const node_t *h)
{
    int n = 0;

    for (; h; h = h->next)
    {
        n++;
    }
    return n;
}

node_t *intersect_len(node_t *a, node_t *b)
{
    int la = len(a);
    int lb = len(b);

    while (la > lb)                         /* skip the extra nodes of the longer list */
    {
        a = a->next;
        la--;
    }
    while (lb > la)
    {
        b = b->next;
        lb--;
    }
    while (a != b)                          /* now equally far from the end: walk together */
    {
        a = a->next;
        b = b->next;
    }
    return a;                               /* shared node, or NULL */
}

node_t *intersect_switch(node_t *a, node_t *b)
{
    node_t *p = a;
    node_t *q = b;

    while (p != q)
    {
        p = p ? p->next : b;                /* at the end of a, continue on b */
        q = q ? q->next : a;                /* at the end of b, continue on a */
    }
    return p;
}

int main(void)
{
    node_t *common = mk(8, mk(9, mk(10, NULL)));
    node_t *a = mk(1, mk(2, mk(3, common)));    /* 1 2 3 8 9 10 */
    node_t *b = mk(6, common);                  /* 6 8 9 10     */
    node_t *c = mk(5, mk(4, NULL));             /* separate     */
    node_t *r;

    r = intersect_len(a, b);
    printf("length method : %d\n", r ? r->val : -1);
    r = intersect_switch(a, b);
    printf("switch method : %d\n", r ? r->val : -1);
    r = intersect_switch(a, c);
    printf("no intersection -> %s\n", r ? "FAIL" : "NULL (PASS)");
    /* (nodes intentionally not freed - shared tail makes freeing need care) */
    return 0;
}
