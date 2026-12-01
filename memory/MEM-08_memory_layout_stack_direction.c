/*
 * MEM-08: Memory layout of a C program + detect stack growth direction
 *
 * INTERVIEW QUESTION
 *   "Where in memory does each of these live: a function, a string literal, an
 *    initialised global, an uninitialised global, a static local, a malloc'd
 *    block, a local variable? Then write a program that tells whether the stack
 *    grows up or down on the machine it runs on."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Knowing the layout explains startup code, linker scripts, why globals are
 *   zero, and where stack overflows and heap corruption come from.
 *     .text   : code, string literals (read-only, often .rodata)
 *     .data   : initialised globals/statics
 *               (initial values stored in flash, copied to RAM by startup code)
 *     .bss    : zero/uninitialised globals/statics (zeroed at startup, no space in image)
 *     heap    : malloc, grows upward (usually)
 *     stack   : locals, return addresses, grows downward on most CPUs (x86, ARM)
 *   Stack direction: compare the address of a local in a caller vs a callee.
 *   The callee's frame is created AFTER the caller's, so its local is "further
 *   along" the stack: lower address = grows down.
 *   (Strictly, comparing pointers to different objects is unspecified; casting to
 *    uintptr_t is the accepted interview answer.) noinline stops the compiler
 *   from merging frames.
 */

/**
 * Limitations and how they are worked around
 * 1. Addresses vary between runs:
 *      ASLR on a PC randomises segment positions; on an MCU they are fixed by the
 *      linker script. The ORDER on a PC is not guaranteed either.
 * 2. The direction test relies on separate frames:
 *      Without noinline (or with tail calls / LTO) the compiler may inline the
 *      callee and the test is meaningless. volatile keeps the locals in memory.
 * 3. A static local is in .data even though it is declared inside a function:
 *      Its lifetime is the whole program; only its NAME is local.
 * 4. On an MCU, find the real layout in the linker map file (-Wl,-Map=out.map):
 *      section sizes, addresses and which object file each symbol came from.
 * 5. Stack overflow detection:
 *      Fill the stack with a pattern at boot and check the high-water mark, or use
 *      the MPU / stack limit register (Cortex-M33 MSPLIM).
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

int g_init = 42;                            /* .data */
int g_uninit;                               /* .bss  */
const int g_const = 7;                      /* .rodata */

#ifdef __GNUC__
__attribute__((noinline))
#endif
static int stack_grows_down(uintptr_t caller_local)
{
    volatile int callee_local = 0;          /* lives in the callee's (newer) frame */
    return (uintptr_t)&callee_local < caller_local;
}

int main(void)
{
    volatile int local = 0;                 /* stack */
    static int s_local = 1;                 /* .data, even though declared in a function */
    int *heap = malloc(sizeof *heap);       /* heap */
    const char *lit = "literal";            /* the pointer is on the stack, the text in .rodata */

    printf("text   (main)      : %p\n", (void *)(uintptr_t)main);
    printf("rodata (literal)   : %p\n", (const void *)lit);
    printf("rodata (g_const)   : %p\n", (const void *)&g_const);
    printf("data   (g_init)    : %p\n", (void *)&g_init);
    printf("data   (static loc): %p\n", (void *)&s_local);
    printf("bss    (g_uninit)  : %p\n", (void *)&g_uninit);
    printf("heap   (malloc)    : %p\n", (void *)heap);
    printf("stack  (local)     : %p\n", (void *)&local);
    printf("Stack grows %s\n", stack_grows_down((uintptr_t)&local) ? "DOWN (high -> low)" : "UP (low -> high)");
    free(heap);
    return 0;
}
