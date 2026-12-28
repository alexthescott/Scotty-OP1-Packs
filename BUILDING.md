# Building the packs

If you only want to play them, the [README](README.md) and each pack's manual are all you need.

## With build.py

`build.py` builds `tympan`, `middle-finger` and `sirena`, and holds each result to `built.json` and to the `.pack` at the top of this repository. The layout follows [open-field-packs](https://github.com/LaP0573/open-field-packs).

You need Python 3, git, and a checkout of open-field beside this repository, with the Blackfin toolchain in its `open-xy/` folder. From the folder that holds this repository:

```bash
git clone https://github.com/LaP0573/open-field open-field
git clone https://github.com/etcetc000/open-xy open-field/open-xy
git -C open-field/open-xy checkout f10f6bdc397b2766bb02ee68041687fcc478bdd1
python3 open-field/open-xy/sdk.py toolchain fetch
```

Then, in this repository:

```bash
python3 -I build.py
```

It says `the same` for each pack that comes out byte for byte as kept, and answers 0 when all do. Results and the log go to `out/`, which must be empty before each run.

| Option | What |
| --- | --- |
| `--only tympan` | builds one pack |
| `--open-field <path>` | names another checkout. `OPEN_FIELD` in the environment does the same |
| `--out <folder>` | builds somewhere else than `out/` |

The tools, linker scripts, header and profile come from the commit `open-field.json` names, whatever your checkout stands at.

### Which computer

The toolchain is offered for Windows and for Macs with Apple silicon. The hashes in `built.json` were reproduced with the Windows compiler. open-xy says its Mac compiler can order some instructions differently, so a Mac build can be valid and still say `DIFFERS`.

On Linux, the Windows compiler runs under Wine, which is how the hashes were last checked (Ubuntu 24.04, 64-bit Wine 9.0). `toolchain fetch` has no Linux download, so:

1. Unpack `open-xy-toolchain-windows-x86_64.zip` from [open-xy's toolchain-1 release](https://github.com/etcetc000/open-xy/releases/tag/toolchain-1) into `open-xy/local/toolchain-win`. Its SHA-256 is in `open-xy/profiles/toolchains.json`.
2. In `open-xy/local/toolchain/bin`, make an executable script for each of `bfin-elf-as`, `bfin-elf-g++`, `bfin-elf-ld`, `bfin-elf-objcopy` and `bfin-elf-objdump`, with the full path to the tool of that name:

```sh
#!/bin/sh
exec env -i PATH=/usr/bin:/bin HOME=/tmp WINEPREFIX=/tmp/op1-wine WINEDEBUG=-all \
  /usr/lib/wine/wine64 /full/path/to/open-xy/local/toolchain-win/bin/bfin-elf-as.exe "$@"
```

## Changing a pack

1. Change the source and raise `version` in the pack's `recipe.json`.
2. `python3 -I build.py --make` writes the generated `*_card.s` and `*_pictures.s` again.
3. `python3 -I build.py --update` writes the new `.pack` and `built.json`. It refuses a changed pack whose version did not grow.
4. Put the new version, size and hashes into the pack's notes, and say what was tried on a unit.

## Host tests

These need only a C++ compiler and make:

```bash
make -C middle-finger/source/test check
make -C cosmo/test check
make -C cz/test check
make -C sirena/test check
```

`tympan` has no host test. The `.py` files in `tympan/source/` are the scripts some of its tables were worked out with. They read folders that are not in this repository, and the build does not use them.

## cosmo and cz

`build.py` leaves these two out, because their sources do not give the `.pack` files at the top (checked 2026-12-28):

- `cosmo.pack` holds 15 sounds and is 32,797 bytes. The sources here have 20 sounds and give 35,009 bytes, under the same version 1.
- `cz.pack` has the same size and version as a build of its sources, but not the same bytes. The reason is not known.

`cosmo/tools/build.sh` builds cosmo alone. To add either to `build.py`, raise its version, name it in `open-field.json`, and run `--make` and `--update`.

## The install page's catalog

[`catalog/`](catalog) holds the entries for open-field's [pack catalog](https://github.com/LaP0573/open-field/blob/main/docs/catalog.md), ready but not sent.

**Not listed yet (2026-12-28).** The catalog asks for a test on hardware first, and `tympan` 17 and `middle finger` 12 have not had one. They were checked on base 76 and the install page gives base 88, so they need a run there too. The on-unit manuals need base 85 or newer. When both have passed, copy the two files into `catalog/packs/` of a fork of open-field and open a pull request there.

The entries follow this repository's `main`: once listed, a new `.pack` merged there reaches owners by itself.
