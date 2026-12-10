/* Differential test: ASM kernels must equal the C reference. */
#include "mrajg/kernels.h"
#include "mrajg_test.h"

#ifdef MRAJG_USE_ASM
int main(void)
{
    /* divmod10: ALL 2^32 inputs */
    for (uint64_t n = 0; n <= 0xFFFFFFFFull; n++) {
        uint32_t ra, rr;
        uint32_t qa = mrajg_asm_divmod10_u32((uint32_t)n, &ra);
        uint32_t qr = (uint32_t)n / 10u;
        rr = (uint32_t)n % 10u;
        if (qa != qr || ra != rr) { CHECK(qa == qr && ra == rr); break; }
    }
    CHECK(mrajg_asm_divmod10_u32(1234, 0) == 123); /* NULL rem accepted */
    CHECK(mrajg_ref_divmod10_u32(1234, 0) == 123);

    /* battery: ALL 65536 inputs */
    for (uint32_t mv = 0; mv < 65536; mv++)
        CHECK(mrajg_asm_battery_pct((uint16_t)mv) == mrajg_ref_battery_pct((uint16_t)mv));

    /* clamp: edge grid + random, including lo > hi */
    int32_t e[] = {INT32_MIN, INT32_MIN + 1, -2, -1, 0, 1, 2, INT32_MAX - 1, INT32_MAX};
    for (unsigned a = 0; a < 9; a++)
        for (unsigned b = 0; b < 9; b++)
            for (unsigned c = 0; c < 9; c++)
                CHECK(mrajg_asm_clamp_i32(e[a], e[b], e[c]) == mrajg_ref_clamp_i32(e[a], e[b], e[c]));
    for (int i = 0; i < 5000000; i++) {
        int32_t x = (int32_t)t_rand(), lo = (int32_t)t_rand(), hi = (int32_t)t_rand();
        CHECK(mrajg_asm_clamp_i32(x, lo, hi) == mrajg_ref_clamp_i32(x, lo, hi));
    }

    /* scale: edges + random */
    uint32_t v[] = {0, 1, 2, 199, 200, 201, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFEu, 0xFFFFFFFFu};
    for (unsigned a = 0; a < 10; a++)
        for (unsigned b = 0; b < 10; b++)
            for (unsigned c = 0; c < 10; c++)
                CHECK(mrajg_asm_scale_u32(v[a], v[b], v[c]) == mrajg_ref_scale_u32(v[a], v[b], v[c]));
    for (int i = 0; i < 5000000; i++) {
        uint32_t n = t_rand(), dd = t_rand(), w = (i & 1) ? t_rand() : t_rand() % 4096;
        if (i % 3 == 0) n %= (dd ? dd : 1); /* bias toward num < den */
        CHECK(mrajg_asm_scale_u32(n, dd, w) == mrajg_ref_scale_u32(n, dd, w));
        CHECK(mrajg_ref_scale_u32(n, dd, w) <= w);
    }
    TEST_DONE();
}
#else
int main(void)
{
    printf("ASM not built on this architecture; skipped\n");
    return 0;
}
#endif
