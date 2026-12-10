/**
 * mrajg_sim -- terminal simulator of the MRAJG.mp3 player.
 *
 * Runs the *same* nav state machine, app glue and MRDB reader as the firmware; only the HAL
 * (display, audio, buttons) is replaced by a text screen and stdin.
 *
 *   mrajg_sim library.mrdb [script]
 * Commands (whitespace separated, from the script file or stdin):
 *   u d   encoder up/down      s select    b back      p play/pause   n next   v previous
 *   + -   volume               h hold      w sleep(power button)      t tick (5 s)   bat=NN battery %
 *   q     quit
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mrajg/app.h"
#include "mrajg/pager.h"
#include "mrajg/timefmt.h"

typedef struct { uint8_t *data; uint32_t len; } mem_t;

static int32_t mem_read(void *ctx, uint32_t off, uint8_t *buf, uint32_t len)
{
    const mem_t *m = ctx;
    if ((uint64_t)off + len > m->len) return -1;
    memcpy(buf, m->data + off, len);
    return 0;
}

static const char *now_playing = "";
static char now_path[256];

static void h_play(void *c, const char *p) { (void)c; snprintf(now_path, sizeof now_path, "%s", p); now_playing = now_path; printf("  [audio] play %s\n", p); }
static void h_pause(void *c) { (void)c; printf("  [audio] pause/resume\n"); }
static void h_vol(void *c, uint8_t v) { (void)c; printf("  [audio] volume %u/21\n", v); }
static void h_sleep(void *c) { (void)c; printf("  [power] deep sleep requested\n"); }
static void h_restart(void *c) { (void)c; printf("  [power] restart requested\n"); }
static void h_remount(void *c) { (void)c; printf("  [sd] remount requested\n"); }

static const char *const home_items[MRAJG_HOME_ITEMS] = {"Pieces", "Composers", "Eras", "Settings"};
static const char *const set_items[MRAJG_SETTINGS_ITEMS] = {"Restart", "Re-mount SD", "Sleep"};

static void draw(void *c, const mrajg_app_t *a)
{
    (void)c;
    const mrajg_nav_t *s = &a->nav;
    char buf[96], t[MRAJG_FMT_MSS_CAP];
    static const char *const names[] = {"HOME", "PIECES", "COMPOSERS", "ERAS", "SETTINGS", "FILTERED", "PLAYING"};
    printf("+-- %s -- vol %u  bat %u%%%s%s\n", names[s->screen], s->volume, s->battery_pct, s->locked ? "  [HOLD]" : "",
           s->playing ? (s->paused ? "  [paused]" : "  [playing]") : "");
    if (s->screen == MRAJG_SCR_PLAYING) {
        uint32_t id, len = 0;
        if (mrajg_app_piece_id(a, s->q_kind, s->q_arg, s->q_pos, &id) == 0) {
            mrajg_db_piece_field(&a->db, id, MRAJG_DB_F_TITLE, buf, sizeof buf);
            printf("|  %s\n", buf);
            mrajg_db_piece_field(&a->db, id, MRAJG_DB_F_COMPOSER, buf, sizeof buf);
            printf("|  %s\n", buf);
            mrajg_db_piece_length(&a->db, id, &len);
            mrajg_fmt_mss(len, t, sizeof t);
            printf("|  0:00/%s   track %u of %u\n", t, s->q_pos + 1, s->q_len);
        }
    } else if (s->screen == MRAJG_SCR_HOME || s->screen == MRAJG_SCR_SETTINGS) {
        uint32_t n = s->list_len;
        for (uint32_t i = 0; i < n; i++)
            printf("| %c %s\n", i == s->cursor ? '>' : ' ', s->screen == MRAJG_SCR_HOME ? home_items[i] : set_items[i]);
    } else {
        uint8_t kind = MRAJG_LIST_ALL_PIECES; uint32_t arg = 0;
        if (s->screen == MRAJG_SCR_COMPOSERS) kind = MRAJG_LIST_COMPOSERS;
        else if (s->screen == MRAJG_SCR_ERAS) kind = MRAJG_LIST_ERAS;
        else if (s->screen == MRAJG_SCR_FILTERED) { kind = s->filter_kind; arg = s->group_sel; }
        uint32_t page = mrajg_page_of(s->cursor), n = mrajg_page_len(s->list_len, page);
        if (s->list_len == 0) printf("|  (empty)\n");
        for (uint32_t i = 0; i < n; i++) {
            uint32_t rank = page * MRAJG_PAGE_SIZE + i;
            buf[0] = 0;
            mrajg_app_label(a, kind, arg, rank, buf, 40);
            printf("| %c %s\n", rank == s->cursor ? '>' : ' ', buf);
        }
        printf("|  page %u/%u\n", page + 1, mrajg_page_count(s->list_len));
    }
    printf("+--\n");
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s library.mrdb [script]\n", argv[0]); return 2; }
    mem_t m = {0, 0};
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END); m.len = (uint32_t)ftell(f); fseek(f, 0, SEEK_SET);
    m.data = malloc(m.len);
    if (!m.data || fread(m.data, 1, m.len, f) != m.len) { fprintf(stderr, "read error\n"); return 1; }
    fclose(f);

    MrajgSource src = {&m, mem_read};
    mrajg_hal_t hal = {NULL, h_play, h_pause, h_vol, h_sleep, h_restart, h_remount, draw};
    mrajg_app_t app;
    int32_t rc = mrajg_app_init(&app, &hal, &src);
    if (rc != 0) fprintf(stderr, "warning: database not usable (error %d); lists will be empty\n", rc);
    else if (mrajg_db_verify(&app.db) != 0) fprintf(stderr, "warning: database failed verification\n");
    draw(NULL, &app);

    FILE *in = argc > 2 ? fopen(argv[2], "r") : stdin;
    if (!in) { perror(argv[2]); return 1; }
    char tok[64];
    while (fscanf(in, "%63s", tok) == 1) {
        uint8_t type = MRAJG_EV_NONE; uint32_t arg = 0;
        if (!strcmp(tok, "q")) break;
        else if (!strcmp(tok, "u")) type = MRAJG_EV_SCROLL_UP;
        else if (!strcmp(tok, "d")) type = MRAJG_EV_SCROLL_DOWN;
        else if (!strcmp(tok, "s")) type = MRAJG_EV_SELECT;
        else if (!strcmp(tok, "b")) type = MRAJG_EV_BACK;
        else if (!strcmp(tok, "p")) type = MRAJG_EV_PLAY_PAUSE;
        else if (!strcmp(tok, "n")) type = MRAJG_EV_NEXT;
        else if (!strcmp(tok, "v")) type = MRAJG_EV_PREV;
        else if (!strcmp(tok, "+")) type = MRAJG_EV_VOL_UP;
        else if (!strcmp(tok, "-")) type = MRAJG_EV_VOL_DOWN;
        else if (!strcmp(tok, "h")) type = MRAJG_EV_HOLD_TOGGLE;
        else if (!strcmp(tok, "w")) type = MRAJG_EV_POWER;
        else if (!strcmp(tok, "t")) type = MRAJG_EV_TICK;
        else if (!strncmp(tok, "bat=", 4)) { type = MRAJG_EV_BATTERY; arg = (uint32_t)atoi(tok + 4); }
        else { fprintf(stderr, "unknown command '%s'\n", tok); continue; }
        printf("> %s\n", tok);
        mrajg_app_post(&app, type, arg);
        mrajg_app_poll(&app);
    }
    (void)now_playing;
    free(m.data);
    return 0;
}
