# sirena

An original synth engine (levels 9 and 10) for the OP-1 Field. Not a
recreation of any existing hardware: one box of interesting sounds for
modern production — futuristic and ancient at once. Five core sounds in
chord and lead pairs on one core that blends FM with feedback and phase
distortion (the modulator bends the carrier, the carrier bends itself,
and its own sine bends its phase; each family mixes the two in its own
proportion). Around the core, a generation-loss chain: filtered
distortion (drive before a resonant lowpass, so saturation is tamed by
the filter), a pump (compression-style ducking), pitch-shifted
self-layers (detuned copies of the part haunting it), and a feedback
echo whose return re-enters before the drive, so the echoes are damaged
too. Wow, drift and vibrato are the internal character; the factory
sounds ship with the unit's own value LFO engaged, to be re-aimed in
the stock LFO page.

Eight values and no more, and no deep pages: **open** (the filter),
**tear** (drive and feedback), **swell** (the modulation) and **fog**
(the space) on the four knobs, each anchored at the value its factory
sound was voiced at; with shift, **voice**, **pump**, **wow** and
**echo**.

The page is a faceted wireframe solid, painted on the canvas over a
picture that carries only the header: the brand and the sound's name
set into `sirena.svg`'s placeholders with `op1f_text_set`, in the
firmware's own letters exactly as cz sets its header. The solid is
drawn in the unit's own line language (palette ramps, flat fills, no
gradients). Nothing on it reads as a labeled control — no parameter
names, no values, no bars; the four encoder colours sit as dots under
the solid. The knobs deform the
object and the animation is the modulation readout:

- **open** folds the facets around a core: closed, the solid contracts
  and the core dims down the blue ramp; open, it unfolds and brightens.
- **tear** fractures it: vertices drift off their corners, edges jitter
  and some turn red.
- **swell** wobbles the tumble: speed and axis wander with the
  modulation, so its rate is legible.
- **fog** leaves ghost solids trailing the rotation.
- Shift held thickens the outline and inverts the core. The pump
  breathes in the solid's scale. Pressing a knob freezes the tumble;
  shift+press is **shatter**: the facets blow outward and the echo
  rises with them.

Each family turns a different solid: prism/refract an octahedron,
tilt/signal a cube, drift/perch an icosahedron, hollow/cold a
tetrahedron, ember/flare a jagged solid.

Attacks are voiced per sound, not uniform: leads fast and present,
chords blooming, drift slow. The engine keeps a fast attack round
rather than stabby — the amp attack is eased, the brightness (index,
feedback, phase distortion, drive) blooms in behind it instead of
peaking on the loudest sample, oscillator phases start scattered
rather than aligned, and the bend into a lead note is a slow scoop.

The cycle budget is a design constraint. Measured in the open-field
emulator (`--timing unit`, six voices of `prism` held, base 56 stand-in
disk), average / peak cycles a voice against 40,000 declared:

| build | average | peak |
| --- | --- | --- |
| first draft | 38.5k | 46.5k |
| this revision, default (`SIRENA_CRUNCH=9`) | 39.8k | 48.7k |
| `SIRENA_CRUNCH=13` | 42.1k | 51.6k |
| `SIRENA_CRUNCH=31` (the first draft's sound, bug fixes kept) | 38.1k | 46.2k |
| `SIRENA_CRUNCH=0` (fully clean) | 67.5k | 76.5k |

Floors, same method, same card, a stub in place of the render: an
empty render (zero fill) 0.77k; one interpolated oscillator 4.3k; an FM
pair 8.4k; an FM pair, drive and the state-variable filter 22.1k. So the
engine cannot be made an order of magnitude cheaper: the call and the
256 stores cost 0.77k, which is already 1/50 of the draft, and the
audible core (FM pair, drive, filter) is over half of it. Reads from the
voice's memory cost about 20 cycles each, which is why table
interpolation (+9k) and per-frame wet taps (+22k) do not fit.

Clean-by-default is therefore a switch, not the shipped build:

| bit | switch | what it keeps rough | cycles it saves |
| --- | --- | --- | --- |
| 1 | `NEAR` | oscillators read the 512-point table without interpolation | 9k |
| 2 | `HOLD` | phase distortion, second carrier, sub at half rate, noise at quarter | none measured |
| 4 | `DRIVE` | the drive's tanh table read without interpolation | 2k alone, but 13 measured dearer than 9 |
| 8 | `WET` | layers and echo read every 32nd frame, ramped between (aliased) | 22k |
| 16 | `HOT` | output 6 dB hotter into a hard clip | 3k |

Build with `-DSIRENA_CRUNCH=N` (the sum). Hold on to these for a
crunchier sound; to get the clean sound inside the budget, the delay
line and the tables have to move to faster memory (not tried).

The stock LFO ships engaged in the preset JSONs (destination word 1024,
the engine's first knob, open); engagement is verified at the
JSON/loader level — emulator captures select voices by knob and do not
load preset JSONs, so it was not audibly exercised there. Resonance is
preset-defined and rises slightly as the aperture closes, voice having
taken the shift+blue slot.
73,728 bytes of working memory a voice (self-layers and echo share one
delay line), cleared by its reset on the display thread. It changes no
place of the firmware and needs the base.

`gen_sirena.py` makes the tables, the factory voices, the preset JSONs
and the solids; the card comes from `tools/pack_build.py card`. Build
with:

```bash
python3 -I tools/pack_build.py build3 --recipe examples/sirena/recipe.json \
    --profile profiles/op1f-1.7.3.json --out sirena.pack
```

## Revision notes (fixes)

- `sirena_publish` copied 40 bytes of a 39-byte voice: it wrote one byte
  into the neighbouring buffer (the live voice's `ratio`) and read one
  past its source. Now a byte copy; `static_assert` on the size.
- The FM bend overflowed `int` at high tear and index (a glitch burst).
  The scale is now applied so the product stays under 2^31.
- Pitch: wow, vibrato and drift were quantized (about 40 cents at 27 Hz)
  and linear (about 50 cents off at the extremes). Now a 2^(c/1200)
  table, worst error 0.04 cent (`make -C test pitch`).
- The tables are word aligned (the voice's copy loads them as words).
- The drive table was scaled for 511 steps and indexed as 512.
- The DC blocker had a 55 Hz corner (it ate bass notes) and a dead zone;
  it is now a 14 Hz leaky mean on the dry sound, and the right channel no
  longer borrows the left's correction.
- The default output no longer clips (it was about 13% of samples across
  the test scenarios; now under 0.001%): the hot `>>14` is gone for a
  soft knee above three quarters of full scale.
- The attack's smoothstep used 765 for 768; sustain 99 exceeded full scale.
- `render` copies the voice definition once a block (the page may publish
  mid-block); `fold` and `tame` are reserved and unused.
- Sample rate: the unit renders at 88,200 Hz. The cutoff, envelope and
  lfo tables were voiced by ear against 44,100 in `gen_sirena.py`, so the
  real cutoff is half the number written, envelopes twice as short and
  lfos half as fast. They are kept as voiced.

## Tests

`make -C test check` (host render hashes; `goldens.txt`, with peak, clip
count and rms per scenario), `make -C test pitch`, `tools/bfin_probe.sh`
(static Blackfin cost). The cycle table above comes from the emulator.
