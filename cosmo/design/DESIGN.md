# cz (not faithful): design

Status: mock-ups and design only. No engine code changed yet.

![main page](page-main.svg)
![shift page](page-shift.svg)
![ADSR relation](adsr-relation.svg)

Animated version of all of this: mock.html.

## Problem

The replica carries the CZ-5000's envelope model: eight-step DCW and DCA
envelopes on two lines, with sustain and end points. On the OP-1 that is a
second, private envelope system beside the global ADSR that every synth
engine already gets. Concretely:

- The base applies the sound's ADSR to the engine's output. The engine's
  own DCA is a second amp envelope on top of it (the two fight).
- The 32 DCW points and 32 DCA points are the "menu": ENV scene, steps,
  tabs, sustain and end pickers, DCW/DCA switch.
- Deep edits are not saved with a patch (README: "a saved patch keeps the
  eight macro values and the voice number"). The OP-1 way is that a sound
  is its knobs.

What is worth keeping is phase distortion itself: a sine whose phase is
bent, where one number (the bend) sweeps from sine to a rich wave.

## Principles

1. **Amplitude belongs to the ADSR.** The engine has no DCA. Output level
   follows the unit's ADSR, as for every other engine.
2. **Bend is the instrument.** The main page is a picture of the bend:
   the phase map, the wave it makes, and where the bend sits over the note.
3. **A sound is its eight knobs.** No scenes, no edit buffer, no voice
   number. Everything a sound is lives in the eight values, so a saved
   sound is the whole sound.
4. **One page, two layers.** No scene hopping. Shift only swaps which four
   values the knobs turn; the pictures follow what you touch.
5. **Fewer parts, same family.** The wave families, the resonant windows
   (cycle count follows the bend), the detuned second line, chorus and
   vibrato stay. Ring mod, noise mod and the two-wave alternation are cut.

## The eight values

Turn / shift-turn, knob colours as before.

| knob | turn | shift-turn | notes |
|---|---|---|---|
| blue | BEND 0..100 | WAVE 0..100 | BEND is the peak distortion. WAVE scans a ring of the eight families and *morphs* between neighbours (blend of the two phase maps), so there is no pick-a-waveform menu. Ring order: saw, square, pulse, double sine, saw-pulse, res I, res II, res III. |
| ochre | SWEEP 0..100, 50 = none | KEY 0..100 | SWEEP is how much of the ADSR's shape DCW borrows. Above 50: bend follows the ADSR (bright attack that closes as it decays, falls on release). Below 50: inverted (opens as it sustains, a swell). Distance from 50 is depth. KEY: bend rises with pitch so highs stay bright and lows stay round. |
| grey | DETUNE | DOUBLE | DOUBLE is line 2's level (0 = single line, one voice's cost). DETUNE is line 2's offset, centred at 50, +/- cents either way. |
| red | CHORUS | VIB | CHORUS: off at 0, mix above that, type 1/2 folded into one sweep (depth and rate scale together). VIB: depth, with its rate and delay fixed to the old defaults. |

Dropped: LEVEL (the ADSR and the unit's own mixer carry it), VOICE (no
factory definition to select), RATE (nothing left to scale), BALANCE
(DOUBLE replaces it).

## How DCW rides the ADSR

The base's voice block today gives the engine begin and end events and
velocity (`OP1F_VOICE_BEGINS`, `OP1F_VOICE_ENDS`), not the ADSR's stage or
level. Two ways to make "DCW follows the ADSR" true:

- **A. Read the ADSR.** If the base can hand the engine the sound's ADSR
  numbers or its current level per block, DCW is `bend * (1 - |s| + |s| *
  adsr_level)`, with `s` the signed SWEEP depth. Exact and free.
- **B. Mirror it.** If not, the engine runs one tiny shadow envelope with
  four fixed-shape stages whose times are copied from the sound's ADSR at
  load (the sound file already carries them), driven by the same events.
  One envelope instead of 64 points, and it stays in step unless the owner
  turns the ADSR live.

Open question for the base: can a render see the ADSR? Plan on B until
that is checked, and keep the DCW computation behind one function so A
drops in. The sweep curves in adsr-relation.svg are the intended result.

## Page

480 x 220, same silkscreen as cz.svg (page-main.svg, page-shift.svg).

- Left, PHASE: the bent phase map against the diagonal. Turning BEND bends
  it live. With shift held it becomes the WAVE ring, a dot travelling
  around the eight families.
- Upper right, WAVE: two cycles of the sound, with the sine ghost behind.
  With shift held it shows both lines (line 2 dashed, offset by DETUNE).
- Lower right, HARMONICS: 20 bars of the bent wave's spectrum, live. Outlines
  mark the ceiling BEND sets; filled bars are what the note has now, so with
  SWEEP up they close as the note decays. The unit's ADSR is deliberately
  not drawn: the unit has its own screen for it, and DCW's ride on it shows
  in the bars. An optional thin bend ribbon (DCW over the note, with
  playhead) is in mock.html as a toggle; start without it. With shift held
  this pane shows the KEY slope, DOUBLE and VIB bars.
- Foot: four columns, the active layer's name and value large, the other
  layer's name small beneath.
- A press on a knob does nothing new: the unit's usual behaviour. No
  scenes to press into.

## Cost and memory

Expect the voice to get smaller and cheaper: one shadow envelope instead
of four eight-step machines, no DCA, no ring/noise passes, and DOUBLE = 0
skips line 2 entirely. Not measured; the 7,168 byte and 40,000 cycle asks
are upper bounds until the new render is built and measured as the README
describes.

## What survives from the existing code

- Phase maps, sine table, resonant windows, chorus, vibrato, cost guard,
  host test harness and WAV renderer (the render shrinks around them).
- Fitting tools (tools/fit) still apply: the fitted hazy chords and low
  lead can be re-fitted to the eight values as a test of the new model.

Rewritten: CzVoice/CzLineDef (to eight macros), the page (cz_page.cpp:
five scenes become one page with two layers), gen_cz.py (presets become
eight numbers each), test goldens (all re-recorded), recipe.json.

## Fifteen sounds

Old presets do not carry over (their eight-step envelopes have nowhere to
go). Fifteen new ones, each an eight-value set plus the ADSR it ships
with: A attack, D decay, S sustain, R release, as short/med/long words
until real numbers are set in the sound files.

Values: BEND, WAVE, SWEEP, KEY, DETUNE, DOUBLE, CHORUS, VIB. WAVE ring
positions: saw 0, square 12, pulse 25, double sine 37, saw-pulse 50,
res I 62, res II 75, res III 87.

| # | name | BEND | WAVE | SWEEP | KEY | DETUNE | DOUBLE | CHORUS | VIB | ADSR | idea |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | glass keys | 70 | 0 | 78 | 55 | 57 | 60 | 40 | 10 | short A, med D, mid S, med R | saw that closes after the strike |
| 2 | hollow pad | 55 | 12 | 40 | 50 | 58 | 70 | 55 | 8 | long A, long D, high S, long R | square that opens as it swells |
| 3 | res reed | 90 | 62 | 70 | 40 | 50 | 20 | 25 | 12 | short A, med D, high S, short R | formant wah on the decay |
| 4 | warm strings | 50 | 0 | 45 | 45 | 62 | 80 | 60 | 10 | med A, long D, high S, long R | slow bloom, wide |
| 5 | glass bass | 75 | 37 | 85 | 20 | 50 | 0 | 0 | 0 | instant A, short D, low S, short R | single line, tight |
| 6 | res bell | 95 | 75 | 82 | 55 | 56 | 40 | 30 | 6 | instant A, long D, zero S, long R | res II ring as the bend closes |
| 7 | hollow square | 60 | 12 | 55 | 50 | 54 | 50 | 26 | 6 | short A, short D, high S, short R | plain, game-ish |
| 8 | dusty lead | 66 | 50 | 65 | 45 | 55 | 50 | 30 | 28 | short A, med D, high S, med R | saw-pulse with slow vibrato |
| 9 | velvet choir | 46 | 37 | 35 | 50 | 63 | 75 | 58 | 10 | long A, long D, high S, long R | double sine, opens late |
| 10 | brittle pluck | 85 | 0 | 90 | 60 | 50 | 30 | 12 | 0 | instant A, short D, zero S, short R | bend falls faster than any pluck |
| 11 | deep reso | 88 | 87 | 60 | 30 | 50 | 25 | 20 | 8 | short A, long D, mid S, med R | res III low and growling |
| 12 | chorus pad | 52 | 0 | 50 | 50 | 68 | 90 | 85 | 12 | long A, long D, high S, long R | two saws, wide |
| 13 | tape keys | 48 | 25 | 66 | 50 | 54 | 50 | 46 | 20 | short A, med D, mid S, med R | pulse with wobble |
| 14 | sine choir | 26 | 37 | 30 | 55 | 65 | 75 | 52 | 8 | long A, long D, high S, long R | barely bent: nearly a sine |
| 15 | swell brass | 80 | 50 | 25 | 45 | 52 | 40 | 22 | 18 | med A, short D, high S, med R | SWEEP below 50: bend opens with the note |

The two fitted sounds (hazy chords, low lead) are not in this set; they
come back after the model is built, as re-fits (docs/fitting.md).

## Build order

1. Settle A vs B above (check the base).
2. Render: strip to one DCW source, one line pair, morphing wave ring.
3. gen_cz.py: eight-number presets, 15 sound files, new picture.
4. Page: one page, two layers, from the mock-ups.
5. Re-record goldens; update README and manual.html (its bench already
   shows the bend, which stays).
