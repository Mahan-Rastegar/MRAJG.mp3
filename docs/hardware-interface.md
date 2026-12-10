# Hardware interface (facts the firmware depends on)

Taken from the upstream firmware (`config.h`, `main.cpp`, `Power.cpp`) — verify against your board revision.

| Function | GPIO | Notes |
|---|---|---|
| Battery sense | 10 | ADC through a 1:2 divider → `V_bat = 2 · analogReadMilliVolts` |
| Charge sense | 8 | defined, unused (`isCharging()` returned `false`) |
| TFT CS / DC / RST | 21 / 14 / 3 | ST7789 240×320, `setRotation(2)`; backlight PWM on 9 (`analogWrite(9, 100)`) |
| Rotary encoder A / B | 1 / 2 | `RotaryEncoder::LatchMode::TWO03` |
| Buttons (INPUT_PULLUP, active low) | left 40 (prev), up 39 (back), down 41 (play/pause), right 42 (next), center 38 (select) | 200 ms debounce |
| Volume | 47 → volume **down**, 48 → volume **up** | the original `vUp`/`vDown` names were crossed in software; preserved |
| Hold switch | 16 | toggles on every edge (`CHANGE`); also the deep-sleep wake pin |
| Power button | 0 | |
| I2S DAC | DOUT 6, BCLK 7, LRC 5 | ESP32-audioI2S |
| SD (SD_MMC 1-bit) | CLK 36, CMD 35, D0 37 | |

## Battery model

The original: `voltage = analogReadMilliVolts·2000/1000/1000`, `percent = 100·(voltage − 3.35)/0.8` (unclamped).
Now (`mrajg_battery_pct`): `percent = clamp((2·mv − 3350)/8, 0, 100)` — identical in the linear range (3.35 V → 0 %, 4.15 V → 100 %),
integer arithmetic, truncating division, clamped. The 0 % shutdown (original `powerDown()` at `p == 0`) is kept as the `BATTERY(0)` → `SLEEP` rule.
