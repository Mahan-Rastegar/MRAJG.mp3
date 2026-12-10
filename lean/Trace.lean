import MRAJG.Nav
/-!
# Translation validation: replay the C test's random walk on the Lean model

`tests/c/test_nav.c` drives `mrajg_nav_step` with a deterministic pseudo-random event stream and prints an
FNV-1a hash of every (state, effects) pair. This program does the same with the Lean `step` function. Equal hashes
mean the proved model and the C code agree on every one of the 300 000+ transitions (state, effects and all).
This is evidence about the *correspondence*, not a proof of it; see docs/formal-verification.md.
-/
open MRAJG

def fnv (h v : UInt32) : UInt32 := Id.run do
  let mut h := h
  for i in [0:4] do
    h := h ^^^ ((v >>> (8 * i).toUInt32) &&& 0xFF)
    h := h * 16777619
  return h

def simListLen (kind arg : Nat) : Nat := (kind * 7 + arg * 3) % 23

def flags (fx : Fx) : Nat :=
  (if fx.redraw then 1 else 0) + (if fx.loadList then 2 else 0) + (if fx.play then 4 else 0) +
  (if fx.pauseToggle then 8 else 0) + (if fx.setVolume then 16 else 0) + (if fx.sleep then 32 else 0) +
  (if fx.restart then 64 else 0) + (if fx.sdRemount then 128 else 0)

def hashState (h : UInt32) (s : Nav) (fx : Fx) : UInt32 :=
  let u := Nat.toUInt32
  let h := fnv h (u s.screen ||| u s.locked <<< 8 ||| u s.volume <<< 16 ||| u s.battery <<< 24)
  let h := fnv h (u s.idle ||| u s.playing <<< 8 ||| u s.paused <<< 16 ||| u s.homeCursor <<< 24)
  let h := fnv h (u s.filterKind ||| u s.qKind <<< 8 ||| u s.qOrigin <<< 16)
  let h := fnv h (u s.cursor)
  let h := fnv h (u s.listLen)
  let h := fnv h (u s.groupCursor)
  let h := fnv h (u s.groupSel)
  let h := fnv h (u s.qArg)
  let h := fnv h (u s.qLen)
  let h := fnv h (u s.qPos)
  let h := fnv h (u (flags fx))
  let h := fnv h (u fx.listKind ||| u fx.playKind <<< 8)
  let h := fnv h (u fx.listArg)
  let h := fnv h (u fx.playArg)
  fnv h (u fx.playPos)

def main (args : List String) : IO Unit := do
  let steps := match args with
    | a :: _ => a.toNat!
    | [] => 300000
  let mut h : UInt32 := 2166136261
  let mut s := Nav.init
  let mut seed : UInt32 := 12345
  for _ in [0:steps] do
    seed := seed * 1664525 + 1013904223
    let ty : Nat := 1 + ((seed >>> 24).toNat % 15)
    let mut arg : Nat := if ty == 15 then (seed >>> 8).toNat % 130 else (seed >>> 8).toNat % 40
    if ty == 12 then arg := arg % 25
    let (s1, fx) := step s ty arg
    s := s1
    h := hashState h s fx
    if fx.loadList then
      let (s2, fx2) := step s 12 (simListLen fx.listKind fx.listArg)
      s := s2
      h := hashState h s fx2
  IO.println s!"nav trace hash after {steps} steps: {String.mk ((Nat.toDigits 16 h.toNat).reverse.reverse)}"
