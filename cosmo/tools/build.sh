#!/bin/sh
# Builds cosmo.pack with open-field's tools. The recipe names its sources as examples/cosmo/..., so this puts a
# temporary link of that name into the open-field checkout for the length of the build and takes it away after.
# Usage: OPEN_FIELD=/path/to/open-field tools/build.sh [out.pack]
#   Writes cosmo_card.s first (generated from recipe.json), then the pack. The pack file must not exist.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
of=${OPEN_FIELD:-$(cd "$(dirname "$0")/../../.." && pwd)/open-field}
out=${1:-$here/cosmo.pack}
[ -e "$of/examples/cosmo" ] && { echo "$of/examples/cosmo exists: remove it first" >&2; exit 1; }
ln -s "$here" "$of/examples/cosmo"
trap 'rm -f "$of/examples/cosmo"' EXIT
cd "$of"
export PATH="$of/open-xy/local/toolchain/bin:$PATH"
card="$here/cosmo_card.s"
rm -f "$card"
python3 -I tools/pack_build.py card --recipe examples/cosmo/recipe.json --out "$card"
rm -f "$here/cosmo_pictures.s"
python3 -I tools/pack_build.py pictures --recipe examples/cosmo/recipe.json --out "$here/cosmo_pictures.s"
python3 -I tools/pack_build.py build3 --recipe examples/cosmo/recipe.json --profile profiles/op1f-1.7.3.json --out "$out"
