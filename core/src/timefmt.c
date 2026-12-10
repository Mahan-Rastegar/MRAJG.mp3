#include "mrajg/timefmt.h"
#include "mrajg/kernels.h"

size_t mrajg_fmt_mss(uint32_t secs, char *buf, size_t cap)
{
    if (buf == 0 || cap == 0u) {
        return 0u;
    }
    uint32_t rem = 0;
    uint32_t minutes = secs / 60u;
    uint32_t ss = secs % 60u;

    char digits[10];
    size_t nd = 0;
    uint32_t m = minutes;
    do {
        uint32_t d;
        m = mrajg_divmod10_u32(m, &d);
        digits[nd++] = (char)('0' + (int)d);
    } while (m != 0u);

    size_t need = nd + 3u; /* digits + ':' + 2 digits */
    if (need + 1u > cap) {
        buf[0] = '\0';
        return 0u;
    }
    size_t o = 0;
    while (nd > 0u) {
        buf[o++] = digits[--nd];
    }
    buf[o++] = ':';
    uint32_t tens = mrajg_divmod10_u32(ss, &rem);
    buf[o++] = (char)('0' + (int)tens);
    buf[o++] = (char)('0' + (int)rem);
    buf[o] = '\0';
    return o;
}
