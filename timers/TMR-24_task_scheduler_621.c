/*
 * TMR-24: Task Scheduler (LeetCode 621)
 *
 * INTERVIEW QUESTION
 *   "You are given a list of tasks, each a capital letter, and a cooldown n. Each
 *    slot runs one task or stays idle. Two runs of the SAME letter must be at least
 *    n slots apart. What is the minimum number of slots needed to run every task?
 *    e.g. tasks = AAABBB, n = 2 -> A B . A B . A B -> 8."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Only the most frequent letter really constrains the answer. Picture its copies
 *   as fence posts with n slots between each pair; everything else fills the gaps.
 *   Formula (O(N)): let maxf = highest frequency, cnt = how many letters have it.
 *       answer = max(len(tasks), (maxf - 1) * (n + 1) + cnt)
 *     The most frequent letter forms (maxf - 1) frames of size n+1, plus a final partial
 *     frame holding every letter that ties for max. If there are enough other tasks to
 *     fill all idle gaps, no idle is needed and the answer is just len(tasks).
 *   Greedy simulation (to print the schedule): each slot, run the ready letter with the
 *   most remaining copies; if none is ready, idle.
 *   Embedded link: same shape as "a peripheral needs a cooldown between commands"
 *   (flash erase, radio duty-cycle limits).
 */

/**
 * Limitations and how they are worked around
 * 1. The formula gives only the COUNT, not the order:
 *      Use the greedy simulation (or a max-heap + cooldown queue) to produce it.
 * 2. Greedy here scans 26 letters per slot:
 *      O(26 * answer) - fine for letters; for many task types use a max-heap.
 * 3. simulate() output is limited by 'cap':
 *      It stops early if the buffer is too small - size it to the formula's answer + 1.
 * 4. Assumes 'A'..'Z' only:
 *      Other characters would index outside f[26].
 */
#include <stdio.h>
#include <string.h>

int least_interval(const char *tasks, int n)
{
    int f[26] = {0};                        /* frequency of each letter */
    int maxf = 0;                           /* highest frequency */
    int cnt = 0;                            /* letters that share maxf */
    int i;
    int len = (int)strlen(tasks);
    int frames;

    for (i = 0; tasks[i]; i++)
    {
        f[tasks[i] - 'A']++;
    }
    for (i = 0; i < 26; i++)
    {
        if (f[i] > maxf)
        {
            maxf = f[i];
        }
    }
    for (i = 0; i < 26; i++)
    {
        if (f[i] == maxf)
        {
            cnt++;
        }
    }
    frames = (maxf - 1) * (n + 1) + cnt;    /* slots forced by the most frequent letter(s) */
    return frames > len ? frames : len;
}

/* Greedy: build the schedule in out[] ('.' = idle); returns its length */
int simulate(const char *tasks, int n, char *out, int cap)
{
    int left[26] = {0};                     /* copies left of each letter */
    int ready_at[26] = {0};                 /* first slot each letter may run again */
    int remaining = 0;                      /* total copies left */
    int t = 0;                              /* current slot */
    int i;

    for (i = 0; tasks[i]; i++)
    {
        left[tasks[i] - 'A']++;
        remaining++;
    }

    while (remaining && t < cap - 1)
    {
        int best = -1;

        /* ready letter with the most copies left */
        for (i = 0; i < 26; i++)
        {
            if (left[i] && ready_at[i] <= t && (best < 0 || left[i] > left[best]))
            {
                best = i;
            }
        }

        if (best < 0)                       /* nothing ready: idle */
        {
            out[t] = '.';
        }
        else
        {
            out[t] = (char)('A' + best);
            left[best]--;
            ready_at[best] = t + n + 1;     /* cooldown starts */
            remaining--;
        }
        t++;
    }
    out[t] = '\0';
    return t;
}

int main(void)
{
    struct
    {
        const char *tasks;
        int n;
        int expect;
    } tc[] =
    {
        {"AAABBB", 2, 8},
        {"AAABBB", 0, 6},
        {"AAAAAABCDEFG", 2, 16},
        {"AABBCCDD", 2, 8},
        {"AAABBBCC", 3, 10},
    };
    unsigned i;
    char sched[64];

    for (i = 0; i < sizeof tc / sizeof tc[0]; i++)
    {
        int f = least_interval(tc[i].tasks, tc[i].n);
        int s = simulate(tc[i].tasks, tc[i].n, sched, sizeof sched);
        printf("tasks=%-13s n=%d formula=%2d greedy=%2d expect=%2d %s  schedule: %s ('.' = idle)\n",
               tc[i].tasks, tc[i].n, f, s, tc[i].expect, (f == tc[i].expect && s == f) ? "PASS" : "FAIL", sched);
    }
    return 0;
}
