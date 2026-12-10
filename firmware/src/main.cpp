/*
 * MRAJG.mp3 firmware entry point (ESP32-S3, Arduino framework).
 *
 * Architecture (compare with the 836-line monolithic main.cpp it replaces):
 *   ISRs      -> debounce -> push a tiny event into a lock-free queue      (no logic, no flags)
 *   loop()    -> mrajg_app_poll(): nav state machine decides, app executes (all logic is in C core/app)
 *   HAL below -> display / audio / SD / power callbacks
 *
 * UNTESTED ON HARDWARE: this file could not be compiled or run in the authoring environment (no Xtensa
 * toolchain). The code it calls (core, app, store) is tested on the host; see docs/firmware.md.
 */
#include <Arduino.h>
#include <Audio.h>
#include <RotaryEncoder.h>
#include <SD_MMC.h>

#include "board_pins.h"
#include "display.h"

extern "C" {
#include "mrajg/app.h"
#include "mrajg/debounce.h"
#include "mrajg/kernels.h"
}

static mrajg_app_t app;
static Audio audio;
static RotaryEncoder *encoder = nullptr;
static File dbFile;

/* ---- storage: MRDB read through the SD card, nothing is loaded into RAM ---- */
static int32_t sd_read_at(void *, uint32_t off, uint8_t *buf, uint32_t len)
{
    if (!dbFile || !dbFile.seek(off)) return -1;
    return dbFile.read(buf, len) == (int)len ? 0 : -1;
}
static MrajgSource dbSource = {nullptr, sd_read_at};

static bool mountSd()
{
    SD_MMC.setPins(PIN_SD_CLK, PIN_SD_CMD, PIN_SD_D0);
    return SD_MMC.begin("/sdcard", true);
}

static int32_t openDb()
{
    if (dbFile) dbFile.close();
    dbFile = SD_MMC.open(MRAJG_DB_PATH, FILE_READ);
    if (!dbFile) return MRAJG_DB_E_IO;
    return mrajg_app_init(&app, &app.hal, &dbSource);
}

/* ---- HAL callbacks (run in loop(), never in an ISR) ---- */
static void hal_play(void *, const char *path) { audio.connecttoFS(SD_MMC, path); }
static void hal_pause(void *) { audio.pauseResume(); }
static void hal_volume(void *, uint8_t v) { audio.setVolume(v); }
static void hal_restart(void *) { ESP.restart(); }
static void hal_remount(void *)
{
    mountSd();
    openDb();
}
static void hal_sleep(void *)
{
    gpio_reset_pin((gpio_num_t)PIN_HOLD);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_HOLD, 0); /* same wake-up source as the original firmware */
    esp_deep_sleep_start();
}
static void hal_redraw(void *, const mrajg_app_t *a) { display_draw(a); }

/* ---- ISRs: debounce, post one event, return ---- */
struct Button {
    uint8_t pin;
    uint8_t event;
    mrajg_debounce_t deb;
};
static Button buttons[] = {
    {PIN_BTN_CENTER, MRAJG_EV_SELECT, MRAJG_DEBOUNCE_INIT},    {PIN_BTN_UP, MRAJG_EV_BACK, MRAJG_DEBOUNCE_INIT},
    {PIN_BTN_DOWN, MRAJG_EV_PLAY_PAUSE, MRAJG_DEBOUNCE_INIT},  {PIN_BTN_RIGHT, MRAJG_EV_NEXT, MRAJG_DEBOUNCE_INIT},
    {PIN_BTN_LEFT, MRAJG_EV_PREV, MRAJG_DEBOUNCE_INIT},        {PIN_VOL_UP, MRAJG_EV_VOL_UP, MRAJG_DEBOUNCE_INIT},
    {PIN_VOL_DOWN, MRAJG_EV_VOL_DOWN, MRAJG_DEBOUNCE_INIT},    {PIN_HOLD, MRAJG_EV_HOLD_TOGGLE, MRAJG_DEBOUNCE_INIT},
    {PIN_POWER, MRAJG_EV_POWER, MRAJG_DEBOUNCE_INIT},
};

static void IRAM_ATTR onButton(void *arg)
{
    Button *b = static_cast<Button *>(arg);
    if (mrajg_debounce_accept(&b->deb, millis(), MRAJG_DEBOUNCE_MS)) mrajg_app_post(&app, b->event, 0);
}

static void IRAM_ATTR onEncoder()
{
    static int pos = 0;
    encoder->tick();
    int p = encoder->getPosition();
    if (p != pos) {
        mrajg_app_post(&app, p > pos ? MRAJG_EV_SCROLL_DOWN : MRAJG_EV_SCROLL_UP, 0);
        pos = p;
    }
}

/* ESP32-audioI2S callback: end of an MP3 file */
void audio_eof_mp3(const char *) { mrajg_app_post(&app, MRAJG_EV_TRACK_ENDED, 0); }

void setup()
{
    Serial.begin(115200);
    mrajg_hal_t hal = {nullptr, hal_play, hal_pause, hal_volume, hal_sleep, hal_restart, hal_remount, hal_redraw};
    app.hal = hal;

    display_init();
    audio.setPinout(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
    audio.setVolume(MRAJG_VOLUME_DEFAULT);

    int32_t rc = MRAJG_DB_E_IO;
    if (mountSd()) rc = openDb();
    if (rc != 0) {
        Serial.printf("library not available (%d): the lists will be empty\n", (int)rc);
        mrajg_app_init(&app, &hal, nullptr);
    } else if (mrajg_db_verify(&app.db) != 0) {
        Serial.println("library failed its CRC check; re-create it with mrajg-lib");
    }

    for (auto &b : buttons) {
        pinMode(b.pin, INPUT_PULLUP);
        attachInterruptArg(b.pin, onButton, &b, b.pin == PIN_HOLD ? CHANGE : FALLING);
    }
    encoder = new RotaryEncoder(PIN_ENC_A, PIN_ENC_B, RotaryEncoder::LatchMode::TWO03);
    attachInterrupt(PIN_ENC_A, onEncoder, CHANGE);
    attachInterrupt(PIN_ENC_B, onEncoder, CHANGE);

    mrajg_app_dispatch(&app, {MRAJG_EV_BATTERY, mrajg_battery_pct((uint16_t)analogReadMilliVolts(PIN_BAT_SENSE))});
    display_draw(&app);
}

void loop()
{
    audio.loop();

    static uint32_t last = 0;
    if (millis() - last >= 5000) { /* 5 s housekeeping, wrap-safe */
        last = millis();
        mrajg_app_post(&app, MRAJG_EV_BATTERY, mrajg_battery_pct((uint16_t)analogReadMilliVolts(PIN_BAT_SENSE)));
        mrajg_app_post(&app, MRAJG_EV_TICK, 0);
    }
    mrajg_app_poll(&app);
    display_progress(&app, audio.getAudioCurrentTime(), audio.getAudioFileDuration());
}
