# Middle Finger v6.5

v6.5 is v6.4 plus one safety fix: Middle Finger takes HELP on the FINGER
screen only if its firmware CRC check passed. On a mismatch the pack stays
inert and stock keeps HELP. The handoff reports the normal path pixel- and
audio-identical to v6.4 in the emulator. No hardware run yet, and
no run on a base newer than 76. How to play it: [manual.md](manual.md).

> [!WARNING]
> **Middle Finger and seqbank are not supported together.** Both want the help key on FINGER. Middle Finger gets it, and seqbank's Finger banks are unreachable. If you want those banks, do not install both.

24 held pattern keys in the stock OP-1 Field FINGER sequencer. Black keys
are patterns like white keys, played by the stock player itself (borrowed
slot + synthetic key): clock, swing, JOIN/REPLACE/FILL-IN, tape sync and
recording are stock exactly. **Stock plays two patterns total, any two of
the 24.** A third key evicts one; in FILL-IN a held key plays one loop and
must be re-pressed, as stock.

- Play: hold any white/black keys, on finger, sound, mixer or tape
  screens, wherever FINGER is selected and on. Black-key-first starts a REC
  take. Physical keys only (no MIDI-in blacks).
- Ops, only while HELP is held (finger screen), v5.1 positions:
  UNDO REDO COPY PASTE VARY / RESTORE PAGE- PAGE+ SAVE LOAD. Down previews
  with the target named, release acts, release HELP first to cancel. Hold
  RESTORE ~1 s = factory page (both layers, undoable).
- Edit: the highlighted key is selected (below). White: stock untouched.
  Black: shift+note inserts at the cursor (dot strip while shift held),
  shift+blue cursor, shift+blue click erases the step, grey length.
  No audible insert preview.
- Pages: 8 a side, 24 slots each. Page 1 stock whites + your empty
  blacks; 2-4 factory white+black (seeded per layer only when absent or
  noteless, one note is yours; cleared factory layer reseeds next arrival);
  5-8 yours. Blacks write through ~1 s after an edit.
- Highlight: stock's own keyboard, black keys included, **both
  held keys lit** (v6.4) in the same bone: a white pill filled, a black
  ellipse recoloured, stock's half dot(s). The lit set is stock's player,
  measured: JOIN = primary + latest joiner (a third key evicts the
  joiner and it does not return; releasing the primary promotes the
  joiner), REPLACE = last key down alone, FILL-IN = primary + the fill
  key while held (it sounds one loop; the pack does not know the loop
  boundary, so lit = engaged until released). HOLD latches the pair,
  re-tap un-latches, HOLD off clears; a FILL-IN joiner never latches
  past release. At rest the selection alone is lit, as stock, and
  selection is v6.3's exactly (last down, release-revert; shift edits
  and HELP ops unchanged), held and selected are not told apart while
  playing. A pair spanning the keyboard halves lights both positions
  and **both** half dots: exact if the positions coincide, otherwise it
  says both halves and both positions but not which key is in which
  half (the folded stock keyboard can say no more). An empty black
  lights while held without evicting anything (it never reaches stock);
  empty whites count, as stock. No tick row: which blacks are empty and
  whether a black edit is unsaved is still gone, by choice, HELP names
  the selected slot.

Install: back up `user/op1.json` + `user/pf/middle-finger/`,
one Middle Finger pack only, OS 1.7.3, never TE 1.7.6. Downgrade to v5.1
ignores black files; delete the pack and stock is intact. See PROOF.md for
what is and is not proven, v6.2 ran solid on hardware; v6.4 is
emulator-proven so far.

v6.1 fixes the borrowed-key release window: releasing a black key and
quickly pressing the white key whose slot it borrowed no longer swallows
the press (v6 was silent at 20-70 ms gaps). The press is replayed when
the slot is restored, up to ~75 ms after the black release, only if the
key is still held. See PROOF.md.

v6.2 fixes every escape the 2026-12-19 adversarial battery found in v6.1:

- Borrowed white key, pressed second, now plays. The black keeps its
  slot and phase; the white pattern guests in another free slot as the key
  just pressed (chains included). Any two of 24 in any order, under stock's
  mode: JOIN sounds two, REPLACE/FILL-IN take over, as stock.
- Stock HOLD works with blacks. Tap a black (or a borrowed white) under
  HOLD and stock latches, evicts and un-latches it exactly as a white.
  Mutating HELP ops are refused while HOLD is on and a slot is borrowed
  ("HOLD OFF FIRST"; COPY still works), turn HOLD off, then switch page.
  HOLD off stops everything, held keys included, as stock; re-press to play.
  Latched slots are journalled, so powering off under HOLD cannot make a
  swap permanent.
- Shift cannot insert phantom notes. Synthetic keys are never posted
  while shift (or HELP) is held; a key still held when shift clears sounds
  then. A tap that begins and ends under shift may stay silent.
- Data: a legacy v5.1 bank LOAD (or a missing black companion) keeps
  the black layer; undo and redo are 16 each and a new edit always clears
  redo; swing is clamped to 20..80 on read; an unreadable white page file
  is preserved byte-for-byte, like black, until a real edit replaces it.
- Stock white shift/grey edits are refused while a guest has left stock's
  selection pointing at the guest slot; it resyncs itself when idle.

v6.3 replaces the tick row with the stock keyboard highlight above, and
makes the selection follow it (v6.2 selected the last key touched, so
after a release-revert an edit could hit a key that was not lit; stock's
edit target reverts with its highlight, measured). Player, borrows,
guests, HOLD, files and ops are v6.2's untouched. Three stated
deviations from stock: with three or more keys held, releasing the last
reverts to the most recent remaining (stock skips the evicted joiner and
reverts to the first); re-tapping a HOLD-latched key to stop it lights
that key (stock keeps the previous highlight); a white carried through
the borrowed-key release window is not reverted to. Boot lights the
first white a side. See PROOF.md.

Limits, stated: stock still plays two patterns total. If every white slot
is borrowed, held or latched, a further colliding key is suppressed until
re-pressed (needs a pathological HOLD accumulation; ordinary pairs always
have a slot). A power cut mid-hold, not latched, keeps v6.1's small risk.
**seqbank** is not supported together with this pack (see the warning at
the top). That is a decision, and there is no pass-through. Physical keys only.
v6.4 lights both held keys as above (Alex's call on v6.3's both-held
shot); player, selection, borrows, guests, HOLD, files and ops are
v6.3's untouched, the only code is an engaged-pair model in the input,
the play-mode/empty-black words the frame publishes, and painting a set
instead of one key. Stated edges: a carried white (invisible release)
lights only as selection, so beside a sounding pair it is not lit; when
nothing is engaged the selection is lit even if a silent evicted key is
still held; changing mode/page mid-hold, ops that stop borrows, or a key
stock never got (slot exhaustion) can leave the set describing the keys
as pressed until released; REPLACE lights the new key at its down,
though stock's audio takeover lands at the loop boundary.
v6.4 emulator-proven (base 76); its hardware run and PERFS not yet.
