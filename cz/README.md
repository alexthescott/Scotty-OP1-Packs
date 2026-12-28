# cz

A Casio CZ-5000-style phase distortion synth for the OP-1 Field, built on
open-field. Two lines per voice, each DCO -> DCW -> DCA: the DCO reads a
sine with a distorted phase, the DCW envelope is the distortion amount
(0 = sine, full = the target waveform), and the resonant families are
windowed sines whose inner cycle count (1..16) follows the DCW level.
Seventeen factory sounds in the glassy, hollow, chorused register,
two of them fitted to a CZ-5000 recording (docs/fitting.md).

## What the owner meets

Pick `cz` in the synth slot's engine list (shift + T1, turn to CZ). The
page is a silkscreen panel in five scenes. Three rules hold in every
scene:

- A press goes to that knob's scene: blue WAVE, ochre ENV, grey
  LINES, red CHORUS. Pressing the knob of the scene you are in comes
  home to the PANEL. A press never edits anything.
- **A turn edits one of four values; a turn with shift held edits one of
  four more**, as the unit's own engines do.
- The legend at the foot names what each knob turns. It flips to
  the shift layer, and the header shows SHIFT, while shift is held.
  Values that no scene draws elsewhere follow their names.

| Scene | blue | ochre | grey | red |
|---|---|---|---|---|
| PANEL | DCW / voice | rate / vib | detune / balance | chorus / level |
| WAVE | first wave / key follow | second wave / pitch env | bend preview / line | DCW amount / n/a |
| ENV | step level / sustain | step / end | step rate / line | env rate / DCW·DCA |
| LINES | line 1 level / balance | line 2 level / level | detune / n/a | mode / n/a |
| CHORUS | rate / vib rate | depth / vib delay | vib depth / n/a | mix / type |

(turn / shift-turn)

- PANEL (home): both lines' DCO/DCW/DCA blocks, the live DCW amount in
  each DCW box, signal dots that travel while notes sound, the line-1
  DCW envelope as a rail of bars, and the chorus bar. Turns are the
  unit's own eight values (voice is the factory sound, 0..16).
- WAVE: the line's two waveforms drawn big at the current DCW amount,
  the eight family glyphs, the first x second readout. The CZ rule is
  enforced: a resonant first waveform allows no resonant second. Shift +
  grey chooses line 1 or 2; ENV edits the same line.
- ENV: the eight-step envelope full width, its playhead travelling at
  the real envelope speed and parking on the sustain point. Shift + blue
  moves the sustain point (none, 1..8) and shift + ochre the end point;
  each pushes the other so the sustain never falls after the end. Shift
  + red switches DCW and DCA.
- LINES: the two lines drawn as traces, detune drift, ring braid,
  noise freckle, single ghost, over the mode row (single / dual / ring
  / noise).
- CHORUS: the left and right wave copies sliding against each other,
  the gap showing the depth. Shift + red chooses off / type 1 / type 2.

Shift + a knob press is left to the unit.

Edits beyond the macros (waveforms, line amounts, key follow, pitch
envelopes, envelope steps, modes, chorus and vibrato settings) live in the slot's RAM edit buffer while the unit
runs; a saved patch keeps the eight macro values and the voice number,
and the deep edits return to the factory sound's when the voice changes
or the unit restarts.

## Sounds

glass keys, hollow pad, res reed, warm strings, glass bass, res bell,
noise keys, dusty lead, velvet choir, hollow square, tape keys, sine
choir, brittle pluck, deep reso, chorus pad, hazy chords, low lead,
written by the engine into
user/synth_presets/cz on first boot, each with the full two-line state
folded into its voice number and macro values.

## Memory and cost

The card asks 7,168 bytes a voice and the voice uses 6,992. That covers
both lines' envelope machines, phase state and cached phase maps, a copy
of the sine table, one chorus delay line read at two taps, and two
128-frame scratch rows for the line passes.

The card declares 40,000 cycles a voice, which is the base's ceiling
(OP1F_ENGINE_CYCLES_MOST). The base switches the engine off until the
next start if eight renders within one second each cost more than both
2 x 40,000 and 40,000 + 20,000 (so more than 80,000), or if any single
render costs more than 120,000. Interrupts taken during a render count
toward its cost. Six voices at the declared cost would take about
240,000 of the roughly 580,000 cycles in a block.

The first draft measured about 51,000 cycles on average and 54,000 at
peak in the emulator, which is over the declared cost. The render has
since been restructured:
- one out-of-line loop per waveform kind;
- separate mix and chorus passes;
- a sine table stored as value/slope pairs;
- phase maps cached while the bend holds;
- no line-2 wave in single and noise modes;
- level and balance folded into one gain.

It has not yet been measured again in the emulator or on the unit. Set
`cycles` from the unit's measured peak plus about 11%, rounded up to the
next thousand, as pluck does, and never above 40,000.

### The cost guard

Each render times itself with the processor's cycle counter, the same
counter the base uses. If a render costs more than 64,000 cycles (80% of
the switch-off line), the next 384 renders, about 90 ms of six voices,
run in economy mode:
- the chorus taps are skipped, so both channels carry the dry mix;
- a line keeps its phase maps until its bend moves by more than about 3%.

Every 16 s while anything sounds, the page logs the costliest render and
how often the guard has stepped in:

    cz: costliest render N cycles in the last 16 s; the cost guard has stepped in M times

If the guard steps in often, the render needs more work. The guard
cannot stop a single render from costing more than 120,000.

## Without the pack

Sounds made with cz keep the engine's name; without the pack the unit
shows the engine as missing, the same as any engine pack.

## Build

    PATH=$PWD/open-xy/local/toolchain/bin:$PATH python3 -I tools/pack_build.py build3 \
      --recipe examples/cz/recipe.json --profile profiles/op1f-1.7.3.json --out cz.pack

cz.cpp is the render and the edit store, cz_page.cpp the page, cz.h the
shared shapes. gen_cz.py writes the tables (cz_tables.inc), the factory
voices (cz_presets.inc), the factory sound files and cz.svg; run it
before building if any of those change, then regenerate the card and
pictures assemblies.

## Testing

### On the host

Running `make -C test check` renders 315 scripted scenarios through
cz_render and compares each one's hash against test/goldens.txt:
- every factory voice at three notes and three envelope rates;
- every voice through the edit path in each line mode and chorus type.

A structural change must keep every hash. A deliberate numeric change is
judged with `make -C test raw` and `test/diff_raw.py` against an earlier
dump before the goldens are re-recorded. Folding the gains moved the
output by at most 5 steps of 16 bits; the worst SNR was 82.5 dB.

`make -C test build/render_wav` builds a tool that renders any factory
voice to a WAV file through cz_render, with `--set` edits, for listening
and for measuring against a reference recording (tools/fit, docs/fitting.md).

`tools/bfin_probe.sh` compiles both sources with the pack's own flags.
For each audio-thread function it reports instructions, hardware loops,
stack frame size and stack loads and stores. It fails loudly if a
divide, modulo, 64-bit or memcpy helper is called. It is a static
measure, not a cycle count.

### In the emulator

The first draft was tested in the open-field emulator only (stand-in
disk, base v56):
- boot and loader placement;
- all fifteen sounds written;
- scripted visits to all five scenes, with values changed by scripted
  turns;
- audio captures of one phrase on glass keys, res reed and hollow pad.

Measurements from those captures:
- On glass keys the held note's spectral centroid falls 461 -> 385 ->
  375 Hz across three seconds, as the DCW envelope decays to its sustain.
- Res reed parks a formant on the 13th harmonic (about 3.40 kHz,
  centroid 3.1-3.8 kHz).
- Chorus on versus off on glass keys measures a stereo width of 0.136
  against 0.000.

Repeat these after the changes listed above, and read the engine's
per-period cycle line.

### On the unit

No run of this version on hardware is recorded here. For the next one:

1. Install from user/pk and start the unit. The log should show
   `engine: 'cz' of 'cz' rides dsynth ... 40000 cycles a voice declared,
   7168 bytes a voice` and the memory line granting the six voice blocks.
   Version 3 replaces earlier versions in user/pk. **Before installing
   version 3, delete user/synth_presets/cz.** The base never overwrites a
   sound file, and the voice value's range grew from 0..14 to 0..16, so the
   older sound files would load the wrong voices. The base writes the
   seventeen fresh files at the next start. A sound you saved yourself
   keeps its knob words, so check its voice after the update.
2. Raise the load in steps. After each step, read `engine: 'cz' this
   period:` for peak, average and overruns, and the guard's own
   `cz: costliest render` line:
   1. one voice in mono play mode, glass keys, one note held for 30 s;
   2. each of the seventeen sounds;
   3. six-note chords;
   4. the worst cases: envelope rate knob at 100, top octave, chorus at
      100, dual mode with a resonant wave;
   5. the same again with the tape running, an effect and a sequencer,
      watching the `aud` load line.
3. Stop and restart if any period's peak passes 60,000. If the engine
   is switched off, the log gives the reason.
4. Visit every scene on synth slots 1 to 8. Load sounds 9 to 15 and
   check that the header names the sound that was loaded.
5. Build once with `SINE_IN_VOICE = 0` (cz.cpp) and compare peaks: the
   voice's own sine copy against the pack's table.
6. Record the unit-to-emulator cycle ratio here, and set `cycles`.
