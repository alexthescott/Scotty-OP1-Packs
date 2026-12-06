# Fitting two cz voices to a recording

This page records how the factory voices `hazy chords` (16) and `low lead` (17) were fitted to a reference
recording made on a CZ-5000. The recording itself is not in the repository.

## What was measured

All analysis ran on the decoded stereo mix (44.1 kHz). Python with numpy and scipy did the measuring;
the scripts are in `tools/fit/`.

| | Intro synth (0–26 s) | Low lead (from 28 s) |
|---|---|---|
| Where | the whole mix: it plays alone | the side channel (L−R), where centred bass, kick and voice cancel |
| Register | chords, about G♯2–C5 | a line in B3–F♯4, held notes 0.25–1 s |
| Tuning | about 34 cents sharp of A440 | about 33 cents flat of A440 (A ≈ 432 Hz) |
| Spectrum | octave bands re loudest: 250 Hz 0, 500 Hz 0, 1 kHz −17, 2 kHz −33, 4 kHz −45 dB | harmonics re h1, from the onset (mean of four D4 measurements): h2 −6, h3 −9, h4 −20, h5 −21, h6 −27, h7 −26, h8 −29, h9 −30, h10 −34, h11 −37, h12 −42 dB |
| Envelope | no attack transient; each chord swells for 0.4–0.6 s and holds | about 50–100 ms to full level; bright from the onset, darker by +0.4 s |
| Movement | ±3 dB shimmer, slow pitch wobble near 1.4 Hz | strong chorus: the side channel swings ±8 dB every 100–150 ms |

The two parts sit about 0.7 of a semitone apart in tuning, so the intro may have been varispeeded. To
play along with the record, tune the OP-1 by the amounts above.

## How the voices were fitted

1. **Steady-state spectra from the engine itself.** `tools/fit/spectra.cpp` links cz.cpp and uses
   `cz_display_trace` to tabulate the harmonic spectrum of every waveform and every allowed pair, at 65
   bends. A pair is traced over two cycles, so its octave-below energy shows up.
2. **Search.** `tools/fit/fit.py` scores every entry against the targets above:
   - for the lead, the weighted RMS dB error of h2–h12;
   - for the intro, the band tilt when the intro's chord tones are played through it;
   - it also tries two-line blends.

   The lead is a saw at a bend of about 84 (2.9 dB), well ahead of everything else: square misses by
   74 dB because it has no even harmonics. For the intro, anything near a sine fits; saw + saw-pulse at
   a bend of about 28 fits best (1.3 dB).
3. **Render and measure.** The voices were written into gen_cz.py and rendered through cz_render with
   `test/build/render_wav`. The renders were measured with the same code as the recording, and the line-2
   settings and the lead's DCW envelope were swept.

   For the lead, a DCW that rises from 0 left the onset window about 17 dB too dark. The fit wanted a
   fast DCW attack to 99 and a rate-40 fall to a sustain of 70, with line 2 a quieter saw-pulse at a
   high bend. The final lead is 2.6 dB from the target profile.

   The intro matches at 250 Hz–1 kHz with the DCW knob at 65. It is 3–4 dB brighter at 2–4 kHz, where
   the record's master is darker.

## The voices

| | hazy chords | low lead |
|---|---|---|
| Line 1 | saw + saw-pulse, line amount 45, key follow 3, level 90 | saw, line amount 99, key follow 2, level 94 |
| Line 2 | double sine, amount 40, level 65 | saw-pulse, amount 85, level 35 |
| DCW envelope | 80 @ rate 40, 99 @ 30, sustain 85 @ 25, then 0 @ 45 | 99 @ rate 92, sustain 70 @ 40, then 0 @ 50 |
| DCA envelope | 99 @ rate 40 (about 0.3 s), sustain 92 @ 30, then 0 @ 45 | 99 @ rate 62 (about 50 ms), sustain 88 @ 40, then 0 @ 50 |
| Mode, chorus | dual; type 2, rate 60, depth 30 | dual; type 2, rate 40, depth 45 |
| Vibrato | rate 30, delay 50, depth knob 3 | rate 86 (about 5 Hz), delay 20 (200 ms), depth knob 10 |
| Knobs | dcw 65, rate 50, detune 54 (+4 cents), chorus 60, balance 50, level 82 | dcw 95, rate 50, detune 56 (+6 cents), chorus 100, balance 42, level 85 |
| OP-1 envelope | open, long release, poly | open, legato |

## Limits

- **Measured in a mix.** Bass, guitar, reverb and the master all colour these figures. The fit gets the
  timbre's shape right; the last few dB are for your ears.
- **Stereo width.** The cz chorus mixes in at most half wet. At full mix the lead's side-to-mid ratio
  reaches about 0.37. The record's lead passage measures 0.6–0.78, and part of that is the rest of the
  mix. For more width, add an OP-1 effect after cz.
- **Steady-state search.** The search used steady states. Envelope rates were matched by measurement and
  ear, not searched.
