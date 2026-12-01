/*
 * LL-02: Reverse a linked list - iterative, recursive, in groups of K, between m..n
 *
 * INTERVIEW QUESTION
 *   "Reverse a singly linked list (1) iteratively, (2) recursively, (3) in groups
 *    of K nodes (1-8 with K=3 -> 3 2 1 6 5 4 7 8), and (4) only between positions
 *    m and n (1-7, m=2, n=5 -> 1 5 4 3 2 6 7). All in place."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Reversal is the most common list question and the base for many others
 *   (palindrome check, adding numbers in forward order, K-group problems).
 *   Iterative is O(n)/O(1) - the expected answer. Recursive is O(n) stack (risky on MCUs).
 *    - iterative: prev/cur/next - save next, point cur back at prev, step forward
 *    - recursive: reverse the rest, then make the node after h point back to h
 *    - K-group: first check that K nodes exist (leftovers stay as they are),
 *      reverse those K, then the old first node (now the group's tail) links to
 *      the result of reversing the remainder
 *    - between m..n: a dummy node before the head removes the "m == 1" special
 *      case; then repeatedly move the node after 'cur' to the front of the sublist
 */

/**
 * Limitations and how they are worked around
 * 1. rev_rec and rev_k_group recurse once per node / per group:
 *      Long lists can overflow a small stack - write them iteratively for firmware.
 * 2. rev_between assumes 1 <= m <= n <= length:
 *      Out-of-range positions dereference NULL; validate first.
 * 3. build() doesn't check malloc for NULL (demo code only).
 * 4. rev_k_group counts K nodes before reversing every group:
 *      Each node is visited twice - still O(n), but worth saying.
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct node
{
    int val;
    struct node *next;
} node_t;

/* list 1 -> 2 -> ... -> n */
static node_t *build(int n)
{
    node_t *h = NULL;
    node_t **t = &h;                        /* link where the next node goes */
    int i;

    for (i = 1; i <= n; i++)
    {
        *t = malloc(sizeof **t);
        (*t)->val = i;
        (*t)->next = NULL;
        t = &(*t)->next;
    }
    return h;
}

static void print(const char *s, const node_t *h)
{
    printf("%-16s:", s);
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

node_t *rev_iter(node_t *h)
{
    node_t *prev = NULL;                    /* already-reversed part */

    while (h)
    {
        node_t *nx = h->next;               /* save the rest */
        h->next = prev;                     /* turn this node around */
        prev = h;
        h = nx;
    }
    return prev;
}

node_t *rev_rec(node_t *h)
{
    node_t *rest;

    if (!h || !h->next)                     /* 0 or 1 node: already reversed */
    {
        return h;
    }
    rest = rev_rec(h->next);                /* reverse everything after h */
    h->next->next = h;                      /* the node after h now points back to h */
    h->next = NULL;
    return rest;                            /* new head = old tail */
}

/* leftover < k nodes stay as they are */
node_t *rev_k_group(node_t *h, int k)
{
    node_t *cur = h;
    node_t *prev = NULL;
    node_t *nx = NULL;
    int i;

    for (i = 0; i < k; i++)                 /* are there k nodes left? */
    {
        if (!cur)
        {
            return h;
        }
        cur = cur->next;
    }
    cur = h;
    for (i = 0; i < k; i++)                 /* reverse exactly k nodes */
    {
        nx = cur->next;
        cur->next = prev;
        prev = cur;
        cur = nx;
    }
    h->next = rev_k_group(cur, k);          /* h is now the tail of this group */
    return prev;
}

/* 1-based positions */
node_t *rev_between(node_t *h, int m, int n)
{
    node_t dummy = {0, h};                  /* sentinel before the real head */
    node_t *pre = &dummy;                   /* node just before position m */
    node_t *cur;
    int i;

    for (i = 1; i < m; i++)
    {
        pre = pre->next;
    }
    cur = pre->next;                        /* first node of the sublist (ends up last) */
    for (i = 0; i < n - m; i++)             /* move cur->next to front of the sublist */
    {
        node_t *mv = cur->next;
        cur->next = mv->next;
        mv->next = pre->next;
        pre->next = mv;
    }
    return dummy.next;
}

int main(void)
{
    node_t *h = build(8);

    print("original", h);
    h = rev_iter(h);
    print("iterative", h);
    h = rev_rec(h);
    print("recursive (back)", h);
    h = rev_k_group(h, 3);
    print("k-group k=3", h);
    free_list(h);
    h = rev_between(build(7), 2, 5);
    print("between 2..5", h);
    free_list(h);
    return 0;
}
