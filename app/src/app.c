#include "mrajg/app.h"

/* Map nav list kinds onto the database's group/list kinds. Returns 0 on success. */
static int piece_list(uint8_t kind, uint32_t *dbkind)
{
    switch (kind) {
    case MRAJG_LIST_ALL_PIECES:
        *dbkind = MRAJG_DB_LIST_ALL;
        return 0;
    case MRAJG_LIST_COMPOSER_PIECES:
        *dbkind = MRAJG_DB_LIST_COMPOSER;
        return 0;
    case MRAJG_LIST_ERA_PIECES:
        *dbkind = MRAJG_DB_LIST_ERA;
        return 0;
    default:
        return -1;
    }
}

int32_t mrajg_app_init(mrajg_app_t *app, const mrajg_hal_t *hal, const MrajgSource *src)
{
    int32_t rc = MRAJG_DB_E_NULL;
    mrajg_nav_init(&app->nav);
    mrajg_evq_init(&app->queue);
    app->db_ok = 0;
    app->hal = *hal;
    if (src != NULL) {
        rc = mrajg_db_open(src, &app->db);
        app->db_ok = (rc == 0);
    }
    return rc;
}

bool mrajg_app_post(mrajg_app_t *app, uint8_t type, uint32_t arg)
{
    mrajg_event_t e = {type, arg};
    return mrajg_evq_push(&app->queue, e);
}

uint32_t mrajg_app_list_len(const mrajg_app_t *app, uint8_t kind, uint32_t arg)
{
    uint32_t dbk;
    int64_t n;
    if (!app->db_ok) {
        return 0u;
    }
    if (kind == MRAJG_LIST_COMPOSERS) {
        return mrajg_db_group_count(&app->db, MRAJG_DB_COMPOSERS);
    }
    if (kind == MRAJG_LIST_ERAS) {
        return mrajg_db_group_count(&app->db, MRAJG_DB_ERAS);
    }
    if (piece_list(kind, &dbk) != 0) {
        return 0u;
    }
    n = mrajg_db_list_len(&app->db, dbk, arg);
    return n > 0 ? (uint32_t)n : 0u;
}

int32_t mrajg_app_piece_id(const mrajg_app_t *app, uint8_t kind, uint32_t arg, uint32_t rank, uint32_t *id)
{
    uint32_t dbk;
    if (!app->db_ok) {
        return MRAJG_DB_E_NULL;
    }
    if (piece_list(kind, &dbk) != 0) {
        return MRAJG_DB_E_RANGE;
    }
    return mrajg_db_list_id(&app->db, dbk, arg, rank, id);
}

int32_t mrajg_app_label(const mrajg_app_t *app, uint8_t kind, uint32_t arg, uint32_t rank, char *buf, uint32_t cap)
{
    uint32_t id;
    int32_t rc;
    if (!app->db_ok) {
        return MRAJG_DB_E_NULL;
    }
    if (kind == MRAJG_LIST_COMPOSERS) {
        return mrajg_db_group_name(&app->db, MRAJG_DB_COMPOSERS, rank, buf, cap);
    }
    if (kind == MRAJG_LIST_ERAS) {
        return mrajg_db_group_name(&app->db, MRAJG_DB_ERAS, rank, buf, cap);
    }
    rc = mrajg_app_piece_id(app, kind, arg, rank, &id);
    if (rc != 0) {
        return rc;
    }
    return mrajg_db_piece_field(&app->db, id, MRAJG_DB_F_TITLE, buf, cap);
}

static void do_play(mrajg_app_t *app, const mrajg_fx_t *fx)
{
    char path[256];
    uint32_t id;
    if (app->hal.play != NULL &&
        mrajg_app_piece_id(app, fx->play_kind, fx->play_arg, fx->play_pos, &id) == 0 &&
        mrajg_db_piece_field(&app->db, id, MRAJG_DB_F_PATH, path, (uint32_t)sizeof path) >= 0) {
        app->hal.play(app->hal.ctx, path);
    }
}

void mrajg_app_dispatch(mrajg_app_t *app, mrajg_event_t ev)
{
    mrajg_fx_t fx = mrajg_nav_step(&app->nav, ev);
    const mrajg_hal_t *h = &app->hal;

    if (fx.flags & MRAJG_FX_SET_VOLUME && h->set_volume != NULL) {
        h->set_volume(h->ctx, app->nav.volume);
    }
    if (fx.flags & MRAJG_FX_PAUSE_TOGGLE && h->pause_toggle != NULL) {
        h->pause_toggle(h->ctx);
    }
    if (fx.flags & MRAJG_FX_PLAY) {
        do_play(app, &fx);
    }
    if (fx.flags & MRAJG_FX_LOAD_LIST) {
        /* HAL contract of nav.h: LIST_LOADED is delivered before any other event. */
        mrajg_event_t loaded = {MRAJG_EV_LIST_LOADED, mrajg_app_list_len(app, fx.list_kind, fx.list_arg)};
        fx.flags |= mrajg_nav_step(&app->nav, loaded).flags;
    }
    if (fx.flags & MRAJG_FX_RESTART && h->restart != NULL) {
        h->restart(h->ctx);
    }
    if (fx.flags & MRAJG_FX_SD_REMOUNT && h->remount != NULL) {
        h->remount(h->ctx);
    }
    if (fx.flags & MRAJG_FX_REDRAW && h->redraw != NULL) {
        h->redraw(h->ctx, app);
    }
    if (fx.flags & MRAJG_FX_SLEEP && h->sleep != NULL) {
        h->sleep(h->ctx);
    }
}

unsigned mrajg_app_poll(mrajg_app_t *app)
{
    unsigned n = 0;
    mrajg_event_t ev;
    while (mrajg_evq_pop(&app->queue, &ev)) {
        mrajg_app_dispatch(app, ev);
        n++;
    }
    return n;
}
