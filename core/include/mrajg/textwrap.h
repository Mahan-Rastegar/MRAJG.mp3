/** @file textwrap.h  Word-aware line wrapping for the playback title (byte based, UTF-8 safe). */
#ifndef MRAJG_TEXTWRAP_H
#define MRAJG_TEXTWRAP_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    size_t start; /**< byte offset into the input */
    size_t len;   /**< byte length (>= 1) */
} mrajg_span_t;

/**
 * Split s[0..len) into at most @p max_spans lines of at most @p width bytes.
 * Breaks at the last space inside the window when there is one, otherwise hard-breaks
 * (backing off to a UTF-8 character boundary). Spaces at line starts/ends are dropped.
 * Text that does not fit into max_spans lines is dropped. Returns the number of spans.
 * width == 0 or max_spans == 0 -> 0.
 */
size_t mrajg_wrap(const char *s, size_t len, size_t width, mrajg_span_t *out, size_t max_spans);

#ifdef __cplusplus
}
#endif
#endif
