/** @file queue.h  Play-queue index arithmetic (in-bounds by construction). */
#ifndef MRAJG_QUEUE_H
#define MRAJG_QUEUE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/** Next position, wrapping to 0 after the last item. len == 0 -> 0. */
uint32_t mrajg_queue_next(uint32_t pos, uint32_t len);
/** Previous position, wrapping to len-1 before the first item. len == 0 -> 0. */
uint32_t mrajg_queue_prev(uint32_t pos, uint32_t len);

/** xorshift32 step. State 0 (a fixed point of xorshift) is replaced by a constant. */
uint32_t mrajg_rng_next(uint32_t *state);
/** Random position in [0, len) that differs from @p pos when len > 1. */
uint32_t mrajg_queue_random(uint32_t *rng, uint32_t pos, uint32_t len);

#ifdef __cplusplus
}
#endif
#endif
