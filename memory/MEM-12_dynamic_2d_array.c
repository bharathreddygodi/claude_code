/*
 * MEM-12: Dynamically allocate a 2D array (rows x cols)
 *
 * INTERVIEW QUESTION
 *   "Allocate a rows x cols matrix of ints at runtime so the caller can use
 *    m[r][c]. Show more than one way. Which needs the fewest malloc/free calls,
 *    which is most cache-friendly, and how do you clean up if a malloc fails
 *    halfway through?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   C has no built-in runtime-sized 2D array type before C99, and m[r][c] only
 *   works if m is either an array of row pointers or a pointer to rows.
 *   Method 1: array of row pointers, each row malloc'd separately (rows+1 mallocs).
 *             Rows can live anywhere in the heap (poor locality); rows may differ
 *             in length ("jagged").
 *   Method 2: ONE malloc - row pointer table followed by contiguous data (1 free).
 *       [ptr0][ptr1][ptr2][ row0 data ][ row1 data ][ row2 data ]
 *   Method 3: pointer to VLA / fixed-width array: int (*m)[cols] (C99, simplest).
 *             No pointer table at all - the compiler computes r * cols + c.
 *   Interview points: freeing correctly (rows first, then table), cache friendliness
 *   of contiguous memory, checking every malloc for NULL and cleaning up on failure.
 */

/**
 * Limitations and how they are worked around
 * 1. Size overflow:
 *      rows * cols * sizeof(int) can overflow for big inputs - check it like
 *      calloc does (MEM-13) before calling malloc.
 * 2. Method 2 alignment:
 *      The data starts right after the pointer table; fine for int, but for a
 *      type with stricter alignment than a pointer (double on 32-bit), round the
 *      table size up first.
 * 3. Method 3 needs VLAs:
 *      Optional in C11 and not supported by some embedded compilers / MISRA.
 *      With a compile-time 'cols' it works everywhere: int (*m)[4].
 * 4. The demos don't check the mallocs in main for NULL - real code must.
 * 5. Embedded: avoid runtime allocation entirely - use a static array when the
 *      maximum size is known.
 */
#include <stdio.h>
#include <stdlib.h>

/* Method 1 */
int **alloc2d_rows(int rows, int cols)
{
    int r;
    int **m = malloc(rows * sizeof *m);     /* the table of row pointers */

    if (!m)
    {
        return NULL;
    }
    for (r = 0; r < rows; r++)
    {
        m[r] = malloc(cols * sizeof **m);   /* one block per row */
        if (!m[r])                          /* cleanup on partial failure */
        {
            while (r--)                     /* free the rows already allocated */
            {
                free(m[r]);
            }
            free(m);
            return NULL;
        }
    }
    return m;
}

void free2d_rows(int **m, int rows)
{
    int r;

    if (!m)
    {
        return;
    }
    for (r = 0; r < rows; r++)              /* rows first... */
    {
        free(m[r]);
    }
    free(m);                                /* ...then the table */
}

/* Method 2: single allocation, still usable as m[r][c] */
int **alloc2d_single(int rows, int cols)
{
    int r;
    int **m = malloc(rows * sizeof(int *) + (size_t)rows * cols * sizeof(int));   /* table + data */

    if (!m)
    {
        return NULL;
    }
    int *data = (int *)(m + rows);          /* data starts right after the pointer table */
    for (r = 0; r < rows; r++)
    {
        m[r] = data + r * cols;             /* point each row into the data area */
    }
    return m;                               /* caller does a single free(m) */
}

static void fill_print(int **m, int rows, int cols, const char *tag)
{
    int r;
    int c;

    printf("%s:\n", tag);
    for (r = 0; r < rows; r++)
    {
        for (c = 0; c < cols; c++)
        {
            m[r][c] = r * cols + c;
            printf("%3d", m[r][c]);
        }
        printf("\n");
    }
}

int main(void)
{
    int rows = 3;
    int cols = 4;
    int r;
    int c;

    int **a = alloc2d_rows(rows, cols);
    fill_print(a, rows, cols, "Method 1 (row pointers)");
    free2d_rows(a, rows);

    int **b = alloc2d_single(rows, cols);
    fill_print(b, rows, cols, "Method 2 (single malloc)");
    free(b);                                /* one free for everything */

    int (*v)[cols] = malloc(sizeof(int[rows][cols]));   /* Method 3 (C99 VLA type) */
    printf("Method 3 (pointer to VLA):\n");
    for (r = 0; r < rows; r++)
    {
        for (c = 0; c < cols; c++)
        {
            v[r][c] = r * 10 + c;
            printf("%3d", v[r][c]);
        }
        printf("\n");
    }
    free(v);
    return 0;
}
