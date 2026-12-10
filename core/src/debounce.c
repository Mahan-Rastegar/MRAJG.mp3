#include "mrajg/debounce.h"

bool mrajg_debounce_accept(mrajg_debounce_t *d, uint32_t now_ms, uint32_t window_ms)
{
    if (d->armed && (uint32_t)(now_ms - d->last_ms) <= window_ms) {
        return false;
    }
    d->last_ms = now_ms;
    d->armed = true;
    return true;
}
