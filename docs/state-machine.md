# The UI state machine (`core/src/nav.c`, `lean/MRAJG/Nav.lean`)

`void mrajg_nav_step(mrajg_nav_t *s, mrajg_event_t ev)` returns `mrajg_fx_t`. It is total (every state/event pair is
handled; unknown event types are ignored), allocation-free and deterministic.

## Screens

```
HOME ─SELECT(item 0)─► PIECES ───────────────SELECT────────────► PLAYING
  │  ─SELECT(item 1)─► COMPOSERS ─SELECT─► FILTERED ─SELECT──────►   ▲
  │  ─SELECT(item 2)─► ERAS      ─SELECT─► FILTERED ─SELECT────────────┘
  │  ─SELECT(item 3)─► SETTINGS (Restart / Re-mount SD / Sleep)
  └─ BACK, only while a track is loaded ─► PLAYING
BACK moves one level up (depth: HOME 0; PIECES, COMPOSERS, ERAS, SETTINGS 1; FILTERED 2; PLAYING 3).
BACK from PLAYING returns to the list the track was started from (PIECES or FILTERED) with the cursor on it.
```

## State (`mrajg_nav_t`)

| Field | Meaning |
|---|---|
| `screen` | current screen |
| `cursor`, `list_len` | selected item and size of the list shown; `list_len == 0` while a load is pending |
| `home_cursor` | HOME item to restore on BACK |
| `group_cursor`, `group_sel`, `filter_kind` | which composer/era list FILTERED shows, and the cursor to restore in COMPOSERS/ERAS |
| `q_kind`, `q_arg`, `q_len`, `q_pos`, `q_origin` | the **play queue**: list kind/argument it was started from, its length, the current position, and the screen BACK returns to |
| `playing`, `paused` | a track is loaded / paused |
| `volume` (0..21), `battery_pct` (0..100), `locked` (hold switch), `idle_ticks` | housekeeping |

The play queue is separate from the displayed list on purpose: the user can browse elsewhere while music
continues, and NEXT/PREV/track-end always operate on the queue (the original used the *displayed* list plus a drifting
offset `z`, which could index past the end).

## Events → transitions

| Event | Effect on state (when not locked) | Effects emitted |
|---|---|---|
| `SCROLL_UP/DOWN` | HOME, SETTINGS, list screens: `cursor = cursor_step(cursor, list_len, ∓1)` (clamped, no wrap, page derived from cursor) | `REDRAW` if the cursor moved |
| `SELECT` | HOME: remember item, enter the list (PIECES/COMPOSERS/ERAS) or SETTINGS. PIECES/FILTERED (non-empty list): start the queue at `cursor`, go to PLAYING. COMPOSERS/ERAS (non-empty): enter FILTERED for that group. SETTINGS: run the selected action | `LOAD_LIST`, `PLAY`, `RESTART`, `SD_REMOUNT`, `SLEEP`, `REDRAW` |
| `BACK` | see the diagram | `LOAD_LIST` + `REDRAW` when a list screen is re-entered |
| `PLAY_PAUSE` | toggles `paused` if a track is loaded | `PAUSE_TOGGLE` |
| `NEXT` / `PREV` | `q_pos = queue_next/prev` (wraps), `paused = 0`, if a track is loaded | `PLAY` |
| `VOL_UP/DOWN` | saturating ±1 | `SET_VOLUME` |
| `HOLD_TOGGLE` | flips `locked` (always processed) | `REDRAW` |
| `POWER` | – (always processed, even when locked) | `SLEEP` |
| `LIST_LOADED(n)` | on list screens: `list_len = n`, cursor clamped into the list | `REDRAW` |
| `TRACK_ENDED` | like `NEXT` (processed even when locked, so playback continues) | `PLAY` |
| `TICK` (every 5 s) | `idle_ticks++` while nothing plays | `SLEEP` after more than 5 idle ticks |
| `BATTERY(pct)` | stores `min(pct, 100)` | `REDRAW`; `SLEEP` at 0 % |

Any user input (scroll, buttons, volume, power) resets `idle_ticks`. While `locked`, all user events except
`POWER` are ignored (the state changes only in `idle_ticks`).

## Pending lists

Whenever a list screen is entered, the machine sets `list_len = 0` and requests `LOAD_LIST(kind, arg)`. The HAL answers
with `LIST_LOADED(n)` *before any other event is processed*. An empty library therefore yields `list_len = 0` and
SELECT does nothing; the UI never indexes a list that is not there. (In the invariant: `list_len = 0 ∨ cursor < list_len`.)

## The invariant (`mrajg_nav_invariant`, `Inv` in Lean)

1. `screen < 7`, `volume ≤ 21`, `battery_pct ≤ 100`, `locked`, `playing`, `paused` ∈ {0,1}
2. `home_cursor < 4`
3. `list_len = 0 ∨ cursor < list_len`
4. `screen = HOME ⇒ list_len = 4`; `screen = SETTINGS ⇒ list_len = 3`
5. `playing ⇒ 0 < q_len ∧ q_pos < q_len`
6. `screen = PLAYING ⇒ playing`
7. `filter_kind ∈ {COMPOSER_PIECES, ERA_PIECES}`
8. `q_origin ∈ {PIECES, FILTERED}`, and `q_origin = FILTERED ⇒ q_kind ∈ {COMPOSER_PIECES, ERA_PIECES}`

Item 8's second half was **found by the Lean proof attempt** (the C tests had not caught it because no reachable state
violates it, but nothing in the code's structure said so). It is now also checked in C.

## HAL contract

* Deliver `LIST_LOADED(len)` immediately after executing `FX_LOAD_LIST`, before dequeuing the next event.
* `FX_PLAY` carries `(kind, arg, pos)`; resolve it to a file through the store and start decoding.
* Post `TRACK_ENDED` when the decoder reaches the end of a file, `BATTERY` and `TICK` every 5 s.
* `mrajg_evq_push` is single-producer: ISRs that cannot preempt one another (ESP32 GPIO ISRs at equal priority) are fine.
