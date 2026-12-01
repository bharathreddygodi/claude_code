/*
 * Implement offsetof() and container_of() (Linux kernel style)
 *
 * INTERVIEW QUESTION
 *   "Implement offsetof(type, member) yourself. Then implement container_of(ptr,
 *    type, member): given a pointer to a member inside a struct, return a pointer
 *    to the whole struct. Why would anyone need that? Show it with a linked list
 *    whose node is embedded inside the data struct."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   offsetof(T, m): address of member m in a struct placed at address 0.
 *     (if the struct starts at 0, the member's address IS its offset)
 *   container_of(ptr, T, m): given a pointer to a member, get the enclosing struct.
 *     struct address = member address - member offset
 *   Used by intrusive linked lists (Linux list_head), drivers, RTOS kernels.
 *   An intrusive list puts the 'next' link INSIDE the user's struct, so one generic
 *   list implementation works for any type with no extra allocation per node; the
 *   list hands back node pointers and container_of turns them into the real objects.
 *   Interview points: why cast to char* (byte arithmetic), size_t result,
 *   the "null pointer" trick is technically UB -> real code uses __builtin_offsetof.
 */

/**
 * Limitations and how they are worked around
 * 1. MY_OFFSETOF dereferences a null pointer (technically undefined):
 *      Works on every mainstream compiler; production code uses <stddef.h> offsetof
 *      (__builtin_offsetof) instead.
 * 2. No type check in CONTAINER_OF:
 *      Passing a pointer to the wrong member silently returns a bad pointer. The
 *      Linux version adds a typeof() check that fails to compile on a mismatch.
 * 3. Casting away const:
 *      This version returns a non-const pointer even for a const member pointer.
 * 4. Bit-field members have no address:
 *      offsetof can't be used on them.
 */
#include <stdio.h>
#include <stddef.h>

#define MY_OFFSETOF(type, member) ((size_t)&(((type *)0)->member))   /* member address of a struct at 0 */

#define CONTAINER_OF(ptr, type, member) \
    ((type *)((char *)(ptr) - MY_OFFSETOF(type, member)))   /* char*: subtract in bytes */

/* Intrusive list node embedded in the user struct */
struct list_node
{
    struct list_node *next;
};

struct sensor
{
    char name[10];
    int id;
    double value;
    struct list_node node;                  /* the link lives inside the data */
};

int main(void)
{
    struct sensor s[3] =
    {
        {"temp", 1, 25.5, {NULL}},
        {"press", 2, 1013.2, {NULL}},
        {"humid", 3, 40.0, {NULL}},
    };
    struct list_node *it;

    printf("offsetof(id)    mine=%u std=%u\n", (unsigned)MY_OFFSETOF(struct sensor, id),
           (unsigned)offsetof(struct sensor, id));
    printf("offsetof(value) mine=%u std=%u\n", (unsigned)MY_OFFSETOF(struct sensor, value),
           (unsigned)offsetof(struct sensor, value));
    printf("offsetof(node)  mine=%u std=%u\n", (unsigned)MY_OFFSETOF(struct sensor, node),
           (unsigned)offsetof(struct sensor, node));

    s[0].node.next = &s[1].node;            /* build a list through embedded nodes */
    s[1].node.next = &s[2].node;

    printf("Walking intrusive list with container_of:\n");
    for (it = &s[0].node; it; it = it->next)    /* the list only knows about nodes... */
    {
        struct sensor *p = CONTAINER_OF(it, struct sensor, node);   /* ...we recover the sensor */
        printf("  id=%d name=%-6s value=%.1f\n", p->id, p->name, p->value);
    }

    int *pid = &s[1].id;
    printf("container_of(&s[1].id) == &s[1] -> %s\n",
           CONTAINER_OF(pid, struct sensor, id) == &s[1] ? "PASS" : "FAIL");
    return 0;
}
