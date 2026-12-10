#include "display.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include "board_pins.h"
extern "C" {
#include "mrajg/kernels.h"
#include "mrajg/pager.h"
#include "mrajg/textwrap.h"
#include "mrajg/timefmt.h"
}

static Adafruit_ST7789 tft(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
static const char *const homeItems[] = {"Pieces", "Composers", "Eras", "Settings"};
static const char *const setItems[] = {"Restart", "Re-mount SD", "Sleep"};
static const uint16_t ORANGE = ST77XX_ORANGE;

void display_init(void)
{
    tft.init(240, 320);
    pinMode(PIN_TFT_BACKLIGHT, OUTPUT);
    analogWrite(PIN_TFT_BACKLIGHT, 100);
    tft.setRotation(2);
    tft.fillScreen(ST77XX_BLACK);
    tft.setFont(&FreeSans9pt7b);
    tft.setTextWrap(false);
}

static void statusBar(const mrajg_nav_t *s)
{
    tft.fillRect(0, 0, 240, 22, ST77XX_BLACK);
    tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    tft.setCursor(3, 15);
    tft.printf("Vol %u | Bat %u%%%s", s->volume, s->battery_pct, s->locked ? " | HOLD" : "");
    tft.drawFastHLine(1, 20, 239, ST77XX_WHITE);
}

static void row(int i, bool selected, const char *text)
{
    tft.setTextColor(selected ? ORANGE : ST77XX_WHITE, ST77XX_BLACK);
    tft.fillRect(0, 24 + 24 * i, 240, 24, ST77XX_BLACK);
    tft.setCursor(10, 20 + 24 * (i + 1));
    tft.print(selected ? "> " : "  ");
    tft.print(text);
}

void display_draw(const mrajg_app_t *app)
{
    const mrajg_nav_t *s = &app->nav;
    char buf[64];
    tft.fillScreen(ST77XX_BLACK);
    statusBar(s);

    if (s->screen == MRAJG_SCR_HOME || s->screen == MRAJG_SCR_SETTINGS) {
        for (uint32_t i = 0; i < s->list_len; i++)
            row((int)i, i == s->cursor, s->screen == MRAJG_SCR_HOME ? homeItems[i] : setItems[i]);
    } else if (s->screen == MRAJG_SCR_PLAYING) {
        uint32_t id;
        if (mrajg_app_piece_id(app, s->q_kind, s->q_arg, s->q_pos, &id) == 0) {
            char title[160];
            mrajg_db_piece_field(&app->db, id, MRAJG_DB_F_TITLE, title, sizeof title);
            mrajg_span_t sp[4];
            size_t n = mrajg_wrap(title, strlen(title), 20, sp, 4);
            tft.setFont(&FreeSansBold9pt7b);
            tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
            for (size_t i = 0; i < n; i++) {
                tft.setCursor(20, 50 + 24 * (int)i);
                tft.write((const uint8_t *)title + sp[i].start, sp[i].len);
            }
            tft.setFont(&FreeSans9pt7b);
            mrajg_db_piece_field(&app->db, id, MRAJG_DB_F_COMPOSER, buf, sizeof buf);
            tft.setCursor(20, 50 + 24 * (int)n + 10);
            tft.print(buf);
        }
        tft.drawRect(20, 290, 200, 10, ST77XX_WHITE);
    } else {
        uint8_t kind = MRAJG_LIST_ALL_PIECES;
        uint32_t arg = 0;
        if (s->screen == MRAJG_SCR_COMPOSERS) kind = MRAJG_LIST_COMPOSERS;
        else if (s->screen == MRAJG_SCR_ERAS) kind = MRAJG_LIST_ERAS;
        else if (s->screen == MRAJG_SCR_FILTERED) { kind = s->filter_kind; arg = s->group_sel; }
        uint32_t page = mrajg_page_of(s->cursor), n = mrajg_page_len(s->list_len, page);
        for (uint32_t i = 0; i < n; i++) {
            uint32_t rank = page * MRAJG_PAGE_SIZE + i;
            buf[0] = 0;
            mrajg_app_label(app, kind, arg, rank, buf, 26); /* ~26 glyphs fit the 240 px width */
            row((int)i, rank == s->cursor, buf);
        }
    }
}

void display_progress(const mrajg_app_t *app, uint32_t cur, uint32_t dur)
{
    static uint32_t lastMs = 0;
    if (app->nav.screen != MRAJG_SCR_PLAYING || !app->nav.playing || millis() - lastMs < 100) return;
    lastMs = millis();
    char a[MRAJG_FMT_MSS_CAP], b[MRAJG_FMT_MSS_CAP], line[32];
    mrajg_fmt_mss(cur, a, sizeof a);
    mrajg_fmt_mss(dur, b, sizeof b);
    snprintf(line, sizeof line, "%s/%s", a, b);
    tft.fillRect(20, 263, 140, 20, ST77XX_BLACK);
    tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    tft.setCursor(20, 278);
    tft.print(line);
    uint32_t px = mrajg_scale_u32(cur, dur, 200); /* never exceeds 200 (proved in Lean), 0 if dur == 0 */
    tft.fillRect(20, 290, 200, 10, ST77XX_BLACK);
    tft.drawRect(20, 290, 200, 10, ST77XX_WHITE);
    tft.fillRect(20, 290, (int)px, 10, ST77XX_WHITE);
}
