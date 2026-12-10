/** @file timefmt.h  "M:SS" formatting without printf/heap. */
#ifndef MRAJG_TIMEFMT_H
#define MRAJG_TIMEFMT_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/** Worst case "71582788:15" + NUL. */
#define MRAJG_FMT_MSS_CAP 12u

/**
 * Format @p secs as "M:SS" (minutes are not wrapped into hours: 75 min -> "75:00").
 * Writes a NUL-terminated string and returns its length. If @p cap is too small
 * for the text plus NUL, writes "" (if cap > 0) and returns 0; never overruns.
 */
size_t mrajg_fmt_mss(uint32_t secs, char *buf, size_t cap);

#ifdef __cplusplus
}
#endif
#endif
