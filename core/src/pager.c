#include "mrajg/pager.h"
#include "mrajg/kernels.h"

uint32_t mrajg_cursor_step(uint32_t cursor, uint32_t len, int dir)
{
    if (len == 0u) {
        return 0u;
    }
    if (cursor >= len) {
        cursor = len - 1u;
    }
    if (dir > 0 && cursor + 1u < len) {
        return cursor + 1u;
    }
    if (dir < 0 && cursor > 0u) {
        return cursor - 1u;
    }
    return cursor;
}

uint32_t mrajg_page_of(uint32_t cursor)
{
    return mrajg_divmod10_u32(cursor, 0);
}

uint32_t mrajg_row_of(uint32_t cursor)
{
    uint32_t r;
    (void)mrajg_divmod10_u32(cursor, &r);
    return r;
}

uint32_t mrajg_page_count(uint32_t len)
{
    uint32_t r;
    uint32_t q = mrajg_divmod10_u32(len, &r);
    return r != 0u ? q + 1u : q;
}

uint32_t mrajg_page_len(uint32_t len, uint32_t page)
{
    if (page >= mrajg_page_count(len)) {
        return 0u;
    }
    /* page < ceil(len/10) so page*10 < len <= UINT32_MAX: no overflow. */
    uint32_t rest = len - page * MRAJG_PAGE_SIZE;
    return rest < MRAJG_PAGE_SIZE ? rest : MRAJG_PAGE_SIZE;
}
