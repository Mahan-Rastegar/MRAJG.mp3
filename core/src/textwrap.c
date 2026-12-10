#include "mrajg/textwrap.h"

static int is_cont(char c)
{
    return (((unsigned char)c) & 0xC0u) == 0x80u;
}

size_t mrajg_wrap(const char *s, size_t len, size_t width, mrajg_span_t *out, size_t max_spans)
{
    size_t n = 0;
    size_t pos = 0;
    if (s == 0 || out == 0 || width == 0u) {
        return 0u;
    }
    while (n < max_spans) {
        while (pos < len && s[pos] == ' ') {
            pos++;
        }
        if (pos >= len) {
            break;
        }
        size_t remaining = len - pos;
        size_t take;
        size_t skip;
        if (remaining <= width) {
            take = remaining;
            skip = remaining;
        } else {
            size_t k = width;
            while (k > 0u && s[pos + k] != ' ') {
                k--;
            }
            if (k == 0u) { /* no space: hard break on a character boundary */
                k = width;
                while (k > 0u && is_cont(s[pos + k])) {
                    k--;
                }
                if (k == 0u) {
                    k = width;
                }
            }
            take = k;
            skip = k;
        }
        while (take > 0u && s[pos + take - 1u] == ' ') {
            take--;
        }
        out[n].start = pos;
        out[n].len = take;
        n++;
        pos += skip;
    }
    return n;
}
