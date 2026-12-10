#include <string.h>
#include "mrajg/nav.h"
#include "mrajg_test.h"

/* Deterministic stand-in for the database: list sizes as a function of (kind,arg).
 * lean/Trace.lean uses the same function so both implementations can be compared. */
static uint32_t sim_list_len(uint8_t kind, uint32_t arg)
{
    return (kind * 7u + arg * 3u) % 23u;
}

static mrajg_fx_t send(mrajg_nav_t *s, uint8_t type, uint32_t arg)
{
    mrajg_event_t e = {type, arg};
    mrajg_fx_t fx = mrajg_nav_step(s, e);
    CHECK(mrajg_nav_invariant(s));
    return fx;
}

/* HAL contract: deliver LIST_LOADED right after FX_LOAD_LIST. */
static mrajg_fx_t send_h(mrajg_nav_t *s, uint8_t type, uint32_t arg)
{
    mrajg_fx_t fx = send(s, type, arg);
    if (fx.flags & MRAJG_FX_LOAD_LIST) {
        send(s, MRAJG_EV_LIST_LOADED, sim_list_len(fx.list_kind, fx.list_arg));
    }
    return fx;
}

static uint32_t fnv(uint32_t h, uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        h ^= (v >> (8 * i)) & 0xFFu;
        h *= 16777619u;
    }
    return h;
}

static uint32_t nav_hash(uint32_t h, const mrajg_nav_t *s, const mrajg_fx_t *fx)
{
    h = fnv(h, s->screen | (uint32_t)s->locked << 8 | (uint32_t)s->volume << 16 | (uint32_t)s->battery_pct << 24);
    h = fnv(h, s->idle_ticks | (uint32_t)s->playing << 8 | (uint32_t)s->paused << 16 | (uint32_t)s->home_cursor << 24);
    h = fnv(h, s->filter_kind | (uint32_t)s->q_kind << 8 | (uint32_t)s->q_origin << 16);
    h = fnv(h, s->cursor); h = fnv(h, s->list_len); h = fnv(h, s->group_cursor);
    h = fnv(h, s->group_sel); h = fnv(h, s->q_arg); h = fnv(h, s->q_len); h = fnv(h, s->q_pos);
    h = fnv(h, fx->flags); h = fnv(h, fx->list_kind | (uint32_t)fx->play_kind << 8);
    h = fnv(h, fx->list_arg); h = fnv(h, fx->play_arg); h = fnv(h, fx->play_pos);
    return h;
}

int main(int argc, char **argv)
{
    mrajg_nav_t s;
    mrajg_nav_init(&s);
    CHECK(mrajg_nav_invariant(&s));

    /* ---- scripted walk: HOME -> COMPOSERS -> FILTERED -> PLAYING -> back out ---- */
    send_h(&s, MRAJG_EV_SCROLL_DOWN, 0);
    CHECK(s.cursor == 1);
    mrajg_fx_t fx = send_h(&s, MRAJG_EV_SELECT, 0);
    CHECK(s.screen == MRAJG_SCR_COMPOSERS && (fx.flags & MRAJG_FX_LOAD_LIST) && fx.list_kind == MRAJG_LIST_COMPOSERS);
    CHECK(s.list_len == sim_list_len(MRAJG_LIST_COMPOSERS, 0) && s.home_cursor == 1);
    send_h(&s, MRAJG_EV_SCROLL_DOWN, 0);
    send_h(&s, MRAJG_EV_SCROLL_DOWN, 0);
    fx = send_h(&s, MRAJG_EV_SELECT, 0);
    CHECK(s.screen == MRAJG_SCR_FILTERED && fx.list_kind == MRAJG_LIST_COMPOSER_PIECES && fx.list_arg == 2);
    send_h(&s, MRAJG_EV_SCROLL_DOWN, 0);
    uint32_t pick = s.cursor;
    fx = send_h(&s, MRAJG_EV_SELECT, 0);
    CHECK(s.screen == MRAJG_SCR_PLAYING && (fx.flags & MRAJG_FX_PLAY));
    CHECK(fx.play_kind == MRAJG_LIST_COMPOSER_PIECES && fx.play_arg == 2 && fx.play_pos == pick);
    /* NEXT wraps inside the queue; volume works while playing */
    fx = send_h(&s, MRAJG_EV_NEXT, 0);
    CHECK((fx.flags & MRAJG_FX_PLAY) && fx.play_pos == (pick + 1) % s.q_len);
    send_h(&s, MRAJG_EV_PLAY_PAUSE, 0);
    CHECK(s.paused == 1);
    send_h(&s, MRAJG_EV_VOL_UP, 0);
    CHECK(s.volume == 13);
    /* BACK returns to the same filtered list with the cursor on the playing track */
    fx = send_h(&s, MRAJG_EV_BACK, 0);
    CHECK(s.screen == MRAJG_SCR_FILTERED && s.cursor == s.q_pos && fx.list_arg == 2 && s.playing);
    fx = send_h(&s, MRAJG_EV_BACK, 0);
    CHECK(s.screen == MRAJG_SCR_COMPOSERS && s.cursor == 2);
    send_h(&s, MRAJG_EV_BACK, 0);
    CHECK(s.screen == MRAJG_SCR_HOME && s.cursor == 1);
    send_h(&s, MRAJG_EV_BACK, 0); /* playing -> jumps to the player */
    CHECK(s.screen == MRAJG_SCR_PLAYING);

    /* ---- hold switch makes the device inert ---- */
    send_h(&s, MRAJG_EV_HOLD_TOGGLE, 0);
    mrajg_nav_t before = s;
    for (uint8_t t = MRAJG_EV_SCROLL_UP; t <= MRAJG_EV_VOL_DOWN; t++) {
        fx = send_h(&s, t, 0);
        CHECK(fx.flags == 0u);
        before.idle_ticks = s.idle_ticks;
        CHECK(memcmp(&before, &s, sizeof s) == 0);
    }
    fx = send_h(&s, MRAJG_EV_POWER, 0);
    CHECK(fx.flags & MRAJG_FX_SLEEP); /* power still works */
    send_h(&s, MRAJG_EV_HOLD_TOGGLE, 0);
    CHECK(!s.locked);

    /* ---- idle sleep only when nothing plays; battery; settings ---- */
    mrajg_nav_init(&s);
    for (int i = 0; i < 5; i++) CHECK(send(&s, MRAJG_EV_TICK, 0).flags == 0);
    CHECK(send(&s, MRAJG_EV_TICK, 0).flags & MRAJG_FX_SLEEP);
    send(&s, MRAJG_EV_SCROLL_DOWN, 0);
    CHECK(s.idle_ticks == 0);
    CHECK(send(&s, MRAJG_EV_BATTERY, 0).flags & MRAJG_FX_SLEEP);
    CHECK(send(&s, MRAJG_EV_BATTERY, 250).flags == MRAJG_FX_REDRAW && s.battery_pct == 100);
    mrajg_nav_init(&s);
    s.cursor = 3; send_h(&s, MRAJG_EV_SELECT, 0);
    CHECK(s.screen == MRAJG_SCR_SETTINGS && s.list_len == 3);
    send_h(&s, MRAJG_EV_SCROLL_DOWN, 0); send_h(&s, MRAJG_EV_SCROLL_DOWN, 0); send_h(&s, MRAJG_EV_SCROLL_DOWN, 0);
    CHECK(s.cursor == 2 && (send_h(&s, MRAJG_EV_SELECT, 0).flags & MRAJG_FX_SLEEP));
    CHECK(send(&s, 200, 0).flags == 0); /* unknown event ignored */

    /* ---- BACK strictly decreases depth from every screen other than HOME ---- */
    /* ---- random walk: invariant holds; BACK depth rule; optional trace hash ---- */
    uint32_t h = 2166136261u;
    long steps = argc > 1 ? atol(argv[1]) : 300000;
    mrajg_nav_init(&s);
    uint32_t seed = 12345u;
    for (long i = 0; i < steps; i++) {
        seed = seed * 1664525u + 1013904223u;
        uint8_t type = (uint8_t)(1u + (seed >> 24) % 15u); /* 1..15 */
        uint32_t arg = (type == MRAJG_EV_BATTERY) ? (seed >> 8) % 130u : (seed >> 8) % 40u;
        if (type == MRAJG_EV_LIST_LOADED) arg %= 25u;
        uint32_t d0 = mrajg_nav_depth(s.screen);
        uint8_t scr0 = s.screen;
        fx = send(&s, type, arg);
        if (type == MRAJG_EV_BACK && !s.locked && scr0 != MRAJG_SCR_HOME) {
            CHECK(mrajg_nav_depth(s.screen) < d0);
        }
        h = nav_hash(h, &s, &fx);
        if (fx.flags & MRAJG_FX_LOAD_LIST) {
            fx.flags = 0;
            mrajg_event_t e = {MRAJG_EV_LIST_LOADED, sim_list_len(fx.list_kind, fx.list_arg)};
            mrajg_fx_t fx2 = mrajg_nav_step(&s, e);
            CHECK(mrajg_nav_invariant(&s));
            h = nav_hash(h, &s, &fx2);
        }
    }
    printf("nav trace hash after %ld steps: %08x\n", steps, h);
    TEST_DONE();
}
