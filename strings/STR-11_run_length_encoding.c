/*
 * STR-11: Run-length encoding / decoding (string compression)
 *
 * INTERVIEW QUESTION
 *   "Compress a string by replacing each run of the same character with the
 *    character and the run length: 'aaabccddd' -> 'a3b1c2d3'. Write the decoder
 *    too. How big must the output buffer be in the worst case? How do you make
 *    sure you never write past it?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   RLE is the simplest compression scheme - used for images with large flat
 *   areas, sensor logs with repeated values, and as a warm-up for buffer safety.
 *   "aaabccddd" -> "a3b1c2d3". Variant (CTCI): return original if not shorter.
 *   Interview points: output buffer size (worst case 2x+ for counts >= 10),
 *   multi-digit counts, bounds checking with snprintf.
 *     - encode: measure each run, then append char + count
 *     - snprintf returns how many chars it WANTED to write; if that is >= the
 *       space left, the output was truncated -> report an error
 *     - decode: read the char, then all following digits as the count
 */

/**
 * Limitations and how they are worked around
 * 1. Digits in the INPUT break decoding:
 *      "a11" can't be told apart from "a" x 11. Use an escape byte, or binary RLE
 *      (count byte + value byte) for arbitrary data.
 * 2. Worst case grows the data:
 *      "abcd" -> "a1b1c1d1" is twice as long. Compare sizes and keep the original
 *      if RLE doesn't help.
 * 3. rle_decode's run count is an int built from digits with no overflow check:
 *      Limit the number of digits for untrusted input.
 * 4. On failure the output buffer holds a partial result - callers must check the
 *      return value.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* returns length or -1 */
int rle_encode(const char *in, char *out, size_t cap)
{
    size_t w = 0;                           /* bytes written so far */

    while (*in)
    {
        char c = *in;
        int run = 0;
        int n;

        while (*in == c)                    /* measure the run */
        {
            in++;
            run++;
        }
        n = snprintf(out + w, cap - w, "%c%d", c, run);
        if (n < 0 || (size_t)n >= cap - w)  /* didn't fit: truncated */
        {
            return -1;
        }
        w += (size_t)n;
    }
    out[w] = '\0';
    return (int)w;
}

int rle_decode(const char *in, char *out, size_t cap)
{
    size_t w = 0;

    while (*in)
    {
        char c = *in++;                     /* the character */
        int run = 0;

        while (isdigit((unsigned char)*in)) /* the (possibly multi-digit) count */
        {
            run = run * 10 + (*in++ - '0');
        }
        while (run--)
        {
            if (w + 1 >= cap)               /* keep room for '\0' */
            {
                return -1;
            }
            out[w++] = c;
        }
    }
    out[w] = '\0';
    return (int)w;
}

int main(void)
{
    const char *src = "aaabccddddddddddddx";
    char enc[64];
    char dec[64];

    rle_encode(src, enc, sizeof enc);
    rle_decode(enc, dec, sizeof dec);
    printf("encode: %s -> %s\n", src, enc);
    printf("decode: %s -> %s %s\n", enc, dec, strcmp(dec, src) ? "FAIL" : "PASS");
    printf("tiny buffer -> %d (expect -1)\n", rle_encode(src, enc, 4));
    return 0;
}
