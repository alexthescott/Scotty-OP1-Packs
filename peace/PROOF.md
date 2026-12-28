# peace: what was checked

No run on a real unit, no PERFS numbers, no USB or MIDI check.
Version 14 was checked on a desktop only. Versions 11 and 12
were checked in the emulator, base 76, OS 1.7.3. The install
page gives a newer base than 76; nothing here was tried on it.

## Version 14

`peace.pack` 35,496 bytes, MD5
`034245e3880ead2a45b9f9b892fee86c`, SHA-256
`e9766400ed1dd98e695b65a494fb763b9e1fc85ee3a207ad08cde830c28d9e71`,
declared 40,000 cycles per voice, 40,960 bytes per voice. Built
twice, the same bytes.

**The emulator has not seen this version.** Its sound code and
its page changed since version 12, so the battery and the
cycle numbers below are of versions 11 and 12, and are owed
again.

New in version 14:

- Velocity is the unit's alone, as open-field's level 9 asks.
  Before, the engine scaled each note too. The engine now
  plays every note as it played velocity 100: velocity 1 and
  127 leave it bit for bit alike. After the unit's own scaling
  a soft note is up to 6 dB louder than before, the hardest
  1.1 dB quieter.
- The page is drawn anew: a figure for each voice, each
  overtone at its own wavelength, four inks where there was
  one, and no dots. Every knob from 0 to 100 changes at least
  1,500 pixels of a frozen figure, and the closest two voices
  differ in more than 5,000. The page's zeroed memory grew
  from 38 KB to 73 KB. Its frame time has not been measured.

Faults of version 12, mended in version 13, each measured in
the host test before and after:

| What | Version 12 | Now |
| --- | --- | --- |
| Still | raised every mode to full level at once, an overtone by 33 dB | holds the level each mode has |
| The pond after the last voice ends | never came to rest: moving in 120 of 120 frames | 0 of 120 |
| `body` turned from 0 to 100, bell | overtone 5.7 dB louder against the note, the opposite of the manual | 6.9 dB softer |
| `material` from 0 to 100, deep's lowest sub | 16 dB softer: taken for the highest partial | unchanged |
| `bloom` 0 against 20, bell | 4.8 dB quieter | the same, within 0.1 dB |
| Chime on C8 | a false tone at 572 Hz, -25 dB | -78 dB |
| Per-note detune | overflowed on partials above about 690 Hz | exact |
| Loud, hard-panned notes at the ends of the knobs | the gain could overflow and flip sign: 5 of 600 notes in bell's loudest corner | cannot |
| A knob turned up under a held note | ended one step short | ends where it was turned to |
| `voice` turned fast past the last | did nothing | goes to the last |
| Still, after another engine was picked | was still on when Peace came back | ends |

At their own knob positions, with the LFO off and at velocity
100, the eight sounds are bit for bit version 12's but for the
detune: version 12 with that one line mended gives the same
hashes at three pitches each. The peak is about 9,400 of
32,767 for the factory sounds and 14,200 with the knobs at
their ends. Version 12's source gave 7,199 as a proven bound,
which was wrong, but nothing clipped.

The sample loop was one loop over all eight modes, short of
registers. It is now a loop per mode, a filter pass and an
output pass, and a mode that has died away is skipped. The
output is bit-identical to the same source before the split.
Counted in the compiler's output, the sample loops run about
16,100 instructions a block, from about 19,200, and about
9,600 once the six overtones are silent. Of the overtones, 27
to 97 percent are silent in the third second of a held C4.
**These are instruction counts, not cycles**: stalls and cache
are not in them.

`make -C peace/test check` repeats the last column and the rules above.

## Version 12

`peace.pack` 37,924 bytes, MD5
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
now asserts every word against the bounds, and every knob
against its voice's own values, and runs first in the build. It fails the old preset files.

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

Scripted and adversarial emulator proof on base 76 only, and
not of version 14.
Still is unsaved. Changing voice discards tweaks. The level
is conservative. Hardware, PERFS, ear and eye verdicts are
owed before this is called tested.
