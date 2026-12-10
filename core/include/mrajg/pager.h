/**
 * @file pager.h
 * @brief Cursor and page arithmetic for the 10-rows-per-screen list views.
 *
 * The UI keeps ONE linear cursor into a list of `len` items; page and row are
 * derived from it. (The original firmware kept page/row counters separately,
 * which allowed them to drift apart and mishandled lists whose length is a
 * multiple of 10.)
 */
#ifndef MRAJG_PAGER_H
#define MRAJG_PAGER_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define MRAJG_PAGE_SIZE 10u

/** Move the cursor by one (dir > 0: down, dir < 0: up, 0: stay), clamped to
 *  [0, len-1]. len == 0 -> 0. A cursor already >= len is first pulled to len-1. */
uint32_t mrajg_cursor_step(uint32_t cursor, uint32_t len, int dir);

/** Page that contains item @p cursor. */
uint32_t mrajg_page_of(uint32_t cursor);
/** Row (0..9) of item @p cursor within its page. */
uint32_t mrajg_row_of(uint32_t cursor);
/** Number of pages needed for @p len items (ceil(len / 10)). */
uint32_t mrajg_page_count(uint32_t len);
/** Number of items on page @p page (0 for pages past the end). */
uint32_t mrajg_page_len(uint32_t len, uint32_t page);

#ifdef __cplusplus
}
#endif
#endif
