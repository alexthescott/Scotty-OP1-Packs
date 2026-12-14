# Cosmo

An OP-1 Field synth-engine pack (open-field). Phase distortion is the draw: a cosine read at a bent phase, eight
waves in a ring, a second detuned line, chorus and vibrato. The unit's own ADSR shapes the note; Cosmo adds a
shadow "bend over a note" (SWEEP) so the timbre moves with the envelope instead of a second envelope editor.

![Cosmo's main page running in the op1emu emulator](docs/screens/1-squiggle.png)
![Cosmo's second page running in the op1emu emulator](docs/screens/3-page-two.png)

*Page one and page two, captured from the op1emu emulator.*

Eight knob values (the sound's saved values), page one. Press any encoder for page two: eight more settings
(curve, settle (sweep time), span, spread, velocity, partner, chorus and vibrato rates). Page two is session-only: it is
not saved with the sound and resets when the slot leaves Cosmo.

## Build
    OPEN_FIELD=/path/to/open-field tools/build.sh [out.pack]
Needs open-field's toolchain; makes `cosmo.pack` (and the generated `cosmo_card.s`, `cosmo_pictures.s`).

Sounds live in `presets/`; `gen_cosmo.py` writes them.

## Tests
    cd test && make check      # host render against goldens.txt
    tools/bfin_probe.sh        # no libgcc/libc helpers in the Blackfin build

## What was and was not tested
Tested: every one of the 16 knobs (8 values, 8 page-two settings) changes the emulator's screen against a no-turn control run (pixel diffs from 45 for SPREAD to 11,749 for WAVE); host render of 125 scenarios (no clipping, worst peak 28421); Blackfin compile with no helper calls;
`build3` pack builds; **loaded and run in the op1emu emulator** (open-field's base pack v49): Cosmo appears in the
engine list, its page draws in the firmware's own font, both pages and the shift layer show, an encoder press swaps pages.
**Not tested:** on an OP-1 Field; sound in the emulator; page-two turns; real render cycle cost (`cycles` 40000 in recipe.json is a
declared ceiling, not a measurement); the audio goldens were not reviewed by ear.

## Screens and presets
`docs/screens/` holds emulator screenshots (squiggle, shift layer, page two, page two turned, a held note).
`docs/PRESETS.md` lists the twenty sounds with their values and a host-rendered audio clip each (engine output only).
The sounds were written into the emulator's `synth_presets/cosmo`, but I did not get its sound browser open in a script, so no screenshot of them in the unit's list.
