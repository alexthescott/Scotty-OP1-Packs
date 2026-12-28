# peace

A modal resonator with the strike removed. Eight modes, the
main two each a pair of close partials, bloom in instead of
being struck. What
you hear is the resonance after a bell, bowl, glass or wind
chime would have been hit. There is no attack.

This manual is for version 14, on OS 1.7.3 with open-field.
This version has been tested on a computer only: not on a
real unit, and not yet in the emulator, where version 12 was
checked on base 76. No newer base has been tried.

## Install

Put `peace.pack` on the unit, from the install page or in the
`packs` folder in disk mode, and restart. Keep one Peace only.
The eight sounds seed themselves into the synth browser under
**PEACE**: bell, bowl, glass, hum, chime, vessel, halo, deep.

Coming from version 9 or older, delete the `synth_presets/peace`
folder before the first boot with this version, then restart
twice. In the wrong order the sounds play about 18 dB too quiet
and deleting after does not bring them back. From version 10
or later there is nothing to do. Sounds you saved with `body`
or `material` away from where they started will sound a little
different: both knobs were corrected in version 13. From
version 14 soft notes are up to 6 dB louder and the hardest
about 1 dB quieter: velocity used to be counted twice.

## The knobs

- `blue`: bloom, how slowly the resonance arrives
- `ochre`: material, how fast the partials above the note die
- `grey`: geometry, how far the partials stretch from harmonic
- `orange`: couple, the split and beating between paired modes

With `shift` held:

- `blue`: voice, the eight sounds
- `ochre`: decay, how long the modes ring
- `grey`: body, size: turned up, darker and heavier
- `orange`: room, a faint echo

Hold `shift` and press a knob for **still**: the decay freezes
and the note holds at the level it has. Still is not saved
with the sound, and ends when you pick another engine.

One click of a knob moves a value by two. You can always turn
back to exactly where the sound started, and to 0 and 100.
Changing voice loads that voice's own values, and your changes
are gone. Save the sound first if you want to keep them.

## Envelope and LFO

The unit ADSR is the envelope. A fast attack still has no
strike: the bloom is in the engine. A slow attack adds to the
bloom. Held notes decay like chimes unless still is on.

Each sound carries the stock value LFO on bloom, so the
arrival breathes. Move the LFO to another knob on the LFO
page if you want. Corner readouts show knob position when you
turn, then fade. The LFO does not move them.

## The page

Standing waves on black, in a figure of its own for each
voice: a squared bell, an oval rim, six petals of glass, plain
circles, hanging tubes, a drumhead in three, a ring, a low
swell. A note lights the figure and sets it moving. At rest it
is dim and does not move. With still on, it freezes and turns
to bone.

The knobs shape it: geometry the spacing, body the weight of
the rings, couple how far it swings, bloom how far it reaches.
Hold the help key for the knob map. `shift` and help still
opens the stock guide.

## Good to know

- Notes arrive a little apart and a little uneven, like tubes
  in wind. Bloom at 0 brings them together.
- The sounds are quiet next to stock synths. Turn the level
  up before you record.
- Without the pack, the eight sounds stay in the list and make
  no sound.

## Remove it

Delete `peace.pack` on the install page or from the `packs`
folder in disk mode, and restart. The eight sounds stay until
you delete them.

If a pack stops the unit from starting properly, hold the
help key while you switch on: it starts without any packs,
that one time.
