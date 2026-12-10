# Formal verification with Lean 4

Everything under `lean/` type-checks with Lean 4.20 (`lake build`), contains no `sorry`, and uses only core Lean
(no Mathlib; tactics: `omega`, `simp`, `split`). Run it with `make test-lean` (or `scripts/check_lean.sh`).

## What is proved

| File | Theorems (all machine-checked) |
|---|---|
| `Kernels.lean` | `clamp_le_hi`, `clamp_ge_lo`, `clamp_id`; **`divMagic_correct`**: `(n·0xCCCCCCCD)>>35 = n/10` for all `n < 2^32`; `divMagic_no_overflow` (product < 2^64); `rem_correct`; `scale_le_width`, `scale_full`, `scale_zero_den`, **`scale_div_no_overflow`** (the ASM `div` cannot raise #DE); `batteryPct_le_100`, `batteryPct_mono`, `batteryPct_zero_low`, `batteryPct_full` |
| `Scalar.lean` | volume: `volumeUp_le`, `volumeDown_le`, `volumeUp_inc`, `volumeDown_dec`, `volume_up_down`; pager: `cursorStep_lt`, `cursorStep_zero`, `cursorStep_close` (moves by ≤ 1), `page_row` (`page·10 + row = cursor`), `row_lt`, `pageCount_eq`, `pageLen_le`, **`pageLen_pos`** (page non-empty ⇔ `page < pageCount`), `cursor_on_page`; queue: `queueNext_lt`, `queuePrev_lt`, `queue_next_prev`, `queueNext_cycle`; debounce: **`elapsed_wrap`** (correct across counter rollover), `debounce_reject_keeps_state`, `debounce_accept_spaced` |
| `Nav.lean` | `inv_init`; **`step_safe`/`step_inv`**: every transition from every state satisfying `Inv` lands in `Inv`, and every `PLAY` effect names a position inside the queue it names (`PlayOK`); **`locked_inert`**; `tick_sleep_idle_only`; **`back_decreases_depth`** (+ `onBack_depth`); `hold_involutive` |

Consequences for the device (assuming the C code matches the model, see below): the cursor can never leave its list, no
track index can leave its queue, the volume never leaves 0..21, an empty library can never be "played", BACK from any
screen reaches HOME in at most three presses, and a locked device ignores its buttons.

## What is *not* proved — read this

1. **The proofs are about the Lean model of the C code, not the C code.** The link is by (a) writing the C so each function
   is a direct, total, branch-for-branch image of its Lean definition (see [core-modules.md](core-modules.md)),
   (b) *translation validation*: `scripts/check_lean.sh` replays a 300 000-step deterministic event stream through both
   the C `mrajg_nav_step` and the Lean `step` and compares an FNV-1a hash of every (state, effects) pair — they agree
   (`ddfa0211`), and (c) the C test-suite checks the same invariant dynamically (`mrajg_nav_invariant`).
   This gives strong evidence, not a proof, of equivalence. A real proof of the C needs a C verifier
   (Frama-C/WP with ACSL, VST/CompCert, or Cerberus-BMC) or a C→Lean extractor; the code style was chosen to make that feasible.
2. **Numbers are `Nat`/`Int` in Lean, fixed-width in C.** Overflow freedom is argued case by case (`cursor + 1 < len`
   guards, `elapsed_wrap`, `divMagic_no_overflow`) rather than by a bit-vector model. A bit-precise variant using `BitVec 32`
   and `bv_decide` is the natural upgrade for the kernels.
3. **The Rust store and the ASM are not translated to Lean.** The store is covered by tests (round-trip, determinism,
   corruption sweep over every byte, UTF-8 truncation) and by lints; the ASM by exhaustive/differential tests plus the
   algebraic lemmas above. Candidates for formalisation: Rust → Lean with Aeneas/Charon (the reader is `no_std`, no
   `unsafe`, loop-light — the intended fit), ASM with a Lean semantics of the four instructions' effects.
4. **The environment is assumed:** the HAL delivers `LIST_LOADED` right after `LOAD_LIST`, the store returns consistent list
   lengths, `mrajg_evq_push` has a single producer context. Violations are survivable (clamping, `Error` results) but not covered by the theorems.
5. **Liveness and timing** (the screen redraws within *x* ms, audio never underruns) are out of scope.

## How the proof found a bug

The first attempt at `step_safe` failed on `BACK` from PLAYING: it copies `q_kind` into `filter_kind`, which must be a
`*_PIECES` kind, but the invariant did not say `q_origin = FILTERED ⇒ q_kind ∈ {COMPOSER_PIECES, ERA_PIECES}`.
No reachable state violated it (all 300 000 random steps were fine) — the proof demanded the missing invariant clause,
which was added to both Lean and `mrajg_nav_invariant`.

## Extending

* Add a transition: change `nav.c` and `Nav.lean` together; run `make test-lean`. If the C and Lean disagree the trace check fails;
  if the change breaks an invariant, `step_safe` stops compiling at the offending branch.
* Add a property: state it over `step` in `Nav.lean` (e.g. "SLEEP is never requested while a track plays and the user pressed a key").
* Install Lean: `https://leanprover.github.io/lean4/doc/quickstart.html` (elan). Pinned in `lean/lean-toolchain`.

## Correspondence table

| C | Lean |
|---|---|
| `mrajg_clamp_i32` | `clamp` |
| `mrajg_ref_divmod10_u32` / asm | `divMagic` (+ `Nat./`, `Nat.%`) |
| `mrajg_scale_u32` | `scale` |
| `mrajg_battery_pct` | `batteryPct` |
| `mrajg_volume_up/down` | `volumeUp`, `volumeDown` |
| `mrajg_cursor_step`, `page_*` | `cursorStep`, `pageOf`, `rowOf`, `pageCount`, `pageLen` |
| `mrajg_queue_next/prev` | `queueNext`, `queuePrev` |
| `mrajg_debounce_accept` | `elapsed`, `debounceAccept` |
| `mrajg_nav_t`, `mrajg_fx_t` | `Nav`, `Fx` (flag bits as `Bool`s) |
| `mrajg_nav_step` | `step` = idle reset + `stepCore` (`onUser`, `onSelect`, `onBack`, `queueMove`, `enterList`, `startPlay`) |
| `mrajg_nav_invariant` | `Inv` |
| `mrajg_nav_depth` | `depth` |
