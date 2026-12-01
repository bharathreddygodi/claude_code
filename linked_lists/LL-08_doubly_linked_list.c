/*
 * LL-08: Doubly linked list - insert front/back/after, delete node in O(1), reverse
 *
 * INTERVIEW QUESTION
 *   "Implement a doubly linked list with head and tail pointers: push_front,
 *    push_back, insert_after(node), remove(node) in O(1), and reverse. Why can a
 *    doubly linked list delete a given node in O(1) when a singly linked one can't?
 *    What does it cost?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   With head AND tail pointers, push/pop at both ends are O(1) (used as a deque).
 *   Delete given a node pointer is O(1) - the big advantage over singly linked:
 *   the node knows its predecessor, so nothing has to be searched.
 *   Cost: extra pointer per node, more links to keep consistent.
 *   Every operation updates up to four links; the edge cases are the ends:
 *     no prev -> the node was the head, so update l->head
 *     no next -> the node was the tail, so update l->tail
 *   reverse: swap prev and next in every node, then swap head and tail.
 *   Used for LRU caches (LL-12), RTOS ready lists, undo history.
 */

/**
 * Limitations and how they are worked around
 * 1. remove_node trusts that n belongs to l:
 *      Removing a node from the wrong list corrupts both. Debug builds can store
 *      an owner pointer in each node.
 * 2. Edge cases everywhere (head/tail NULL checks):
 *      A circular list with a sentinel node (LL-11) removes them all.
 * 3. push_* ignore calloc failure silently: return an error in real code.
 * 4. Two pointers per node (8-16 bytes) - significant for tiny payloads on an MCU.
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct dnode
{
    int val;
    struct dnode *prev;
    struct dnode *next;
} dnode_t;

typedef struct
{
    dnode_t *head;
    dnode_t *tail;
    int size;
} dlist_t;

/* zeroed node: prev = next = NULL */
static dnode_t *mk(int v)
{
    dnode_t *n = calloc(1, sizeof *n);

    if (n)
    {
        n->val = v;
    }
    return n;
}

void push_front(dlist_t *l, int v)
{
    dnode_t *n = mk(v);

    if (!n)
    {
        return;
    }
    n->next = l->head;
    if (l->head)                            /* old head points back to n */
    {
        l->head->prev = n;
    }
    else                                    /* list was empty: n is also the tail */
    {
        l->tail = n;
    }
    l->head = n;
    l->size++;
}

void push_back(dlist_t *l, int v)
{
    dnode_t *n = mk(v);

    if (!n)
    {
        return;
    }
    n->prev = l->tail;
    if (l->tail)
    {
        l->tail->next = n;
    }
    else                                    /* list was empty: n is also the head */
    {
        l->head = n;
    }
    l->tail = n;
    l->size++;
}

void insert_after(dlist_t *l, dnode_t *at, int v)
{
    dnode_t *n;

    if (at == l->tail)                      /* after the tail = push_back */
    {
        push_back(l, v);
        return;
    }
    n = mk(v);
    if (!n)
    {
        return;
    }
    n->prev = at;                           /* at <-> n <-> at->next */
    n->next = at->next;
    at->next->prev = n;
    at->next = n;
    l->size++;
}

/* O(1) */
void remove_node(dlist_t *l, dnode_t *n)
{
    if (n->prev)                            /* left neighbour skips n */
    {
        n->prev->next = n->next;
    }
    else                                    /* n was the head */
    {
        l->head = n->next;
    }
    if (n->next)                            /* right neighbour skips n */
    {
        n->next->prev = n->prev;
    }
    else                                    /* n was the tail */
    {
        l->tail = n->prev;
    }
    free(n);
    l->size--;
}

void reverse(dlist_t *l)
{
    dnode_t *cur = l->head;
    dnode_t *tmp;

    while (cur)                             /* swap prev/next of every node */
    {
        tmp = cur->prev;
        cur->prev = cur->next;
        cur->next = tmp;
        cur = cur->prev;                    /* old next is now in prev */
    }
    tmp = l->head;
    l->head = l->tail;
    l->tail = tmp;
}

/* print forwards and backwards: proves both directions are linked correctly */
static void print(const char *s, const dlist_t *l)
{
    const dnode_t *n;

    printf("%-18s fwd:", s);
    for (n = l->head; n; n = n->next)
    {
        printf(" %d", n->val);
    }
    printf("  bwd:");
    for (n = l->tail; n; n = n->prev)
    {
        printf(" %d", n->val);
    }
    printf("  size=%d\n", l->size);
}

int main(void)
{
    dlist_t l = {NULL, NULL, 0};

    push_back(&l, 2);
    push_back(&l, 3);
    push_front(&l, 1);
    print("push 1,2,3", &l);
    insert_after(&l, l.head, 9);
    print("insert 9 after 1", &l);
    remove_node(&l, l.head->next);
    print("remove 9 (O(1))", &l);
    remove_node(&l, l.tail);
    print("remove tail", &l);
    push_back(&l, 4);
    push_back(&l, 5);
    reverse(&l);
    print("reverse", &l);
    while (l.head)
    {
        remove_node(&l, l.head);
    }
    print("empty", &l);
    return 0;
}
