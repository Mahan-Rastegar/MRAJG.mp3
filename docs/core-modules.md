# Core modules (`core/`)

All functions are `static`-free pure C11, use fixed-width integers, never allocate and never read globals. Headers
in `core/include/mrajg/`. "Lean" names refer to theorems in `lean/MRAJG/`.

| Module | API | Semantics | Fixes vs original |
|---|---|---|---|
| `volume` | `mrajg_volume_up/down` | saturating ±1 within 0..21 | unbounded `volume` ints in ISRs |
| `kernels` | `mrajg_clamp_i32`, `mrajg_divmod10_u32`, `mrajg_scale_u32`, `mrajg_battery_pct` | see [asm-kernels.md](asm-kernels.md) | battery % was an unclamped `double` that could be negative or >100 |
| `debounce` | `mrajg_debounce_accept` | accept an edge iff first, or `(uint32_t)(now - last) > window`; rejected edges do not move the window | the copy-pasted ISR code updated the timestamp on every bounce, extending the lock-out |
| `pager` | `mrajg_cursor_step`, `page_of`, `row_of`, `page_count`, `page_len` | one linear cursor; page = `cursor/10`, row = `cursor%10`; clamped, overflow-safe up to 2^32−1 items | separate page/row counters (`w`, `y`) could disagree; last page had length 0 when `len % 10 == 0` |
| `queue` | `mrajg_queue_next/prev`, `mrajg_rng_next`, `mrajg_queue_random` | wrap-around neighbours; xorshift32; random pick ≠ current | `advanceTrack()` indexed `argv[y+z]` with `<=` (off by one, out of bounds) |
| `timefmt` | `mrajg_fmt_mss` | `"M:SS"` into a caller buffer, never overruns, no `String` | heap `String` concatenation each 100 ms redraw |
| `textwrap` | `mrajg_wrap` | line spans of ≤ width bytes, break at spaces, hard-break on UTF-8 boundaries | the "PRETTY STRING NEWLINE" TODO; fixed 20-byte chops that cut words (and UTF-8 characters) |
| `event` | `mrajg_evq_*` | SPSC lock-free ring buffer (32 events) | ~30 `volatile` flags polled in `loop()` |
| `nav` | `mrajg_nav_step` etc. | [state-machine.md](state-machine.md) | monolithic `main.cpp`/`gui.h` |

## Conventions that make Lean translation direct

* **Total functions.** Preconditions are replaced by defined behaviour for every input (e.g. `queue_next(pos, 0) = 0`,
  `cursor_step` pulls a stale cursor into range). A Lean `def` is total anyway, so the translation has no side conditions
  that the C code silently relies on.
* **No hidden state.** Debounce state, RNG state and nav state are explicit structs passed in.
* **Straight-line integer arithmetic**, guarded against overflow *before* it can happen (`cursor + 1 < len`, never `cursor + 1 <= len - 1`
  on possibly-zero `len`).
* **One decision per `if`**, same shape as the Lean `if … then … else`.

## Worked example: `mrajg_cursor_step`

```c
uint32_t mrajg_cursor_step(uint32_t cursor, uint32_t len, int dir) {
    if (len == 0u) return 0u;
    if (cursor >= len) cursor = len - 1u;
    if (dir > 0 && cursor + 1u < len) return cursor + 1u;
    if (dir < 0 && cursor > 0u)       return cursor - 1u;
    return cursor;
}
```
```lean
def cursorStep (cur len : Nat) (dir : Int) : Nat :=
  if len = 0 then 0 else
    let c := if cur ≥ len then len - 1 else cur
    if dir > 0 ∧ c + 1 < len then c + 1
    else if dir < 0 ∧ c > 0 then c - 1
    else c
theorem cursorStep_lt (cur len : Nat) (dir : Int) (h : 0 < len) : cursorStep cur len dir < len
```
