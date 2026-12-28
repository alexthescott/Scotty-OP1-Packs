# Middle Finger v6.5 proof

## v6.5

Pack: version 12, 65,725 bytes, md5 `1f5a8a708abd540811f58d4866f8e8d0`,
sha256 `3e9fee43739a0a7c76005cd450eff5f5c9b15bf69894da8522bb769f1b20e4c8`.

The only change in the shipped build is the CRC gate on HELP. The seqbank
pass-through prototype, which was compiled out, is gone from the source
since 2026-12-28. The source without it still builds the md5 above, so the
shipped pack holds none of it: 0 optional names wanted, and no seqbank name
among the 16 it needs. The host test passes (`make -C source/test check`).
The handoff reports normal-path screens and audio identical to v6.4 in the
emulator. It ships the two check scripts but no run output, and they were
not re-run here. Not tested on hardware.

## v6.4

Emulator only: op1emu, open-field base 76, OS 1.7.3 ldr. v6.3 PROOF
stands for the stock keyboard templates, selection and its deviations;
v6.2's for the player, guests, HOLD, data and battery, none of that
code changed (diff: an engaged-pair model in `disp_down`/`disp_up`,
HOLD-off clearing it, `disp_frame_state` publishing the object's
play-mode word and the empty-black mask, `paint_keyboard` painting a
set). Hardware, PERFS and real key feel for v6.4 are NOT proven.

Candidate: `middlefinger-v6.4.pack`, version 11, level 5, 65,549 bytes,
body 42,704, zeroed 243,668, md5 `532bb12524d75fd8fbd5b061cb863f5f`,
sha256 `3ecd19d12a1909f9e1777e466e8a16b3ab728e16def982f681d088bb27f3a8f5`.
Steady finger frame in the emulator ~252-257 us least / ~527-618 us most
per 256-call window, against v6.3's ~239-247 least: the empty-black scan
(first note decides) and set painting cost ~10-15 us of emulator frame
time. Not a PERFS number.

## Stock player, measured before building

`held-keys/probe_modes.py` / `.txt` (v6.3 pack, whites W0/W1/W2 =
48/55/43, audio per window). JOIN: three keys sound primary+latest
(48+43), releasing the latest leaves the primary alone (evicted 55 does
not return), releasing the primary then is silence with the evicted key
held; releasing the primary of a pair promotes the joiner; HOLD re-tap
of the primary leaves the joiner, and a new tap joins it. REPLACE: last
key alone, releasing it is silence (no return), HOLD taps replace.
FILL-IN: primary+fill, the fill one loop then primary, releasing the
primary promotes the fill key; under HOLD a fill tap is not latched
(re-tapping the primary is silence). Empty whites engaging the player
and HOLD on/off semantics are v6.2/v6.3's measurements; an empty black
is never posted to stock (`borrow_start`), so it cannot evict.

## What v6.4 does

Selection (`in_disp`) is v6.3's byte-for-byte in behaviour: last down,
release-revert, edit/op target, VARY, boot, sides. Beside it, per side,
one word: primary + joiner, updated in the input from the measured
rules above (mode from the object's own play-mode word; no clock
scrape). Paint: the pair if any, plus any held empty black, else the
selection; all seven pills and both dot places repainted from the stock
templates each finger frame as v6.3, then every lit pill/ellipse bone
and the half dot(s). Cross-half lights both positions and both dots:
exact when positions coincide (same pill/ellipse + both dots can only
be that pair), ambiguous in assignment when they differ, stated in the
README rather than invented around. No new glyph, colour, ring or red;
held vs selected indistinguishable while playing, by design.

## Proof run

`proof/t_keyboard64.py`, 79 checks, FAILS [] (`logs/t_keyboard64.txt`),
images in `images/` (integer nearest-neighbour contact sheet + 3x
keyboard crop). Every shot asserts the keyboard region (x160-313,
y168-215) pixel-exact against the stock keyboard plus the expected
template set, tick strip blank. JOIN: boot, white+black both orders
(both lit; down and up probes exact at 8/20/50 ms, next frame),
release each, rest, white+white, black+black, guest collision (B0 in
W0's slot, W0 guesting: ellipse + W0's home pill, never the guest slot),
third-key eviction ({W0,W2}), evicted not returning, primary release
promoting the joiner, empty black with a white and third over a sounding
pair (three lit, pair still sounding), cross-half different positions /
same pill / same ellipse (both dots), HOLD latch pair, HOLD third
evicting the joiner, re-tap primary un-latching, HOLD off, and the
v6.3 edit-target proof rerun (B1 held, W1 tapped over it, both lit,
both released, shift insert landed in B1, W1 byte-exact). REPLACE:
last only white and black-then-white, silence on releasing it, HOLD
last, re-tap silence. FILL-IN: primary+fill lit early and late (fill
loop over, primary sounding), release, black+white, HOLD fill joiner
lit while held and gone on release, re-tap silence. Audio asserted in
the same windows for every sounding claim above (note energies in the
log).

Regressions rerun on the final pack (`logs/reg-*.txt`): smoke (drum
factory page seeded, black sounding in slot 1 by log, HELP
preview/cancel; its audio windows read zero in this harness, so no audio
claim from it), guest 12 pass (the one FAIL is v6.2's known silence4
window boundary), HOLD 15, modes 8, shift 16, editor PASS, ops PASS,
host tests pass with goldens unchanged. Not rerun: the adversarial
battery, any-two, journal, tape, soak, player code is untouched except
display bookkeeping, and the scripts above cover the paths that touch it.

## Honest limits

- FILL-IN lit = engaged, not instant sounding: the fill key stays lit
  while held after its one loop. REPLACE lights the new key at its down;
  stock's audio takeover lands at the loop boundary.
- Cross-half different positions: both positions + both dots, assignment
  ambiguous. Same position is exact.
- When nothing is engaged the selection is lit, including a silent
  evicted/replaced key still physically held (proven as stated). A
  carried white (invisible release) cannot enter the pair; alone it
  lights as selection, beside a pair it is not lit (code path; the
  emulator hits replay, not carried, as in v6.3).
- Changing play mode or page mid-hold, ops that stop borrows, a key
  suppressed by slot exhaustion, and keys held through seq off / an
  instrument switch (pair cleared there) can leave the set describing
  the keys as pressed until released. HOLD in REPLACE re-tap silence is
  proven; exotic HOLD+mode-change sequences are not.
- Ellipse fringe may differ one 565 step from a firmware-drawn bone
  ellipse; pills and dots are stock pixels exactly (v6.3).
- Frame cost up ~10-15 us in the emulator over v6.3; PERFS on hardware
  is the verdict, with Tympan dense as before. Zeroed memory 243,668 B.
- v6.3/v6.2 limits stand: two patterns total, slot exhaustion, HOLD ops
  refused while borrowed, physical keys only, seqbank HELP shadow,
  selection deviations (three-key revert to most recent, HOLD re-tap
  selects).
