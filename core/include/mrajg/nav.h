/**
 * @file nav.h
 * @brief The UI state machine: (state, event) -> (state', effects).
 *
 * Pure, allocation-free, hardware-free and deterministic. It replaces the
 * nest of ISR-mutated globals (screen, y, w, z, navY, argv, flags...) of the
 * original firmware. A HAL feeds events in and performs the returned effects.
 * The same transition function is modelled 1:1 in lean/MRAJG/Nav.lean, where
 * the invariants listed in docs/formal-verification.md are proved.
 *
 *   HOME ──SELECT──► PIECES ───────────SELECT──────────────► PLAYING
 *    │ │ │            COMPOSERS ─SELECT─► FILTERED ─SELECT──►   ▲
 *    │ │ └──────────► ERAS      ─SELECT─► FILTERED ─SELECT──────┘
 *    │ └────────────► SETTINGS (restart / re-mount SD / sleep)
 *    └─(BACK, only while a track is playing)───────────────────► PLAYING
 *   BACK goes up one level; from PLAYING it returns to the list it came from.
 */
#ifndef MRAJG_NAV_H
#define MRAJG_NAV_H
#include <stdint.h>
#include "mrajg/event.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MRAJG_SCR_HOME = 0,
    MRAJG_SCR_PIECES,    /**< all pieces, ordered by composer then title */
    MRAJG_SCR_COMPOSERS,
    MRAJG_SCR_ERAS,
    MRAJG_SCR_SETTINGS,
    MRAJG_SCR_FILTERED,  /**< pieces of one composer or one era */
    MRAJG_SCR_PLAYING,
    MRAJG_SCR_COUNT
} mrajg_screen_t;

/** Which list a screen shows / a queue plays from. Matches the store's list kinds. */
typedef enum {
    MRAJG_LIST_NONE = 0,
    MRAJG_LIST_ALL_PIECES,
    MRAJG_LIST_COMPOSERS,
    MRAJG_LIST_ERAS,
    MRAJG_LIST_COMPOSER_PIECES, /**< arg = composer index */
    MRAJG_LIST_ERA_PIECES       /**< arg = era index */
} mrajg_list_kind_t;

#define MRAJG_HOME_ITEMS 4u     /**< Pieces, Composers, Eras, Settings */
#define MRAJG_SETTINGS_ITEMS 3u /**< Restart, Re-mount SD, Sleep */
#define MRAJG_IDLE_TICKS_MAX 5u /**< ticks (5 s each) of inactivity before sleep */

/** Effect flags returned by mrajg_nav_step(). */
enum {
    MRAJG_FX_REDRAW = 1u << 0,
    MRAJG_FX_LOAD_LIST = 1u << 1,   /**< load list_kind/list_arg, then send LIST_LOADED(len) */
    MRAJG_FX_PLAY = 1u << 2,        /**< start item play_pos of list play_kind/play_arg */
    MRAJG_FX_PAUSE_TOGGLE = 1u << 3,
    MRAJG_FX_SET_VOLUME = 1u << 4,
    MRAJG_FX_SLEEP = 1u << 5,
    MRAJG_FX_RESTART = 1u << 6,
    MRAJG_FX_SD_REMOUNT = 1u << 7
};

typedef struct {
    uint8_t screen;      /**< mrajg_screen_t */
    uint8_t locked;      /**< hold switch engaged */
    uint8_t volume;      /**< 0..MRAJG_VOLUME_MAX */
    uint8_t battery_pct; /**< 0..100 */
    uint8_t idle_ticks;  /**< saturating */
    uint8_t playing;     /**< a track is loaded (playing or paused) */
    uint8_t paused;
    uint8_t home_cursor; /**< remembered HOME item, < MRAJG_HOME_ITEMS */
    uint8_t filter_kind; /**< LIST_COMPOSER_PIECES or LIST_ERA_PIECES (valid in FILTERED) */
    uint8_t q_kind;      /**< list kind of the play queue */
    uint8_t q_origin;    /**< screen BACK returns to from PLAYING: PIECES or FILTERED */
    uint32_t cursor;     /**< selected item of the current list screen */
    uint32_t list_len;   /**< items in the current list; 0 while a load is pending */
    uint32_t group_cursor; /**< COMPOSERS/ERAS cursor to restore when leaving FILTERED */
    uint32_t group_sel;  /**< composer/era index shown in FILTERED */
    uint32_t q_arg;      /**< composer/era index of the play queue */
    uint32_t q_len;      /**< items in the play queue */
    uint32_t q_pos;      /**< item currently loaded; < q_len whenever playing */
} mrajg_nav_t;

typedef struct {
    uint32_t flags;      /**< MRAJG_FX_* */
    uint8_t list_kind;   /**< valid with FX_LOAD_LIST */
    uint32_t list_arg;
    uint8_t play_kind;   /**< valid with FX_PLAY */
    uint32_t play_arg;
    uint32_t play_pos;
} mrajg_fx_t;

void mrajg_nav_init(mrajg_nav_t *s);

/** Apply one event. Total: every (state, event) pair is handled; unknown events are ignored. */
mrajg_fx_t mrajg_nav_step(mrajg_nav_t *s, mrajg_event_t ev);

/** The structural invariant that every reachable state satisfies (checked by tests, proved in Lean). */
int mrajg_nav_invariant(const mrajg_nav_t *s);

/** Depth in the screen tree: HOME 0; PIECES/COMPOSERS/ERAS/SETTINGS 1; FILTERED 2; PLAYING 3. */
uint32_t mrajg_nav_depth(uint8_t screen);

#ifdef __cplusplus
}
#endif
#endif
