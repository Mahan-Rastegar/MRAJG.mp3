#ifndef MRAJG_FW_DISPLAY_H
#define MRAJG_FW_DISPLAY_H
#include <stdint.h>
extern "C" {
#include "mrajg/app.h"
}
void display_init(void);
/** Redraw the whole screen for the current navigation state (called only when nav asks for REDRAW). */
void display_draw(const mrajg_app_t *app);
/** Update the progress bar on the PLAYING screen at most 10 times per second. */
void display_progress(const mrajg_app_t *app, uint32_t cur_s, uint32_t dur_s);
#endif
