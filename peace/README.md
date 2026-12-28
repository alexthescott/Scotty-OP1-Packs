# peace

A modal resonator synth engine for open-field, with the
excitation removed: no strike, only the resonance after it.
Voiced toward wind chime, a near-sine fundamental with slight
overtones, with bell, bowl and glass in the family. Eight
sounds: bell, bowl, glass, hum, chime, vessel, halo, deep.

[manual.md](manual.md) is the manual. [PROOF.md](PROOF.md)
says what was checked and what was not.

## How it works

Eight modes with scattered phases. The first two, which carry
the note, are doublet pairs of sines; the others are single
sines, to keep the cost down. Each mode blooms in over its own onset, then decays
exponentially to a near-zero floor, so held notes decay like
chimes. Partial ratios follow the family: church-bell hum,
prime, tierce, quint and nominal for bell; tube flexural
partials 1, 2.756, 5.404, 8.933 for chime; ring modes for bowl. Material is damping slope
against frequency, in the Chromaphone sense: it goes by each
partial's pitch above the note, so subs and the note itself
are left alone. Geometry is
inharmonicity stretch. Couple is doublet split, beating, and
stereo radiation, with a slow pendulum sway so a held note
breathes at 1 to 2 Hz like a tube in wind. Partials fade out
from 17 to 20 kHz, so high notes do not fold down.

Per note, arrival, gain, pan, detune and decay vary a little.
A chord arrives staggered and uneven, not as one block. That
variation, and removing an internal hard clip that turned the
fundamental into a flat-topped wave behind a clean-looking
level, are what took the sound from train horn to chime. The
measurements are in PROOF.md.

The unit ADSR is the only amp envelope. There is no private
envelope beside it. A fast unit attack still has no strike,
because bloom is resonator voicing. Each preset carries the
stock value LFO on bloom. Every preset word is checked
against firmware bounds at build time by
`source/check_presets.py`; an out-of-bounds word fails the
build. Earlier versions shipped preset words the firmware
rejected, so the presets never loaded. That check is the
regression test.

## The page

Stillwater: modal interference on a pond surface, dithered
ripples on pure black. Eight modes are radial waves from one
source, couple is a second source, and the fields interfere.
Screen texture and ink change by voice. Still at idle, notes
advance ripple time, knobs re-form the surface. No permanent
labels or value bars. Corner readouts reveal on knob turn,
show knob position, and fade, including while the preset LFO
runs. Plain help shows the knob map; shift and help is left
to the stock guide.

## Building

From the repository root, `python3 -I build.py --only peace`
builds it with open-field's tools and holds it to `built.json`
and to `peace.pack` at the top. [../BUILDING.md](../BUILDING.md)
says what that needs. Both it and `tools/build.sh`, which
writes `peace/peace.pack`, run the preset check first.

`make -C peace/test check` runs the sound and the page on a
desktop: the factory sounds bit for bit, and the promises of
the manual, measured. [PROOF.md](PROOF.md) lists them.

The recipe names its sources as `examples/peace/...`, so a
build places `peace/source/` at that path in the work folder.

## State

Version 13. `peace.pack` is 35,932 bytes, MD5
`f493be4e8e50c1349e5d67011269d52f`, SHA-256
`8e344b5f0f38bdd2e77a54e1ddea64c67a6d1c9c98ee37ff87b9b0994560cf11`,
declared 40,000 cycles per voice, 40,960 bytes per voice.

Version 13 has run in its host tests only. Versions 11 and 12
were checked in the emulator on base 76, and that has to be
done again for this one: its sound code changed. No version
has run on a real unit. No PERFS numbers. Ear and eye verdicts
are still open. Do not take Teenage Engineering's OS 1.7.6.
