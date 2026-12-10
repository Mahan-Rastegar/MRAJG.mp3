/** @file event.h  Input/system events and the ISR-safe single-producer event queue. */
#ifndef MRAJG_EVENT_H
#define MRAJG_EVENT_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MRAJG_EV_NONE = 0,
    MRAJG_EV_SCROLL_UP,   /**< encoder counter-clockwise */
    MRAJG_EV_SCROLL_DOWN, /**< encoder clockwise */
    MRAJG_EV_SELECT,      /**< centre button */
    MRAJG_EV_BACK,        /**< top button */
    MRAJG_EV_PLAY_PAUSE,  /**< bottom button */
    MRAJG_EV_NEXT,        /**< right button */
    MRAJG_EV_PREV,        /**< left button */
    MRAJG_EV_VOL_UP,
    MRAJG_EV_VOL_DOWN,
    MRAJG_EV_HOLD_TOGGLE, /**< hold (lock) switch changed */
    MRAJG_EV_POWER,       /**< power button */
    MRAJG_EV_LIST_LOADED, /**< arg = number of items of the list requested via FX_LOAD_LIST */
    MRAJG_EV_TRACK_ENDED, /**< audio decoder reached end of file */
    MRAJG_EV_TICK,        /**< 5 s housekeeping timer */
    MRAJG_EV_BATTERY,     /**< arg = battery percent (0..100) */
    MRAJG_EV_COUNT
} mrajg_event_type_t;

typedef struct {
    uint8_t type; /**< mrajg_event_type_t */
    uint32_t arg;
} mrajg_event_t;

#define MRAJG_EVQ_CAP 32u /**< power of two */

typedef struct {
    mrajg_event_t buf[MRAJG_EVQ_CAP];
    volatile uint32_t head; /**< written only by the producer */
    volatile uint32_t tail; /**< written only by the consumer */
} mrajg_evq_t;

void mrajg_evq_init(mrajg_evq_t *q);
/** Producer side (ISR). Returns false (event dropped) when full. */
bool mrajg_evq_push(mrajg_evq_t *q, mrajg_event_t ev);
/** Consumer side (main loop). Returns false when empty. */
bool mrajg_evq_pop(mrajg_evq_t *q, mrajg_event_t *ev);

#ifdef __cplusplus
}
#endif
#endif
