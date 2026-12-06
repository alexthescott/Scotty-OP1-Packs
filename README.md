# cz

A Casio CZ-5000-style phase distortion synth for the OP-1 Field, built on
open-field. Two lines per voice, each DCO -> DCW -> DCA: the DCO reads a
sine with a distorted phase, the DCW envelope is the distortion amount
(0 = sine, full = the target waveform), and the resonant families are
windowed sines whose inner cycle count (1..16) follows the DCW level.
Fifteen factory sounds in the glassy, hollow, chorused register.

## What the owner meets

Pick `cz` in the synth slot's engine list (shift + T1, turn to CZ). The
page is a silkscreen panel in five scenes. Press an encoder to open its
scene; press the same encoder again to come home.

- PANEL (home): both lines' DCO/DCW/DCA blocks, the live DCW amount in
  each DCW box, signal dots that travel while notes sound, the line-1
  DCW envelope as a rail of bars, and the chorus bar. Turns are the live
  macros: blue DCW amount, ochre envelope rate, grey detune, red chorus
  mix. Shift-turns reach voice (the factory sound, 0..14), vibrato,
  line balance and level.
- WAVE (press blue): the line's two waveforms drawn big at the current
  DCW amount, the eight family glyphs, the first x second readout.
  Blue/ochre turns step the first/second waveform (the CZ rule is
  enforced: a resonant first waveform allows no resonant second), grey
  turn previews the bend, grey press swaps the line being edited.
- ENV (press ochre): the eight-step envelope full width, its playhead
  travelling at the real envelope speed and parking on the sustain
  point. Blue sets the chosen step's level, ochre chooses the step,
  grey sets its rate (grey press marks sustain/end there), red turn is
  the global rate, red press tabs between DCW and DCA.
- LINES (press grey): the two lines drawn as traces — detune drift,
  ring braid, noise freckle, single ghost — over the mode row
  (single / dual / ring / noise). Blue and ochre set the line levels,
  grey the detune, red steps the mode.
- CHORUS (press red): the left and right wave copies sliding against
  each other, the gap showing the depth. Blue rate, ochre depth, grey
  vibrato depth, red turn the mix, red press cycles off / type 1 /
  type 2.

Edits beyond the macros (waveforms, envelope steps, modes, chorus and
vibrato settings) live in the slot's RAM edit buffer while the unit
runs; a saved patch keeps the eight macro values and the voice number,
and the deep edits return to the factory sound's when the voice changes
or the unit restarts.

## Sounds

glass keys, hollow pad, res reed, warm strings, glass bass, res bell,
noise keys, dusty lead, velvet choir, hollow square, tape keys, sine
choir, brittle pluck, deep reso, chorus pad — written by the engine into
user/synth_presets/cz on first boot, each with the full two-line state
folded into its voice number and macro values.

## Memory

10,240 bytes a voice: the two lines' envelope machines and phase state,
a copy of the sine table, and one shared chorus delay line read at two
taps (the two channels always held the same frames, so one line is
stored). The card declares 40,000 cycles a voice; in the emulator the
engine measures about 51,000 on average and 54,000 at most per render,
which the base carries inside its declared-plus-20,000 allowance. That
is an emulator measurement, not a hardware one.

## Without the pack

Sounds made with cz keep the engine's name; without the pack the unit
shows the engine as missing, the same as any engine pack.

## Build

    PATH=$PWD/open-xy/local/toolchain/bin:$PATH python3 -I tools/pack_build.py build3 \
      --recipe examples/cz/recipe.json --profile profiles/op1f-1.7.3.json --out cz.pack

cz.cpp is the render and the edit store, cz_page.cpp the page, cz.h the
shared shapes. gen_cz.py writes the tables (cz_tables.inc), the factory
voices (cz_presets.inc), the fifteen sound files and cz.svg; run it
before building if any of those change, then regenerate the card and
pictures assemblies.

## Testing

Proven in the open-field emulator only (stand-in disk, base v56):
boot and loader placement, all fifteen sounds written, scripted visits
to all five scenes with values changed by scripted turns, and audio
captures of one phrase on glass keys, res reed and hollow pad. On
glass keys the held note's spectral centroid falls 461 -> 385 -> 375 Hz
across three seconds as the DCW envelope decays to its sustain; res
reed parks a formant on the 13th harmonic (about 3.40 kHz, centroid
3.1-3.8 kHz); chorus on versus off on glass keys measures a stereo
width of 0.136 against 0.000. Nothing has run on hardware.
