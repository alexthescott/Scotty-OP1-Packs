# Middle Finger v6.2 proof

Emulator only: op1emu, open-field base 76 checkout, OS 1.7.3 ldr. Hardware,
PERFS, real key bounce and real HOLD feel are NOT proven. v6.1 PROOF stands
for everything not named here. Logs in `logs/`, `battery/logs/`,
`regression/logs/`; scripts beside them.

Candidate: `middlefinger-v6.2.pack`, version 9, level 5, 61,057 bytes,
body 39,224, zeroed 243,540 (redo 16 is most of the growth over v6.1),
md5 `1ba9ce3cfaa1dbaa68119040100bf6ef`. Shipped `../middlefinger.pack`
untouched. Steady frame in emulator ~187-191 us least / ~456-564 us most per
256-call window (soak/guest), same class as v6.1; not a PERFS number.

## The eight battery escapes

1. **Borrowed white dead second — fixed (guests).** `proof/t_anytwo.py`,
   full page, every pattern a distinct pitch, JOIN: every black first then
   the white it borrows (10/10), black 0 then every white (14/14), whites
   first sample, black+black sample — both pitches present every pair,
   files exact, silence clean. `t_guest.py`: release either key first,
   BB+borrowed white enters as third, guest chain (B0, W0 guest, W1 guest),
   selection sync (shift insert lands in W0, guest slot unchanged). One
   script FAIL is a window boundary: silence4's only onset is at 1.182 s of
   a 1.2 s window, the next key down. Battery rerun: t_collision
   B0-then-W0 both held now 48=10.13 / 84=9.73; factory soak 73 borrows +
   38 guests = 111 restored, edits 0, silent after (v6.1: 35 dead keys).
   REPLACE/FILL-IN (`t_modes62.py`, battery t_modes 0/2): colliding white
   enters and stock mode governs; two continuous patterns is JOIN only,
   stock's rule.
2. **HOLD — works, stock's own latch.** Stock HOLD measured first
   (`probe_hold*`): plain orange turn cw on / ccw off, click 57 toggles,
   re-tap stops, third evicts joiner, HOLD off stops held keys, instrument
   switch kills it, empty keys occupy a voice. `t_hold62.py` all pass:
   black latched (not white), borrowed white guest+latched, re-tap stops
   black leaving white, white latched first on a full page, third enters,
   re-tap evicted returns, HOLD on while held, next black not dead, op
   refused "HOLD OFF FIRST" still playing, empty-slot borrow latches and
   re-tap stops, files exact. Battery t_hold/t_screens same. Journal
   (`t_journal.py`): HOLD-latched black+guest, op1.json then contaminated
   exactly as a stock autosave under HOLD would, reboot puts both whites
   back exact and clears the journal.
3. **Shift races — fixed.** `t_shift62.py`: shift 2/8/20 ms after black,
   replay+shift 15/40/60 ms, normal replay 20/40/70 ms, empty black edited
   under shift = exactly the two user inserts, no phantom in B0/W0. Battery
   t_follow replay+shift files exact, edits 0. Battery t_shift itself ends
   differently by design: its "pmknob" turn 3 is orange = HOLD on, so the
   black latches, the control re-tap stops it, and the final page op is
   refused HOLD OFF FIRST (script then cannot parse a page file never
   written; segments and live object show no phantom notes). The
   swallowed-down queue-backlog path is code-reviewed, not directly
   triggered in the emulator.
4. **Legacy bank — fixed.** `t_data62.py` + battery t_corrupt: legacy
   white-only LOAD and missing bbank both keep and sound the black layer.
5. **Redo depth 16.** Battery t_undo: 12 edits, 12 undos, 1 redo = length
   17 (v6.1: 21). Host test walks all 16 states both ways.
6. **Stale redo — fixed.** Battery t_undo2: final length 21, correct
   (stale-redo would be 18).
7. **Swing / invalid white.** Swing 100000 clamped to 80 and the page plays
   white+black; garbage white page byte-exact (240 B) after switch-away.
   Caveat: 20..80 is the documented sequencer knob range; FINGER's exact
   knob range was not independently measured. A real edit to an unreadable
   page replaces its bytes, by design.
8. **Seqbank HELP shadow — documented** in README, source head and recipe:
   Middle Finger HELP wins on FINGER; seqbank HELP genres unreachable there.

## Whole battery + regressions

All 17 battery scripts rerun against v6.2 (`battery/run_all.sh`, base 76):
collision, hold, follow, modes 0/1/2, screens, undo, undo2, corrupt, ops,
editor, cycle, tape, soak, tempo, drum/octave, seqbank clean (no crash
lines; tempo's CtlKnob assert is stock's own at extreme tempo, as v6.1);
t_shift as explained above. Battery ran on the pack just before the journal
and two small guards (sync never while recording; swallowed sync down);
journal, any-two, HOLD, guest, shift, modes, data and all original v6.1
regressions (smoke, editor PASS, cycle/gate, ops PASS, reset+migration
PASS, tape, edge RESTORE-EXACT True) ran on the final pack. Host tests pass,
goldens unchanged.

## Honest limits

- Two patterns total (stock). JOIN any two; REPLACE/FILL-IN take over.
- Slot exhaustion: if all 14 slots are borrowed, held, carried or possibly
  latched, a colliding key is suppressed until re-press. Possibly-latched
  and carried slots are last resorts before that. Not reachable with an
  ordinary pair; reachable in principle by HOLD accumulation.
- Mutating HELP ops refused under HOLD with a borrowed slot; COPY allowed.
- Tap entirely under shift may be silent (never an insert).
- Stock white edits refused while selection diverges after a guest and keys
  are held; resyncs when idle on FINGER, never while recording.
- Power cut mid-hold (not latched) keeps v6.1's risk; latched is journalled.
- HOLD tracking is observation (orange turn/click on FINGER); exotic paths
  that change HOLD without those controls would desync it until HOLD is
  toggled again. Instrument/seq changes clear it, measured.
- Drum side is file/log evidence (harness drum audio silent). MIDI-in
  blacks still no. Hardware/PERFS unproven; zeroed memory 243,540 B may
  matter in a full pack set.
