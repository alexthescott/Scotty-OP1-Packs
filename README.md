# Scotty's OP-1 packs

My packs for [open-field](https://github.com/LaP0573/open-field), for an OP-1 Field on OS 1.7.3. The layout follows [open-field-packs](https://github.com/LaP0573/open-field-packs): the finished `.pack` files sit at the top, and each pack has a folder with its manual and sources.

> [!WARNING]
> **At your own risk.** open-field changes your unit's firmware. That can leave a unit unable to start ("bricked"), and it voids the warranty.

> [!NOTE]
> **Unofficial.** Not made, endorsed or supported by Teenage Engineering, and not affiliated with them.

> [!IMPORTANT]
> **Treat every pack here as untested on a real OP-1 Field.** `cosmo`, `cz`, `tympan` and `middle-finger` say so in their notes; the checks so far are the op1emu emulator and host renders. Each pack's notes say what was and wasn't checked. Do not take Teenage Engineering's OS 1.7.6.

| | Pack | What it is | Manual |
| --- | --- | --- | --- |
| <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-cosmo-dark.svg"><img src="readme/pack-cosmo-light.svg" alt="" width="90"></picture> | [cosmo.pack](cosmo.pack) | A phase distortion synth engine. A cosine at a bent phase, eight waves, a detuned second line, chorus and vibrato. 20 sounds. | [cosmo/README.md](cosmo/README.md) |
|  | [sirena.pack](sirena.pack) | A synth engine that blends FM, feedback and phase distortion, with a generation-loss chain of drive, pump, pitch-shifted layers and echo. | [sirena/README.md](sirena/README.md) |
| <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-cz-dark.svg"><img src="readme/pack-cz-light.svg" alt="" width="90"></picture> | [cz.pack](cz.pack) | A Casio CZ-5000-style phase distortion synth engine, two lines per voice. 17 sounds, two fitted to a CZ-5000 recording. | [cz/README.md](cz/README.md) |
| <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-tympan-dark.svg"><img src="readme/pack-tympan-light.svg" alt="" width="90"></picture> | [tympan.pack](tympan.pack) | A drum engine in five rhythm-box lineages, with 30 kits that the pack writes itself on first run. | [tympan/INSTALL.md](tympan/INSTALL.md) |
| <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-middle-finger-dark.svg"><img src="readme/pack-middle-finger-light.svg" alt="" width="90"></picture> | [middle-finger.pack](middle-finger.pack) | 24 held pattern keys in the stock FINGER sequencer: black keys play patterns like white keys. | [middle-finger/README.md](middle-finger/README.md) |

`cosmo` and `cz` are close relatives: `cosmo` is the reworked successor of `cz`, with different sounds and pages. Both stay here.

## Installing

Each pack needs open-field's `base.pack`. Either use [open-field's install page](https://lap0573.github.io/open-field/) with a local pack, or put the `.pack` file in the `packs` folder in disk mode, leave disk mode and restart. Delete the file the same way to remove it.

> [!IMPORTANT]
> **A pack is a program that can read and write the files on your unit.** If one acts up, hold the help key (the speech bubble) while you switch on: the unit starts without any packs, that one time.

## Folders

| Path | What |
| --- | --- |
| `cosmo/`, `sirena/`, `cz/` | Sources, `recipe.json`, the generator for the sounds (`gen_*.py`), the sounds as `.json`, a host test in `test/`, and `tools/` |
| `tympan/` | `INSTALL.md`, `PROOF.md`, the kit manual, and `source/` |
| `middle-finger/` | `README.md`, `PROOF.md`, and `source/` |

## Building

The recipes name their sources as `examples/<pack>/...`, so a build runs inside an open-field checkout. `cosmo/tools/build.sh` shows how: it links the pack's folder into `open-field/examples/`, runs `tools/pack_build.py`, and removes the link. By default the scripts look for `open-field` beside this repository, or take `OPEN_FIELD=/path/to/open-field`.

The host tests (`make check` in a pack's `test/`) need only a C++ compiler. They write to `test/build/`, which git ignores.

Firmware never goes into this repository, in any form.
