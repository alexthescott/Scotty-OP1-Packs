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

The unit ADSR is the only amp envelope, and the unit alone
scales a note by its velocity. There is no private
envelope beside it. A fast unit attack still has no strike,
because bloom is resonator voicing. Each preset carries the
stock value LFO on bloom. Every preset word is checked
against firmware bounds at build time by
`source/check_presets.py`; an out-of-bounds word fails the
build. Earlier versions shipped preset words the firmware
rejected, so the presets never loaded. That check is the
regression test.

## The page

![Eight figures, each at rest, ringing, and held by still](images/pond.png)

Stillwater: standing waves on pure black. Each voice has the
figure of the thing it sounds like, shown here at rest, while
a note rings, and held by still. Left: bell squared by its
four-sided modes, bowl a rim pulled oval, glass six petals,
hum plain circles. Right: chime hanging tubes that sway,
vessel a drumhead in three, halo a ring that spreads both
ways, deep a wide low swell. The pictures are painted by the
page's own code on a desktop, not taken from a unit.

The waves are the sound's own modes. The note makes the
rings. Each overtone has its own ripple width and stands in
lobes around them. Bloom is how far the waves have reached,
material dims the fine ones, geometry sets the spacing,
couple swings the figure and splits its outer rings, decay is
how long it stays bright, body the weight of the rings, room
a wave coming back.

No permanent labels, value bars or dots. Corner readouts
reveal on knob turn, show knob position, and fade, including
while the preset LFO runs. Plain help shows the knob map in
the pond's place; shift and help is left to the stock guide.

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

Version 14. `peace.pack` is 35,496 bytes, MD5
`034245e3880ead2a45b9f9b892fee86c`, SHA-256
`e9766400ed1dd98e695b65a494fb763b9e1fc85ee3a207ad08cde830c28d9e71`,
declared 40,000 cycles per voice, 40,960 bytes per voice.

Version 14 has run in its host tests only. Versions 11 and 12
were checked in the emulator on base 76, and that has to be
done again for this one: its sound code changed. No version
has run on a real unit. No PERFS numbers. Ear and eye verdicts
are still open. Do not take Teenage Engineering's OS 1.7.6.
