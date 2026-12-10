#include "mrajg/queue.h"

uint32_t mrajg_queue_next(uint32_t pos, uint32_t len)
{
    if (len == 0u) {
        return 0u;
    }
    return (pos < len && pos + 1u < len) ? pos + 1u : 0u;
}

uint32_t mrajg_queue_prev(uint32_t pos, uint32_t len)
{
    if (len == 0u) {
        return 0u;
    }
    return (pos > 0u && pos < len) ? pos - 1u : len - 1u;
}

uint32_t mrajg_rng_next(uint32_t *state)
{
    uint32_t x = *state != 0u ? *state : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

uint32_t mrajg_queue_random(uint32_t *rng, uint32_t pos, uint32_t len)
{
    if (len <= 1u) {
        return 0u;
    }
    uint32_t r = mrajg_rng_next(rng) % (len - 1u); /* [0, len-2] */
    return (pos < len && r >= pos) ? r + 1u : r;   /* skip `pos` */
}
