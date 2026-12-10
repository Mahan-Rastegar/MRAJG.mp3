#include "mrajg/kernels.h"

int32_t mrajg_ref_clamp_i32(int32_t x, int32_t lo, int32_t hi)
{
    if (x < lo) {
        x = lo;
    }
    if (x > hi) {
        x = hi;
    }
    return x;
}

uint32_t mrajg_ref_divmod10_u32(uint32_t n, uint32_t *rem)
{
    uint32_t q = n / 10u;
    if (rem != 0) {
        *rem = n - q * 10u;
    }
    return q;
}

uint32_t mrajg_ref_scale_u32(uint32_t num, uint32_t den, uint32_t width)
{
    if (den == 0u) {
        return 0u;
    }
    if (num >= den) {
        return width;
    }
    return (uint32_t)(((uint64_t)num * (uint64_t)width) / (uint64_t)den);
}

uint8_t mrajg_ref_battery_pct(uint16_t pin_mv)
{
    uint32_t vbat = 2u * (uint32_t)pin_mv; /* <= 131070, no overflow */
    if (vbat <= 3350u) {
        return 0u;
    }
    uint32_t pct = (vbat - 3350u) / 8u;
    return (uint8_t)(pct > 100u ? 100u : pct);
}
