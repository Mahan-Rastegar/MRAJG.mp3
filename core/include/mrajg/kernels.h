/**
 * @file kernels.h
 * @brief Tiny arithmetic kernels with a portable C reference and an x86-64 ASM twin.
 *
 * Every kernel has two implementations with *identical* semantics:
 *   - mrajg_ref_*  : portable C (always built; this is the specification)
 *   - mrajg_asm_*  : hand-written assembly (asm/x86_64/kernels.asm)
 * The unprefixed names (mrajg_clamp_i32, ...) dispatch at compile time:
 * the ASM version when MRAJG_USE_ASM is defined, the reference otherwise.
 * tests/c/test_kernels_diff.c proves (exhaustively where feasible) that both agree.
 */
#ifndef MRAJG_KERNELS_H
#define MRAJG_KERNELS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** max(lo, min(x, hi)) evaluated as min(max(x, lo), hi); total (lo > hi yields hi). */
int32_t mrajg_ref_clamp_i32(int32_t x, int32_t lo, int32_t hi);
int32_t mrajg_asm_clamp_i32(int32_t x, int32_t lo, int32_t hi);

/** Returns n / 10; stores n % 10 in *rem when rem != NULL. */
uint32_t mrajg_ref_divmod10_u32(uint32_t n, uint32_t *rem);
uint32_t mrajg_asm_divmod10_u32(uint32_t n, uint32_t *rem);

/**
 * floor(num * width / den) clamped to [0, width]:
 * 0 when den == 0, width when num >= den. Used for progress-bar pixels.
 */
uint32_t mrajg_ref_scale_u32(uint32_t num, uint32_t den, uint32_t width);
uint32_t mrajg_asm_scale_u32(uint32_t num, uint32_t den, uint32_t width);

/**
 * Battery charge in percent from the ADC pin voltage in millivolts.
 * The pin sits behind a 1:2 divider, so V_bat = 2 * pin_mv.
 * 3350 mV (or less) -> 0 %, 4150 mV (or more) -> 100 %, linear in between
 * with 8 mV per percent: pct = clamp((2*pin_mv - 3350) / 8, 0, 100).
 */
uint8_t mrajg_ref_battery_pct(uint16_t pin_mv);
uint8_t mrajg_asm_battery_pct(uint16_t pin_mv);

#ifdef MRAJG_USE_ASM
#define mrajg_clamp_i32 mrajg_asm_clamp_i32
#define mrajg_divmod10_u32 mrajg_asm_divmod10_u32
#define mrajg_scale_u32 mrajg_asm_scale_u32
#define mrajg_battery_pct mrajg_asm_battery_pct
#else
#define mrajg_clamp_i32 mrajg_ref_clamp_i32
#define mrajg_divmod10_u32 mrajg_ref_divmod10_u32
#define mrajg_scale_u32 mrajg_ref_scale_u32
#define mrajg_battery_pct mrajg_ref_battery_pct
#endif

#ifdef __cplusplus
}
#endif
#endif /* MRAJG_KERNELS_H */
