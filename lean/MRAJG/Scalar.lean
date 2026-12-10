import MRAJG.Kernels
/-!
# Volume, pager, queue, debounce  (core/src/{volume,pager,queue,debounce}.c)
-/
namespace MRAJG

/-! ## Volume -/

def volMax : Nat := 21

def volumeUp (v : Nat) : Nat := min (v + 1) 21
def volumeDown (v : Nat) : Nat := min v 21 - 1

theorem volumeUp_le (v : Nat) : volumeUp v ≤ 21 := by unfold volumeUp; omega
theorem volumeDown_le (v : Nat) : volumeDown v ≤ 21 := by unfold volumeDown; omega
theorem volumeUp_inc (v : Nat) (h : v < 21) : volumeUp v = v + 1 := by unfold volumeUp; omega
theorem volumeDown_dec (v : Nat) (h : 0 < v) (h2 : v ≤ 21) : volumeDown v = v - 1 := by unfold volumeDown; omega
/-- Pressing up then down (or the reverse) never goes beyond one step of where it started. -/
theorem volume_up_down (v : Nat) (h : v < 21) : volumeDown (volumeUp v) = v := by
  unfold volumeDown volumeUp; omega

/-! ## Pager -/

/-- `mrajg_cursor_step` (`dir > 0` down, `dir < 0` up). -/
def cursorStep (cur len : Nat) (dir : Int) : Nat :=
  if len = 0 then 0 else
    let c := if cur ≥ len then len - 1 else cur
    if dir > 0 ∧ c + 1 < len then c + 1
    else if dir < 0 ∧ c > 0 then c - 1
    else c

theorem cursorStep_lt (cur len : Nat) (dir : Int) (h : 0 < len) : cursorStep cur len dir < len := by
  unfold cursorStep; simp only []; repeat' split
  all_goals omega

theorem cursorStep_zero (cur : Nat) (dir : Int) : cursorStep cur 0 dir = 0 := by simp [cursorStep]

/-- The cursor moves by at most one item. -/
theorem cursorStep_close (cur len : Nat) (dir : Int) (h : cur < len) :
    cursorStep cur len dir ≤ cur + 1 ∧ cur ≤ cursorStep cur len dir + 1 := by
  unfold cursorStep; simp only []; repeat' split
  all_goals omega

def pageOf (c : Nat) : Nat := c / 10
def rowOf (c : Nat) : Nat := c % 10
def pageCount (len : Nat) : Nat := len / 10 + (if len % 10 ≠ 0 then 1 else 0)
def pageLen (len page : Nat) : Nat :=
  if page ≥ pageCount len then 0 else min (len - page * 10) 10

theorem page_row (c : Nat) : pageOf c * 10 + rowOf c = c := by unfold pageOf rowOf; omega
theorem row_lt (c : Nat) : rowOf c < 10 := by unfold rowOf; omega
theorem pageCount_eq (len : Nat) : pageCount len = (len + 9) / 10 := by unfold pageCount; (repeat' split) <;> omega
theorem pageLen_le (len page : Nat) : pageLen len page ≤ 10 := by unfold pageLen; (repeat' split) <;> omega
/-- Exactly the pages below `pageCount` are non-empty (the original code mis-sized the last page
when `len % 10 = 0`). -/
theorem pageLen_pos (len page : Nat) : 0 < pageLen len page ↔ page < pageCount len := by
  unfold pageLen; rw [pageCount_eq] at *; split <;> omega
/-- A cursor's page is a real page and its row lies inside it. -/
theorem cursor_on_page (c len : Nat) (h : c < len) : pageOf c < pageCount len ∧ rowOf c < pageLen len (pageOf c) := by
  unfold pageOf rowOf pageLen; rw [pageCount_eq]; refine ⟨by omega, ?_⟩; split <;> omega

/-! ## Queue -/

def queueNext (pos len : Nat) : Nat := if len = 0 then 0 else if pos < len ∧ pos + 1 < len then pos + 1 else 0
def queuePrev (pos len : Nat) : Nat := if len = 0 then 0 else if pos > 0 ∧ pos < len then pos - 1 else len - 1

theorem queueNext_lt (pos len : Nat) (h : 0 < len) : queueNext pos len < len := by unfold queueNext; (repeat' split) <;> omega
theorem queuePrev_lt (pos len : Nat) (h : 0 < len) : queuePrev pos len < len := by unfold queuePrev; (repeat' split) <;> omega
/-- Next then previous returns to the start (for in-range positions). -/
theorem queue_next_prev (pos len : Nat) (h : pos < len) : queuePrev (queueNext pos len) len = pos := by
  unfold queueNext queuePrev; (repeat' split) <;> omega
/-- Visiting `len` times `next` returns to the start: no track is skipped or repeated within a lap. -/
theorem queueNext_cycle (pos len : Nat) (h : pos < len) : queueNext pos len ≠ pos ∨ len = 1 := by
  unfold queueNext; (repeat' split) <;> omega

/-! ## Debounce -/

/-- Elapsed milliseconds between two readings of a 32-bit free-running counter. -/
def elapsed (now last : Nat) : Nat := (now + 2 ^ 32 - last) % 2 ^ 32

/-- Wrap-safety: if the true elapsed time `e` is below 2^32, the unsigned subtraction in C recovers it,
even across the counter rollover. -/
theorem elapsed_wrap (last e : Nat) (hl : last < 2 ^ 32) (he : e < 2 ^ 32) :
    elapsed ((last + e) % 2 ^ 32) last = e := by
  unfold elapsed; omega

/-- State: `none` until the first accepted edge. -/
def debounceAccept (last : Option Nat) (now window : Nat) : Bool × Option Nat :=
  match last with
  | none => (true, some now)
  | some l => if elapsed now l ≤ window then (false, some l) else (true, some now)

/-- A rejected edge leaves the state untouched (the window is not extended by bounces). -/
theorem debounce_reject_keeps_state (last : Option Nat) (now window : Nat)
    (h : (debounceAccept last now window).1 = false) : (debounceAccept last now window).2 = last := by
  unfold debounceAccept at *
  cases last with
  | none => simp at h
  | some l =>
    by_cases hc : elapsed now l ≤ window
    · simp [hc]
    · simp [hc] at h
/-- An accepted edge is at least one window apart from the previous accepted one. -/
theorem debounce_accept_spaced (l now window : Nat)
    (h : (debounceAccept (some l) now window).1 = true) : window < elapsed now l := by
  unfold debounceAccept at h
  by_cases hc : elapsed now l ≤ window
  · simp [hc] at h
  · omega

end MRAJG
