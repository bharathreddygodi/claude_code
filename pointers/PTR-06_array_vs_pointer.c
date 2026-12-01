/*
 * PTR-06: Arrays vs pointers (favourite trick questions)
 *
 * INTERVIEW QUESTION
 *   "Is an array a pointer? Explain why sizeof(arr) gives 20 in main but 8 inside
 *    void f(int arr[]). What is the difference between arr and &arr, given that
 *    they print the same address? How do you pass a 2D array to a function?
 *    What is the difference between  char s[] = "hi"  and  char *s = "hi" ?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Arrays and pointers look alike, which hides real bugs (wrong lengths, writes to
 *   read-only memory).
 *    - an array "decays" to a pointer to its first element in most expressions,
 *      EXCEPT sizeof, &, and string-literal initialisation
 *    - arr and &arr have the same address but different types: int* vs int(*)[5]
 *      so arr + 1 moves one int, &arr + 1 moves the whole array
 *    - sizeof(arr) inside a function taking int arr[] is sizeof(int*) !
 *      -> always pass the length as a separate parameter
 *    - 2D arrays: int m[3][4] decays to int (*)[4] (pointer to a row of 4 ints)
 *    - char s[] = "hi" (modifiable copy) vs char *s = "hi" (read-only literal)
 */

/**
 * Limitations and how they are worked around
 * 1. ARRAY_SIZE on a pointer silently gives the wrong answer:
 *      GCC/Clang can be made to reject it with a __builtin_types_compatible_p check
 *      (the Linux kernel's ARRAY_SIZE does this).
 * 2. print_matrix only works for exactly 4 columns:
 *      For any width, pass cols and use a C99 VLA parameter  int m[][cols] , or a
 *      flat int* with m[r * cols + c].
 * 3. (&arr)[1] - arr is a neat trick but technically forms a pointer past the end
 *      and dereferences it as an array - use sizeof in real code.
 * 4. Writing to a string literal compiles but is undefined (often a crash):
 *      Always declare such pointers 'const char *'.
 */
#include <stdio.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))   /* only for REAL arrays */

/* gcc even warns about this bug (-Wsizeof-array-argument); silenced here on purpose */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsizeof-array-argument"
static void f(int arr[])                    /* really: int *arr */
{
    printf("inside f: sizeof(arr) = %u (pointer!)\n", (unsigned)sizeof(arr));
}
#pragma GCC diagnostic pop

/* same as int m[][4] */
static void print_matrix(int (*m)[4], int rows)
{
    int r;
    int c;

    for (r = 0; r < rows; r++)
    {
        for (c = 0; c < 4; c++)
        {
            printf("%3d", m[r][c]);
        }
        printf("\n");
    }
}

int main(void)
{
    int arr[5] = {1, 2, 3, 4, 5};
    int m[3][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}};
    char s1[] = "hi";                       /* array of 3 chars, a writable copy */
    const char *s2 = "hi";                  /* pointer to a read-only literal */

    printf("sizeof(arr)=%u ARRAY_SIZE=%u\n", (unsigned)sizeof(arr), (unsigned)ARRAY_SIZE(arr));
    f(arr);
    printf("arr   =%p  arr+1   =%p (+%u)\n", (void *)arr, (void *)(arr + 1), (unsigned)sizeof(int));
    printf("&arr  =%p  &arr+1  =%p (+%u, whole array)\n", (void *)&arr, (void *)(&arr + 1), (unsigned)sizeof(arr));
    printf("array length via pointer math: (&arr)[1] - arr = %d\n", (int)((&arr)[1] - arr));

    printf("m[1][2]=%d *(*(m+1)+2)=%d sizeof(m[0])=%u\n", m[1][2], *(*(m + 1) + 2), (unsigned)sizeof(m[0]));
    print_matrix(m, 3);

    printf("sizeof(s1)=%u (array) sizeof(s2)=%u (pointer)\n", (unsigned)sizeof(s1), (unsigned)sizeof(s2));
    s1[0] = 'H';                            /* fine */
    /* ((char *)s2)[0] = 'H';  UB - may crash, literal is in read-only memory */
    printf("s1=%s s2=%s\n", s1, s2);
    return 0;
}
