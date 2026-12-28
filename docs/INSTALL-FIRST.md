Install both packs, restart, wait ~15 seconds until the thin grey line along the very bottom of the screen is gone, then restart again. Tympan's kits appear on that second restart. If Tympan v16.1 is already on the unit, just replace Middle Finger and restart once.

# Tympan v16.1 + Middle Finger v6.5: hardware handoff

Two packs at the top of this repository. Copy only those to the unit.
Source is in `tympan/source/` and `middle-finger/source/`; `build.py`
rebuilds both byte for byte (checked 2026-12-28, see
[BUILDING.md](../BUILDING.md)). How to play them: the
[Tympan manual](../tympan/manual.md) and the
[Middle Finger manual](../middle-finger/manual.md).

> [!WARNING]
> **Middle Finger and seqbank are not supported together.** Both want the help key on FINGER. Middle Finger gets it, and seqbank's Finger banks are unreachable. If you want those banks, do not install both.

- `tympan.pack`: v16.1, 65,194 B, pack version 17,
  md5 `188ceaf34cda220f155a1caa11a5270d`,
  sha256 `d41c996815b9716e8198d38b6a1ddf79d586c54162f692f914674f913db5e65f`
- `middle-finger.pack`: v6.5, 65,725 B, pack version 12,
  md5 `1f5a8a708abd540811f58d4866f8e8d0`,
  sha256 `3e9fee43739a0a7c76005cd450eff5f5c9b15bf69894da8522bb769f1b20e4c8`

v6.5 is v6.4 plus one safety fix: Middle Finger only takes HELP on the
FINGER screen if its firmware CRC check passed. If the interface ever
mismatches, the pack stays inert and stock keeps HELP instead of the key
being silently eaten. Normal path proven pixel- and audio-identical to
v6.4 in the emulator (base 76 / OS 1.7.3). Hardware run is yours.
**Do not take TE OS 1.7.6**: it changes the bootloader for good and a
unit on it cannot take open-field.

## Install

1. Back up `user/op1.json` (and `user/pf/middle-finger/` if reachable).
2. Install both packs the usual way (open-field web page in Chrome,
   + local pack, send, T1 confirm; or `packs/` in disk mode). **One
   Tympan and one Middle Finger only**: replace the old ones. No file
   copying: Tympan seeds its own 30 kits.
3. Restart. Tympan writes its kits in small pieces; a thin grey line
   along the very bottom fills left to right. **Give it ~15 seconds and do
   not power off until the line is gone.** No slot is touched. If kits
   are already seeded this is a quick recount/repair pass.
4. **Restart once more.** The firmware walks sound folders at start, so
   TYMPAN appears on this boot.
5. Drum mode, sacrificial slot (browsing preview-loads and autosaves
   over it, stock behaviour), **shift+that number**, blue encoder to
   **TYMPAN**, ochre to a kit (`01 SAMBA` … `30 TEMPLE`), press drum.
   TEMPLE = DRIVE 16, dry. Shift+T1 has no preset list for any drum
   engine; kits live in shift+1–8 where stock kits live.

Deleted kits stay deleted. A valid existing kit is never overwritten;
only a corrupt/truncated one is repaired. Nothing is written if kits
would leave fewer than 20 of 500 user sounds free. If TYMPAN is absent
after restart two, report the log line (`tympan: writes no new kits`,
`of 30 kits valid`, or `kit writing stopped`). Escape: hold help at
power-on skips all packs.

## If Tympan is silent after a restart (E2)

Known base-76 behaviour, not Tympan: the base's own drum example does
it identically. Power off with drum active and the slot can come back as
the silent stock sampler. **Recovery: press the slot's number key once.**
Tympan attaches immediately, state intact. Powering off from synth
avoids it.

## Controls, short

Tympan: five engines (MP-7, Ace, Maestro, ER-9, CR-78), 30 kits,
stock drum placement 1:1, no duplicate keys. Click blue = next engine,
shift+click = previous, shift+turn blue = kits within engine. Encoders
2 units/detent on the anchor's lattice, 0/100 stops, so normal is always
reachable. Tweaks are lost on kit/engine navigation; save the sound
first. Anchors are hot by choice; DRIVE character lives at 80+. More in
[Known behaviour](../tympan/INSTALL.md#known-behaviour).

Middle Finger: 24 held pattern keys on stock FINGER, any two at
once, both lit in stock's bone pill treatment. Operations only while
HELP is held (down previews, release acts, release HELP first cancels):
UNDO REDO COPY PASTE VARY / RESTORE PAGE− PAGE+ SAVE LOAD. Hold RESTORE
~1 s = factory page, undoable. Pages: 1 stock + your blacks, 2–4
factory, 5–8 yours; empty layers seed, one note anywhere is yours and
untouched. Stock HOLD works with blacks; mutating ops under HOLD say
"HOLD OFF FIRST". Black editor: shift+note insert, shift+blue cursor,
shift+blue click erase step, grey length.

## Hardware checklist: crackle is the verdict

1. Seeding: grey line visible, how long on real flash, TYMPAN after
   restart two, 30 kits, TEMPLE = DRIVE 16 dry.
2. E2: power off with drum active, power on. If silent, press slot
   number once. Attaches? Power off from synth avoids it?
3. Any two, both orders: black first then the white it borrowed, and
   reverse. Both audible, no dead key, clean release.
4. Both lit: white+black, white+white, black+black, third key,
   cross-half pair (both dots: legible on the real screen?), REPLACE,
   FILL-IN. Watch for flicker or a stale key.
5. HOLD: tap black latches, borrowed white joins, re-tap stops.
   Page op under HOLD = "HOLD OFF FIRST". Power off under HOLD once;
   page intact on reboot.
6. Tape: REC held + black key first starts the take; join white
   mid-take; playback has both, in sync, no stuck notes.
7. PERFS: Tympan MP-7, dense two-pattern groove, all macros and
   shift halves max, USB closed, then open. Include a page switch and
   macro sweep. Crackle is the verdict.
8. Pages: 2–4 filled, a page-5 black edit survives power cycle,
   hold-RESTORE resets a factory page and UNDO brings the edit back.
9. Taste: lattice return-to-anchor, DRIVE at anchor vs 80+,
   velocity floor, bass clipping, ER-9 distinctness.

Emulator-proven only (base 76). Not hardware tested, no PERFS yet. The
install page gives base 88: neither pack has been tried on a base newer
than 76. Record results with the pack's md5 in its `PROOF.md`.
