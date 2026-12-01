/*
 * TMR-26: Logger Rate Limiter (LeetCode 359)
 *
 * INTERVIEW QUESTION
 *   "Design a logger that receives messages with timestamps (in seconds,
 *    non-decreasing). shouldPrintMessage(timestamp, msg) returns true if the same
 *    message has NOT been printed in the last 10 seconds. Follow-up: you are on a
 *    microcontroller with no malloc - how do you bound the memory?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Classic answer: hash map msg -> next allowed time. O(1) per call.
 *   Embedded version (shown): no malloc, so a fixed-size open-addressing hash table
 *   with copied keys. The interviewer's follow-up is "memory grows forever" ->
 *     - entries whose window has passed are reusable, so a lookup that lands on a stale
 *       entry can recycle it
 *     - if the table is full of live entries, decide a policy: allow the message
 *       (fail open, may spam) or drop it (fail closed, may lose a real error) - say which
 *   Real-world use: throttling repeated fault logs ("sensor timeout" every 1 ms would
 *   flood a UART and the flash log).
 */

/**
 * Limitations and how they are worked around
 * 1. Slots are never emptied, only recycled:
 *      Once every slot has been used, a lookup for a NEW message probes the whole
 *      table (O(SLOTS)) before it recycles a stale slot. Fine for 8 slots; bigger
 *      tables need a periodic sweep that frees expired entries.
 * 2. Keys longer than KEYLEN-1 are truncated:
 *      Two long messages with the same prefix share one entry. Store a hash of the
 *      full message, or a message ID instead of text.
 * 3. Small table (8 slots):
 *      With more distinct messages than slots in one window, the fail-open policy
 *      lets everything through. Size SLOTS for the number of distinct log sources.
 * 4. Single-threaded:
 *      Calls from several tasks/ISRs need a lock (or a per-source table).
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#define WINDOW  10                          /* seconds between prints of the same message */
#define SLOTS   8u                          /* power of 2, small on purpose */
#define KEYLEN  24

typedef struct
{
    char key[KEYLEN];                       /* copy of the message text */
    int next_ok;                            /* earliest time it may print again */
    bool used;                              /* slot has ever been filled */
} entry_t;

static entry_t table[SLOTS];

/* FNV-1a */
static uint32_t hash(const char *s)
{
    uint32_t h = 2166136261u;

    while (*s)
    {
        h ^= (uint8_t)*s++;
        h *= 16777619u;
    }
    return h;
}

bool should_print(int ts, const char *msg)
{
    uint32_t i;
    uint32_t start = hash(msg) & (SLOTS - 1);   /* home slot */
    int reuse = -1;                         /* first empty or stale slot we could take */

    for (i = 0; i < SLOTS; i++)             /* linear probing */
    {
        entry_t *e = &table[(start + i) & (SLOTS - 1)];

        if (!e->used)                       /* empty slot: message is not in the table */
        {
            if (reuse < 0)
            {
                reuse = (int)((start + i) & (SLOTS - 1));
            }
            break;
        }
        if (strncmp(e->key, msg, KEYLEN) == 0)  /* found the message */
        {
            if (ts < e->next_ok)            /* still inside its window: suppress */
            {
                return false;
            }
            e->next_ok = ts + WINDOW;
            return true;
        }
        if (ts >= e->next_ok && reuse < 0)  /* stale, recyclable */
        {
            reuse = (int)((start + i) & (SLOTS - 1));
        }
    }

    if (reuse < 0)                          /* table full of live entries: fail open (policy!) */
    {
        return true;
    }

    /* new message: store it and allow this print */
    strncpy(table[reuse].key, msg, KEYLEN - 1);
    table[reuse].key[KEYLEN - 1] = '\0';
    table[reuse].next_ok = ts + WINDOW;
    table[reuse].used = true;
    return true;
}

int main(void)
{
    struct
    {
        int ts;
        const char *msg;
        bool expect;
    } tc[] =                                /* LeetCode example */
    {
        {1, "foo", true},
        {2, "bar", true},
        {3, "foo", false},
        {8, "bar", false},
        {10, "foo", false},
        {11, "foo", true},
    };
    unsigned i;
    int printed = 0;
    int t;

    for (i = 0; i < sizeof tc / sizeof tc[0]; i++)
    {
        bool r = should_print(tc[i].ts, tc[i].msg);
        printf("t=%2d %-4s -> %-5s %s\n", tc[i].ts, tc[i].msg, r ? "true" : "false", r == tc[i].expect ? "PASS" : "FAIL");
    }

    for (t = 100; t < 1100; t++)            /* a fault firing every ms for 1 s */
    {
        printed += should_print(t, "sensor timeout");
    }
    printf("'sensor timeout' raised 1000 times in 1000 ticks, printed %d times\n", printed);
    return 0;
}
