# Tympan v16.1 — the pack seeds its own kits

`tympan.pack` 65,194 B, pack version 17, md5 `188ceaf34cda220f155a1caa11a5270d`,
sha256 `d41c996815b9716e8198d38b6a1ddf79d586c54162f692f914674f913db5e65f`.
Sound code unchanged from v15.1/v16 (DSP sources byte-identical; v16.1 is
seeder fixes from the 2026-12-19 adversarial battery — see PROOF.md).
Emulator-proven base 76; **not hardware tested. Do not take TE OS 1.7.6.**

## Install (pack only — no file copying)

1. Replace `tympan.pack` the way you installed v15.1 (open-field web page
   in Chrome, + local pack, send, T1 confirm; or `packs/` in disk mode).
   One Tympan only.
2. Restart. On this boot the pack writes its 30 kits itself, in small
   pieces so the screen keeps moving. **A thin grey line along the very
   bottom of the screen fills left to right while it writes — give it
   ~15 seconds and do not power off until the line is gone.** (Emulator:
   ~8 s plain, ~9 s in the strict timing model; real flash may differ.
   If you do power off mid-seed it resumes next boot — no marker is
   written until all 30 kits recount valid — but don't.)
   No slot is touched.
3. **Restart once more.** The firmware walks the sound folders at start,
   so — exactly like base-written synth presets — the folder appears on
   the next boot, not the seeding boot.
4. Drum mode, pick a slot you do not mind losing (browsing preview-loads
   and autosaves over that slot, stock behaviour), **shift+that number**,
   blue encoder to **TYMPAN**, ochre to a kit (`01 SAMBA` … `30 TEMPLE`),
   press drum. Expect the Tympan page on that kit, keys sounding;
   TEMPLE = DRIVE 16, dry.

This is shift+1–8, where stock drum kits live. **Shift+T1 still has no
preset list** — no drum engine gets one through base 82; shift+T1 picks
the engine, the kits are in the drum browser.

## If Tympan is silent / shows the stock sampler after a restart

Known base-76 behaviour, not Tympan (the base's own thump example does it
identically in the emulator): if the drum was the active instrument when
you powered off, the slot can come back built as the stock sampler —
waveform page, silent keys, T1 and synth→drum do not fix it.
**Recovery: press the slot's number key once.** Tympan attaches
immediately, state intact. Powering off from synth avoids it. Emulator-
reproducible; whether real hardware does it is a first hardware check
(pick Tympan, power cycle from drum, drum, keys — then slot number).

Safety built in: a valid existing kit is never overwritten (your tweaks
survive; only a corrupt/truncated kit file is repaired, and a file too
large to be ours is left alone); writes go via a temp file; nothing new
is written if the kits would leave fewer than 20 of your 500 user sounds
free (log line, recheck next boot); the marker `user/pf/.tympan-kits-1`
is written only after all 30 kits recount valid with zero failures, so a
failed seed retries next boot instead of silently staying incomplete.
Costs: 30 of 500 user presets, ~2.6 MB (1 s silence under each kit),
silent without the pack, anchors frozen at v15.1 values until a newer
seed version.

**Do NOT delete kits expecting them to come back.** Once seeded, deleted
kits stay deleted (that is the marker doing its job), and the marker is
not reachable from Field Kit. If you want kits back or refreshed, ask for
a seed-version bump or use the manual .aif set — don't delete first.

If nothing appears after the second restart: check the log for
`tympan: writes no new kits` (the 20-free rule), `of 30 kits valid`, or
`kit writing stopped`, and tell us the line. Escape: hold help at
power-on skips all packs.

Known, by choice (not v16.1 changes): anchors are hot — an anchor groove
to tape at default level can clip a few samples; LOCK is LFO-selectable in
T4 and an LFO into LOCK can drive hard clipping (742 clip samples/10 hits
measured at amount 84); SPACE still sits dead in the T4 list (DRIVE
replaced it in the UI). Tweaks are lost on kit/engine navigation — save
the sound first.

## Kits without the .aifs (already true in v15.1)

Drum mode → ordinary kit first (base 76, not dbox) → shift+T1 → TYMPAN.
**Click blue** next engine, **shift+click blue** previous, **shift+turn
blue** kits within the engine (6, clamped, 3 detents/kit). Kit change
loads anchor macros — live tweaks are lost, save the sound first.

## Manual fallback (only if seeding is refused)

`tympan-kits-manual.zip` (in `../tympan-presets-install/`) holds
`drum/tympan/*.aif` (the v15.1 set). Mac: shift+COM → T4 (MTP), TE Field
Kit (Finder may not mount it), open `drum/`. First put a `tympan/` folder
containing **only `30 temple.aif`** inside, exit, restart, browse from a
sacrificial slot (shift+number → TYMPAN → 30 TEMPLE; expect DRIVE 16,
dry, sounding). If good, copy the other 29 and restart. The real-unit
.aif import is still unproven — that is why one file first.
