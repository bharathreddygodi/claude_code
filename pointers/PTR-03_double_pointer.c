/*
 * PTR-03: Pointer to pointer
 *
 * INTERVIEW QUESTION
 *   "Why doesn't  void alloc(int *p) { p = malloc(...); }  give the caller any
 *    memory? Fix it. Then write push() and remove() for a singly linked list so
 *    that removing the HEAD node needs no special case."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   C passes everything by value - including pointers. A function gets a COPY of
 *   the caller's pointer, so assigning to it changes only the copy.
 *    - a function that must CHANGE the caller's pointer needs T** (C is pass-by-value)
 *    - linked list insert/delete at head with node**  (no special case for head!)
 *      Keep a pointer to the LINK that points at the current node (first that is
 *      'head' itself, later some node's 'next'). Removing = rewrite that link.
 *    - char **argv / array of strings
 */

/**
 * Limitations and how they are worked around
 * 1. alloc_wrong() leaks:
 *      The malloc'd block is lost when the function returns - shown on purpose.
 * 2. push() silently does nothing if malloc fails:
 *      Return an error code so the caller knows the value wasn't added.
 * 3. remove_val() removes only the FIRST matching node:
 *      Loop again (without advancing pp after a removal) to remove all matches.
 * 4. The '**' style is harder to read for beginners:
 *      Comment it, or use a dummy head node, which gives the same "no special
 *      case" benefit.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* leaks; caller sees nothing */
void alloc_wrong(int *p)
{
    p = malloc(sizeof *p);                  /* changes only the local copy */
    (void)p;
}

int alloc_right(int **pp)
{
    *pp = malloc(sizeof **pp);              /* writes into the CALLER's pointer */
    if (!*pp)
    {
        return -1;
    }
    **pp = 99;
    return 0;
}

typedef struct node
{
    int val;
    struct node *next;
} node_t;

void push(node_t **head, int v)
{
    node_t *n = malloc(sizeof *n);

    if (!n)
    {
        return;
    }
    n->val = v;
    n->next = *head;                        /* new node points at the old head */
    *head = n;                              /* caller's head now points at the new node */
}

/* Linus Torvalds' "good taste" delete: walk a pointer-to-the-link */
void remove_val(node_t **head, int v)
{
    node_t **pp = head;                     /* the link that points at the current node */

    while (*pp && (*pp)->val != v)
    {
        pp = &(*pp)->next;                  /* move to the next link */
    }
    if (*pp)                                /* found: bypass it by rewriting the link */
    {
        node_t *dead = *pp;
        *pp = dead->next;
        free(dead);
    }
}

static void print_list(const node_t *n)
{
    for (; n; n = n->next)
    {
        printf("%d -> ", n->val);
    }
    printf("NULL\n");
}

int main(void)
{
    int *p = NULL;
    node_t *head = NULL;
    const char *names[] = {"uart", "spi", "i2c", NULL};    /* NULL-terminated like argv */
    const char **it;

    alloc_wrong(p);
    printf("after alloc_wrong p=%p (still NULL)\n", (void *)p);
    alloc_right(&p);
    printf("after alloc_right *p=%d\n", *p);
    free(p);

    push(&head, 3);
    push(&head, 2);
    push(&head, 1);
    print_list(head);
    remove_val(&head, 1);                   /* head removal - no special case */
    remove_val(&head, 3);
    print_list(head);
    remove_val(&head, 2);

    for (it = names; *it; it++)             /* walk the array of strings */
    {
        printf("%s ", *it);
    }
    printf("\n");
    return 0;
}
