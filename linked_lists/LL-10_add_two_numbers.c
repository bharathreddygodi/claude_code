/*
 * LL-10: Add two numbers stored as linked lists (digits in reverse order)
 *
 * INTERVIEW QUESTION
 *   "Two non-negative integers are stored as linked lists, one digit per node,
 *    least significant digit first: (2 -> 4 -> 3) is 342. Return their sum as a
 *    list in the same format. The lists may have different lengths. Follow-up:
 *    what if the digits are stored most significant first?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Schoolbook addition on a structure with no fixed size - the same idea as
 *   big-number arithmetic for crypto or counters wider than 64 bits.
 *     (2 -> 4 -> 3) + (5 -> 6 -> 4) = 7 -> 0 -> 8     i.e. 342 + 465 = 807
 *   Reverse order is convenient: the lists start at the ones digit, where
 *   addition starts. Each step: sum = carry + digit_a + digit_b,
 *   output sum % 10, carry = sum / 10.
 *   Handle different lengths and the final carry (loop while a OR b OR carry).
 *   Follow-up: digits in forward order -> reverse both, add, reverse result (shown).
 */

/**
 * Limitations and how they are worked around
 * 1. add_lists doesn't check malloc:
 *      On failure, free the partial result and return NULL.
 * 2. Forward-order follow-up without modifying the inputs:
 *      Push digits onto two stacks instead of reversing the lists.
 * 3. One decimal digit per node wastes memory:
 *      Real big-number libraries store base 2^32 "digits" in arrays.
 * 4. from_digits() doesn't validate that the input is all digits.
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct node
{
    int val;
    struct node *next;
} node_t;

/* "342" -> 2 -> 4 -> 3 (reverse order) */
static node_t *from_digits(const char *s)
{
    node_t *h = NULL;

    for (; *s; s++)                         /* push each digit at the front */
    {
        node_t *n = malloc(sizeof *n);
        n->val = *s - '0';
        n->next = h;
        h = n;
    }
    return h;
}

static void print(const char *tag, const node_t *h)
{
    printf("%-10s:", tag);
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

node_t *add_lists(const node_t *a, const node_t *b)
{
    node_t dummy = {0, NULL};               /* result starts at dummy.next */
    node_t *t = &dummy;                     /* tail of the result */
    int carry = 0;

    while (a || b || carry)                 /* continue while any digit or a carry is left */
    {
        int sum = carry + (a ? a->val : 0) + (b ? b->val : 0);   /* missing digit = 0 */
        t->next = malloc(sizeof *t->next);
        t = t->next;
        t->val = sum % 10;
        t->next = NULL;
        carry = sum / 10;
        if (a)
        {
            a = a->next;
        }
        if (b)
        {
            b = b->next;
        }
    }
    return dummy.next;
}

int main(void)
{
    node_t *a = from_digits("342");
    node_t *b = from_digits("465");
    node_t *r;

    print("342", a);
    print("465", b);
    r = add_lists(a, b);
    print("sum (rev)", r);
    free_list(a);
    free_list(b);
    free_list(r);

    a = from_digits("9999");
    b = from_digits("1");
    r = add_lists(a, b);
    print("9999+1", r);                     /* carry creates a new digit */
    r = reverse(r);
    print("forward", r);
    free_list(a);
    free_list(b);
    free_list(r);
    return 0;
}
