import pathlib
C=pathlib.Path.home()/"workspace/op1f-packs/tympan-v14.3-perf/code"
s=(pathlib.Path.home()/"workspace/op1f-packs/tympan-v14.3-auditfix/source/tympan_page.cpp").read_text()
def rep(a,b):
 global s; assert s.count(a)==1,a[:80]; s=s.replace(a,b)
rep('enum { COUNTS_PER_UNIT = 171 };      // 1024 counts/detent, ~6 units a detent (stock feel, bump README); FEEL CALL',
'''enum { COUNTS_PER_DETENT = 1024 };    // 1024 counts a detent, ONE lattice step (2 units) a detent
// v14.4 detents (Alex): two units a detent, on a lattice anchored at
// the kit's own anchor, so every state a knob can reach can be reached
// again and "normal" is always a turn away without reloading the kit.
// The lattice is {0, 100} plus every anchor +/- 2n inside 0..100 --
// it depends only on the anchor's parity, so it is STATELESS: derived
// from (kit anchor, stored value) at each turn, nothing to drift, and
// a saved/reloaded value, a kit change, the vintage lock (which clamps
// travel in the DSP, never the stored value) or an LFO (op1f_more_get
// is the unmodulated stored value; modulation never writes it) cannot
// shift it. Rails are lattice points, not clamps: anchor 37 runs
// ... 5, 3, 1, 0 and one detent back is 1, then 3, 5 ... 37 exactly;
// at the top 97, 99, 100, back 99. An even anchor already contains
// 0 and 100. Detents banged past a rail are discarded (no windup), so
// the first reverse detent always moves. An off-lattice stored value
// (a v14.3 tweak, a browser preset) snaps to the next lattice point
// in the direction of travel -- that one arbitrary value is the only
// state not re-reachable, and the anchor is reachable from it at once.
// Full 0..100 sweep is 50 detents (51 with the 1-unit rail steps
// on an odd anchor: 52 states). Kit navigation is unchanged
// (3 detents a kit, shift+blue; click-blue engines).
// LATTICE-BEGIN (extracted verbatim by the exhaustive host proof)
static int lattice_move(int cur, int anchor, int detents, int* clamped) {
    int p = anchor & 1, v = cur < 0 ? 0 : cur > 100 ? 100 : cur;
    *clamped = 0;
    while (detents > 0) {
        if (v >= 100) { *clamped = 1; break; }
        ++v; if (v < 100 && (v & 1) != p) ++v;   // next lattice point
        --detents;
    }
    while (detents < 0) {
        if (v <= 0) { *clamped = 1; break; }
        --v; if (v > 0 && (v & 1) != p) --v;
        ++detents;
    }
    return v;
}
// LATTICE-END
static int anchor_of(int kit, int param) {
    const TympanKit& k = TYMPAN_FACTORY[kit];
    int space = (int)k.echo_amt + ((int)k.room >> 1); if (space > 100) space = 100;
    const int a[P_COUNT] = {k.trans0, k.decay0, k.body0, k.age0, kit, k.metal_amt, space, 24};
    return a[param];   // exactly navigate()'s anchors, human 24 included
}''')
rep('''        int total = turn_rem[e][sh] + c;
        int delta = sdiv(total, COUNTS_PER_UNIT);
        turn_rem[e][sh] = total - delta * COUNTS_PER_UNIT;
        if (!delta) continue;
        int param = e + (sh ? 4 : 0), cur = 0;
        if (op1f_more_get(&op1f_card_tympan, ASK, place_of(slot), param, &cur) != 0) continue;
        int want = clampi(cur + delta, 0, 100);
        if (want != cur + delta) turn_rem[e][sh] = 0;   // no windup into a rail
        if (want != cur) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), param, want);''',
'''        int total = turn_rem[e][sh] + c;
        int delta = sdiv(total, COUNTS_PER_DETENT);   // detents, not units
        turn_rem[e][sh] = total - delta * COUNTS_PER_DETENT;
        if (!delta) continue;
        int param = e + (sh ? 4 : 0), cur = 0, clamped = 0;
        if (op1f_more_get(&op1f_card_tympan, ASK, place_of(slot), param, &cur) != 0) continue;
        int want = lattice_move(cur, anchor_of((int)edit_base[slot], param), delta, &clamped);
        if (clamped) turn_rem[e][sh] = 0;   // no windup into a rail: first reverse detent moves
        if (want != cur) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), param, want);''')
(C/"variants/tympan_page_lattice.cpp").write_text(s); print("lattice page ok")
