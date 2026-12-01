/*
 * LL-07: Is a linked list a palindrome? O(n) time, O(1) space
 *
 * INTERVIEW QUESTION
 *   "Check whether a singly linked list reads the same forwards and backwards
 *    (1 2 3 2 1) in O(n) time and O(1) extra memory. The caller's list must be
 *    unchanged afterwards."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   With an array you'd compare from both ends - but a singly linked list can't
 *   walk backwards. So reverse the second half to make it walkable from the end.
 *    1) find middle (slow/fast)  2) reverse second half  3) compare  4) restore list.
 *       1 2 3 2 1  ->  first half 1 2 (3), second half reversed 1 2  -> compare
 *   For an odd length the middle node is left in the first half and never compared
 *   (it matches itself).
 *   Restoring is a nice touch interviewers like - don't leave input modified.
 */

/**
 * Limitations and how they are worked around
 * 1. The list is temporarily modified:
 *      Not safe if another task reads the list at the same time - lock it, or use
 *      the O(n)-memory method (push values on a stack, then compare).
 * 2. Early exit on mismatch still restores the list (the 'break' keeps it simple).
 * 3. from_array() doesn't check malloc (demo code).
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

static void free_list(node_t *h)
{
    while (h)
    {
        node_t *n = h->next;
        free(h);
        h = n;
    }
}

static void print(const node_t *h)
{
    for (; h; h = h->next)
    {
        printf("%d ", h->val);
    }
}

static node_t *reverse(node_t *h)
{
    node_t *p = NULL;

    while (h)
    {
        node_t *n = h->next;
        h->next = p;
        p = h;
        h = n;
    }
    return p;
}

int is_palindrome(node_t *h)
{
    node_t *slow = h;
    node_t *fast = h;
    node_t *second;                         /* head of the reversed second half */
    node_t *p;
    node_t *q;
    int ok = 1;

    if (!h || !h->next)                     /* 0 or 1 node */
    {
        return 1;
    }
    while (fast->next && fast->next->next)  /* slow stops at the end of the first half */
    {
        slow = slow->next;
        fast = fast->next->next;
    }
    second = reverse(slow->next);
    for (p = h, q = second; q; p = p->next, q = q->next)   /* compare halves */
    {
        if (p->val != q->val)
        {
            ok = 0;
            break;
        }
    }
    slow->next = reverse(second);           /* restore original list */
    return ok;
}

int main(void)
{
    int t1[] = {1, 2, 3, 2, 1};
    int t2[] = {1, 2, 2, 1};
    int t3[] = {1, 2, 3};
    int t4[] = {7};
    const int *tests[] = {t1, t2, t3, t4};
    int sizes[] = {5, 4, 3, 1};
    int i;

    for (i = 0; i < 4; i++)
    {
        node_t *h = from_array(tests[i], sizes[i]);
        int r = is_palindrome(h);
        print(h);                           /* printed after the check: proves it was restored */
        printf("-> %s (list restored)\n", r ? "palindrome" : "not palindrome");
        free_list(h);
    }
    return 0;
}
