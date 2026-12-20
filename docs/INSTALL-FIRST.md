If Tympan v16.1 is already on the unit, just replace Middle Finger with v6.4 and restart once. Fresh install: install both packs, restart, wait ~15 seconds until the thin grey line along the very bottom of the screen is gone, then restart again, Tympan's kits appear on that second restart.

# Tympan v16.1 + Middle Finger v6.4

Middle Finger visual release, from Alex's call on v6.3's both-held shot
("Light both held keys"): both engaged patterns are now lit on stock's own
keyboard, black keys included, in the same bone. Tympan is v16.1 unchanged,
byte-identical. **v6.4 is emulator-proven (base 76 / OS 1.7.3); its hardware
run is yours. Do not take TE OS 1.7.6**, it changes the bootloader for good
and a unit on it cannot take open-field.

- `tympan.pack`, 65,194 B, pack version 17,
  md5 `188ceaf34cda220f155a1caa11a5270d`,
  sha256 `d41c996815b9716e8198d38b6a1ddf79d586c54162f692f914674f913db5e65f`
- `middle-finger.pack`, 65,549 B, pack version 11,
  md5 `532bb12524d75fd8fbd5b061cb863f5f`,
  sha256 `3ecd19d12a1909f9e1777e466e8a16b3ab728e16def982f681d088bb27f3a8f5`

## Install

1. Back up `user/op1.json` (and `user/pf/middle-finger/` if reachable) first.
2. Install both packs the usual way (open-field web page in Chrome, + local
   pack, send, T1 confirm; or `packs/` in disk mode). **One Tympan and one
   Middle Finger pack only**, replace the old ones, don't leave duplicates.
   No file copying: Tympan seeds its own 30 kits.
3. Restart. On this boot Tympan writes its kits itself, in small pieces so
   the screen keeps moving. **A thin grey line along the very bottom of the
   screen fills left to right while it writes, give it ~15 seconds and do
   not power off until the line is gone.** (Emulator: writing 2.4→10.4 s
   unit time; real flash may differ. A mid-seed power-off resumes next boot,
   no marker is written until all 30 kits recount valid with zero failures,
   but don't.) No slot is touched. If the kits are already seeded, this boot
   is a quick recount/repair pass instead.
4. Restart once more. The firmware walks the sound folders at start, so
   TYMPAN appears on this boot, not the seeding boot.
5. Drum mode, pick a sacrificial slot (browsing preview-loads and autosaves
   over that slot, stock behaviour), **shift+that number**, blue encoder to
   **TYMPAN**, ochre to a kit (`01 SAMBA` … `30 TEMPLE`), press drum. TEMPLE =
   DRIVE 16, dry. **Shift+T1 still has no preset list**, no drum engine gets
   one; shift+T1 picks the engine, the kits are in shift+1–8 where stock kits
   live.

**Do NOT delete kits expecting them to come back.** Once seeded, deleted kits
stay deleted, and the marker is not reachable from Field Kit. A valid existing
kit is never overwritten (your tweaks survive); only a corrupt/truncated kit
file is repaired. Nothing new is written if the kits would leave fewer than
20 of your 500 user sounds free. If TYMPAN is absent after the second restart,
check the log for `tympan: writes no new kits`, `of 30 kits valid`, or
`kit writing stopped`, and report the line. Escape for either pack: hold help
at power-on skips all packs.

## If Tympan is silent / shows the stock sampler after a restart (E2)

Known base-76 behaviour, not Tympan, the base's own thump drum example does
it identically in the emulator, with no Tympan on disk. If the drum was the
active instrument when you powered off, the slot can come back built as the
stock sampler: waveform page, silent keys, and T1 and synth→drum do **not**
fix it.

**Recovery: press the slot's number key once.** Tympan attaches immediately,
state intact. Powering off from synth avoids it. Emulator-reproducible;
whether real hardware does it is a first hardware check (checklist below).
There is no pack-side fix on base 76: no API to rebuild a slot or inject a
slot key, and calling firmware slot-build by address is undocumented and
fragile, not shipped for a one-key recovery.

## Middle Finger v6.4 controls

24 held pattern keys in the stock FINGER sequencer. Black keys are patterns
like white keys, played by the stock player itself, so clock, swing,
JOIN/REPLACE/FILL-IN, tape sync and recording are stock exactly. **Stock plays
two patterns total, any two of the 24, in any order.** A third key evicts
one; in FILL-IN a held key plays one loop and must be re-pressed, as stock.
Physical keys only, no MIDI-in blacks.

- Play: hold any white/black keys on finger, sound, mixer or tape screens,
  wherever FINGER is selected and on. A black key first starts a REC take.
  New in v6.2: the white key whose slot a black borrowed is no longer dead
  when pressed second, the white pattern guests in another free slot, the
  black keeps its slot and phase (chains included).
- Highlight (v6.4): both held keys lit, stock's keyboard, no tick row.
  Same bone pill/ellipse and half dot(s) as v6.3, now for the engaged set,
  measured from stock's player: JOIN = primary + latest joiner (a third key
  evicts the joiner and it does not return; releasing the primary promotes
  the joiner), REPLACE = last key down alone, FILL-IN = primary + the fill
  key while held (it sounds one loop; lit = engaged until released). HOLD
  latches the pair, re-tap un-latches, HOLD off clears; a FILL-IN joiner
  never latches past release. At rest the selection alone is lit, and
  selection is v6.3's exactly (last down, release-revert, so shift edits
  and HELP ops are unchanged), held and selected are not told apart while
  playing. A pair spanning the keyboard halves lights both positions and
  **both** half dots: exact if the positions coincide, otherwise both
  halves and both positions but not which key is in which half. An empty
  black lights while held without evicting anything. Edges, stated: a
  carried white lights only as selection; with nothing engaged the
  selection is lit even if a silent evicted key is still held; mode/page
  changes mid-hold can leave the set as pressed until released; REPLACE
  lights at the down, audio takeover at the loop boundary.
- Stock HOLD works with blacks (v6.2). Tap a black (or a borrowed white)
  under HOLD and stock latches, evicts and un-latches it exactly as a white;
  re-tap stops it. **Mutating HELP ops are refused while HOLD is on and a
  slot is borrowed, the screen says "HOLD OFF FIRST"** (COPY still works).
  Turn HOLD off, then switch page / edit. HOLD off stops everything, held
  keys included, as stock; re-press to play. Latched slots are journalled, so
  powering off under HOLD cannot make a swap permanent.
- Ops, only while HELP is held (finger screen), v5.1 positions: UNDO REDO
  COPY PASTE VARY / RESTORE PAGE− PAGE+ SAVE LOAD. Pressing down previews with
  the target named; release acts; release HELP first to cancel. Hold RESTORE
  ~1 s = factory page, both layers, undoable. Undo and redo are 16 each; a
  new edit always clears redo.
- Editor: the highlighted key is selected. White: stock
  untouched. Black: shift+note inserts at the cursor (dot strip while shift
  held), shift+blue moves the cursor, shift+blue click erases the cursor step,
  grey sets length. No audible insert preview. Shift cannot insert phantom
  notes (v6.2); a tap that begins and ends under shift may stay silent.
- Pages: 8 a side, 24 slots each. Page 1 stock whites + your empty blacks;
  2–4 factory white+black (seeded per layer only when absent or noteless, one
  note is yours; a cleared factory layer reseeds on next arrival); 5–8 yours.
  Blacks write through ~1 s after an edit. A legacy v5.1 bank LOAD keeps the
  black layer. With **seqbank** also installed, Middle Finger's HELP wins on
  the FINGER screen, so seqbank's HELP genres are unreachable there.

Downgrade to v5.1 ignores the black files; delete the pack and stock FINGER is
intact.

## Tympan v16.1, what changed

Sound code unchanged from v15.1/v16 (DSP sources byte-identical). Seeder only:
marker only after a validated 30/30 recount with zero failures (a failed seed
retries next boot instead of silently staying incomplete); chunked 8 KiB/frame
writes with the bottom progress line (worst frame 206 ms in the strict timing
model, vs 672 ms in v16, a visible stutter or two at the start is possible,
not seconds hung); corrupt/truncated kit files repaired, valid user kits and
oversize files untouched, deleted kits stay deleted. Known, by choice: anchors
are hot (an anchor groove to tape at default level can clip a few samples);
LOCK is LFO-selectable in T4 and an LFO into LOCK can drive hard clipping;
SPACE still sits dead in the T4 list (DRIVE replaced it in the UI). Tweaks are
lost on kit/engine navigation, save the sound first. Detail:
`tympan/INSTALL.md` + `tympan/PROOF.md`.

## Hardware checklist (first run: crackle is the verdict)

1. Two-restart seeding: bottom line visible on the seeding boot, roughly
   how long until it's gone on real flash, any hitch; TYMPAN folder present
   after restart two, 30 kits, TEMPLE = DRIVE 16 dry, keys sounding. If
   absent, the log line above.
2. E2 power cycle: pick Tympan, power off with drum active, power on, drum,
   keys. If silent / stock sampler, press the slot's number once, does
   Tympan attach immediately? Also confirm powering off from synth avoids it.
3. Any two, both orders: factory drum page, Tympan kit, black first then
   the white it borrowed, and white first then black. Both patterns audible
   both ways, no dead key, clean silence on release.
4. HOLD: HOLD on, tap a black, latches; tap the borrowed white, both;
   re-tap the black, white left. Try a page op under HOLD: expect
   **"HOLD OFF FIRST"**, still playing. HOLD off = silence. Power off under
   HOLD once, reboot: page intact, no swapped pattern.
5. Tape record: FINGER on, tape screen, REC held + a **black key first**:
   take starts on the black key; join the borrowed white mid-take, stop, play
   back: both patterns on tape, in sync, no stuck notes.
6. PERFS: Tympan MP-7, dense two-pattern Middle Finger groove, all macros
   (and shift halves) max, USB closed, then open; crackle is the verdict.
   Include a page switch and a macro sweep, not only steady state (strict
   timing showed single-frame spikes on page switch/file write and drum-screen
   macro turns, no audio overrun in the model). Watch for a write hiccup ~1 s
   after a black edit. Middle Finger v6.4 zeroed memory is 243,668 B (redo 16)
  , RAM with your full pack set is unproven.
7. Pages/power cycle: pages 2–4 filled white+black, one black edit on
   page 5 survives a power cycle, hold-RESTORE resets a factory page and UNDO
   brings the edit back.
8. Both held keys: white+black both orders (both bone, release each,
   the other stays, rest = selection), white+white, black+black, borrowed
   white pressed second (home pill + ellipse), third key (primary+latest,
   evicted dark and not returning), HOLD tap a pair (both latched), re-tap
   one off, a cross-half pair (both dots, is that legible on the real
   screen?), empty black over a pair, REPLACE (last only) and FILL-IN
   (both while held). Watch for flicker or a stale key beside a pair; the
   emulator asserts pixel-exact, hardware timing is the check. Frame cost
   rose ~10-15 us in the emulator over v6.3; PERFS in item 6 covers it.
9. Tympan carry-overs: lattice rail-bang / return-to-anchor (encoders 2
   units/detent on the anchor's lattice, 0/100 stops), DRIVE feel at anchor
   vs 80+, velocity floor, bass sine/clipping taste flags.

Details: `tympan/INSTALL.md` + `tympan/PROOF.md`,
`middle-finger/README.md` + `PROOF.md`, screenshots in
`middle-finger/images/` (contact sheet + 3x keyboard crop). PROOF files list exactly what is and is not proven.
