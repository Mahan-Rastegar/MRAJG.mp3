/* Pin map of the MRAJG.mp3 board (unchanged from the original hardware; see docs/hardware-interface.md). */
#ifndef MRAJG_BOARD_PINS_H
#define MRAJG_BOARD_PINS_H

#define PIN_BAT_SENSE 10      /* ADC, battery through a 1:2 divider */
#define PIN_CHARGE_SENSE 8
#define PIN_TFT_CS 21
#define PIN_TFT_RST 3
#define PIN_TFT_DC 14
#define PIN_TFT_BACKLIGHT 9   /* PWM */
#define PIN_ENC_A 1
#define PIN_ENC_B 2
#define PIN_BTN_LEFT 40       /* previous track */
#define PIN_BTN_UP 39         /* back */
#define PIN_BTN_DOWN 41       /* play / pause */
#define PIN_BTN_RIGHT 42      /* next track */
#define PIN_BTN_CENTER 38     /* select */
/* The original firmware wired pin 47 ("vUp") to volumeDown and 48 ("vDown") to volumeUp
 * (the switch is mounted inverted). That behaviour is preserved here. */
#define PIN_VOL_DOWN 47
#define PIN_VOL_UP 48
#define PIN_HOLD 16           /* hold switch; also the deep-sleep wake-up pin */
#define PIN_POWER 0
#define PIN_I2S_DOUT 6
#define PIN_I2S_BCLK 7
#define PIN_I2S_LRC 5
#define PIN_SD_CLK 36
#define PIN_SD_CMD 35
#define PIN_SD_D0 37

#define MRAJG_DB_PATH "/sdcard/player/library.mrdb"

#endif
