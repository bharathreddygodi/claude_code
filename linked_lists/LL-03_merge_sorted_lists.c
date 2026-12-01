/*
 * LL-03: Merge two sorted lists (in place, no new nodes)
 *
 * INTERVIEW QUESTION
 *   "Merge two sorted linked lists into one sorted list by relinking the existing
 *    nodes (no new allocations). Then merge K sorted lists. What is the complexity
 *    of each?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Merging is the heart of merge sort (LL-04) and of combining sorted streams
 *   (e.g. timer lists or log sources).
 *   Dummy-head trick removes the special case for the first node. O(n+m), O(1).
 *     A local 'dummy' node acts as the head of the result; 't' is its tail. Always
 *     link the smaller front node, and at the end attach whatever list is left.
 *   Also: merge K sorted lists by repeated pairwise merging (O(N log K)).
 *     Like a tournament: merge 0+1, 2+3, ... then 0+2, ... until one list remains.
 *     Each node takes part in log2(K) merges.
 */

/**
 * Limitations and how they are worked around
 * 1. merge_k overwrites the caller's lists[] array:
 *      Only lists[0] is meaningful afterwards.
 * 2. Alternative for K lists: a min-heap of the K heads, also O(N log K), better
 *      when lists arrive as streams.
 * 3. from_array() doesn't check malloc (demo code).
 * 4. Stability: '<=' takes from list a on ties, so equal values keep their order -
 *      needed for merge sort to be stable.
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct node
{
    int val;
    struct node *next;
} node_t;

static node_t *from_array(const int *a, int n)
{
    node_t *h = NULL;
    node_t **t = &h;
    int i;

    for (i = 0; i < n; i++)
    {
        *t = malloc(sizeof **t);
        (*t)->val = a[i];
        (*t)->next = NULL;
        t = &(*t)->next;
    }
    return h;
}

static void print(const char *s, const node_t *h)
{
    printf("%-10s:", s);
    for (; h; h = h->next)
    {
        printf(" %d", h->val);
    }
    printf("\n");
}

static void free_list(node_t *h)
{
    while (h)
    {
        node_t *n = h->next;
        free(h);
        h = n;
    }
}

node_t *merge(node_t *a, node_t *b)
{
    node_t dummy = {0, NULL};               /* fake head: result starts at dummy.next */
    node_t *t = &dummy;                     /* tail of the result */

    while (a && b)
    {
        if (a->val <= b->val)               /* <= keeps it stable */
        {
            t->next = a;
            a = a->next;
        }
        else
        {
            t->next = b;
            b = b->next;
        }
        t = t->next;
    }
    t->next = a ? a : b;                    /* append the leftover list */
    return dummy.next;
}

node_t *merge_k(node_t **lists, int k)
{
    int step;
    int i;

    if (k == 0)
    {
        return NULL;
    }
    for (step = 1; step < k; step *= 2)     /* 1, 2, 4, ... : rounds of the tournament */
    {
        for (i = 0; i + step < k; i += 2 * step)
        {
            lists[i] = merge(lists[i], lists[i + step]);
        }
    }
    return lists[0];
}

int main(void)
{
    int a[] = {1, 4, 7, 10};
    int b[] = {2, 3, 8};
    int c[] = {0, 5, 6, 11, 12};
    node_t *m = merge(from_array(a, 4), from_array(b, 3));

    print("merge 2", m);
    free_list(m);

    node_t *ls[3] = {from_array(a, 4), from_array(b, 3), from_array(c, 5)};
    m = merge_k(ls, 3);
    print("merge k=3", m);
    free_list(m);
    print("merge NULL", merge(NULL, NULL));
    return 0;
}
