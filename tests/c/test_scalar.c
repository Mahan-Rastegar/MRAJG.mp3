#include <string.h>
#include "mrajg/debounce.h"
#include "mrajg/pager.h"
#include "mrajg/queue.h"
#include "mrajg/textwrap.h"
#include "mrajg/timefmt.h"
#include "mrajg/volume.h"
#include "mrajg/kernels.h"
#include "mrajg_test.h"

int main(void)
{
    /* volume: saturates, never leaves 0..21, inputs above max are pulled in */
    for (unsigned v = 0; v < 256; v++) {
        unsigned up = mrajg_volume_up((uint8_t)v), dn = mrajg_volume_down((uint8_t)v);
        CHECK(up <= 21u && dn <= 21u);
        if (v < 21) CHECK(up == v + 1);
        if (v >= 21) CHECK(up == 21u && dn == 20u);
        if (v > 0 && v <= 21) CHECK(dn == v - 1);
    }
    CHECK(mrajg_volume_down(0) == 0);

    /* battery */
    CHECK(mrajg_battery_pct(0) == 0);
    CHECK(mrajg_battery_pct(1675) == 0);  /* 3350 mV */
    CHECK(mrajg_battery_pct(1679) == 1);  /* 3358 mV */
    CHECK(mrajg_battery_pct(2075) == 100);/* 4150 mV */
    CHECK(mrajg_battery_pct(65535) == 100);
    for (unsigned mv = 1; mv < 65536; mv++)
        CHECK(mrajg_battery_pct((uint16_t)mv) >= mrajg_battery_pct((uint16_t)(mv - 1))); /* monotone */

    /* debounce: first edge accepted, bounces rejected, window not extended, wrap-safe */
    mrajg_debounce_t d = MRAJG_DEBOUNCE_INIT;
    CHECK(mrajg_debounce_accept(&d, 1000, 200));
    CHECK(!mrajg_debounce_accept(&d, 1100, 200));
    CHECK(!mrajg_debounce_accept(&d, 1200, 200));
    CHECK(mrajg_debounce_accept(&d, 1201, 200)); /* not extended by rejected edges */
    mrajg_debounce_t w = MRAJG_DEBOUNCE_INIT;
    CHECK(mrajg_debounce_accept(&w, 0xFFFFFFF0u, 200));
    CHECK(!mrajg_debounce_accept(&w, 0x00000010u, 200)); /* 32 ms later, across the rollover */
    CHECK(mrajg_debounce_accept(&w, 0x00000100u, 200));  /* 272 ms later */
    mrajg_debounce_t z = MRAJG_DEBOUNCE_INIT;
    CHECK(mrajg_debounce_accept(&z, 0, 200)); /* time 0 is a valid first edge */

    /* pager */
    CHECK(mrajg_page_count(0) == 0 && mrajg_page_count(1) == 1 && mrajg_page_count(10) == 1);
    CHECK(mrajg_page_count(11) == 2 && mrajg_page_count(20) == 2);
    CHECK(mrajg_page_count(0xFFFFFFFFu) == 429496730u);
    CHECK(mrajg_page_len(20, 1) == 10); /* original bug: len%10 == 0 -> 0 */
    CHECK(mrajg_page_len(25, 2) == 5 && mrajg_page_len(25, 3) == 0);
    CHECK(mrajg_page_len(0xFFFFFFFFu, 429496729u) == 5);
    for (uint32_t len = 0; len < 100; len++) {
        uint32_t sum = 0;
        for (uint32_t p = 0; p < mrajg_page_count(len); p++) {
            CHECK(mrajg_page_len(len, p) >= 1 && mrajg_page_len(len, p) <= 10);
            sum += mrajg_page_len(len, p);
        }
        CHECK(sum == len); /* pages partition the list */
        for (uint32_t c = 0; c < len; c++) CHECK(mrajg_page_of(c) * 10 + mrajg_row_of(c) == c);
    }
    CHECK(mrajg_cursor_step(0, 0, 1) == 0 && mrajg_cursor_step(5, 0, -1) == 0);
    CHECK(mrajg_cursor_step(0, 3, -1) == 0 && mrajg_cursor_step(2, 3, 1) == 2);
    CHECK(mrajg_cursor_step(1, 3, 1) == 2 && mrajg_cursor_step(1, 3, -1) == 0);
    CHECK(mrajg_cursor_step(99, 3, 0) == 2); /* stale cursor pulled in */
    CHECK(mrajg_cursor_step(0xFFFFFFFEu, 0xFFFFFFFFu, 1) == 0xFFFFFFFEu); /* no overflow */

    /* queue */
    CHECK(mrajg_queue_next(2, 3) == 0 && mrajg_queue_next(0, 3) == 1 && mrajg_queue_next(0, 0) == 0);
    CHECK(mrajg_queue_prev(0, 3) == 2 && mrajg_queue_prev(2, 3) == 1 && mrajg_queue_prev(9, 3) == 2);
    CHECK(mrajg_queue_next(0xFFFFFFFEu, 0xFFFFFFFFu) == 0);
    uint32_t rng = 1;
    for (int i = 0; i < 100000; i++) {
        uint32_t len = 1 + t_rand() % 50, pos = t_rand() % len;
        uint32_t r = mrajg_queue_random(&rng, pos, len);
        CHECK(r < len);
        if (len > 1) CHECK(r != pos);
    }
    uint32_t zero = 0;
    CHECK(mrajg_rng_next(&zero) != 0);

    /* timefmt */
    char b[MRAJG_FMT_MSS_CAP];
    CHECK(mrajg_fmt_mss(0, b, sizeof b) == 4 && strcmp(b, "0:00") == 0);
    CHECK(mrajg_fmt_mss(59, b, sizeof b) == 4 && strcmp(b, "0:59") == 0);
    CHECK(mrajg_fmt_mss(61, b, sizeof b) == 4 && strcmp(b, "1:01") == 0);
    CHECK(mrajg_fmt_mss(4500, b, sizeof b) == 5 && strcmp(b, "75:00") == 0);
    CHECK(mrajg_fmt_mss(0xFFFFFFFFu, b, sizeof b) == 11 && strcmp(b, "71582788:15") == 0);
    char s[5];
    CHECK(mrajg_fmt_mss(4500, s, sizeof s) == 0 && s[0] == '\0'); /* too small, no overrun */
    CHECK(mrajg_fmt_mss(5, s, sizeof s) == 4 && strcmp(s, "0:05") == 0);
    CHECK(mrajg_fmt_mss(5, 0, 0) == 0);

    /* textwrap */
    mrajg_span_t sp[8];
    const char *t = "Symphony No. 5 in C minor, Op. 67";
    size_t n = mrajg_wrap(t, strlen(t), 20, sp, 8);
    CHECK(n == 2 && sp[0].start == 0 && sp[0].len == 19 && sp[1].start == 20 && sp[1].len == 13);
    n = mrajg_wrap("abcdefghijklmnopqrstuvwxyz", 26, 10, sp, 8);
    CHECK(n == 3 && sp[0].len == 10 && sp[1].len == 10 && sp[2].len == 6);
    const char *u = "\xC5\xA1\xC5\xA1\xC5\xA1\xC5\xA1\xC5\xA1"; /* 5 x 2-byte chars */
    n = mrajg_wrap(u, 10, 5, sp, 8);
    CHECK(n == 3 && sp[0].len == 4 && sp[1].len == 4 && sp[2].len == 2); /* never splits a char */
    CHECK(mrajg_wrap("   ", 3, 5, sp, 8) == 0 && mrajg_wrap("a", 1, 0, sp, 8) == 0);
    CHECK(mrajg_wrap("a b c d e f", 11, 3, sp, 2) == 2); /* truncates to max_spans */
    /* property: spans in order, within width, non-empty, no leading/trailing space */
    for (int i = 0; i < 20000; i++) {
        char buf[64];
        size_t len = t_rand() % 63;
        for (size_t k = 0; k < len; k++) buf[k] = (t_rand() % 4 == 0) ? ' ' : (char)('a' + t_rand() % 26);
        size_t width = 1 + t_rand() % 12;
        mrajg_span_t o[64];
        size_t cnt = mrajg_wrap(buf, len, width, o, 64);
        size_t prev_end = 0;
        for (size_t k = 0; k < cnt; k++) {
            CHECK(o[k].len >= 1 && o[k].len <= width && o[k].start >= prev_end);
            CHECK(o[k].start + o[k].len <= len);
            CHECK(buf[o[k].start] != ' ' && buf[o[k].start + o[k].len - 1] != ' ');
            prev_end = o[k].start + o[k].len;
        }
        /* all non-space characters are covered exactly once */
        size_t nonspace = 0, covered = 0;
        for (size_t k = 0; k < len; k++) nonspace += buf[k] != ' ';
        for (size_t k = 0; k < cnt; k++)
            for (size_t j = 0; j < o[k].len; j++) covered += buf[o[k].start + j] != ' ';
        CHECK(nonspace == covered);
    }
    TEST_DONE();
}
