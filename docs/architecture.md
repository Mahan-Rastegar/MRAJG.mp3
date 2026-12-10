# Architecture

MRAJG.mp3 is split by **what must be trusted** rather than by feature. The part that decides what the
player does is small, pure and formally modelled; everything touching hardware is thin and replaceable.

```
                     ┌────────────────────────────── firmware/ (C++, Arduino) ───────────────────────────┐
 buttons, encoder ─► │ ISR: debounce ─► mrajg_app_post()                                                  │
                     │                                                                                     │
                     │ loop(): mrajg_app_poll() ─┐                    HAL: display.cpp, Audio, SD_MMC, deep sleep │
                     └───────────────────────────┼─────────────────────────────▲────────────────────────┘
                                                 ▼                              │ callbacks (mrajg_hal_t)
                     ┌──────────────── app/ (C): mrajg_app_dispatch ────────────┴─────────┐
                     │  1. fx = mrajg_nav_step(state, event)        ◄── core/ (C, pure)   │
                     │  2. execute fx: LOAD_LIST → db, PLAY → db path → hal.play, ...      │
                     │  3. deliver LIST_LOADED(len) synchronously                          │
                     └──────────────────────────────┬─────────────────────────────────────┘
                                                    │ C ABI (ffi/include/mrajg_store.h)
                     ┌──────────────────────────────▼─────────────────────────────────────┐
                     │ ffi/ (Rust, the only `unsafe`)  →  store/ (Rust, no_std, no heap)  │
                     │                MRDB file on the SD card, read through ReadAt        │
                     └─────────────────────────────────────────────────────────────────────┘
 asm/x86_64: ASM twins of four arithmetic kernels used by core/ (host builds); lean/: models + proofs of core/
 tools/mrajg-lib: host CLI that builds/inspects/verifies MRDB files          sim/: the same stack with a text HAL
```

## Layers

| Layer | Language | Contains | Trust level |
|---|---|---|---|
| `core/` | C11, freestanding style | volume, battery, debounce, pager, queue, M:SS, text wrap, **nav state machine**, event queue | Modelled in Lean 4; exhaustively/property tested |
| `asm/` | x86-64 NASM | `clamp`, `divmod10`, `scale`, `battery_pct` | Differentially tested against C on all/millions of inputs; key facts proved in Lean |
| `store/` | Rust `no_std` (+ `std` builder) | MRDB reader, writer, CRC | `unsafe` forbidden, panicking constructs denied by lint, corruption-swept |
| `ffi/` | Rust | C ABI, null checks | The only `unsafe` in the Rust workspace |
| `app/` | C11 | Executes effects; owns no policy | Integration-tested with a mock HAL |
| `firmware/`, `sim/` | C++ / C | Hardware / terminal HAL | Sim: smoke-tested. Firmware: **not run on hardware** |

## Why this shape (versus the original)

The original `main.cpp` mixed interrupt handlers, display code, SQL and control flow, communicated through
~30 `volatile` globals (`screen`, `y`, `w`, `z`, `navY`, `argv`, `recalcDb`, …) mutated from ISRs, and executed
SQL and display calls on the same data. That made it unverifiable (shared mutable state, ISR/loop races) and
glitchy. The rewrite enforces three rules:

1. **ISRs do one thing**: debounce, then push an 8-byte event. All decisions happen in `loop()`.
2. **Policy is a pure function** `step : State × Event → State × Effects`, with no I/O and no allocation. It is the
   unit that is modelled in Lean and tested against the model.
3. **Effects are data**: the state machine *asks* (`FX_LOAD_LIST`, `FX_PLAY`, …); `app/` *does*. This is what makes
   the policy testable without hardware and keeps hardware faults out of the verified core.

## Event flow in detail

1. Falling edge on `PIN_BTN_CENTER` → `onButton` → `mrajg_debounce_accept` → `mrajg_app_post(SELECT)`.
2. `loop()` → `mrajg_app_poll` pops the event → `mrajg_app_dispatch`.
3. `mrajg_nav_step` returns e.g. `FX_LOAD_LIST(kind = COMPOSER_PIECES, arg = 3) | FX_REDRAW`.
4. `app` asks the store for `list_len(composer 3)` and feeds `LIST_LOADED(n)` straight back into `nav_step`
   (this is the "HAL contract": the load completes before the next queued event is looked at).
5. `FX_REDRAW` → `hal.redraw(app)` draws the page containing the cursor (`mrajg_page_of`) using
   `mrajg_app_label` for each of at most 10 rows — O(1) store reads per row.

See [state-machine.md](state-machine.md), [core-modules.md](core-modules.md), [database-format.md](database-format.md).
