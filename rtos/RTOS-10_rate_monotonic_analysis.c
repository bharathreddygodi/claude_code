/*
 * RTOS-10: Schedulability - Rate Monotonic (RM) and EDF
 *
 * INTERVIEW QUESTION
 *   "You have three periodic tasks, each with a worst-case execution time C and a
 *    period T (deadline = period). Using fixed priorities, how do you assign them,
 *    and how do you PROVE that every task always meets its deadline? What changes
 *    if the scheduler can use dynamic priorities (EDF)?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   "It works on my bench" is not a guarantee. Schedulability analysis proves,
 *   before shipping, that even in the worst case every deadline is met.
 *   Rate Monotonic: fixed priorities, SHORTER period = HIGHER priority. It is the
 *   optimal fixed-priority assignment (if any fixed order works, RM works).
 *   Step 1 - Utilisation  U = sum(Ci / Ti)   (fraction of CPU used)
 *            U > 1        -> impossible on one CPU, no scheduler can do it
 *   Step 2 - Liu & Layland bound:  U <= n(2^(1/n) - 1)
 *            (0.780 for n = 3, ~0.693 as n -> inf) -> guaranteed schedulable.
 *            The bound is sufficient, NOT necessary: above it it MAY still work.
 *   Step 3 - exact Response Time Analysis (RTA) for each task i:
 *              R = Ci + sum over higher-prio j of ceil(R / Tj) * Cj
 *            Start with R = Ci and iterate until R stops changing (fixed point).
 *            ceil(R/Tj) = how many times task j can preempt i during R.
 *            Schedulable if R <= Di (deadline, here = period).
 *   EDF (Earliest Deadline First): dynamic priorities - always run the task whose
 *   deadline is nearest. Schedulable iff U <= 1 (optimal on one CPU).
 *
 * Three example sets: A passes the bound, B fails the bound but passes RTA,
 * C is overloaded (U > 1), so T3 misses its deadline and not even EDF can help.
 */

/**
 * Limitations and how they are worked around
 * 1. Needs a true WORST-CASE execution time C:
 *      Measure under worst conditions (cache misses, max input) and add margin, or
 *      use static WCET analysis tools. Underestimating C invalidates the proof.
 * 2. The basic model ignores blocking on shared resources:
 *      Add a blocking term B (longest lower-priority critical section, bounded by
 *      priority inheritance / ceiling): R = C + B + sum(...).
 * 3. Ignores ISR time and context-switch overhead:
 *      Model ISRs as the highest-priority tasks and add switch cost to each C.
 * 4. Deadline shorter than period (D < T):
 *      Use Deadline Monotonic (shorter DEADLINE = higher priority); RTA still works.
 * 5. EDF is optimal but rare in RTOSes:
 *      Overload behaviour is bad (a domino of misses) and fixed priorities are
 *      simpler to certify - that is why FreeRTOS etc. use fixed priorities.
 */
#include <stdio.h>
#include <math.h>

typedef struct
{
    const char *name;
    double C;                               /* worst-case execution time */
    double T;                               /* period (= deadline) */
} task_t;

static void analyse(const char *title, task_t *t, int n)   /* t sorted by period (RM order) */
{
    double U = 0;
    double bound = n * (pow(2.0, 1.0 / n) - 1.0);   /* Liu & Layland bound for n tasks */
    int i;
    int j;
    int ok = 1;                             /* stays 1 if every task meets its deadline */

    /* Step 1 + 2: utilisation vs the bound */
    for (i = 0; i < n; i++)
    {
        U += t[i].C / t[i].T;
    }
    printf("== %s ==\n U = %.3f, RM bound(n=%d) = %.3f -> %s\n", title, U, n, bound,
           U <= bound ? "schedulable by bound" : (U <= 1.0 ? "bound inconclusive, run RTA" : "overloaded (U>1)"));

    /* Step 3: response time analysis for each task (index 0 = highest priority) */
    for (i = 0; i < n; i++)
    {
        double R = t[i].C;                  /* first guess: no interference */
        double prev = 0;

        while (R != prev && R <= t[i].T)    /* stop at a fixed point or past the deadline */
        {
            prev = R;
            R = t[i].C;
            for (j = 0; j < i; j++)         /* every higher-priority task */
            {
                R += ceil(prev / t[j].T) * t[j].C;   /* its releases during prev, times its C */
            }
        }
        printf("  %-3s C=%-4g T=%-4g response=%-5g %s\n", t[i].name, t[i].C, t[i].T, R,
               R <= t[i].T ? "meets deadline" : "MISSES deadline");
        if (R > t[i].T)
        {
            ok = 0;
        }
    }
    printf(" RM result: %s | EDF: %s\n\n", ok ? "SCHEDULABLE" : "NOT schedulable",
           U <= 1.0 ? "schedulable" : "not schedulable");
}

int main(void)
{
    task_t a[] = {{"T1", 1, 4}, {"T2", 2, 6}, {"T3", 1, 10}};    /* below bound */
    task_t b[] = {{"T1", 1, 3}, {"T2", 2, 5}, {"T3", 1, 7}};     /* above bound but OK */
    task_t c[] = {{"T1", 2, 4}, {"T2", 3, 7}, {"T3", 1, 9}};     /* U > 1: overloaded, misses */

    analyse("set A", a, 3);
    analyse("set B", b, 3);
    analyse("set C", c, 3);
    return 0;
}
