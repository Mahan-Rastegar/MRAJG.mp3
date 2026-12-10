/* Minimal test harness: CHECK() counts failures; main returns non-zero on any. */
#ifndef MRAJG_TEST_H
#define MRAJG_TEST_H
#include <stdio.h>
#include <stdlib.h>

static int mrajg_failures = 0;
static long mrajg_checks = 0;

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        mrajg_checks++;                                                                  \
        if (!(cond)) {                                                                   \
            mrajg_failures++;                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
            if (mrajg_failures > 20) exit(1);                                            \
        }                                                                                \
    } while (0)

#define TEST_DONE()                                                                      \
    do {                                                                                 \
        printf("%s: %ld checks, %d failures\n", __FILE__, mrajg_checks, mrajg_failures); \
        return mrajg_failures ? 1 : 0;                                                   \
    } while (0)

/* deterministic xorshift for property tests */
static unsigned int t_rng = 2463534242u;
__attribute__((unused)) static unsigned int t_rand(void)
{
    t_rng ^= t_rng << 13;
    t_rng ^= t_rng >> 17;
    t_rng ^= t_rng << 5;
    return t_rng;
}
#endif
