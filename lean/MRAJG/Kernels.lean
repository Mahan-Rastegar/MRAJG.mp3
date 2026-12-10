/-!
# Arithmetic kernels (core/src/kernels_ref.c  and  asm/x86_64/kernels.asm)

C `int32_t`/`uint32_t` are modelled by `Int` / `Nat` together with the range side conditions that the C
code guarantees; each theorem states exactly the property the C/ASM code relies on.
-/
namespace MRAJG

/-- `mrajg_ref_clamp_i32`: `min (max x lo) hi`. -/
def clamp (x lo hi : Int) : Int := min (max x lo) hi

theorem clamp_le_hi (x lo hi : Int) : clamp x lo hi ≤ hi := by unfold clamp; omega
theorem clamp_ge_lo (x lo hi : Int) (h : lo ≤ hi) : lo ≤ clamp x lo hi := by unfold clamp; omega
theorem clamp_id (x lo hi : Int) (h1 : lo ≤ x) (h2 : x ≤ hi) : clamp x lo hi = x := by unfold clamp; omega

/-! ## divmod10 by multiplication (the ASM trick) -/

/-- The multiply-shift quotient used by `mrajg_asm_divmod10_u32`. -/
def divMagic (n : Nat) : Nat := (n * 0xCCCCCCCD) >>> 35

/-- For **every** 32-bit `n`, `(n * 0xCCCCCCCD) >> 35 = n / 10`. (The C test checks all 2^32 inputs
too; this is the proof.) -/
theorem divMagic_correct (n : Nat) (h : n < 2 ^ 32) : divMagic n = n / 10 := by
  unfold divMagic
  rw [Nat.shiftRight_eq_div_pow]
  omega

/-- The 64-bit product cannot overflow, so `imul rax, rcx` is exact. -/
theorem divMagic_no_overflow (n : Nat) (h : n < 2 ^ 32) : n * 0xCCCCCCCD < 2 ^ 64 := by
  have : n * 0xCCCCCCCD ≤ (2 ^ 32 - 1) * 0xCCCCCCCD := Nat.mul_le_mul_right _ (by omega)
  omega

/-- Remainder computation of the ASM (`n - 10*q`) is exact and < 10. -/
theorem rem_correct (n : Nat) (h : n < 2 ^ 32) : n - 10 * divMagic n = n % 10 ∧ n % 10 < 10 := by
  rw [divMagic_correct n h]; omega

/-! ## progress-bar scaling -/

/-- `mrajg_ref_scale_u32`. -/
def scale (num den width : Nat) : Nat :=
  if den = 0 then 0 else if num ≥ den then width else num * width / den

theorem scale_le_width (num den width : Nat) : scale num den width ≤ width := by
  unfold scale
  split
  · omega
  · split
    · omega
    · rename_i h1 h2
      exact Nat.div_le_of_le_mul (Nat.mul_le_mul_right width (show num ≤ den by omega))

/-- The ASM executes `div rcx` only when `num < den` and `width < 2^32`; then the 64-bit quotient fits in
32 bits, so `div` cannot raise #DE (quotient overflow). -/
theorem scale_div_no_overflow (num den width : Nat) (hn : num < den) (hw : width < 2 ^ 32) :
    num * width / den < 2 ^ 32 := by
  have h : num * width / den ≤ width := Nat.div_le_of_le_mul (Nat.mul_le_mul_right width (show num ≤ den by omega))
  omega

theorem scale_zero_den (num width : Nat) : scale num 0 width = 0 := by simp [scale]
theorem scale_full (num den width : Nat) (h : 0 < den) (h2 : den ≤ num) : scale num den width = width := by
  unfold scale; rw [if_neg (by omega), if_pos (by omega)]

/-! ## battery percentage -/

/-- `mrajg_ref_battery_pct`: pin millivolts → percent (1:2 divider, 3350..4150 mV). -/
def batteryPct (pinMv : Nat) : Nat :=
  let v := 2 * pinMv
  if v ≤ 3350 then 0 else min ((v - 3350) / 8) 100

theorem batteryPct_le_100 (mv : Nat) : batteryPct mv ≤ 100 := by unfold batteryPct; simp only []; (repeat' split) <;> omega

theorem batteryPct_mono (a b : Nat) (h : a ≤ b) : batteryPct a ≤ batteryPct b := by
  unfold batteryPct; simp only []; (repeat' split) <;> omega

theorem batteryPct_zero_low (mv : Nat) (h : mv ≤ 1675) : batteryPct mv = 0 := by
  unfold batteryPct; simp only []; (repeat' split) <;> omega

theorem batteryPct_full (mv : Nat) (h : 2075 ≤ mv) : batteryPct mv = 100 := by
  unfold batteryPct; simp only []; (repeat' split) <;> omega

end MRAJG
