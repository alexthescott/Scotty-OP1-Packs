# Scotty's OP-1 packs

My packs for [open-field](https://github.com/LaP0573/open-field), for an OP-1 Field on OS 1.7.3. The layout follows [open-field-packs](https://github.com/LaP0573/open-field-packs): the finished `.pack` files sit at the top, and each pack has a folder with its manual and sources.

> [!WARNING]
> **At your own risk.** open-field changes your unit's firmware. That can leave a unit unable to start ("bricked"), and it voids the warranty.

> [!NOTE]
> **Unofficial.** Not made, endorsed or supported by Teenage Engineering, and not affiliated with them.

> [!IMPORTANT]
> **None of the `.pack` files here has a recorded run on a real OP-1 Field.** Earlier versions of some have: [What is tested](#what-is-tested) says which. Do not take Teenage Engineering's OS 1.7.6.

<div align="center">
<table>
  <tr>
    <td align="center" width="33%">
      <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-cosmo-dark.svg"><img src="readme/pack-cosmo-light.svg" alt="" width="150"></picture><br>
      <b>cosmo</b><br>
      <sub>A phase distortion synth engine, with 20 sounds.</sub><br>
      <a href="cosmo/README.md">manual</a>
    </td>
    <td align="center" width="33%">
      <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-sirena-dark.svg"><img src="readme/pack-sirena-light.svg" alt="" width="150"></picture><br>
      <b>sirena</b><br>
      <sub>A synth engine that blends FM, feedback and phase distortion.</sub><br>
      <a href="sirena/README.md">manual</a>
    </td>
    <td align="center" width="33%">
      <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-cz-dark.svg"><img src="readme/pack-cz-light.svg" alt="" width="150"></picture><br>
      <b>cz</b><br>
      <sub>A Casio CZ-5000-style phase distortion synth, with 17 sounds.</sub><br>
      <a href="cz/README.md">manual</a>
    </td>
  </tr>
  <tr>
    <td align="center" width="33%">
      <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-tympan-dark.svg"><img src="readme/pack-tympan-light.svg" alt="" width="150"></picture><br>
      <b>tympan</b><br>
      <sub>A drum engine in five rhythm-box lineages, with 30 kits.</sub><br>
      <a href="tympan/manual.md">manual</a>
    </td>
    <td align="center" width="33%">
      <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-middle-finger-dark.svg"><img src="readme/pack-middle-finger-light.svg" alt="" width="150"></picture><br>
      <b>middle finger</b><br>
      <sub>24 held pattern keys in the stock FINGER sequencer.</sub><br>
      <a href="middle-finger/manual.md">manual</a>
    </td>
    <td align="center" width="33%">
      <picture><source media="(prefers-color-scheme: dark)" srcset="readme/pack-peace-dark.svg"><img src="readme/pack-peace-light.svg" alt="" width="150"></picture><br>
      <b>peace</b><br>
      <sub>A modal resonator with the strike removed, with 8 sounds.</sub><br>
      <a href="peace/manual.md">manual</a>
    </td>
  </tr>
</table>
</div>

`cosmo` and `cz` are close relatives: `cosmo` is the reworked successor of `cz`, with different sounds and pages. Both stay here.

## What is tested

| Pack | This file | On a real unit | Elsewhere |
| --- | --- | --- | --- |
| `tympan` | version 17 (v16.1) | not yet. v14.1 and v15.1 ran on one, and the sound code has not changed since v15.1 | emulator, base 76 ([PROOF](tympan/PROOF.md)) |
| `middle-finger` | version 12 (v6.5) | not yet. v6.2 ran on one, before the keyboard highlight and the help key check | emulator, base 76, and a host test ([PROOF](middle-finger/PROOF.md)) |
| `cosmo` | version 2 | not yet. An earlier build ran on one, but which one and the results are not recorded | emulator, base 49, an earlier build. Host renders of this version ([README](cosmo/README.md)) |
| `cz` | version 3 | it ran on one, but which build and the results are not recorded | emulator, earlier drafts, and host renders ([README](cz/README.md)) |
| `sirena` | version 3 | no run recorded | emulator and host renders ([README](sirena/README.md)) |
| `peace` | version 14 | not yet | host tests of this version. Versions 11 and 12 in the emulator, base 76 ([PROOF](peace/PROOF.md)) |

The install page gives open-field base 88. No pack here has a recorded test on a base newer than 76, so try them there with a backup.

## Installing

First install of `tympan` with `middle-finger`? Read [docs/INSTALL-FIRST.md](docs/INSTALL-FIRST.md): it covers the two restarts, the hardware checklist, and what each pack has and hasn't proven.

Each pack needs open-field's `base.pack`. Either use [open-field's install page](https://lap0573.github.io/open-field/) with a local pack, or put the `.pack` file in the `packs` folder in disk mode, leave disk mode and restart. Delete the file the same way to remove it.

> [!IMPORTANT]
> **A pack is a program that can read and write the files on your unit.** If one acts up, hold the help key (the speech bubble) while you switch on: the unit starts without any packs, that one time.

> [!WARNING]
> **Middle Finger and seqbank are not supported together.** Both want the help key on FINGER. Middle Finger gets it, and seqbank's Finger banks are unreachable. If you want those banks, do not install both.

## Folders

| Path | What |
| --- | --- |
| `cosmo/`, `sirena/`, `cz/` | Sources, `recipe.json`, the generator for the sounds (`gen_*.py`), the sounds as `.json`, a host test in `test/`, and `tools/` |
| `tympan/` | `manual.md`, `INSTALL.md`, `PROOF.md`, the kits as `.aif` files (`tympan-kits-manual.zip`), and `source/` |
| `middle-finger/` | `manual.md`, `README.md`, `PROOF.md`, and `source/` |
| `peace/` | `manual.md`, `README.md`, `PROOF.md`, `source/`, a host test in `test/`, and `tools/` |
| `catalog/` | Entries for open-field's install page, not sent yet |

## Building

`python3 -I build.py` builds `cosmo`, `tympan`, `middle-finger`, `sirena` and `peace` with open-field's tools and holds them, byte for byte, to the files here. [BUILDING.md](BUILDING.md) says what it needs, how to change a pack, how to run the host tests, and why `cz` is not in it yet.

Firmware never goes into this repository, in any form.

## Licence

[MIT](LICENSE), for all of it alike: the `.pack` files, the sources, the sounds and kits, and the manuals.

One exception. The small keyboard pictures in [`middle-finger/source/mf_stock_keys.h`](middle-finger/source/mf_stock_keys.h), which are also inside `middle-finger.pack`, copy the look of the OP-1 Field's own screen pixel for pixel. They are Teenage Engineering's design, and this licence gives no rights to them.
