#!/bin/sh
# Static cost probe for the Blackfin build. Compiles cosmo.cpp and cosmo_page.cpp with the
# pack's own flags (open-field tools/module_build.py) and reports:
#   - libgcc/libc helper calls (divide, modulo, 64-bit, memcpy): there must be none
#   - for each audio-thread function: instruction count, hardware loops (LSETUP),
#     stack-frame size (LINK) and stack loads/stores, the usual sign of register spills.
#     The sample loops are functions of their own (noinline) so that these counts are theirs.
# This is a before/after metric, not a cycle count: cycles come from the emulator's
# and the unit's "engine: 'cosmo' this period" log lines.
# Usage: OPEN_FIELD=/path/to/open-field tools/bfin_probe.sh [outdir]
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
of=${OPEN_FIELD:-$(cd "$(dirname "$0")/../../.." && pwd)/open-field}
out=${1:-$here/test/build}
mkdir -p "$out"
PATH=$of/open-xy/local/toolchain/bin:$PATH
flags="-mcpu=bf707 -O2 -std=gnu++11 -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics
 -fno-use-cxa-atexit -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-common
 -fno-tree-loop-distribute-patterns -fomit-frame-pointer -nostdinc++ -Wall -Werror -Wno-unused-variable"

for src in cosmo cosmo_page; do
    bfin-elf-g++ $flags -I"$of/module" -S "$here/$src.cpp" -o "$out/$src.s"
    bfin-elf-as "$out/$src.s" -o "$out/$src.o"
    helpers=$(bfin-elf-objdump -t "$out/$src.o" | grep '\*UND\*' | awk '{print $NF}' \
              | grep -E '^_*(u?(div|mod)[sd]i3|mul[sd]i3|ashldi3|lshrdi3|memcpy|memset|memmove)$' || true)
    if [ -n "$helpers" ]; then echo "$src: HELPERS CALLED: $helpers"; else echo "$src: no libgcc/libc helpers"; fi
done

# Per-function report for every function in cosmo.s whose name starts with one of these.
awk -v want="cosmo_render run_wave render_line mix_lines chorus_out prep_wave render_kind settle_block" '
    BEGIN { nw = split(want, w, " ") }
    /^[A-Za-z_][A-Za-z0-9_.]*:$/ {
        name = substr($0, 1, length($0) - 1); on = 0
        for (i = 1; i <= nw; i++) if (index(name, w[i]) > 0) on = 1
        if (on) { order[++cnt] = name }
        next
    }
    on && /^\t\.size/ { on = 0 }
    on && /^\t[^.]/ { n[name]++ }
    on && /LSETUP/ { loops[name]++ }
    on && /LINK [0-9]+/ { match($0, /LINK [0-9]+/); link[name] = substr($0, RSTART + 5, RLENGTH - 5) }
    on && /\[(SP|FP|sp|fp) *[+-] *[0-9]+\]/ { stack[name]++ }
    END {
        for (i = 1; i <= cnt; i++) { f = order[i]
            printf "%-40s %5d insns  %2d hw loops  frame %4d  %4d stack ld/st\n", f, n[f], loops[f], link[f] + 0, stack[f] }
    }
' "$out/cosmo.s"
