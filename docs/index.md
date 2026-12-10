# MRAJG.mp3

*A classical-music MP3 player for the ESP32-S3 — rewritten in C, assembly and Rust so that its logic can be formally verified in Lean 4.*

MRAJG.mp3 is a ground-up rewrite of the firmware of **JPL.mp3** (see [NOTICE.md](NOTICE.md) for attribution and a licence caveat).
The original is a single 836-line Arduino file that keeps the whole UI in ~30 interrupt-mutated `volatile` globals and
answers every screen with an SQLite query. It is, in its author's words, "hard to debug and very glitchy". This version keeps the
product (an iPod-style player: encoder + five buttons, ST7789 screen, SD card, I²S DAC, browse by piece / composer / era) and
replaces the engineering underneath.

## What you get

| | |
|---|---|
| **`core/`** (C11) | The UI as a pure function `step(state, event) → (state, effects)`, plus volume, battery, debounce, paging, queue, time formatting, text wrapping and an ISR-safe event queue. No heap, no globals, no hardware. |
| **`asm/`** (x86-64 NASM) | Four arithmetic kernels (`clamp`, `divmod10`, `scale`, `battery_pct`) with C twins; ASM verified against C on **all 2³² / all 65 536** inputs where the domain allows. |
| **`store/` + `ffi/`** (Rust) | **MRDB**, a read-only, pre-sorted, CRC-protected library format replacing SQLite: O(1) paging, zero heap, reads straight from the SD file, `unsafe` forbidden (except the C ABI crate), corrupt cards give errors not crashes. |
| **`app/`** (C) | Glue that executes the state machine's effects against the database and a hardware abstraction. |
| **`lean/`** (Lean 4) | Models of the C logic and machine-checked theorems (invariant preservation, bounds, wrap-safety, lock inertness, BACK termination, …) plus a C↔Lean trace cross-check. |
| **`tools/mrajg-lib`** (Rust) | Command-line replacement for `mezzopiano.sh`: build, inspect, verify, export libraries. |
| **`sim/`** | Terminal simulator running the real stack with a text screen — try the player without hardware. |
| **`firmware/`** | ESP32-S3 hardware layer (PlatformIO). **Not run on hardware** — see [docs/firmware.md](docs/firmware.md). |
| **`docs/`** | In-depth documentation of every part. |

## Quick start (host)

```sh
# prerequisites: gcc, make, nasm (x86-64), Rust (cargo); optional: Lean 4 for `make test-lean`
make test-c test-sim test-rust            # build and run everything except the proofs
make sim                                  # build the simulator
printf 'd s s s s n + p b q\n' | build/mrajg_sim build/sample.mrdb     # browse → composer → play → next → volume → pause → back
cargo run -p mrajg-lib -- build examples/library.csv my.mrdb && cargo run -p mrajg-lib -- info my.mrdb
make test-lean                            # type-check the proofs, cross-check the C and Lean state machines
make test-san                             # C tests under AddressSanitizer + UBSan
```
Simulator keys: `u d` scroll · `s` select · `b` back · `p` play/pause · `n v` next/previous · `+ -` volume · `h` hold ·
`w` power · `t` 5-second tick · `bat=NN` battery · `q` quit.

## Verified results (this repository, authoring environment)

```
C tests          test_scalar 743 705 checks · test_kernels_diff 15 067 267 · test_nav 317 583 · test_event 2 000 268 · test_app 2 042 — 0 failures (also under ASan+UBSan)
Rust tests       store 9 · tool 4 unit + 2 CLI — all pass; cargo clippy --workspace --all-targets: clean
Simulator smoke  OK
Lean 4.20        `lake build` succeeds, 0 `sorry`; C and Lean state machines produce the same trace hash (ddfa0211) over 300 000 steps
```
**Not done / not verified** (details in the linked docs): the firmware has never been compiled or run on an ESP32;
the proofs concern a Lean *model* of the C code (linked by testing, not by proof); the Rust store and the ASM are tested, not proved;
the Xtensa port of the ASM kernels does not exist (the device uses the C reference); the upstream project has no licence file.

## Repository layout

```
MRAJG.mp3/
├── core/        include/mrajg/*.h  src/*.c      pure C logic (the verified part)
├── asm/x86_64/  kernels.asm                      NASM kernels
├── store/       src/ tests/                      Rust: MRDB reader (no_std) + builder
├── ffi/         src/ include/mrajg_store.h       Rust → C ABI
├── app/         include/ src/                    effect executor / HAL vtable
├── tools/mrajg-lib/                              CLI: build / info / ls / verify / export
├── sim/         mrajg_sim.c                      terminal simulator
├── firmware/    platformio.ini src/ scripts/     ESP32-S3 HAL (untested on device)
├── lean/        MRAJG/{Kernels,Scalar,Nav}.lean Trace.lean   models, proofs, trace executable
├── tests/       c/ sim_smoke.sh                  C test-suite, simulator test
├── examples/    library.csv                      12-piece sample library
├── docs/        *.md                             documentation (below)
├── scripts/     check_lean.sh
├── .github/workflows/ci.yml   Makefile   Cargo.toml   CHANGELOG.md   NOTICE.md   hardware/
```

## Documentation map

| Read | To learn |
|---|---|
| [docs/architecture.md](docs/architecture.md) | layers, data flow, why it is built this way |
| [docs/state-machine.md](docs/state-machine.md) | every screen, event, effect and the invariant |
| [docs/core-modules.md](docs/core-modules.md) | each C module, its contract, what it fixed, and the C↔Lean translation style |
| [docs/asm-kernels.md](docs/asm-kernels.md) | the four ASM routines and the evidence for them |
| [docs/database-format.md](docs/database-format.md) | MRDB byte layout, guarantees, migration from SQLite |
| [docs/formal-verification.md](docs/formal-verification.md) | what is proved, what is not, how to extend, C↔Lean table |
| [docs/firmware.md](docs/firmware.md), [docs/hardware-interface.md](docs/hardware-interface.md) | building for the device, pins, battery model |
| [docs/testing.md](docs/testing.md) | the test pyramid and what each suite establishes |
| [docs/migration-from-jpl.md](docs/migration-from-jpl.md) | naming map, original TODOs, defects fixed, behaviour changes |

## The design in one page

1. **Inputs become events.** An ISR debounces and stores `{type, arg}` in a lock-free ring buffer. Nothing else happens in interrupt context.
2. **Events drive one pure function.** `mrajg_nav_step(&state, event)` updates a small struct (`screen`, `cursor`, `list_len`, play queue, volume, …) and returns *effects* as flags.
3. **Effects are executed outside the pure core.** `app/` loads lists, resolves "item 4 of Bach's pieces" to a file path through MRDB, and calls the HAL (play, pause, volume, redraw, sleep).
4. **The database answers positional questions in O(1).** Lists are arrays of piece ids sorted at build time; a page is one seek and ten small reads.
5. **Properties are written down and checked.** The invariant (`cursor` inside its list, `q_pos` inside its queue, `volume ≤ 21`, …) is asserted in C tests on every step of a 300 000-step random walk and *proved* for every transition in Lean.

## Working on it

* C: `make test-c`; style = total functions, no hidden state, one decision per `if` (see core-modules.md). Warnings are errors.
* Rust: `cargo test --workspace && cargo clippy --workspace --all-targets`.
* Changing behaviour in `nav.c`? Change `lean/MRAJG/Nav.lean` too and run `make test-lean`; the proof and the trace check tell you if you broke the invariant or the correspondence.
* Commits use Conventional Commits (`feat(core): …`, `fix(store): …`, `docs: …`); one logical change each, with the *why* in the body.
