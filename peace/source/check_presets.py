#!/usr/bin/env python3
"""Regression check: every bundled preset word within firmware bounds.

Bounds from open-field docs/level-9.md (adsr table, knobs, preset
size/name) plus LFO/fx word ranges measured on the stock LFO page
in the emulator (2026-12-26, peace v7 PROOF.md): value-LFO dest
word 1024..11264 (class = word/4096, FREE bit 2048), parameter
word 0..16383 (knob index = word/2048). Firmware rejects a preset
with any out-of-range adsr word (`invalid json patch`), which is
how v1-v6 shipped unloadable presets. Also holds each preset's knobs
to its voice's anchors in peace_presets.inc: a sound must open exactly
where it was voiced. Run by build.py, tools/build.sh and the host test;
any failure fails the build.
"""
import json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ["bell", "bowl", "glass", "hum", "chime", "vessel", "halo", "deep"]
# adsr: attack, decay, sustain, release (inverted), play mode,
# portamento, bend range, volume -- docs/level-9.md table.
ADSR_BOUNDS = [(64, 16320), (64, 16320), (0, 32767), (64, 16320),
               (2048, 14336), (64, 16448), (2048, 18432), (3276, 32767)]
PARAMS = [("bloom", 0, 100), ("material", 0, 100), ("geometry", 0, 100),
          ("couple", 0, 100), ("voice", 0, 7), ("decay", 0, 100),
          ("body", 0, 100), ("room", 0, 100)]
FX_TYPES = {"delay", "spring", "cwo", "nitro", "phone", "mother", "grid", "punch"}
LFO_TYPES = {"value", "tremolo", "random", "element", "midi", "velocity"}

def anchors():
    """The eight voices' knob values, in the knobs' order, from the generated voices."""
    with open(os.path.join(HERE, "peace_presets.inc")) as f:
        rows = re.findall(r"\}\}, \{([\d, ]+)\}, 0\}", f.read())
    rows = [[int(v) for v in row.split(",")] for row in rows]
    assert len(rows) == 8 and all(len(row) == 7 for row in rows)
    return [row[:4] + [i] + row[4:] for i, row in enumerate(rows)]

def check(name, doc, text, want):
    errs = []
    def req(cond, msg):
        if not cond: errs.append(msg)
    req(len(text.encode()) <= 2048, f"preset {len(text)} B > 2048")
    req(doc.get("name") == name and 1 <= len(name) <= 23, "name")
    req(doc.get("type") == "dsynth", "type != dsynth")
    req(doc.get("op1f_engine") == "peace", "op1f_engine != peace")
    req(doc.get("synth_version") == 3, "synth_version != 3")
    req(isinstance(doc.get("octave"), int) and -4 <= doc["octave"] <= 4, "octave")
    knobs = doc.get("knobs", [])
    req(len(knobs) == 8 and all(isinstance(k, int) and 0 <= k <= 32767 for k in knobs),
        f"knobs {knobs}")
    for i, (pname, lo, hi) in enumerate(PARAMS):
        if len(knobs) == 8:
            back = lo + round(knobs[i] * (hi - lo) / 32767)
            req(back == want[i], f"knob {pname} is {back}, its voice's anchor {want[i]}")
    adsr = doc.get("adsr", [])
    req(len(adsr) == 8, "adsr length")
    for i, (lo, hi) in enumerate(ADSR_BOUNDS):
        if len(adsr) == 8:
            req(isinstance(adsr[i], int) and lo <= adsr[i] <= hi,
                f"adsr[{i}]={adsr[i]} outside {lo}..{hi}")
    req(doc.get("fx_type") in FX_TYPES, f"fx_type {doc.get('fx_type')}")
    req(isinstance(doc.get("fx_active"), bool), "fx_active not bool")
    fx = doc.get("fx_params", [])
    req(len(fx) == 8 and all(isinstance(v, int) and 0 <= v <= 32767 for v in fx),
        f"fx_params {fx}")
    req(doc.get("lfo_type") in LFO_TYPES, f"lfo_type {doc.get('lfo_type')}")
    req(isinstance(doc.get("lfo_active"), bool), "lfo_active not bool")
    lfo = doc.get("lfo_params", [])
    req(len(lfo) == 8 and all(isinstance(v, int) and 0 <= v <= 32767 for v in lfo),
        f"lfo_params {lfo}")
    if doc.get("lfo_type") == "value" and len(lfo) == 8:
        req(0 <= lfo[0] <= 32767, f"lfo speed {lfo[0]}")
        req(0 <= lfo[1] <= 32767, f"lfo amount {lfo[1]}")
        req(1024 <= lfo[2] <= 11264, f"lfo dest word {lfo[2]} outside 1024..11264")
        req(0 <= lfo[3] <= 16383, f"lfo parameter word {lfo[3]} outside 0..16383")
    return errs

def main():
    all_errs = []
    seen, voices = set(), anchors()
    for voice, name in enumerate(NAMES):
        path = os.path.join(HERE, name + ".json")
        with open(path) as f: text = f.read()
        doc = json.loads(text)
        if doc.get("name") in seen: all_errs.append(f"{name}: duplicate name")
        seen.add(doc.get("name"))
        for e in check(name, doc, text, voices[voice]):
            all_errs.append(f"{name}: {e}")
    if all_errs:
        print("PRESET CHECK FAILED:")
        for e in all_errs: print(" ", e)
        return 1
    print(f"preset check ok: {len(NAMES)} presets, every word in bounds")
    return 0

if __name__ == "__main__":
    sys.exit(main())
