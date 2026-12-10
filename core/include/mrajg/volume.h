/** @file volume.h  Volume control (0..21, the range of the ESP32-audioI2S driver). */
#ifndef MRAJG_VOLUME_H
#define MRAJG_VOLUME_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define MRAJG_VOLUME_MAX 21u
#define MRAJG_VOLUME_DEFAULT 12u

/** Saturating +1. Any input above MAX is first clamped to MAX. */
uint8_t mrajg_volume_up(uint8_t v);
/** Saturating -1. Any input above MAX is first clamped to MAX. */
uint8_t mrajg_volume_down(uint8_t v);

#ifdef __cplusplus
}
#endif
#endif
