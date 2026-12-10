# Migrating from JPL.mp3

## Naming

All `JPL`/`JPLabsystems` product naming was replaced by **MRAJG** (`MRAJG.mp3`, prefix `mrajg_`/`MRAJG_`, crates `mrajg-*`, tool `mrajg-lib`, library file `*.mrdb`).
The `mezzopiano.sh` helper became `mrajg-lib` (the name "mezzopiano" is gone). The upstream authorship is credited in `NOTICE.md`.
Hardware files in the upstream repo still carry the old names; they are not part of this repository.

## Code map

| Original | Now |
|---|---|
| `src/main.cpp` (836 lines: ISRs, setup, loop, screen flow) | `firmware/src/main.cpp` (HAL only) + `core/src/nav.c` (flow) + `app/src/app.c` |
| `src/gui.h` (891 lines of drawing + SQL + state) | `firmware/src/display.cpp` (drawing only) |
| `database.h`, `queries.h`, `Database.*`, `List.*` | `store/` (Rust) + `ffi/` |
| `Power.cpp/.h` | `mrajg_battery_pct` (+ ADC read in `main.cpp`) |
| `config.h` | `firmware/src/board_pins.h` |
| `etc/codebits.cpp`, `etc/TODO.txt` | superseded (TODO items addressed below) |
| `mezzopiano/mezzopiano.sh` | `tools/mrajg-lib` |

## Original TODO items

* "DB step wrapper / prepbind": gone, no SQL.
* "global argv": replaced by the queue/list in nav state and ids in the store.
* "Fix gui stuff, is gui loop stuff an issue?": yes — ISR-mutated globals; replaced by the event queue.
* "fix clearMenu()", "PRETTY STRING NEWLINE": `mrajg_wrap` and whole-screen redraws on REDRAW.
* "Multi page library (LIMIT 20 OFFSET ?)": O(1) paging in MRDB.

## Defects fixed along the way (found while reading the original)

1. `advanceTrack()`: `if (y + z <= argv.size()) argv[y + z]` — off-by-one, out-of-bounds read, and `z` drifted from the real position.
2. `execSimpleStmt` never finalised its statement (code after `return`), leaking a prepared statement on every screen; `NULL` columns were dereferenced.
3. `queries[6]` misspelled `piecname`; songs looked up by *title*, so duplicate titles played the wrong file.
4. `advanceScreen2`: last page length `argv.size() % 10` is 0 when the list length is a multiple of 10.
5. Battery percentage unclamped (negative or above 100; `powerDown()` only fired on exactly 0).
6. Debounce updated the timestamp on rejected edges (a bouncing button extended its own lock-out), with the logic copy-pasted into eight ISRs.
7. Hold switch toggled a flag nobody read.
8. 5 s timer ISR, button ISRs and `loop()` raced on non-atomic `volatile` counters (`y`, `w`, `navY`, `batCount`, …); the encoder ISR read `argv.size()` (a `std::vector` the main loop was rewriting) to clamp the cursor.
9. `exec1byX`/`execXby1`: `sqlite3_finalize` after `return`.

## Behaviour changes to be aware of

* The library file format and path changed (rebuild with `mrajg-lib`; see database-format.md for the one-line SQLite export).
* Lists clamp at both ends; the page is always derived from the cursor (the original kept separate page and row counters).
* Next/previous wrap within the queue the track was started from.
* Eras sort chronologically (Baroque, Classical, Romantic, …) instead of `SELECT DISTINCT` insertion order.
* Home menu graphics simplified.
