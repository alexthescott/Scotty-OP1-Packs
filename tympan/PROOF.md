# Tympan v16.1 — battery escapes fixed, emulator proof (2026-12-19)

Candidate only: `tympan-v16.1/tympan.pack` 65,194 B, pack version 17,
md5 188ceaf34cda220f155a1caa11a5270d. Shipped `../tympan.pack` (v16,
ac158285…) untouched, verified by md5. DSP sources byte-identical to v16
(diff: recipe, card, tympan_page.cpp 2 lines, tympan_seed.inc only).
Base 76 / OS 1.7.3, op1emu `--kb-uart --sec-nest`. Harness `emu/run.sh`,
runs `emu/runs/`. Battery: `../battery-2026-12-19/tympan/REPORT.md` +
`integration/REPORT.md`.

## E1 FIXED — marker only on validated 30/30, zero failures
Seeder rewritten as a one-step-a-frame machine; after scanning/writing it
recounts one kit a frame (JSON valid + raw >=1 KiB, not a folder). Marker
only if failures==0, no room refusal, valid==30. Logs say real counts.
- Exact 2-failure case (28 complete pairs, last two raws blocked):
  `28 of 30 kits valid (0 written, 0 repaired, 2 failure(s)); no marker,
  retried next restart`; json=28, marker NO. Unblocked next boot:
  `2 written, 0 repaired, 30 of 30 valid`, marker YES.
- Battery partial (28 JSON, audio path a file): stops at 3 failures,
  no marker, boot 2 retries identically, unblocked boot 3 completes
  30/30 (2 written, 28 raws repaired).
- New hole found by the 2-failure test itself: `file_size` on a folder
  reads >=1 KiB, so a folder named like a kit file passed. `is_folder`
  guards added (JSON, raw, recount); retest above is with them.
- Refusal 465/500: `writes no new kits…`, 0 kits, no marker (repairs of
  present corrupt files would still run; untested in refusal+corrupt mix).
- Kill mid-seed: 24 kits, no marker; next boot wrote exactly 6, 30/30.

## E2 OWNER = BASE 76, not Tympan; no pack fix, recovery documented
- Tympan, power off with drum active: reboot drum+T1 silent (peak 0.0000),
  synth→drum ALSO silent, slot-number press attaches page+voices same
  frame (peak 1.0000; log `drum 1 rides 'tympan'` at 2.359 s, stands-in/
  voices only at slot press 21.004 s).
- **thump (base's own drum example, no Tympan on disk), same scripts:
  identical** — silent drum/T1, silent synth→drum, slot press recovers
  (0.9503). So not Tympan's page/stand-in timing or DSP.
- Power off from synth: reboot drum press attaches instantly
  (voices+page at 7.023 s, hits sound). Mechanism shape: drum active at
  shutdown => firmware builds the drum slot early at boot, before/without
  the ride, and mode switches don't rebuild it; a slot pick does. Both
  boots show the tape screen, so it's the autosaved active instrument,
  not the visible screen. Browser-loaded contrast in the battery likely
  ended with another instrument active.
- Workaround considered and rejected: base 76 has no pack API to rebuild
  a slot or inject a slot key; base 78 `op1f_drum_engine_pick` only starts
  a ride on a slot riding nothing (this slot already rides Tympan), and
  Alex is on 76. Calling firmware slot-build by address is undocumented
  and fragile — not shipped for a one-key recovery. INSTALL documents
  recovery (slot number) + avoidance (power off from synth) + hardware
  check. Newer-base behaviour untested (local disk base is 56; no 82 pack
  at hand). NOT proven on hardware; emulator kill/autosave could still
  differ from real power-off.

## E3 REDUCED + signal — chunked writes, progress line
8 KiB/frame raw chunks, one examine/rename/JSON step a frame (v16: whole
88,200 B kit a frame). Strict `--timing unit --tp fit=2` fresh seed:
3.287→12.588 s (v16 3.287→7.228 — total is LONGER, ~9.3 vs 3.9 s; plain
2.355→10.386 vs 0.51 s). Worst frame work 206 ms (v16 672 ms), first
128-frame window 106/15/7 intervals (v16 97/0/31), every later window
128/0/0 at normal ~17.1 ms, ours steady ~4.9–7.6 ms. Early renames/
allocations still cost up to ~200 ms in the model — a visible stutter or
two at the start, not seconds hung. 0 late-audio/watchdog/replayed lines.
Thin grey progress line along the bottom while writing, gone when settled
(screenshot `emu/runs/fresh2/out-boot20-plain/shots/seeding.png`; first
attempt at y=221 was off the 216-row visible area, now y=212). INSTALL:
~15 s, don't power off until line gone. YAFFS model partly guessed;
hardware timing still unproven.

## E4 FIXED — corrupt-only repair, valid user kits untouched
Minimal validation: JSON 512..8192 B read back, braces + `drum_version`;
>8192 B left alone; raw >=1 KiB; folders rejected.
- Battery truncated (`01` raw 10 B, `02` `{corrupt`): 29 written,
  1 repaired, raw01=88,200, MAMBO valid JSON with anchor values, 30/30.
- Marker-present: user-tweaked 01 (99s+FX) md5 unchanged, oversize 05
  md5 unchanged, corrupt 02 repaired, truncated 04 raw repaired,
  deleted 03 stayed deleted. `2 corrupt kit file(s) repaired`.
- Limits: a braced garbage file containing `drum_version`, a corrupt
  file >8 KiB, or a wrong-but-plausible raw >=1 KiB passes — deliberate
  (never eat a user file we don't understand). Every boot now reads each
  present kit JSON once, one a frame: strict marker boot frame-call most
  4.7 ms, windows 128/0/0 after boot draw — no visible cost in model.

## Docs (integration E1/E2/E5)
INSTALL.md rewritten: v16.1 not "candidate", right hash/size, "Do NOT
delete kits expecting them to come back", seeding time + progress line +
don't power off, E2 recovery, known hot/LOCK-LFO/dead-SPACE noted as
choice (taste, untouched).

## Regressions
Fresh two-restart browse: TYMPAN folder, kit sounds (groove peak 0.8217,
0 clip). Battery keys5 on seeded disk: 120/120 keys sound, 0 silent,
peak <=0.6722, 0 clip, last2s ~0. No crash/assert in any v16.1 run.
Not re-run: full abuse/tape/sequencer/browse30 (DSP and page unchanged
except seed_paint call; seeding now runs ~8 s into a fresh boot, so
battery scripts that act at 6 s on a fresh disk would act during seeding
— picklate at 13 s used here). Interaction during seeding tested
separately (drum/keys/synth/tape/encoder at 4-8 s): seed still
completed 30/30 valid at 10.386 s, marker YES, no crash.
Hardware: everything, esp. real flash seeding time/hitch, E2 power cycle,
PERFS. Promotion/bundle not done — parent/Alex call.
