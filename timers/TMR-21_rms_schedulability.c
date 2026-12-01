/*
 * TMR-21: Schedulability check for periods + WCETs under Rate Monotonic Scheduling
 *
 * INTERVIEW QUESTION
 *   "Given a list of periodic tasks with worst-case execution time C and period T
 *    (in any order), write a function that decides whether they are schedulable
 *    under Rate Monotonic on one CPU. Use integer math only. Then prove your answer
 *    by simulating the schedule."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   RTOS-10 has the formulas; this version also SIMULATES the schedule to prove it.
 *   An analysis you can't check is easy to get wrong, so the simulation is a
 *   second, independent answer.
 *     1) sort by period (shorter period = higher priority)
 *     2) U = sum(C/T). U > 1 -> impossible on one CPU. U <= n(2^(1/n)-1) -> guaranteed.
 *     3) otherwise exact response-time analysis: R = C + sum_{higher j} ceil(R/Tj) * Cj
 *     4) cross-check: simulate a preemptive RM scheduler over the hyperperiod (LCM of periods)
 *        and record each task's worst observed response time and any deadline misses.
 *   With all tasks released together at t=0 (the critical instant), the
 *   hyperperiod contains every possible pattern, so simulating it once is enough.
 *   Integer math for RTA (no floating point needed on the target):
 *     ceil(a / b) = (a + b - 1) / b
 */

/**
 * Limitations and how they are worked around
 * 1. Hyperperiod can be huge:
 *      Periods 7, 11, 13 ms -> LCM = 1001; with co-prime periods it explodes.
 *      Then rely on RTA alone, or pick harmonic periods (5, 10, 20) on purpose.
 * 2. Simulation runs in units of 1 tick:
 *      C and T must be integers in that unit.
 * 3. Same model limits as RTOS-10:
 *      no blocking, no ISR load, no context-switch cost, deadline = period.
 * 4. Fixed arrays of 8:
 *      check() supports at most 8 tasks.
 */
#include <stdio.h>
#include <math.h>

typedef struct
{
    const char *name;
    int C;                                  /* worst-case execution time (ticks) */
    int T;                                  /* period = deadline (ticks) */
} task_t;

static int gcd(int a, int b)                /* Euclid */
{
    while (b)
    {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

/* Insertion sort by period: index 0 = shortest period = highest priority */
static void sort_rm(task_t *t, int n)
{
    int i;
    int j;

    for (i = 1; i < n; i++)
    {
        for (j = i; j > 0 && t[j].T < t[j - 1].T; j--)
        {
            task_t x = t[j];
            t[j] = t[j - 1];
            t[j - 1] = x;
        }
    }
}

static void check(const char *title, task_t *t, int n)
{
    double U = 0;
    double bound = n * (pow(2.0, 1.0 / n) - 1.0);   /* Liu & Layland */
    int i;
    int j;
    int hyper = 1;                          /* LCM of all periods */
    int rta_ok = 1;
    int sim_ok = 1;
    int tick;
    int R[8];                               /* RTA response time per task */
    int remaining[8] = {0};                 /* sim: work left in the current job */
    int release[8] = {0};                   /* sim: when the current job was released */
    int worst[8] = {0};                     /* sim: worst observed response time */
    int misses[8] = {0};                    /* sim: jobs not finished by the next release */

    sort_rm(t, n);
    for (i = 0; i < n; i++)
    {
        U += (double)t[i].C / t[i].T;
        hyper = hyper / gcd(hyper, t[i].T) * t[i].T;   /* lcm(a, b) = a / gcd * b */
    }
    printf("== %s ==  U=%.3f  bound=%.3f  hyperperiod=%d\n", title, U, bound, hyper);

    /* response-time analysis */
    for (i = 0; i < n; i++)
    {
        int r = t[i].C;
        int prev = -1;

        while (r != prev && r <= t[i].T)    /* iterate to a fixed point */
        {
            prev = r;
            r = t[i].C;
            for (j = 0; j < i; j++)
            {
                r += ((prev + t[j].T - 1) / t[j].T) * t[j].C;   /* integer ceil */
            }
        }
        R[i] = r;
        if (r > t[i].T)
        {
            rta_ok = 0;
        }
    }

    /* preemptive RM simulation, 1 unit per tick */
    for (tick = 0; tick < hyper; tick++)
    {
        /* release new jobs */
        for (i = 0; i < n; i++)
        {
            if (tick % t[i].T == 0)
            {
                if (remaining[i] > 0)       /* previous job unfinished */
                {
                    misses[i]++;
                    sim_ok = 0;
                }
                remaining[i] = t[i].C;
                release[i] = tick;
            }
        }

        /* highest priority ready = first task (sorted) with work left */
        for (i = 0; i < n && remaining[i] == 0; i++)
        {
        }

        /* run it for one tick; if it finishes, record its response time */
        if (i < n && --remaining[i] == 0 && tick + 1 - release[i] > worst[i])
        {
            worst[i] = tick + 1 - release[i];
        }
    }

    for (i = 0; i < n; i++)
    {
        printf("  %-3s C=%d T=%-3d RTA R=%-3d simulated worst=%-3d %s\n", t[i].name, t[i].C, t[i].T, R[i], worst[i],
               (R[i] <= t[i].T && !misses[i]) ? "ok" : "MISSES DEADLINE");
    }
    printf("  verdict: %s (analysis %s simulation)\n\n", rta_ok ? "SCHEDULABLE" : "NOT schedulable",
           rta_ok == sim_ok ? "agrees with" : "DISAGREES with");
}

int main(void)
{
    task_t a[] = {{"T1", 1, 4}, {"T2", 2, 6}, {"T3", 1, 12}};
    task_t b[] = {{"T3", 1, 7}, {"T1", 1, 3}, {"T2", 2, 5}};    /* unsorted input on purpose */
    task_t c[] = {{"T1", 2, 4}, {"T2", 3, 7}, {"T3", 1, 9}};

    check("set A (under the bound)", a, 3);
    check("set B (above the bound, still OK)", b, 3);
    check("set C (overloaded)", c, 3);
    return 0;
}
