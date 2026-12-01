/*
 * LL-05: Remove duplicates
 *
 * INTERVIEW QUESTION
 *   "Remove duplicate values from a linked list, keeping the first occurrence:
 *    (1) when the list is sorted, (2) when it is unsorted and you may not use
 *    extra memory, (3) when it is unsorted and you may use extra memory. Also
 *    remove ALL nodes with a given value."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Tests whether you pick the algorithm from the constraints:
 *    - sorted list: compare with next, O(n) - duplicates are always neighbours
 *    - unsorted list, no extra memory: runner technique, O(n^2)
 *      for each node, a second pointer scans the rest and unlinks equal values
 *    - unsorted list with a hash/bitmap of seen values, O(n) (small value range here)
 *    - remove all nodes with a given value: the node** walk (no head special case)
 *   When deleting, keep a pointer to the node BEFORE the one being removed, and
 *   don't advance it after a removal (the new next may also need removing).
 */

/**
 * Limitations and how they are worked around
 * 1. dedup_unsorted_seen assumes values 0..255:
 *      h->val & 0xFF makes 256 and 0 collide (and negatives map oddly) - use a real
 *      hash set for arbitrary ints.
 * 2. dedup_unsorted_seen dereferences prev when a duplicate is found:
 *      Safe because the first node is never a duplicate, so prev is set by then.
 * 3. O(n^2) runner is slow for long lists:
 *      If memory is tight but time matters, sort first (LL-04) then dedup in O(n).
 * 4. from_array() doesn't check malloc (demo code).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    printf("%-20s:", s);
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

void dedup_sorted(node_t *h)
{
    while (h && h->next)
    {
        if (h->val == h->next->val)         /* neighbour is a duplicate: unlink it */
        {
            node_t *d = h->next;
            h->next = d->next;
            free(d);                        /* stay on h: the new next may match too */
        }
        else
        {
            h = h->next;
        }
    }
}

void dedup_unsorted_runner(node_t *h)
{
    for (; h; h = h->next)                  /* for each value... */
    {
        node_t *r = h;                      /* ...the runner scans the rest */

        while (r->next)
        {
            if (r->next->val == h->val)     /* later copy: unlink it */
            {
                node_t *d = r->next;
                r->next = d->next;
                free(d);
            }
            else
            {
                r = r->next;
            }
        }
    }
}

/* values assumed 0..255 */
void dedup_unsorted_seen(node_t *h)
{
    unsigned char seen[256];
    node_t *prev = NULL;                    /* last node we kept */

    memset(seen, 0, sizeof seen);
    while (h)
    {
        if (seen[h->val & 0xFF])            /* seen before: unlink */
        {
            prev->next = h->next;
            free(h);
            h = prev->next;
        }
        else                                /* first time: remember and keep */
        {
            seen[h->val & 0xFF] = 1;
            prev = h;
            h = h->next;
        }
    }
}

void remove_all(node_t **pp, int v)
{
    while (*pp)
    {
        if ((*pp)->val == v)                /* rewrite the link to skip the node */
        {
            node_t *d = *pp;
            *pp = d->next;
            free(d);
        }
        else
        {
            pp = &(*pp)->next;
        }
    }
}

int main(void)
{
    int s[] = {1, 1, 2, 3, 3, 3, 4, 5, 5};
    int u[] = {4, 2, 4, 1, 2, 7, 1, 4};
    node_t *h;

    h = from_array(s, 9);
    dedup_sorted(h);
    print("sorted dedup", h);
    free_list(h);

    h = from_array(u, 8);
    dedup_unsorted_runner(h);
    print("unsorted (runner)", h);
    free_list(h);

    h = from_array(u, 8);
    dedup_unsorted_seen(h);
    print("unsorted (seen[])", h);
    free_list(h);

    h = from_array(u, 8);
    remove_all(&h, 4);
    print("remove all 4s", h);
    free_list(h);
    return 0;
}
