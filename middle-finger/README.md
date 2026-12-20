# Middle Finger v6.2

24 held pattern keys in the stock OP-1 Field FINGER sequencer. Black keys
are patterns like white keys, played by the stock player itself (borrowed
slot + synthetic key): clock, swing, JOIN/REPLACE/FILL-IN, tape sync and
recording are stock exactly. **Stock plays two patterns total — any two of
the 24.** A third key evicts one; in FILL-IN a held key plays one loop and
must be re-pressed, as stock.

- **Play:** hold any white/black keys, on finger, sound, mixer or tape
  screens, wherever FINGER is selected and on. Black-key-first starts a REC
  take. Physical keys only (no MIDI-in blacks).
- **Ops, only while HELP is held** (finger screen), v5.1 positions:
  UNDO REDO COPY PASTE VARY / RESTORE PAGE- PAGE+ SAVE LOAD. Down previews
  with the target named, release acts, release HELP first to cancel. Hold
  RESTORE ~1 s = factory page (both layers, undoable).
- **Edit:** last pattern key touched is selected. White: stock untouched.
  Black: shift+note inserts at the cursor (dot strip while shift held),
  shift+blue cursor, shift+blue click erases the step, grey length.
  No audible insert preview.
- **Pages:** 8 a side, 24 slots each. Page 1 stock whites + your empty
  blacks; 2-4 factory white+black (seeded per layer only when absent or
  noteless — one note is yours; cleared factory layer reseeds next arrival);
  5-8 yours. Blacks write through ~1 s after an edit.
- Tick row under JOIN: dim empty, bone pattern, red sounding, ochre
  underline selected (red = unsaved).

Install: back up `user/op1.json` + `user/pf/middle-finger/`,
one Middle Finger pack only, OS 1.7.3, never TE 1.7.6. Downgrade to v5.1
ignores black files; delete the pack and stock is intact. See PROOF.md for
what is and is not proven — emulator only so far.

v6.1 fixes the borrowed-key release window: releasing a black key and
quickly pressing the white key whose slot it borrowed no longer swallows
the press (v6 was silent at 20-70 ms gaps). The press is replayed when
the slot is restored, up to ~75 ms after the black release, only if the
key is still held. See PROOF.md.

v6.2 fixes every escape the 2026-12-19 adversarial battery found in v6.1:

- **Borrowed white key, pressed second, now plays.** The black keeps its
  slot and phase; the white pattern guests in another free slot as the key
  just pressed (chains included). Any two of 24 in any order, under stock's
  mode: JOIN sounds two, REPLACE/FILL-IN take over, as stock.
- **Stock HOLD works with blacks.** Tap a black (or a borrowed white) under
  HOLD and stock latches, evicts and un-latches it exactly as a white.
  Mutating HELP ops are refused while HOLD is on and a slot is borrowed
  ("HOLD OFF FIRST"; COPY still works) — turn HOLD off, then switch page.
  HOLD off stops everything, held keys included, as stock; re-press to play.
  Latched slots are journalled, so powering off under HOLD cannot make a
  swap permanent.
- **Shift cannot insert phantom notes.** Synthetic keys are never posted
  while shift (or HELP) is held; a key still held when shift clears sounds
  then. A tap that begins and ends under shift may stay silent.
- **Data:** a legacy v5.1 bank LOAD (or a missing black companion) keeps
  the black layer; undo and redo are 16 each and a new edit always clears
  redo; swing is clamped to 20..80 on read; an unreadable white page file
  is preserved byte-for-byte, like black, until a real edit replaces it.
- Stock white shift/grey edits are refused while a guest has left stock's
  selection pointing at the guest slot; it resyncs itself when idle.

Limits, stated: stock still plays two patterns total. If every white slot
is borrowed, held or latched, a further colliding key is suppressed until
re-pressed (needs a pathological HOLD accumulation; ordinary pairs always
have a slot). A power cut mid-hold, not latched, keeps v6.1's small risk.
With **seqbank** also installed, Middle Finger's HELP wins on the FINGER
screen, so seqbank's HELP genres are unreachable there. Physical keys only.
Emulator-proven (base 76); hardware and PERFS not yet.
