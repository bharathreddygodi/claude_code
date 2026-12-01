/*
 * TMR-25: Meeting Rooms II (LeetCode 253) - minimum rooms for overlapping intervals
 *
 * INTERVIEW QUESTION
 *   "Given meeting time intervals [start, end), find the minimum number of
 *    conference rooms required. e.g. [[0,30],[5,10],[15,20]] -> 2.
 *    A meeting that starts exactly when another ends can reuse its room."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   The answer is the maximum number of meetings happening at the same moment.
 *   Method 1 (min-heap, O(n log n)): sort meetings by start. Keep a min-heap of end times
 *     of rooms in use. For each meeting: if the earliest-ending room is free by now
 *     (heap top <= start) reuse it (pop), then push this meeting's end. Rooms = heap size.
 *   Method 2 (sweep, O(n log n)): sort starts and ends separately; walk both; a start
 *     before the next end needs a new room, otherwise one frees up.
 *     (Which meeting ends doesn't matter - only HOW MANY have ended.)
 *   Embedded link: "how many DMA channels / timers / buffers do I need at peak?" -
 *   same as the maximum number of overlapping intervals.
 */

/**
 * Limitations and how they are worked around
 * 1. Fixed arrays of 64:
 *      heap[] and the sweep's s[]/e[] limit n to 64 - size them for the input or
 *      allocate.
 * 2. cmp_start/cmp_int subtract ints:
 *      Can overflow for values near INT_MIN/INT_MAX; use (a > b) - (a < b).
 * 3. rooms_heap sorts the caller's array in place:
 *      Copy it first if the original order matters.
 * 4. Interval convention:
 *      [start, end) - back-to-back meetings share a room. If end is inclusive,
 *      change '<=' to '<' in the heap check (and '<' to '<=' in the sweep).
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct
{
    int start;
    int end;
} iv_t;

/* --- small array-based min-heap --- */
static int heap[64];                        /* heap[0] = smallest end time */
static int hn;                              /* number of elements */

static void heap_push(int v)
{
    int i = hn++;

    heap[i] = v;
    while (i > 0 && heap[(i - 1) / 2] > heap[i])   /* sift up while parent is bigger */
    {
        int p = (i - 1) / 2;
        int t = heap[p];
        heap[p] = heap[i];
        heap[i] = t;
        i = p;
    }
}

static void heap_pop(void)
{
    int i = 0;

    heap[0] = heap[--hn];                   /* move last to the root, then sift down */
    for (;;)
    {
        int l = 2 * i + 1;
        int r = l + 1;
        int m = i;                          /* index of the smallest of i, l, r */
        int t;

        if (l < hn && heap[l] < heap[m])
        {
            m = l;
        }
        if (r < hn && heap[r] < heap[m])
        {
            m = r;
        }
        if (m == i)                         /* heap property holds */
        {
            break;
        }
        t = heap[m];
        heap[m] = heap[i];
        heap[i] = t;
        i = m;
    }
}

static int cmp_start(const void *a, const void *b)
{
    return ((const iv_t *)a)->start - ((const iv_t *)b)->start;
}

static int cmp_int(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

int rooms_heap(iv_t *v, int n)
{
    int i;
    int best = 0;

    qsort(v, (size_t)n, sizeof *v, cmp_start);
    hn = 0;
    for (i = 0; i < n; i++)
    {
        if (hn && heap[0] <= v[i].start)    /* a room freed up; end == start is fine */
        {
            heap_pop();
        }
        heap_push(v[i].end);                /* this meeting occupies a room until its end */
        if (hn > best)
        {
            best = hn;
        }
    }
    return best;
}

int rooms_sweep(const iv_t *v, int n)
{
    int s[64];                              /* sorted start times */
    int e[64];                              /* sorted end times */
    int i;
    int j = 0;                              /* next end time to consider */
    int rooms = 0;
    int best = 0;

    for (i = 0; i < n; i++)
    {
        s[i] = v[i].start;
        e[i] = v[i].end;
    }
    qsort(s, (size_t)n, sizeof(int), cmp_int);
    qsort(e, (size_t)n, sizeof(int), cmp_int);

    for (i = 0; i < n; i++)
    {
        if (s[i] < e[j])                    /* new room */
        {
            rooms++;
        }
        else                                /* reuse one that ended */
        {
            j++;
        }
        if (rooms > best)
        {
            best = rooms;
        }
    }
    return best;
}

int main(void)
{
    iv_t a[] = {{0, 30}, {5, 10}, {15, 20}};
    iv_t b[] = {{7, 10}, {2, 4}};
    iv_t c[] = {{1, 5}, {5, 10}, {10, 15}};                 /* back-to-back: 1 room */
    iv_t d[] = {{1, 10}, {2, 9}, {3, 8}, {4, 7}, {11, 12}}; /* 4 nested */
    struct
    {
        iv_t *v;
        int n;
        int expect;
    } tc[] = {{a, 3, 2}, {b, 2, 1}, {c, 3, 1}, {d, 5, 4}};
    unsigned i;

    for (i = 0; i < 4; i++)
    {
        int s = rooms_sweep(tc[i].v, tc[i].n);
        int h = rooms_heap(tc[i].v, tc[i].n);
        printf("case %u: heap=%d sweep=%d expect=%d %s\n", i, h, s, tc[i].expect,
               (h == tc[i].expect && s == tc[i].expect) ? "PASS" : "FAIL");
    }
    return 0;
}
