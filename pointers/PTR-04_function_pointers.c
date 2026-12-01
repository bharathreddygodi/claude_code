/*
 * PTR-04: Function pointers
 *
 * INTERVIEW QUESTION
 *   "Declare a pointer to a function taking two ints and returning an int, with
 *    and without a typedef. Use function pointers to build (1) a callback,
 *    (2) a command table that maps names to handlers, and (3) a state machine
 *    driven by a table of per-state handlers."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Function pointers let code decide at RUNTIME which function to call, without
 *   long if/else or switch chains. They are the C way to get "plug-in" behaviour.
 *    - declare/typedef, pass as callback, return from a function
 *    - array of function pointers: command table / jump table
 *    - state machine driven by a table of handlers (very common in embedded):
 *        each state's function handles an event and RETURNS the next state;
 *        the main loop is just  s = fsm[s](event);
 *    - ISR vector table is just an array of function pointers (INT-02)
 *   fp(2, 3) and (*fp)(2, 3) are the same call - the function name decays to a pointer.
 */

/**
 * Limitations and how they are worked around
 * 1. Calling a NULL or garbage function pointer crashes (or jumps anywhere):
 *      pick() returns NULL for an unknown op - check before calling. Put tables in
 *      flash as 'static const' so they can't be corrupted.
 * 2. Indexing fsm[s] with an out-of-range state is undefined:
 *      Validate s (or use a switch with a default) in safety-critical code.
 * 3. Calls through pointers can't be inlined and confuse stack-usage analysis:
 *      Fine for dispatch, avoid in tight inner loops.
 * 4. Linear search in dispatch() is O(n):
 *      Sort the table and binary-search, or hash, for large command sets.
 */
#include <stdio.h>
#include <string.h>

typedef int (*binop_t)(int, int);           /* "pointer to function (int, int) returning int" */

static int add(int a, int b)
{
    return a + b;
}

static int sub(int a, int b)
{
    return a - b;
}

static int mul(int a, int b)
{
    return a * b;
}

/* callback */
int apply(binop_t f, int a, int b)
{
    return f(a, b);                         /* caller decides what f does */
}

/* returning a fn ptr */
binop_t pick(char op)
{
    switch (op)
    {
    case '+':
        return add;
    case '-':
        return sub;
    case '*':
        return mul;
    }
    return NULL;                            /* unknown operator */
}

/* Command table */
typedef struct
{
    const char *name;
    void (*handler)(void);
} cmd_t;

static void cmd_led(void)
{
    printf("  -> LED toggled\n");
}

static void cmd_reset(void)
{
    printf("  -> system reset\n");
}

static const cmd_t cmds[] = { {"led", cmd_led}, {"reset", cmd_reset} };   /* const: lives in flash */

static void dispatch(const char *name)
{
    unsigned i;

    for (i = 0; i < sizeof cmds / sizeof cmds[0]; i++)
    {
        if (strcmp(cmds[i].name, name) == 0)
        {
            cmds[i].handler();              /* call through the table */
            return;
        }
    }
    printf("  -> unknown command '%s'\n", name);
}

/* Table-driven state machine */
typedef enum
{
    IDLE,
    RUNNING,
    ERROR_ST,
    NUM_STATES                              /* number of states, sizes the table */
} state_t;

typedef state_t (*state_fn)(int event);     /* handler: takes an event, returns next state */

static state_t on_idle(int e)
{
    printf("  IDLE    evt=%d\n", e);
    return e == 1 ? RUNNING : IDLE;
}

static state_t on_running(int e)
{
    printf("  RUNNING evt=%d\n", e);
    return e == 9 ? ERROR_ST : (e == 0 ? IDLE : RUNNING);
}

static state_t on_error(int e)
{
    printf("  ERROR   evt=%d\n", e);
    return IDLE;
}

static const state_fn fsm[NUM_STATES] = { on_idle, on_running, on_error };   /* index = state */

int main(void)
{
    int (*fp)(int, int) = add;              /* without typedef */
    binop_t ops[] = { add, sub, mul };      /* jump table */
    int events[] = {1, 5, 9, 0, 1, 0};
    state_t s = IDLE;
    unsigned i;

    printf("fp(2,3)=%d (*fp)(2,3)=%d\n", fp(2, 3), (*fp)(2, 3));
    printf("apply(mul,4,5)=%d pick('-')(9,4)=%d ops[0](1,1)=%d\n", apply(mul, 4, 5), pick('-')(9, 4), ops[0](1, 1));

    dispatch("led");
    dispatch("reset");
    dispatch("boom");

    printf("state machine:\n");
    for (i = 0; i < sizeof events / sizeof events[0]; i++)
    {
        s = fsm[s](events[i]);              /* current state's handler picks the next state */
    }
    return 0;
}
