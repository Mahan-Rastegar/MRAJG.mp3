import MRAJG.Scalar
/-!
# The UI state machine  (core/src/nav.c)

A line-by-line model of `mrajg_nav_step`. Numbers are the C enum values (see `core/include/mrajg/nav.h`
and `event.h`); they are written as literals through the macros below so that `omega` can reason about them.
The C `uint8_t/uint32_t` fields are modelled by `Nat`; the invariant keeps every value inside the
range the C type needs (checked against the C code by the trace comparison in `scripts/check_lean.sh`).
-/
namespace MRAJG

-- screens
macro "S_HOME" : term => `(0)
macro "S_PIECES" : term => `(1)
macro "S_COMPOSERS" : term => `(2)
macro "S_ERAS" : term => `(3)
macro "S_SETTINGS" : term => `(4)
macro "S_FILTERED" : term => `(5)
macro "S_PLAYING" : term => `(6)
-- list kinds
macro "L_NONE" : term => `(0)
macro "L_ALL" : term => `(1)
macro "L_COMPOSERS" : term => `(2)
macro "L_ERAS" : term => `(3)
macro "L_COMPOSER_PIECES" : term => `(4)
macro "L_ERA_PIECES" : term => `(5)
-- events
macro "E_UP" : term => `(1)
macro "E_DOWN" : term => `(2)
macro "E_SELECT" : term => `(3)
macro "E_BACK" : term => `(4)
macro "E_PLAY_PAUSE" : term => `(5)
macro "E_NEXT" : term => `(6)
macro "E_PREV" : term => `(7)
macro "E_VOL_UP" : term => `(8)
macro "E_VOL_DOWN" : term => `(9)
macro "E_HOLD" : term => `(10)
macro "E_POWER" : term => `(11)
macro "E_LIST_LOADED" : term => `(12)
macro "E_TRACK_ENDED" : term => `(13)
macro "E_TICK" : term => `(14)
macro "E_BATTERY" : term => `(15)

structure Nav where
  screen : Nat
  locked : Nat
  volume : Nat
  battery : Nat
  idle : Nat
  playing : Nat
  paused : Nat
  homeCursor : Nat
  filterKind : Nat
  qKind : Nat
  qOrigin : Nat
  cursor : Nat
  listLen : Nat
  groupCursor : Nat
  groupSel : Nat
  qArg : Nat
  qLen : Nat
  qPos : Nat
  deriving Repr, DecidableEq

/-- Effects (the C flag bits, as booleans). -/
structure Fx where
  redraw : Bool := false
  loadList : Bool := false
  play : Bool := false
  pauseToggle : Bool := false
  setVolume : Bool := false
  sleep : Bool := false
  restart : Bool := false
  sdRemount : Bool := false
  listKind : Nat := 0
  listArg : Nat := 0
  playKind : Nat := 0
  playArg : Nat := 0
  playPos : Nat := 0
  deriving Repr, DecidableEq

def Nav.init : Nav :=
  { screen := 0, locked := 0, volume := 12, battery := 100, idle := 0, playing := 0, paused := 0,
    homeCursor := 0, filterKind := 4, qKind := 0, qOrigin := 1, cursor := 0, listLen := 4,
    groupCursor := 0, groupSel := 0, qArg := 0, qLen := 0, qPos := 0 }

def isListScreen (scr : Nat) : Bool := scr == 1 || scr == 2 || scr == 3 || scr == 5
def isUserEvent (t : Nat) : Bool := (1 ≤ t && t ≤ 9) || t == 11

def depth (scr : Nat) : Nat := if scr = 0 then 0 else if scr = 5 then 2 else if scr = 6 then 3 else 1

def goHome (s : Nav) : Nav := { s with screen := 0, cursor := s.homeCursor, listLen := 4 }

def enterList (s : Nav) (fx : Fx) (scr cursor kind arg : Nat) : Nav × Fx :=
  ({ s with screen := scr, cursor := cursor, listLen := 0 },
   { fx with loadList := true, redraw := true, listKind := kind, listArg := arg })

def emitPlay (s : Nav) (fx : Fx) : Fx :=
  { fx with play := true, redraw := true, playKind := s.qKind, playArg := s.qArg, playPos := s.qPos }

def startPlay (s : Nav) (fx : Fx) (kind arg len pos origin : Nat) : Nav × Fx :=
  let s := { s with qKind := kind, qArg := arg, qLen := len, qPos := pos, qOrigin := origin,
                    playing := 1, paused := 0, screen := 6 }
  (s, emitPlay s fx)

def queueMove (s : Nav) (fx : Fx) (forward : Bool) : Nav × Fx :=
  if s.playing = 0 then (s, fx) else
    let s := { s with qPos := if forward then queueNext s.qPos s.qLen else queuePrev s.qPos s.qLen, paused := 0 }
    (s, emitPlay s fx)

def onSelect (s : Nav) (fx : Fx) : Nav × Fx :=
  if s.screen = 0 then
    let s := { s with homeCursor := s.cursor }
    if s.cursor = 0 then enterList s fx 1 0 1 0
    else if s.cursor = 1 then enterList s fx 2 0 2 0
    else if s.cursor = 2 then enterList s fx 3 0 3 0
    else ({ s with screen := 4, cursor := 0, listLen := 3 }, { fx with redraw := true })
  else if s.screen = 1 then
    if s.listLen > 0 then startPlay s fx 1 0 s.listLen s.cursor 1 else (s, fx)
  else if s.screen = 2 ∨ s.screen = 3 then
    if s.listLen > 0 then
      let fk := if s.screen = 2 then 4 else 5
      let s := { s with groupCursor := s.cursor, groupSel := s.cursor, filterKind := fk }
      enterList s fx 5 0 fk s.groupSel
    else (s, fx)
  else if s.screen = 5 then
    if s.listLen > 0 then startPlay s fx s.filterKind s.groupSel s.listLen s.cursor 5 else (s, fx)
  else if s.screen = 4 then
    if s.cursor = 0 then (s, { fx with restart := true })
    else if s.cursor = 1 then (s, { fx with sdRemount := true })
    else (s, { fx with sleep := true })
  else (s, fx)

def onBack (s : Nav) (fx : Fx) : Nav × Fx :=
  if s.screen = 0 then
    if s.playing ≠ 0 then ({ s with screen := 6 }, { fx with redraw := true }) else (s, fx)
  else if s.screen = 1 ∨ s.screen = 2 ∨ s.screen = 3 ∨ s.screen = 4 then
    (goHome s, { fx with redraw := true })
  else if s.screen = 5 then
    if s.filterKind = 4 then enterList s fx 2 s.groupCursor 2 0 else enterList s fx 3 s.groupCursor 3 0
  else if s.screen = 6 then
    if s.qOrigin = 5 then
      let s := { s with filterKind := s.qKind, groupSel := s.qArg, groupCursor := s.qArg }
      enterList s fx 5 s.qPos s.qKind s.qArg
    else enterList s fx 1 s.qPos 1 0
  else (s, fx)

def onUser (s : Nav) (ev : Nat) (fx : Fx) : Nav × Fx :=
  if ev = 1 ∨ ev = 2 then
    if isListScreen s.screen || s.screen == 0 || s.screen == 4 then
      let c := cursorStep s.cursor s.listLen (if ev = 2 then 1 else -1)
      ({ s with cursor := c }, { fx with redraw := fx.redraw || decide (c ≠ s.cursor) })
    else (s, fx)
  else if ev = 3 then onSelect s fx
  else if ev = 4 then onBack s fx
  else if ev = 5 then
    if s.playing ≠ 0 then ({ s with paused := if s.paused = 0 then 1 else 0 }, { fx with pauseToggle := true, redraw := true })
    else (s, fx)
  else if ev = 6 then queueMove s fx true
  else if ev = 7 then queueMove s fx false
  else if ev = 8 then ({ s with volume := volumeUp s.volume }, { fx with setVolume := true, redraw := true })
  else if ev = 9 then ({ s with volume := volumeDown s.volume }, { fx with setVolume := true, redraw := true })
  else (s, fx)

/-- Everything `mrajg_nav_step` does after resetting the idle counter. -/
def stepCore (s : Nav) (ev arg : Nat) : Nav × Fx :=
  let fx : Fx := {}
  if ev = 10 then ({ s with locked := if s.locked = 0 then 1 else 0 }, { fx with redraw := true })
  else if ev = 11 then (s, { fx with sleep := true })
  else if ev = 12 then
    if isListScreen s.screen then
      let cur := if arg = 0 then 0 else if s.cursor ≥ arg then arg - 1 else s.cursor
      ({ s with listLen := arg, cursor := cur }, { fx with redraw := true })
    else (s, fx)
  else if ev = 13 then queueMove s fx true
  else if ev = 14 then
    let s := if s.playing = 0 ∧ s.idle < 255 then { s with idle := s.idle + 1 } else s
    (s, { fx with sleep := s.playing = 0 ∧ s.idle > 5 })
  else if ev = 15 then
    let b := min arg 100
    ({ s with battery := b }, { fx with redraw := true, sleep := b = 0 })
  else if s.locked = 0 ∧ isUserEvent ev then onUser s ev fx
  else (s, fx)

/-- `mrajg_nav_step`: event type `ev`, argument `arg`. -/
def step (s : Nav) (ev arg : Nat) : Nav × Fx :=
  stepCore (if isUserEvent ev then { s with idle := 0 } else s) ev arg

/-! ## The invariant -/

def Inv (s : Nav) : Prop :=
  s.screen < 7 ∧ s.volume ≤ 21 ∧ s.battery ≤ 100 ∧ s.locked ≤ 1 ∧ s.playing ≤ 1 ∧ s.paused ≤ 1 ∧
  s.homeCursor < 4 ∧ (s.listLen = 0 ∨ s.cursor < s.listLen) ∧
  (s.screen = 0 → s.listLen = 4) ∧ (s.screen = 4 → s.listLen = 3) ∧
  (s.playing ≠ 0 → 0 < s.qLen ∧ s.qPos < s.qLen) ∧ (s.screen = 6 → s.playing ≠ 0) ∧
  (s.filterKind = 4 ∨ s.filterKind = 5) ∧ (s.qOrigin = 1 ∨ s.qOrigin = 5) ∧
  (s.qOrigin = 5 → s.qKind = 4 ∨ s.qKind = 5)

theorem inv_init : Inv Nav.init := by
  simp [Inv, Nav.init]

/-- Invariant plus: a requested PLAY names a position inside the queue it names. -/
def PlayOK (p : Nav × Fx) : Prop :=
  Inv p.1 ∧ (p.2.play = true → 0 < p.1.qLen ∧ p.2.playPos < p.1.qLen ∧
    p.2.playKind = p.1.qKind ∧ p.2.playArg = p.1.qArg)

theorem queueMove_ok (s : Nav) (fx : Fx) (b : Bool) (h : Inv s) (hf : fx.play = false) :
    PlayOK (queueMove s fx b) := by
  have qn := queueNext_lt s.qPos s.qLen
  have qp := queuePrev_lt s.qPos s.qLen
  simp only [Inv] at h
  simp only [queueMove, emitPlay, PlayOK, Inv]
  repeat' split
  all_goals simp_all
  all_goals omega

theorem onSelect_ok (s : Nav) (fx : Fx) (h : Inv s) (hf : fx.play = false) : PlayOK (onSelect s fx) := by
  simp only [Inv] at h
  simp only [onSelect, enterList, startPlay, emitPlay, PlayOK, Inv]
  repeat' split
  all_goals simp_all
  all_goals omega

theorem onBack_ok (s : Nav) (fx : Fx) (h : Inv s) (hf : fx.play = false) : PlayOK (onBack s fx) := by
  simp only [Inv] at h
  simp only [onBack, goHome, enterList, PlayOK, Inv]
  repeat' split
  all_goals simp_all
  all_goals omega

theorem onUser_ok (s : Nav) (ev : Nat) (fx : Fx) (h : Inv s) (hf : fx.play = false) : PlayOK (onUser s ev fx) := by
  have cs := cursorStep_lt s.cursor s.listLen (if ev = 2 then 1 else -1)
  have vu := volumeUp_le s.volume
  have vd := volumeDown_le s.volume
  have hh := h
  simp only [Inv] at h
  unfold onUser
  repeat' split
  all_goals first
    | exact onSelect_ok s fx hh hf
    | exact onBack_ok s fx hh hf
    | exact queueMove_ok s fx _ hh hf
    | (simp only [PlayOK, Inv, isListScreen, Bool.or_eq_true, beq_iff_eq] at *; simp_all; try omega)

theorem stepCore_ok (s : Nav) (ev arg : Nat) (h : Inv s) : PlayOK (stepCore s ev arg) := by
  have hq := queueMove_ok s {} true h rfl
  have hu := fun e => onUser_ok s e {} h rfl
  have hh := h
  simp only [Inv] at h
  unfold stepCore
  repeat' split
  all_goals first
    | exact hq
    | exact hu _
    | (clear hq hu hh; simp only [PlayOK, Inv, isListScreen, Bool.or_eq_true, beq_iff_eq] at *; simp_all; try omega)

/-- Every transition, from every state satisfying `Inv`, lands in a state satisfying `Inv`; and whenever a
transition asks the HAL to play something, the requested position lies inside the queue it names. -/
theorem step_safe (s : Nav) (ev arg : Nat) (h : Inv s) : PlayOK (step s ev arg) := by
  unfold step
  apply stepCore_ok
  split
  · simp only [Inv] at h ⊢; omega
  · exact h

theorem step_inv (s : Nav) (ev arg : Nat) (h : Inv s) : Inv (step s ev arg).1 := (step_safe s ev arg h).1

/-- With the hold switch on, no button changes anything but the idle counter
(buttons 1..9: scroll, select, back, play/pause, next, prev, volume). -/
theorem locked_inert (s : Nav) (ev arg : Nat) (hl : s.locked = 1) (h1 : 1 ≤ ev) (h2 : ev ≤ 9) :
    step s ev arg = ({ s with idle := 0 }, {}) := by
  have e1 : ev ≠ 10 := by omega
  have e2 : ev ≠ 11 := by omega
  have e3 : ev ≠ 12 := by omega
  have e4 : ev ≠ 13 := by omega
  have e5 : ev ≠ 14 := by omega
  have e6 : ev ≠ 15 := by omega
  have e7 : isUserEvent ev = true := by simp [isUserEvent]; omega
  simp [step, stepCore, e1, e2, e3, e4, e5, e6, e7, hl]

/-- The idle-sleep request only ever happens while nothing is playing. -/
theorem tick_sleep_idle_only (s : Nav) (arg : Nat) (h : (step s 14 arg).2.sleep = true) : s.playing = 0 := by
  by_cases hp : s.playing = 0
  · exact hp
  · simp [step, stepCore, isUserEvent, hp] at h

theorem onBack_depth (s : Nav) (fx : Fx) (h : Inv s) (hs : s.screen ≠ 0) :
    depth (onBack s fx).1.screen < depth s.screen := by
  have h7 := h.1
  simp only [Inv] at h
  simp only [onBack, goHome, enterList, depth]
  repeat' split
  all_goals simp_all
  all_goals omega

/-- BACK strictly moves up the screen tree from every screen except HOME. -/
theorem back_decreases_depth (s : Nav) (h : Inv s) (hl : s.locked = 0) (hs : s.screen ≠ 0) :
    depth (step s 4 0).1.screen < depth s.screen := by
  have := onBack_depth { s with idle := 0 } {} (by simp only [Inv] at h ⊢; omega) hs
  simpa [step, stepCore, onUser, isUserEvent, hl] using this

/-- Hold toggles twice → back to the original lock state. -/
theorem hold_involutive (s : Nav) (h : s.locked ≤ 1) :
    (step (step s 10 0).1 10 0).1.locked = s.locked := by
  unfold step stepCore
  by_cases hl : s.locked = 0 <;> simp [isUserEvent, hl] <;> omega

end MRAJG
