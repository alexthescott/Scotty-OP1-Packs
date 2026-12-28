#!/bin/sh
# Builds peace.pack with open-field's tools. The recipe names its sources as
# examples/peace/..., so this puts a temporary link of that name into the
# open-field checkout for the length of the build and takes it away after.
# Usage: OPEN_FIELD=/path/to/open-field tools/build.sh [out.pack]
#   Runs the preset-bounds regression check first: an out-of-bounds preset
#   word fails the build. Writes peace_card.s and peace_pictures.s first
#   (generated from recipe.json), then the pack. The pack file must not exist.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
of=${OPEN_FIELD:-$(cd "$(dirname "$0")/../../.." && pwd)/open-field}
out=${1:-$here/peace.pack}
python3 -I "$here/source/check_presets.py"
[ -e "$of/examples/peace" ] && { echo "$of/examples/peace exists: remove it first" >&2; exit 1; }
ln -s "$here/source" "$of/examples/peace"
trap 'rm -f "$of/examples/peace"' EXIT
cd "$of"
export PATH="$of/open-xy/local/toolchain/bin:$PATH"
card="$here/source/peace_card.s"
rm -f "$card"
python3 -I tools/pack_build.py card --recipe examples/peace/recipe.json --out "$card"
rm -f "$here/source/peace_pictures.s"
python3 -I tools/pack_build.py pictures --recipe examples/peace/recipe.json --out "$here/source/peace_pictures.s"
python3 -I tools/pack_build.py build3 --recipe examples/peace/recipe.json --profile profiles/op1f-1.7.3.json --out "$out"
python3 -I tools/pack_build.py check --pack "$out"
