# Firmware (ESP32-S3)

> **Status: not compiled or run on hardware.** The authoring environment had no Xtensa toolchain or device. Everything the firmware
> calls — `core/`, `app/`, the Rust store through the C ABI — is built and tested on the host, and `sim/` runs the identical stack
> with a text HAL. Treat `firmware/` as a carefully written but unverified port layer; expect to fix compile errors on first build.

## Build

1. Install PlatformIO and the Espressif Rust toolchain (`cargo install espup && espup install`, then `. ~/export-esp.sh`).
2. `cd firmware && pio run` — `scripts/rust_ffi.py` first runs
   `cargo +esp build --release -Zbuild-std=core --target xtensa-esp32s3-none-elf -p mrajg-ffi --no-default-features --features panic-handler`
   and links `libmrajg_ffi.a`; `platformio.ini` also compiles `core/src/*.c` and `app/src/*.c` (reference kernels; the x86-64 ASM is not used on Xtensa).
3. Build the library on a computer: `mrajg-lib build library.csv library.mrdb`, copy it to `/player/library.mrdb` on the SD card (path: `MRAJG_DB_PATH`).

## File map

| File | Role |
|---|---|
| `src/main.cpp` | setup, ISRs (debounce → `mrajg_app_post`), `loop()` (`audio.loop`, 5 s housekeeping, `mrajg_app_poll`), SD-backed `MrajgSource`, HAL callbacks |
| `src/display.cpp/.h` | ST7789 drawing driven by the nav state: status bar, ≤ 10 rows per page, playing screen with wrapped title and progress bar |
| `src/board_pins.h` | pin map (unchanged from the original board) |
| `scripts/rust_ffi.py` | builds/links the Rust reader |

## Differences from the original firmware's behaviour

* Library: `/player/library.mrdb` (MRDB) instead of `/player/playerdb.db3` (SQLite).
* The curved "iPod wheel" home menu was replaced by a plain list (the layout code was not carried over; the navigation logic is identical in structure).
* Hold switch now really locks the buttons (it only printed to serial before). The power button works while locked.
* Battery % is clamped; idle sleep and 0 % shutdown are driven by `TICK`/`BATTERY` events instead of an ISR counter.
* The 5 s hardware timer ISR was replaced by a `millis()` check in `loop()` (the battery ADC read no longer happens in an interrupt context).
* Volume buttons keep the original inverted wiring (see `board_pins.h`).

## Known risks to check on first power-up

* `RotaryEncoder::tick()` inside an ISR and `attachInterruptArg` with `IRAM_ATTR` functions calling `mrajg_*` (in flash) — functions called from ISRs
  should be placed in IRAM (`IRAM_ATTR`) or flash cache must be active; the debounce/post path is tiny, so mark `mrajg_debounce_accept` and
  `mrajg_evq_push` `IRAM_ATTR` if you see cache-disabled panics during SD access.
* SD reads while the audio library is streaming from the same card share the bus; the MRDB reader performs many small reads (4–32 B). A 512-byte read cache in `sd_read_at` is the first optimisation to try.
* `mrajg_app_init` is re-run by the remount action, which resets navigation.
