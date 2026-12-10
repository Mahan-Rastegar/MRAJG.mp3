#include "mrajg/nav.h"
#include "mrajg/pager.h"
#include "mrajg/queue.h"
#include "mrajg/volume.h"

static mrajg_fx_t no_fx(void)
{
    mrajg_fx_t f;
    f.flags = 0u;
    f.list_kind = MRAJG_LIST_NONE;
    f.list_arg = 0u;
    f.play_kind = MRAJG_LIST_NONE;
    f.play_arg = 0u;
    f.play_pos = 0u;
    return f;
}

uint32_t mrajg_nav_depth(uint8_t screen)
{
    switch (screen) {
    case MRAJG_SCR_HOME:
        return 0u;
    case MRAJG_SCR_FILTERED:
        return 2u;
    case MRAJG_SCR_PLAYING:
        return 3u;
    default:
        return 1u;
    }
}

void mrajg_nav_init(mrajg_nav_t *s)
{
    s->screen = MRAJG_SCR_HOME;
    s->locked = 0u;
    s->volume = (uint8_t)MRAJG_VOLUME_DEFAULT;
    s->battery_pct = 100u;
    s->idle_ticks = 0u;
    s->playing = 0u;
    s->paused = 0u;
    s->home_cursor = 0u;
    s->filter_kind = MRAJG_LIST_COMPOSER_PIECES;
    s->q_kind = MRAJG_LIST_NONE;
    s->q_origin = MRAJG_SCR_PIECES;
    s->cursor = 0u;
    s->list_len = MRAJG_HOME_ITEMS;
    s->group_cursor = 0u;
    s->group_sel = 0u;
    s->q_arg = 0u;
    s->q_len = 0u;
    s->q_pos = 0u;
}

int mrajg_nav_invariant(const mrajg_nav_t *s)
{
    if (s->screen >= MRAJG_SCR_COUNT) {
        return 0;
    }
    if (s->volume > MRAJG_VOLUME_MAX || s->battery_pct > 100u) {
        return 0;
    }
    if (s->locked > 1u || s->playing > 1u || s->paused > 1u) {
        return 0;
    }
    if (s->home_cursor >= MRAJG_HOME_ITEMS) {
        return 0;
    }
    if (!(s->list_len == 0u || s->cursor < s->list_len)) {
        return 0;
    }
    if (s->screen == MRAJG_SCR_HOME && s->list_len != MRAJG_HOME_ITEMS) {
        return 0;
    }
    if (s->screen == MRAJG_SCR_SETTINGS && s->list_len != MRAJG_SETTINGS_ITEMS) {
        return 0;
    }
    if (s->playing && !(s->q_len > 0u && s->q_pos < s->q_len)) {
        return 0;
    }
    if (s->screen == MRAJG_SCR_PLAYING && !s->playing) {
        return 0;
    }
    if (s->filter_kind != MRAJG_LIST_COMPOSER_PIECES && s->filter_kind != MRAJG_LIST_ERA_PIECES) {
        return 0;
    }
    if (s->q_origin != MRAJG_SCR_PIECES && s->q_origin != MRAJG_SCR_FILTERED) {
        return 0;
    }
    if (s->q_origin == MRAJG_SCR_FILTERED && s->q_kind != MRAJG_LIST_COMPOSER_PIECES &&
        s->q_kind != MRAJG_LIST_ERA_PIECES) {
        return 0;
    }
    return 1;
}

/* ---- helpers ---------------------------------------------------------- */

static int is_list_screen(uint8_t scr)
{
    return scr == MRAJG_SCR_PIECES || scr == MRAJG_SCR_COMPOSERS || scr == MRAJG_SCR_ERAS ||
           scr == MRAJG_SCR_FILTERED;
}

static void go_home(mrajg_nav_t *s)
{
    s->screen = MRAJG_SCR_HOME;
    s->cursor = s->home_cursor;
    s->list_len = MRAJG_HOME_ITEMS;
}

/* Enter a list screen whose content must be loaded by the HAL. */
static void enter_list(mrajg_nav_t *s, mrajg_fx_t *fx, uint8_t screen, uint32_t cursor, uint8_t kind,
                       uint32_t arg)
{
    s->screen = screen;
    s->cursor = cursor;
    s->list_len = 0u; /* pending until LIST_LOADED */
    fx->flags |= MRAJG_FX_LOAD_LIST | MRAJG_FX_REDRAW;
    fx->list_kind = kind;
    fx->list_arg = arg;
}

static void emit_play(const mrajg_nav_t *s, mrajg_fx_t *fx)
{
    fx->flags |= MRAJG_FX_PLAY | MRAJG_FX_REDRAW;
    fx->play_kind = s->q_kind;
    fx->play_arg = s->q_arg;
    fx->play_pos = s->q_pos;
}

/* Precondition: len > 0 and pos < len. */
static void start_play(mrajg_nav_t *s, mrajg_fx_t *fx, uint8_t kind, uint32_t arg, uint32_t len,
                       uint32_t pos, uint8_t origin)
{
    s->q_kind = kind;
    s->q_arg = arg;
    s->q_len = len;
    s->q_pos = pos;
    s->q_origin = origin;
    s->playing = 1u;
    s->paused = 0u;
    s->screen = MRAJG_SCR_PLAYING;
    emit_play(s, fx);
}

static void queue_move(mrajg_nav_t *s, mrajg_fx_t *fx, int forward)
{
    if (!s->playing) {
        return;
    }
    s->q_pos = forward ? mrajg_queue_next(s->q_pos, s->q_len) : mrajg_queue_prev(s->q_pos, s->q_len);
    s->paused = 0u;
    emit_play(s, fx);
}

static void on_select(mrajg_nav_t *s, mrajg_fx_t *fx)
{
    switch (s->screen) {
    case MRAJG_SCR_HOME:
        s->home_cursor = (uint8_t)s->cursor; /* cursor < 4 by invariant */
        switch (s->cursor) {
        case 0:
            enter_list(s, fx, MRAJG_SCR_PIECES, 0u, MRAJG_LIST_ALL_PIECES, 0u);
            break;
        case 1:
            enter_list(s, fx, MRAJG_SCR_COMPOSERS, 0u, MRAJG_LIST_COMPOSERS, 0u);
            break;
        case 2:
            enter_list(s, fx, MRAJG_SCR_ERAS, 0u, MRAJG_LIST_ERAS, 0u);
            break;
        default:
            s->screen = MRAJG_SCR_SETTINGS;
            s->cursor = 0u;
            s->list_len = MRAJG_SETTINGS_ITEMS;
            fx->flags |= MRAJG_FX_REDRAW;
            break;
        }
        break;
    case MRAJG_SCR_PIECES:
        if (s->list_len > 0u) {
            start_play(s, fx, MRAJG_LIST_ALL_PIECES, 0u, s->list_len, s->cursor, MRAJG_SCR_PIECES);
        }
        break;
    case MRAJG_SCR_COMPOSERS:
    case MRAJG_SCR_ERAS:
        if (s->list_len > 0u) {
            s->group_cursor = s->cursor;
            s->group_sel = s->cursor;
            s->filter_kind = (s->screen == MRAJG_SCR_COMPOSERS) ? MRAJG_LIST_COMPOSER_PIECES
                                                               : MRAJG_LIST_ERA_PIECES;
            enter_list(s, fx, MRAJG_SCR_FILTERED, 0u, s->filter_kind, s->group_sel);
        }
        break;
    case MRAJG_SCR_FILTERED:
        if (s->list_len > 0u) {
            start_play(s, fx, s->filter_kind, s->group_sel, s->list_len, s->cursor, MRAJG_SCR_FILTERED);
        }
        break;
    case MRAJG_SCR_SETTINGS:
        if (s->cursor == 0u) {
            fx->flags |= MRAJG_FX_RESTART;
        } else if (s->cursor == 1u) {
            fx->flags |= MRAJG_FX_SD_REMOUNT;
        } else {
            fx->flags |= MRAJG_FX_SLEEP;
        }
        break;
    default:
        break;
    }
}

static void on_back(mrajg_nav_t *s, mrajg_fx_t *fx)
{
    switch (s->screen) {
    case MRAJG_SCR_HOME:
        if (s->playing) {
            s->screen = MRAJG_SCR_PLAYING;
            fx->flags |= MRAJG_FX_REDRAW;
        }
        break;
    case MRAJG_SCR_PIECES:
    case MRAJG_SCR_COMPOSERS:
    case MRAJG_SCR_ERAS:
    case MRAJG_SCR_SETTINGS:
        go_home(s);
        fx->flags |= MRAJG_FX_REDRAW;
        break;
    case MRAJG_SCR_FILTERED:
        if (s->filter_kind == MRAJG_LIST_COMPOSER_PIECES) {
            enter_list(s, fx, MRAJG_SCR_COMPOSERS, s->group_cursor, MRAJG_LIST_COMPOSERS, 0u);
        } else {
            enter_list(s, fx, MRAJG_SCR_ERAS, s->group_cursor, MRAJG_LIST_ERAS, 0u);
        }
        break;
    case MRAJG_SCR_PLAYING:
        if (s->q_origin == MRAJG_SCR_FILTERED) {
            s->filter_kind = s->q_kind; /* queue kind is a *_PIECES kind when origin is FILTERED */
            s->group_sel = s->q_arg;
            s->group_cursor = s->q_arg;
            enter_list(s, fx, MRAJG_SCR_FILTERED, s->q_pos, s->q_kind, s->q_arg);
        } else {
            enter_list(s, fx, MRAJG_SCR_PIECES, s->q_pos, MRAJG_LIST_ALL_PIECES, 0u);
        }
        break;
    default:
        break;
    }
}

static void on_user_event(mrajg_nav_t *s, mrajg_event_t ev, mrajg_fx_t *fx)
{
    switch (ev.type) {
    case MRAJG_EV_SCROLL_UP:
    case MRAJG_EV_SCROLL_DOWN:
        if (is_list_screen(s->screen) || s->screen == MRAJG_SCR_HOME || s->screen == MRAJG_SCR_SETTINGS) {
            uint32_t c = mrajg_cursor_step(s->cursor, s->list_len, ev.type == MRAJG_EV_SCROLL_DOWN ? 1 : -1);
            if (c != s->cursor) {
                s->cursor = c;
                fx->flags |= MRAJG_FX_REDRAW;
            }
        }
        break;
    case MRAJG_EV_SELECT:
        on_select(s, fx);
        break;
    case MRAJG_EV_BACK:
        on_back(s, fx);
        break;
    case MRAJG_EV_PLAY_PAUSE:
        if (s->playing) {
            s->paused = (uint8_t)!s->paused;
            fx->flags |= MRAJG_FX_PAUSE_TOGGLE | MRAJG_FX_REDRAW;
        }
        break;
    case MRAJG_EV_NEXT:
        queue_move(s, fx, 1);
        break;
    case MRAJG_EV_PREV:
        queue_move(s, fx, 0);
        break;
    case MRAJG_EV_VOL_UP:
        s->volume = mrajg_volume_up(s->volume);
        fx->flags |= MRAJG_FX_SET_VOLUME | MRAJG_FX_REDRAW;
        break;
    case MRAJG_EV_VOL_DOWN:
        s->volume = mrajg_volume_down(s->volume);
        fx->flags |= MRAJG_FX_SET_VOLUME | MRAJG_FX_REDRAW;
        break;
    default:
        break;
    }
}

static int is_user_event(uint8_t t)
{
    return (t >= MRAJG_EV_SCROLL_UP && t <= MRAJG_EV_VOL_DOWN) || t == MRAJG_EV_POWER;
}

mrajg_fx_t mrajg_nav_step(mrajg_nav_t *s, mrajg_event_t ev)
{
    mrajg_fx_t fx = no_fx();

    if (is_user_event(ev.type)) {
        s->idle_ticks = 0u;
    }

    switch (ev.type) {
    case MRAJG_EV_HOLD_TOGGLE:
        s->locked = (uint8_t)!s->locked;
        fx.flags |= MRAJG_FX_REDRAW;
        break;
    case MRAJG_EV_POWER:
        fx.flags |= MRAJG_FX_SLEEP;
        break;
    case MRAJG_EV_LIST_LOADED:
        if (is_list_screen(s->screen)) {
            s->list_len = ev.arg;
            if (ev.arg == 0u) {
                s->cursor = 0u;
            } else if (s->cursor >= ev.arg) {
                s->cursor = ev.arg - 1u;
            }
            fx.flags |= MRAJG_FX_REDRAW;
        }
        break;
    case MRAJG_EV_TRACK_ENDED:
        queue_move(s, &fx, 1);
        break;
    case MRAJG_EV_TICK:
        if (!s->playing && s->idle_ticks < 255u) {
            s->idle_ticks++;
        }
        if (!s->playing && s->idle_ticks > MRAJG_IDLE_TICKS_MAX) {
            fx.flags |= MRAJG_FX_SLEEP;
        }
        break;
    case MRAJG_EV_BATTERY:
        s->battery_pct = (uint8_t)(ev.arg > 100u ? 100u : ev.arg);
        fx.flags |= MRAJG_FX_REDRAW;
        if (s->battery_pct == 0u) {
            fx.flags |= MRAJG_FX_SLEEP;
        }
        break;
    default:
        if (!s->locked && is_user_event(ev.type)) {
            on_user_event(s, ev, &fx);
        }
        break;
    }
    return fx;
}
