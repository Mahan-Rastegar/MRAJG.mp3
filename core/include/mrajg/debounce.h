/** @file debounce.h  Wrap-safe button debounce (replaces the per-ISR copy-pasted code). */
#ifndef MRAJG_DEBOUNCE_H
#define MRAJG_DEBOUNCE_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define MRAJG_DEBOUNCE_MS 200u

typedef struct {
    uint32_t last_ms; /**< time of the last *accepted* edge */
    bool armed;       /**< false until the first edge has been accepted */
} mrajg_debounce_t;

#define MRAJG_DEBOUNCE_INIT {0u, false}

/**
 * Accept an edge at @p now_ms iff it is the first one or strictly more than
 * @p window_ms after the last accepted edge. The elapsed time uses unsigned
 * subtraction so it stays correct across the 32-bit millis() rollover (~49.7 d).
 * Rejected edges do NOT move the window (the original firmware extended the
 * lock-out on every bounce, so a noisy button could be locked out forever).
 */
bool mrajg_debounce_accept(mrajg_debounce_t *d, uint32_t now_ms, uint32_t window_ms);

#ifdef __cplusplus
}
#endif
#endif
