/*
 * PTR-09: Linked-list pointer manipulation (asked in almost every C interview)
 *
 * INTERVIEW QUESTION
 *   "Given the head of a singly linked list: (1) reverse it in place,
 *    (2) return its middle node in one pass, (3) return the N-th node from the
 *    end in one pass, and (4) detect whether it has a loop and, if so, return the
 *    node where the loop starts - all with O(1) extra memory."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   These four are the classic tests of careful pointer handling:
 *    - reverse a list iteratively (prev/curr/next):
 *        save next BEFORE breaking the link, point curr back at prev, step forward
 *    - find the middle (slow/fast pointers):
 *        fast moves 2, slow moves 1; when fast hits the end, slow is in the middle
 *    - detect a loop and find its start (Floyd's tortoise & hare):
 *        if there is a loop, fast catches slow inside it. Then restart slow at
 *        head and move both one step at a time - they meet at the loop start
 *        (the distance head->start equals meeting point->start, mod loop length).
 *    - Nth node from the end (two pointers N apart):
 *        move 'lead' N steps first; when lead reaches the end, 'trail' is N from it
 */

/**
 * Limitations and how they are worked around
 * 1. build() doesn't check malloc for NULL:
 *      Real code must, and free what was built so far.
 * 2. nth_from_end(h, 0) returns NULL (one past the end), and n > length returns NULL:
 *      Define and document what N means (1-based here).
 * 3. Recursive versions (reverse, print) are shorter but use O(n) stack:
 *      Avoid recursion on long lists on a small MCU stack.
 * 4. Loops must be broken before freeing (main does it), or free_list never ends.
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
    node_t *head = NULL;
    node_t **tail = &head;                  /* the link where the next node goes */
    int i;

    for (i = 1; i <= n; i++)
    {
        *tail = malloc(sizeof **tail);
        (*tail)->val = i;
        (*tail)->next = NULL;
        tail = &(*tail)->next;
    }
    return head;
}

static void print(const node_t *n)
{
    for (; n; n = n->next)
    {
        printf("%d ", n->val);
    }
    printf("\n");
}

node_t *reverse(node_t *head)
{
    node_t *prev = NULL;                    /* already-reversed part */

    while (head)
    {
        node_t *next = head->next;          /* remember the rest before cutting */
        head->next = prev;                  /* point this node backwards */
        prev = head;
        head = next;
    }
    return prev;                            /* old tail = new head */
}

node_t *middle(node_t *h)
{
    node_t *slow = h;
    node_t *fast = h;

    while (fast && fast->next)              /* fast moves 2, slow moves 1 */
    {
        slow = slow->next;
        fast = fast->next->next;
    }
    return slow;
}

/* NULL if no loop */
node_t *loop_start(node_t *h)
{
    node_t *slow = h;
    node_t *fast = h;

    while (fast && fast->next)
    {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast)                   /* met inside loop; restart one from head */
        {
            slow = h;
            while (slow != fast)            /* both 1 step: they meet at the loop start */
            {
                slow = slow->next;
                fast = fast->next;
            }
            return slow;
        }
    }
    return NULL;                            /* fast reached the end: no loop */
}

node_t *nth_from_end(node_t *h, int n)
{
    node_t *lead = h;
    node_t *trail = h;

    while (n-- > 0)                         /* give lead an N-node head start */
    {
        if (!lead)                          /* list shorter than N */
        {
            return NULL;
        }
        lead = lead->next;
    }
    while (lead)                            /* move both until lead falls off */
    {
        lead = lead->next;
        trail = trail->next;
    }
    return trail;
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

int main(void)
{
    node_t *h = build(7);
    node_t *t;
    node_t *start;

    printf("list      : ");
    print(h);
    printf("middle    : %d\n", middle(h)->val);
    printf("2nd from end: %d\n", nth_from_end(h, 2)->val);
    h = reverse(h);
    printf("reversed  : ");
    print(h);
    printf("loop?     : %s\n", loop_start(h) ? "yes" : "no");

    for (t = h; t->next; t = t->next)       /* find the tail */
    {
    }
    t->next = h->next->next;                /* tail -> 3rd node (value 5) makes a loop */
    start = loop_start(h);
    printf("loop start: %d (expect 5)\n", start ? start->val : -1);
    t->next = NULL;                         /* break loop before freeing */
    free_list(h);
    return 0;
}
