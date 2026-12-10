/* Integration: C nav + C app glue + Rust MRDB reader (through the C ABI) + a recording mock HAL. */
#include <stdlib.h>
#include <string.h>
#include "mrajg/app.h"
#include "mrajg_test.h"

typedef struct { uint8_t *data; uint32_t len; } mem_t;

static int32_t mem_read(void *ctx, uint32_t off, uint8_t *buf, uint32_t len)
{
    const mem_t *m = ctx;
    if ((uint64_t)off + len > m->len) return -1;
    memcpy(buf, m->data + off, len);
    return 0;
}

typedef struct { char played[8][256]; int nplayed; int paused; uint8_t vol; int slept; int redraws; } rec_t;
static void h_play(void *c, const char *p) { rec_t *r = c; if (r->nplayed < 8) strcpy(r->played[r->nplayed], p); r->nplayed++; }
static void h_pause(void *c) { ((rec_t *)c)->paused++; }
static void h_vol(void *c, uint8_t v) { ((rec_t *)c)->vol = v; }
static void h_sleep(void *c) { ((rec_t *)c)->slept++; }
static void h_redraw(void *c, const mrajg_app_t *a) { (void)a; ((rec_t *)c)->redraws++; }

static uint8_t *slurp(const char *path, uint32_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    *len = (uint32_t)n;
    return b;
}

static void post(mrajg_app_t *a, uint8_t t) { CHECK(mrajg_app_post(a, t, 0)); }

int main(void)
{
    const char *path = getenv("MRAJG_SAMPLE_DB");
    if (!path) path = "build/sample.mrdb";
    mem_t m;
    m.data = slurp(path, &m.len);
    CHECK(m.data != NULL);
    if (!m.data) TEST_DONE();

    CHECK(mrajg_abi_db_size() == sizeof(MrajgDb)); /* Rust and C agree on the struct layout */

    MrajgSource src = {&m, mem_read};
    MrajgDb db;
    CHECK(mrajg_db_open(&src, &db) == 0);
    CHECK(mrajg_db_verify(&db) == 0);
    CHECK(mrajg_db_piece_count(&db) == 12);
    CHECK(mrajg_db_group_count(&db, MRAJG_DB_COMPOSERS) == 8 && mrajg_db_group_count(&db, MRAJG_DB_ERAS) == 5);
    char buf[64];
    CHECK(mrajg_db_group_name(&db, MRAJG_DB_ERAS, 0, buf, sizeof buf) == 7 && strcmp(buf, "Baroque") == 0);
    CHECK(mrajg_db_group_name(&db, MRAJG_DB_ERAS, 0, buf, 4) == 3 && strcmp(buf, "Bar") == 0); /* truncation */
    CHECK(mrajg_db_group_name(&db, MRAJG_DB_ERAS, 99, buf, sizeof buf) == MRAJG_DB_E_RANGE);
    CHECK(mrajg_db_group_name(&db, 7, 0, buf, sizeof buf) < 0);
    CHECK(mrajg_db_group_name(&db, 0, 0, NULL, 10) == MRAJG_DB_E_NULL);
    CHECK(mrajg_db_group_name(&db, 0, 0, buf, 0) == MRAJG_DB_E_NULL);
    CHECK(mrajg_db_open(NULL, &db) == MRAJG_DB_E_NULL && mrajg_db_open(&src, NULL) == MRAJG_DB_E_NULL);
    CHECK(mrajg_db_piece_count(NULL) == 0);
    uint32_t id, len;
    CHECK(mrajg_db_list_len(&db, MRAJG_DB_LIST_COMPOSER, 0) == 3);
    CHECK(mrajg_db_list_id(&db, MRAJG_DB_LIST_ALL, 0, 12, &id) == MRAJG_DB_E_RANGE);
    CHECK(mrajg_db_list_id(&db, MRAJG_DB_LIST_ALL, 0, 0, &id) == 0);
    CHECK(mrajg_db_piece_length(&db, id, &len) == 0 && len == 1080);
    CHECK(mrajg_db_piece_field(&db, id, MRAJG_DB_F_COMPOSER, buf, sizeof buf) > 0 && strcmp(buf, "Bach, Johann Sebastian") == 0);

    /* ---- full app flow with a mock HAL ---- */
    rec_t rec;
    memset(&rec, 0, sizeof rec);
    mrajg_hal_t hal = {&rec, h_play, h_pause, h_vol, h_sleep, NULL, NULL, h_redraw};
    mrajg_app_t app;
    CHECK(mrajg_app_init(&app, &hal, &src) == 0);

    post(&app, MRAJG_EV_SCROLL_DOWN);
    post(&app, MRAJG_EV_SELECT);          /* Composers */
    CHECK(mrajg_app_poll(&app) == 2);
    CHECK(app.nav.screen == MRAJG_SCR_COMPOSERS && app.nav.list_len == 8);
    CHECK(mrajg_app_label(&app, MRAJG_LIST_COMPOSERS, 0, 0, buf, sizeof buf) > 0 && strcmp(buf, "Bach, Johann Sebastian") == 0);
    post(&app, MRAJG_EV_SELECT);          /* Bach -> filtered */
    post(&app, MRAJG_EV_SELECT);          /* first piece -> playing */
    mrajg_app_poll(&app);
    CHECK(app.nav.screen == MRAJG_SCR_PLAYING && rec.nplayed == 1);
    CHECK(strcmp(rec.played[0], "/library/bach/cello_suite_1.mp3") == 0);
    post(&app, MRAJG_EV_NEXT);
    post(&app, MRAJG_EV_NEXT);
    post(&app, MRAJG_EV_NEXT);           /* wraps back to the first */
    mrajg_app_poll(&app);
    CHECK(rec.nplayed == 4 && strcmp(rec.played[1], "/library/bach/goldberg_aria.mp3") == 0);
    CHECK(strcmp(rec.played[2], "/library/bach/toccata_fugue.mp3") == 0 && strcmp(rec.played[3], rec.played[0]) == 0);
    post(&app, MRAJG_EV_PLAY_PAUSE); post(&app, MRAJG_EV_VOL_UP); post(&app, MRAJG_EV_VOL_UP);
    mrajg_app_poll(&app);
    CHECK(rec.paused == 1 && rec.vol == 14 && rec.redraws > 0);
    post(&app, MRAJG_EV_BACK);
    mrajg_app_poll(&app);
    CHECK(app.nav.screen == MRAJG_SCR_FILTERED && app.nav.list_len == 3 && app.nav.cursor == app.nav.q_pos);
    CHECK(mrajg_app_post(&app, MRAJG_EV_POWER, 0));
    mrajg_app_poll(&app);
    CHECK(rec.slept == 1);
    for (unsigned i = 0; i < MRAJG_EVQ_CAP; i++) CHECK(mrajg_app_post(&app, MRAJG_EV_TICK, 0));
    CHECK(!mrajg_app_post(&app, MRAJG_EV_TICK, 0)); /* queue full: dropped, not corrupted */

    /* ---- no database: the app still runs and shows empty lists ---- */
    mrajg_app_t nodb;
    CHECK(mrajg_app_init(&nodb, &hal, NULL) != 0 && !nodb.db_ok);
    mrajg_app_dispatch(&nodb, (mrajg_event_t){MRAJG_EV_SELECT, 0});
    CHECK(nodb.nav.screen == MRAJG_SCR_PIECES && nodb.nav.list_len == 0);
    mrajg_app_dispatch(&nodb, (mrajg_event_t){MRAJG_EV_SELECT, 0});
    CHECK(nodb.nav.screen == MRAJG_SCR_PIECES); /* nothing to select */
    CHECK(mrajg_nav_invariant(&nodb.nav));

    /* ---- corrupt card: every single-byte flip is either rejected at open or caught by verify ---- */
    int detected = 0;
    for (uint32_t i = 0; i < m.len; i++) {
        m.data[i] ^= 0x5A;
        MrajgDb bad;
        int32_t rc = mrajg_db_open(&src, &bad);
        if (rc != 0 || mrajg_db_verify(&bad) != 0) detected++;
        /* the app must survive whatever the card contains */
        if (rc == 0) {
            mrajg_app_t victim;
            mrajg_app_init(&victim, &hal, &src);
            mrajg_app_dispatch(&victim, (mrajg_event_t){MRAJG_EV_SELECT, 0});
            mrajg_app_dispatch(&victim, (mrajg_event_t){MRAJG_EV_SELECT, 0});
            CHECK(mrajg_nav_invariant(&victim.nav));
        }
        m.data[i] ^= 0x5A;
    }
    CHECK(detected == (int)m.len);
    free(m.data);
    TEST_DONE();
}
