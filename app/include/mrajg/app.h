/**
 * @file app.h
 * @brief Application layer shared by the firmware and the host simulator.
 *
 * Glue between the three verified layers:   events -> nav (C) -> effects -> { db (Rust), hal }.
 * It contains no policy of its own: every decision is made by mrajg_nav_step(); this layer only
 * *executes* the returned effects (loading lists from the database, resolving a piece to a file
 * path, calling the hardware abstraction).
 */
#ifndef MRAJG_APP_H
#define MRAJG_APP_H
#include <stddef.h>
#include "mrajg/event.h"
#include "mrajg/nav.h"
#include "mrajg_store.h"

#ifdef __cplusplus
extern "C" {
#endif

struct mrajg_app;

/** Hardware abstraction. Any callback may be NULL (then the effect is ignored). */
typedef struct {
    void *ctx;
    void (*play)(void *ctx, const char *path); /**< start decoding the file */
    void (*pause_toggle)(void *ctx);
    void (*set_volume)(void *ctx, uint8_t volume);
    void (*sleep)(void *ctx);
    void (*restart)(void *ctx);
    void (*remount)(void *ctx);
    void (*redraw)(void *ctx, const struct mrajg_app *app);
} mrajg_hal_t;

typedef struct mrajg_app {
    mrajg_nav_t nav;
    MrajgDb db;
    uint8_t db_ok; /**< 0: no usable database; every list is empty */
    mrajg_hal_t hal;
    mrajg_evq_t queue;
} mrajg_app_t;

/**
 * Initialise. @p src may be NULL (no database). Returns the database open error (0 or negative
 * MRAJG_DB_E_*); the app is usable either way.
 */
int32_t mrajg_app_init(mrajg_app_t *app, const mrajg_hal_t *hal, const MrajgSource *src);

/** ISR-safe: queue an event for the main loop. False if the queue is full. */
bool mrajg_app_post(mrajg_app_t *app, uint8_t type, uint32_t arg);

/** Main loop: process every queued event. Returns how many were handled. */
unsigned mrajg_app_poll(mrajg_app_t *app);

/** Process one event now (what poll does per event): step, execute effects, deliver LIST_LOADED. */
void mrajg_app_dispatch(mrajg_app_t *app, mrajg_event_t ev);

/** Number of items of a nav list (kind/arg as in mrajg_fx_t). 0 without a database. */
uint32_t mrajg_app_list_len(const mrajg_app_t *app, uint8_t kind, uint32_t arg);

/** Text of item @p rank of a nav list: piece title, or composer/era name. NUL-terminated, truncated to cap. */
int32_t mrajg_app_label(const mrajg_app_t *app, uint8_t kind, uint32_t arg, uint32_t rank, char *buf, uint32_t cap);

/** Piece id of item @p rank of a *piece* list. */
int32_t mrajg_app_piece_id(const mrajg_app_t *app, uint8_t kind, uint32_t arg, uint32_t rank, uint32_t *id);

#ifdef __cplusplus
}
#endif
#endif
