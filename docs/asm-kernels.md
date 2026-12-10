# ASM kernels (`asm/x86_64/kernels.asm`)

Four tiny routines in NASM (`elf64`, System V ABI, caller-saved registers only, no stack use). Each has a C reference
(`core/src/kernels_ref.c`) with *identical* semantics; `core/include/mrajg/kernels.h` selects the ASM twin when
`MRAJG_USE_ASM` is defined (the Makefile does so on x86-64).

| Kernel | Contract | ASM idea |
|---|---|---|
| `clamp_i32(x, lo, hi)` | `min(max(x, lo), hi)`, total (`lo > hi` → `hi`) | `cmp` + `cmovl` + `cmp` + `cmovg` — branch-free |
| `divmod10_u32(n, *rem)` | `n / 10`, `n % 10` (NULL `rem` allowed) | `q = (n × 0xCCCCCCCD) >> 35` via one 64-bit `imul`; `r = n − 10q` with `lea`+`add` |
| `scale_u32(num, den, width)` | `den=0 → 0`; `num ≥ den → width`; else `⌊num·width/den⌋` | 64-bit `imul`, then `div rcx` only when `num < den` |
| `battery_pct(mv)` | `clamp((2·mv − 3350)/8, 0, 100)` | `lea eax,[rax*2−3350]`, `cmovs`, `shr 3`, `cmova` |

## Why these four

They are the arithmetic the UI executes continuously (page/row split on every scroll and redraw, progress-bar pixels
10×/s, battery % every 5 s, clamps everywhere) and they have a crisp mathematical contract, which makes them good
targets for a hand-written implementation whose correctness can be argued completely.

## Evidence of correctness

* `tests/c/test_kernels_diff.c`: **all 2^32** inputs for `divmod10`, **all 65 536** for `battery_pct`, the full
  edge-value grid and 5 million random triples each for `clamp` and `scale` — ASM result == C result.
* Lean (`lean/MRAJG/Kernels.lean`): `divMagic_correct` (the multiply-shift equals `n/10` for every `n < 2^32`),
  `divMagic_no_overflow` (the 64-bit product never wraps), `scale_div_no_overflow` (the quotient of `div rcx` is below 2^32,
  so the instruction can't fault with #DE), `scale_le_width`, `batteryPct_mono`, `batteryPct_le_100`, …

## Limits

* x86-64 only. The device is Xtensa (ESP32-S3), where the C reference is used; an Xtensa/RISC-V port would be written
  against the same contract and re-checked with the same differential test (run on an emulator or on target).
* The ASM is not itself verified by a tool (no CompCert/Vale/`s2n-bignum`-style proof); it is *tested exhaustively where
  the domain is small* and the algebraic facts it depends on are proved on the model.
