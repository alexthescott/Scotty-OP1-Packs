# peace: what was checked

Emulator only, base 76, OS 1.7.3. No run on a real unit, no
PERFS numbers, no USB or MIDI check. The install page gives a
newer base than 76; nothing here was tried on it.

Version 12: `peace.pack` 37,924 bytes, MD5
`ca8e3034094ca3c03916bfb7496ff312`, SHA-256
`02ffda767704f4763fe0ed8b35fdf579e71d5ebfefefe195bbbbc6ca8d4f5e6b`,
declared 40,000 cycles per voice, 40,960 bytes per voice.
Rebuilt byte-identical across two builds. Version 12 changes
only the corner readout from version 11. The DSP, presets,
anchors, ADSR and LFO words are byte-identical to version 11.

## Sound, against real chimes

The voicing was graded against downloaded wind-chime
recordings, analysis only, nothing sampled, and then against
a recording of the owner's own chimes. The target is the
post-strike tail, because Peace removes the strike.

Two faults were found by measurement and fixed. First, the
chord texture: three pure fundamentals arriving together,
equal and centred, read as a train horn. Notes now arrive
staggered with gain, pan, detune and decay variation, and a
slow pendulum sway gives a held note the 1 to 2 Hz amplitude
breathing the recordings have. Second, hidden internal
clipping: the modal sum hard-clipped every cycle and the
preset volume turned the clipped wave down, so captures
peaked clean while the third harmonic sat at -15 dB. After
the gain fix it sits at -87 dB, and energy above 1 kHz fell
from 4.8 percent to 0.40 percent early in the note. A rubric
that scored only the inharmonic overtone had missed it, so
the rubric now carries distortion and high-frequency terms.

Final scores on that rubric: 99.8 of 100 expanded, 99.7 on
the earlier form. A rubric is an instrument, not a verdict.
The ear verdict is still open.

## Presets, ADSR, LFO

All eight presets load through the stock browser on a fresh
seeded disk, zero invalid, zero clipped samples, first-3-ms
energy 0.0 percent on single notes. Single peaks 0.162 to
0.215, chord peaks 0.242 to 0.347.

Preset words were once out of firmware bounds, so the
firmware rejected every preset file. `source/check_presets.py`
now asserts every word against the bounds and runs first in
the build. It fails the old preset files.

ADSR through the unit was measured against set values: fast
attack settles at exactly the sustain ratio with no strike,
slow attack ramps under the modal decay, percussive ADSR dies
while the key is held. The preset value LFO addresses bloom
and the arrival measurably breathes against LFO off.

Migration: from version 10 or 11, none. From version 9,
delete `synth_presets/peace` before the first boot with
version 12. The wrong order leaves presets about 18 dB quiet
and deleting after does not reseed. Both orders were checked
in the emulator.

## Adversarial pass, version 11

67 emulator runs, about 400 key-downs, a 143-second hostile
soak, all eight presets, macro and shift rails, coexistence
with Tympan and Middle Finger. No silent, stuck, clipped or
clicking voice from Peace. It found the corner readout never
fading while the preset LFO ran. Version 12 fixes that:
readouts reveal only on encoder turn, show knob position,
and fade on schedule. Shift and help crashing the emulator
reproduces on stock pages, so that is the base, not Peace.

## Cycles

Strict fitted timing, dense chord, macros at maximum: average
about 29.4k, worst logged 36,697, none over the declared
40,000, no replayed blocks in 22,697. Page frame while
playing is mostly about 2.3 ms, inside the 16.67 ms frame.
The strict model reads compiled C low and does not model USB
audio. PERFS on hardware is ground truth.

## Limits

Scripted and adversarial emulator proof on base 76 only.
Still is unsaved. Changing voice discards tweaks. The level
is conservative. Hardware, PERFS, ear and eye verdicts are
owed before this is called tested.
