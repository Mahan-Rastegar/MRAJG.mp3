# Testing

`make test` runs everything; individual targets: `test-c`, `test-san`, `test-sim`, `test-rust`, `test-lean`.

| Suite | What it proves/checks | Size |
|---|---|---|
| `tests/c/test_scalar.c` | volume saturation (all 256 inputs), battery (all 65 536 inputs monotone), debounce incl. rollover, pager partition for lengths 0–99, queue wraps, M:SS formatting & buffer safety, wrap properties on 20 000 random strings | ~740 k checks |
| `tests/c/test_kernels_diff.c` | ASM == C reference: all 2^32 `divmod10` inputs, all `battery_pct`, grids + 5 M random `clamp`/`scale` | ~15 M checks, ~10 s |
| `tests/c/test_nav.c` | scripted walk through every screen, hold lock, idle sleep, battery, settings; 300 000-step random walk checking `mrajg_nav_invariant` and BACK-depth after **every** step; prints the trace hash used by the Lean cross-check | ~318 k checks |
| `tests/c/test_event.c` | ring buffer: full/empty, 2^32 index wrap, 2 M events across two threads in order | ~2 M checks |
| `tests/c/test_app.c` | C ↔ Rust ABI (struct size agreement, error codes, truncation, null handling), full UI flow against the sample MRDB with a mock HAL, missing DB, **every byte of the card flipped** | ~2 k checks |
| `tests/sim_smoke.sh` | the simulator end to end (browse → play → next → volume → pause → back → hold) | |
| `store/tests/roundtrip.rs` | format round-trip, order independence, eras chronological, duplicates distinguishable, empty library, UTF-8 truncation, truncated/garbled headers, flip-every-byte | 9 tests |
| `tools/mrajg-lib/tests/cli.rs`, `src/csv.rs` | CLI build/info/ls/verify/export round trip (export→build is byte-identical), legacy `piecename` header, error messages, CSV edge cases | 6 tests |
| `lean/` | proofs + C/Lean trace agreement (see [formal-verification.md](formal-verification.md)) | |

`make test-san` rebuilds the C side with `-fsanitize=address,undefined -fno-sanitize-recover=all` (the Rust static library is linked unchanged).

C warnings are errors: `-std=c11 -pedantic -Wall -Wextra -Werror -Wconversion -Wshadow -Wmissing-prototypes -Wstrict-prototypes`.
`cargo clippy --workspace --all-targets` is clean.

## Not tested

The firmware layer on a device, audio decoding, the display driver, SD timing, deep-sleep wake-up, ASM on non-x86 CPUs.
