// tympan's page (see tympan.cpp for the sound): one picture carrying
// only the header -- brand and kit name in the firmware's own letters
// as cz and sirena set theirs -- and a membrane painted on the
// canvas: concentric rings, a drum head seen from above, abstract.
// No bars and no encoder dots. Corner word and value, in the
// firmware's own letters like the header, stay hidden at rest,
// reveal in the encoder's corner when it is turned, then fade
// away in steps; holding shift shows the shift halves in the
// corners (Alex, 2026-12-16, after the Gen Loss packs' corner
// treatment; SVG text, not pixelated, same day).
// The knobs deform the object:
//   transient (blue)  rim ticks lengthen, the centre spike sharpens
//   decay     (ochre) rings spread and trail ghosts behind the hit
//   body      (grey)  the membrane grows, the core fills
//   age       (red)   rings jitter and fracture, dust specks gather
// A hit pulses the rings outward and lights the struck key's place
// on the rim (24 places, the stock drum layout). Shift thickens the
// outline. Pressing a knob chokes; shift+press locks strict vintage and
// the outer ring turns red while locked. No deep pages.

#include "build_r6e_card.h"
#include "tympan.h"

extern "C" const Op1fCard op1f_card_tympan OP1F_NAMED("op1f_card_tympan");

enum { ASK = 0, FRAME_LEVEL_4 = 40, SAID_MOST = 16 };
static const char LOG_FILE[] = "op1f/tympan_page.cpp";

static const unsigned BLUE_R[4] = {
    OP1F_COLOUR(0x4c, 0x7d, 0xa8), OP1F_COLOUR(0x3c, 0x60, 0x87),
    OP1F_COLOUR(0x2b, 0x42, 0x61), OP1F_COLOUR(0x0e, 0x1c, 0x26) };
static const unsigned OCHRE_R[5] = {
    OP1F_COLOUR(0xad, 0x89, 0x59), OP1F_COLOUR(0x8a, 0x65, 0x3c),
    OP1F_COLOUR(0x5e, 0x55, 0x4b), OP1F_COLOUR(0x3f, 0x39, 0x33),
    OP1F_COLOUR(0x29, 0x22, 0x1d) };
static const unsigned GREY_R[5] = {
    OP1F_COLOUR(0xcd, 0xd0, 0xc2), OP1F_COLOUR(0xa2, 0xa4, 0xa6),
    OP1F_COLOUR(0x5b, 0x66, 0x70), OP1F_COLOUR(0x37, 0x3d, 0x42),
    OP1F_COLOUR(0x1e, 0x25, 0x2b) };
static const unsigned RED_R[4] = {
    OP1F_COLOUR(0xff, 0x37, 0x10), OP1F_COLOUR(0xe5, 0x28, 0x17),
    OP1F_COLOUR(0x9e, 0x17, 0x10), OP1F_COLOUR(0x33, 0x1c, 0x29) };

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static u32 udiv(u32 a, u32 b) {
    if (!b) return 0;
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= 1u << i; }
    }
    return q;
}
static int sdiv(int a, int b) {
    if (!b) return 0;
    u32 q = udiv((u32)(a < 0 ? -a : a), (u32)(b < 0 ? -b : b));
    return (a < 0) != (b < 0) ? -(int)q : (int)q;
}

#include "tympan_blob.inc"

// ---------------------------------------------------------------- input
static volatile u32 shown_slot = 8, shown_flags;
struct Click { u32 slot, axis; };
static Click clicks[16];
static volatile u32 clicks_next, clicks_read;
// v14 drum: a drum engine has NO knob values and no unit knob turns
// more values (docs/more-values.md), so this page owns every encoder
// turn while shown and the frame spends them via op1f_more_set.
// Unconsumed turns would edit the stock kit underneath -- never pass
// an encoder turn through. Keys are NOT consumed: they must trigger.
static volatile int turn_acc[4][2];  // [encoder][shift], input -> frame
static int turn_rem[4][2];
enum { COUNTS_PER_DETENT = 1024 };    // 1024 counts a detent, ONE lattice step (2 units) a detent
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
    const int a[P_COUNT] = {k.trans0, k.decay0, k.body0, k.age0, kit, k.metal_amt, tympan_drive_anchor(kit), 24};
    return a[param];   // exactly navigate()'s anchors, human 24 included
}
static int store_of(int param) { return param == P_SPACE ? P_DRIVE : param; }  // B: UI slot 6 = DRIVE, stored 9
static unsigned place_of(u32 slot) { return (unsigned)OP1F_PLACE_DRUM + slot; }
static int kit_turn_rem;            // sub-kit remainder (3 detents = 3072 counts a kit)
enum { KIT_DETENTS = 3 };

extern "C" void tympan_shown(unsigned where, unsigned how) OP1F_NAMED("tympan_shown");
extern "C" void tympan_shown(unsigned where, unsigned how) {
    u32 visible = (how & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) == (u32)OP1F_SHOWN_UP;
    u32 was = op1f_mask();
    u32 slot = where >= (u32)OP1F_PLACE_DRUM && where < (u32)OP1F_PLACE_DRUM + 8u
             ? where - (u32)OP1F_PLACE_DRUM : 99u;   // drum places 8..15
    if (slot != shown_slot || !visible) {
        clicks_read = clicks_next; kit_turn_rem = 0;
        // v15.1: sub-detent remainders too -- under a detent of one
        // slot's turn could complete a detent on another slot
        for (int e = 0; e < 4; ++e) turn_acc[e][0] = turn_acc[e][1] = turn_rem[e][0] = turn_rem[e][1] = 0;
    }
    shown_slot = slot;
    shown_flags = how;
    op1f_unmask(was);
}

extern "C" int tympan_input(const Op1fInput* e) OP1F_NAMED("tympan_input");
extern "C" int tympan_input(const Op1fInput* e) {
    if (!e || e->bytes < (u32)FRAME_LEVEL_4 || e->thread != (u32)OP1F_KEY_THREAD || !e->mine
        || shown_slot >= 8u || (shown_flags & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) != (u32)OP1F_SHOWN_UP) return 0;
    if (e->what == (u32)OP1F_TURN) {
        if (e->key >= 4u) return 0;
        u32 was = op1f_mask();
        volatile int* acc = &turn_acc[e->key][e->shift ? 1 : 0];
        *acc += e->turn;
        if (*acc > 400000) *acc = 400000;
        if (*acc < -400000) *acc = -400000;
        op1f_unmask(was);
        return 1;   // consumed: stock kit underneath is not edited
    }
    if (e->key < 54u || e->key > 57u) return 0;
    if (e->what == (u32)OP1F_UP) return 1;
    if (e->what != (u32)OP1F_DOWN && e->what != (u32)OP1F_DOWN_SHIFT) return 0;
    u32 was = op1f_mask();
    u32 at = clicks_next;
    if (at - clicks_read < 16u) {
        clicks[at & 15u].slot = shown_slot;
        clicks[at & 15u].axis = (e->key - 54u) + (e->what == (u32)OP1F_DOWN_SHIFT ? 8u : 0u);
        clicks_next = at + 1u;
    }
    op1f_unmask(was);
    return 1;
}

// ---------------------------------------------------------------- page state
static TympanKit edit_copy[8];
static u32 edit_base[8];
static u32 seen_kit[8];
static struct {
    u32 tried, stood, said, lines;
    int cache_kit;
} page;
static void* picture;

static void publish(u32 slot) { tympan_publish(slot, &edit_copy[slot]); }

static void say_page(u32 how, u32 where) {
    u32 up = how & (u32)OP1F_SHOWN_UP, off = how & (u32)OP1F_SHOWN_OFF;
    u32 said = up ? (up | off | ((where & 7u) << 4)) : 0u;
    if (said == page.said) return;
    page.said = said;
    if (++page.lines > (u32)SAID_MOST) return;
    if (up) op1f_log(3, LOG_FILE, 1, "tympan: its page is on the screen for drum %u, switched %s", (where & 7u) + 1u, off ? "off" : "on");
    else op1f_log(3, LOG_FILE, 2, "tympan: its page is no longer on the screen");
}

// ---- v13 navigation. The saved kit word stays ABSOLUTE 0..29
// (v12 sounds and preset JSONs identical in meaning); navigation
// is UI only and rewrites that word with op1f_param_set, so
// saved = heard always. Bands are chronological sixes (generator
// asserts); engine for DSP/display still comes from kit.spare.
static void set_kit(u32 slot, int kit) {
    kit = clampi(kit, 0, 29);
    u8 lock = (u8)(edit_copy[slot].flags & TYMPAN_LOCK);  // lock is a mode, not a kit property: it survives navigation (v12 kit turns cleared it)
    seen_kit[slot] = (u32)kit;
    edit_base[slot] = (u32)kit;
    tympan_kit_copy(edit_copy[slot], TYMPAN_FACTORY[kit]);
    edit_copy[slot].flags = (u8)(edit_copy[slot].flags | lock);
    publish(slot);
}
static int band_of(int kit) { int b = 0; while (kit >= 6) { kit -= 6; ++b; } return b; }
static void navigate(u32 slot, int target) {
    // v14: internal kits ARE the presets (no browser presets for drum
    // engines at any base <=82). Any navigation -- shift+turn kit or
    // click-blue engine -- loads the target kit's anchor macros, the
    // exact values its v13 preset JSON carried (trans0/decay0/body0/
    // age0/metal_amt, space = echo_amt + room/2, human 24; generator
    // formula). Live tweaks are therefore LOST on navigation, as when
    // loading a preset; save the drum sound first to keep them.
    // TASTE CALL, flagged: a tweak-preserving kit turn is one flag here.
    // Vintage lock is a mode and survives. External loads (saved
    // sound) never come through here, so saved macros are untouched.
    target = clampi(target, 0, 29);
    if (target == (int)edit_base[slot]) return;
    if (op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), P_KIT, target) != 0) return;
    const TympanKit& k = TYMPAN_FACTORY[target];
    int space = (int)k.echo_amt + ((int)k.room >> 1); if (space > 100) space = 100;
    const int anchors[P_COUNT] = {k.trans0, k.decay0, k.body0, k.age0, target, k.metal_amt, tympan_drive_anchor(target), 24};
    for (int i = 0; i < P_COUNT; ++i)
        if (i != P_KIT) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), store_of(i), anchors[i]);
    op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), P_SPACE, space);  // dead slot kept coherent for v14.4
    for (int e = 0; e < 4; ++e) turn_rem[e][0] = turn_rem[e][1] = 0;
    set_kit(slot, target);   // synchronous display, as v13 (blob/theme)
}
static void apply_click(u32 slot, u32 axis_word) {
    u32 knob = axis_word & 7u;
    if (knob == 0u) {                              // blue = where am I
        int kit = (int)edit_base[slot], band = band_of(kit), pos = kit - band * 6;
        band += (axis_word & 8u) ? 4 : 1;          // click next, shift+click previous
        if (band >= 5) band -= 5;                  // wraps; kit position preserved
        kit_turn_rem = 0;
        navigate(slot, band * 6 + pos);
    } else if (axis_word & 8u) {                   // shift+press E2-E4: vintage lock, SAVED (v14)
        int on = (edit_copy[slot].flags & TYMPAN_LOCK) ? 0 : 1;
        if (op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), P_LOCK, on) == 0) {
            edit_copy[slot].flags = (u8)((edit_copy[slot].flags & ~TYMPAN_LOCK) | (on ? TYMPAN_LOCK : 0));
            publish(slot);
        }
    } else {
        tympan_choke(slot);                        // press E2-E4: choke THIS slot (v14.3; was global)
    }
}
static int take_turn(int e, int sh) {
    u32 was = op1f_mask(); int c = turn_acc[e][sh]; turn_acc[e][sh] = 0; op1f_unmask(was);
    return c;
}
static void spend_turns(u32 slot) {
    // shift+blue: kits within the engine, 3 detents/kit, clamped (v13)
    int counts = take_turn(0, 1);
    if (counts) {
        int total = kit_turn_rem + counts, unit = KIT_DETENTS * 1024;
        int delta = sdiv(total, unit);
        kit_turn_rem = total - delta * unit;
        if (delta) {
            int kit = (int)edit_base[slot], band = band_of(kit);
            int target = clampi(kit + delta, band * 6, band * 6 + 5);
            if (target != kit + delta) kit_turn_rem = 0;
            navigate(slot, target);
        }
    }
    for (int e = 0; e < 4; ++e) for (int sh = 0; sh < 2; ++sh) {
        if (e == 0 && sh) continue;              // kit, above
        int c = take_turn(e, sh);
        if (!c) continue;
        int total = turn_rem[e][sh] + c;
        int delta = sdiv(total, COUNTS_PER_DETENT);   // detents, not units
        turn_rem[e][sh] = total - delta * COUNTS_PER_DETENT;
        if (!delta) continue;
        int param = e + (sh ? 4 : 0), cur = 0, clamped = 0;
        if (op1f_more_get(&op1f_card_tympan, ASK, place_of(slot), store_of(param), &cur) != 0) continue;
        int want = lattice_move(cur, anchor_of((int)edit_base[slot], param), delta, &clamped);
        if (clamped) turn_rem[e][sh] = 0;   // no windup into a rail: first reverse detent moves
        if (want != cur) op1f_more_set(&op1f_card_tympan, ASK, place_of(slot), store_of(param), want);
    }
}

// ---------------------------------------------------------------- painting
static const Op1fFrame* fr;
static int pv[P_COUNT];
static u32 fslot;
// The centre object is the dithered noise blob in tympan_blob.inc:
// still at idle (cached mask, blitted only), moved through its
// time axis by hits, re-formed in place by knob changes. Bounded
// to x 136..343, y 46..197, so it cannot cover the header rule
// (y 34) or the corner readouts (x 14 / 466).
static unsigned char blob_mask[2][BLOB_W * BLOB_H];
static struct {
    int built, time, target, impulse, front, slice, build_time, dirty_params;
    BlobParams snap;
    u32 seen_hits, rng;
    int last[8]; int last_engine;
    u32 version; u32 painted_ver[2]; unsigned painted_ink[2]; int painted_ok[2];
} blob;
// how hard each key shoves time: kick and crash far, hats a nudge
static const unsigned char BLOB_WEIGHT[24] = {
    100,45,75,40,55,60,35,25, 22,35,45,50,60,55,60,95, 70,45,60,40,45,65,40,65 };

static void paint_scene() {
    const TympanKit& kit = edit_copy[fslot];
    int v[8];
    for (u32 i = 0; i < 8u; ++i) {   // unmodulated: the preset LFO must not churn the blob at idle
        int x = pv[i];
        if (op1f_more_get(&op1f_card_tympan, ASK, place_of(fslot), store_of((int)i), &x) != 0) x = pv[i];
        v[i] = clampi(x, 0, i == P_KIT ? 29 : 100);
    }
    if (!blob.built) blob.dirty_params = 1;
    for (int i = 0; i < 8; ++i) if (v[i] != blob.last[i]) { blob.last[i] = v[i]; blob.dirty_params = 1; }
    if ((int)kit.spare != blob.last_engine) { blob.last_engine = kit.spare; blob.dirty_params = 1; }  // belt and braces with synchronous set_kit
    if (tympan_hit_stamp != blob.seen_hits) {
        u32 hits = tympan_hit_stamp - blob.seen_hits;
        blob.seen_hits = tympan_hit_stamp;
        if (hits > 6u) hits = 6u;
        int w = BLOB_WEIGHT[tympan_hit_type < 24u ? tympan_hit_type : 0u];
        blob.rng = blob.rng * 1664525u + 1013904223u;
        int jitter = (((int)(blob.rng >> 24) - 128) * v[P_HUMAN]) >> 6;
        int step = (w * (3 + (v[P_DECAY] >> 3)) + jitter + ((int)tympan_hit_vel - 100) * 2) * (int)hits;
        if (step < 40) step = 40;
        blob.target += step;
        blob.impulse += (w >> 1) + (v[P_TRANSIENT] >> 1);
        if (blob.impulse > 170) blob.impulse = 170;
    }
    // Sliced builder: half the mask a frame into the back buffer,
    // swapped when whole (8 px noise grid, incremental pixel walk;
    // measured strict timing fit=2, dense worst case: slice ~1.06M
    // cycles avg / 1.21M max of a 6.83M frame, 0 dropped frames.
    // Full-frame builds still dropped 2 frames entering the dense
    // period, so half-slices keep the margin). Motion steps about
    // 29 a second while settling, exactly still at idle. Easing and
    // impulse decay are scaled to this rate: same settle, more steps.
    // Hit time only ever grows, so renormalise it between builds
    // long before time * 8 (the top octave) or the target itself
    // can approach int range: 1<<24 is tens of thousands of hits,
    // the cached mask does not change, and the next hit or knob
    // build simply starts from a different place in the noise --
    // one larger step in a blob that is moving anyway, instead of
    // the overflow static a long session used to walk into.
    if (blob.slice == 0 && blob.time >= (1 << 24)) {
        blob.time -= 1 << 24; blob.target -= 1 << 24; blob.build_time -= 1 << 24;
    }
    if (blob.slice == 0 && (blob.dirty_params || blob.time != blob.target || blob.impulse > 0)) {
        blob.snap.trans = v[P_TRANSIENT]; blob.snap.decay = v[P_DECAY];
        blob.snap.body = v[P_BODY]; blob.snap.age = v[P_AGE];
        blob.snap.kit = v[P_KIT]; blob.snap.metal = v[P_METAL];
        blob.snap.space = v[P_SPACE]; blob.snap.impulse = blob.impulse; blob.snap.engine = kit.spare;
        int d = blob.target - blob.time;
        blob.build_time = (d < 24 && d > -24) ? blob.target : blob.time + ((d * 75) >> 8);
        blob.dirty_params = 0;
        blob.slice = 1;
    }
    if (blob.slice > 0) {
        int y0 = (blob.slice - 1) * (BLOB_H / 2);
        blob_build(blob.snap, blob.build_time, blob_mask[blob.front ^ 1], y0, y0 + BLOB_H / 2);
        if (++blob.slice > 2) {
            blob.slice = 0; blob.front ^= 1; blob.built = 1; blob.version += 1u;
            blob.time = blob.build_time;
            blob.impulse = blob.impulse > 24 ? (blob.impulse * 215) >> 8 : 0;
        }
    }
    // Both engines on the same pure black (Alex, 2026-12-17); the ink
    // carries the engine -- pale 78, ochre Ace -- and the vintage lock
    // is the same red on either, one state, one colour.
    // engine from the kit's spare id, never kit parity (v9 bug,
    // fatal under chronological bands). Inks are stock Field SVG
    // colours, checked against unit/display: 78 pale, Ace ochre,
    // Minipops vermilion #F76B39, coil/brush dusty blue #4C7DA8,
    // RC-ladder green #3E8F79 (nearest stock to the proposed sage;
    // no sage exists in the ramps). Lock red is one colour.
    static const unsigned INK[5] = { OP1F_COLOUR(0xcd,0xd0,0xc2), OP1F_COLOUR(0xad,0x89,0x59),
        OP1F_COLOUR(0xf7,0x6b,0x39), OP1F_COLOUR(0x4c,0x7d,0xa8), OP1F_COLOUR(0x3e,0x8f,0x79) };
    unsigned ink = (kit.flags & TYMPAN_LOCK) ? RED_R[1] : INK[kit.spare < 5 ? kit.spare : 0];
    {   // base-33 held picture: SVG not redrawn; blob bbox is pure black
        // ground only (header y<=39, corners at x14/466, blob x136..343
        // y46..197), so erasing it black and repainting the mask is the
        // identical picture. Unchanged front in this buffer: no paint.
        unsigned pic = op1f_frame_picture(fr) & 1u;
        int is_held = op1f_frame_held(fr) != 0;
        if (!is_held || !blob.painted_ok[pic] || blob.painted_ver[pic] != blob.version
            || blob.painted_ink[pic] != ink) {
            if (is_held) op1f_paint_box(fr->canvas, BLOB_X, BLOB_Y, BLOB_W, BLOB_H, OP1F_COLOUR(0, 0, 0));
            op1f_paint_mask(fr->canvas, BLOB_X, BLOB_Y, BLOB_W, BLOB_H, blob_mask[blob.front], BLOB_W, ink);
            blob.painted_ver[pic] = blob.version; blob.painted_ink[pic] = ink; blob.painted_ok[pic] = 1;
        }
    }
}


// ---------------------------------------------------------------- engine theme
// One pure black ground for both engines (Alex, 2026-12-17, all packs:
// #000, no tinted or near-black panels, delineation never by ground).
// 78 kits (even): pale Bayer blob, teal header, single rule. Ace kits
// (odd): ochre clustered-dot halftone, ochre brand, double rule.
// Rules and header are SVG groups/texts shown and hidden on a kit
// change only -- no per-frame paint. Corner colours are the encoders'
// and do not change; one fade set serves both engines, scaled toward
// black, so no per-engine fade duplicates. Header text exists twice
// (two colour treatments); both preset names are set on a kit change,
// one is shown.
static void* theme_group[5];
static void* theme_text[5][2];               // [engine][brand, preset]
static int theme_shown = -1;
static const char* THEME_RULE[5] = {"tympanRule78","tympanRuleAce","tympanRuleMP7","tympanRuleKing","tympanRuleER9"};
static const char* THEME_BRAND[5] = {"tympanBrand","tympanBrandAce","tympanBrandMP7","tympanBrandKing","tympanBrandER9"};
static const char* THEME_PRESET[5] = {"tympanPresetName","tympanPresetAce","tympanPresetMP7","tympanPresetKing","tympanPresetER9"};
static void theme_init() {
    for (int e = 0; e < 5; ++e) {
        op1f_text_set(picture, THEME_BRAND[e], "TYMPAN", 0, OP1F_LEFT);
        op1f_text_set(picture, THEME_PRESET[e], "", 220, OP1F_CENTRE);
        theme_group[e] = op1f_node(picture, THEME_RULE[e]);
        theme_text[e][0] = op1f_text_node(picture, THEME_BRAND[e]);
        theme_text[e][1] = op1f_text_node(picture, THEME_PRESET[e]);
    }
}
static void theme_apply(int engine) {
    if (engine < 0 || engine > 4) engine = 0;
    if (engine == theme_shown) return;
    theme_shown = engine;
    for (int e = 0; e < 5; ++e) {
        if (theme_group[e]) op1f_show(theme_group[e], e == engine);
        for (int t = 0; t < 2; ++t)
            if (theme_text[e][t]) op1f_show(theme_text[e][t], e == engine);
    }
}

// ---------------------------------------------------------------- corners
// One corner an encoder: blue top-left, ochre top-right, grey
// bottom-left, red bottom-right. Hidden at rest; a turn reveals
// word and value there, full for a beat, then fading to nothing
// by 2.4 s. Shift held shows every shift half, fading on release.
// The letters are the firmware's own, set into placeholders in
// tympan.svg (tympanC<corner>W<step> for the word, V<step> for the
// value) as the header's are -- SVG text, never the pixelated
// bitmap font (Alex, 2026-12-16). The base offers no opacity for
// a text, so the fade is five stepped duplicates of each line,
// their stroke colours scaled toward the page ground, shown one
// at a time with op1f_show: a stepped fade, not a smooth one, in
// exchange for real letters. A corner's texts are set and shown
// only when its step, word or value changes.
enum { CORNER_STEPS = 5 };
static int corner_prev[P_COUNT];
static u32 corner_touch[4];
static int corner_shift[4], corner_init, corner_was_shift;
static const char* CORNER_WORD[8] = {
    "TRANSIENT", "DECAY", "BODY", "AGE", "KIT", "METAL", "DRIVE", "HUMAN" };
static const char* CORNER_PART[4][2][CORNER_STEPS] = {
    { { "tympanC0W0", "tympanC0W1", "tympanC0W2", "tympanC0W3", "tympanC0W4" },
      { "tympanC0V0", "tympanC0V1", "tympanC0V2", "tympanC0V3", "tympanC0V4" } },
    { { "tympanC1W0", "tympanC1W1", "tympanC1W2", "tympanC1W3", "tympanC1W4" },
      { "tympanC1V0", "tympanC1V1", "tympanC1V2", "tympanC1V3", "tympanC1V4" } },
    { { "tympanC2W0", "tympanC2W1", "tympanC2W2", "tympanC2W3", "tympanC2W4" },
      { "tympanC2V0", "tympanC2V1", "tympanC2V2", "tympanC2V3", "tympanC2V4" } },
    { { "tympanC3W0", "tympanC3W1", "tympanC3W2", "tympanC3W3", "tympanC3W4" },
      { "tympanC3V0", "tympanC3V1", "tympanC3V2", "tympanC3V3", "tympanC3V4" } } };
static void* corner_node[4][2][CORNER_STEPS];
static int corner_shown[4];                 // the step shown, -1 hidden
static int corner_param[4];
static int corner_engine[4];
static char corner_value[4][16];
static int corner_ready;

static unsigned corner_align(int e) { return (e == 1 || e == 3) ? (unsigned)OP1F_RIGHT : (unsigned)OP1F_LEFT; }

// Every placeholder made a text (empty, hidden) once the picture
// exists, with its corner's alignment: a part's alignment is its
// first use's, and an unconverted placeholder would stand on the
// page as a bare stroke.
static void corners_make_texts() {
    for (int e = 0; e < 4; ++e) {
        corner_shown[e] = -1;
        corner_param[e] = -1;
        corner_value[e][0] = 0;
        for (int line = 0; line < 2; ++line)
            for (int s = 0; s < CORNER_STEPS; ++s) {
                op1f_text_set(picture, CORNER_PART[e][line][s], "", 200, corner_align(e));
                corner_node[e][line][s] = op1f_text_node(picture, CORNER_PART[e][line][s]);
                if (corner_node[e][line][s]) op1f_show(corner_node[e][line][s], 0);
            }
    }
    corner_ready = 1;
}

static int corner_same(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static void corner_put(int e, int step, int param, const char* value) {
    // v14.3: metal cached too, keyed on engine (its word changes);
    // it used to re-set two SVG texts every frame for 2.4 s
    if (step == corner_shown[e] && param == corner_param[e]
        && (int)edit_copy[fslot].spare == corner_engine[e]
        && corner_same(value, corner_value[e])) return;
    corner_engine[e] = edit_copy[fslot].spare;
    int was = corner_shown[e];
    if (was >= 0 && was != step)
        for (int line = 0; line < 2; ++line)
            if (corner_node[e][line][was]) op1f_show(corner_node[e][line][was], 0);
    if (step >= 0) {
        // the organ engine has no metal cluster: that knob is sizzle there
        static const char* METAL_WORD[5] = {"METAL","SIZZLE","BALANCE","COIL","AIR"};
        const char* word = param == P_METAL ? METAL_WORD[edit_copy[fslot].spare < 5 ? edit_copy[fslot].spare : 0]
                                            : CORNER_WORD[param];
        op1f_text_set(picture, CORNER_PART[e][0][step], word, 200, corner_align(e));
        op1f_text_set(picture, CORNER_PART[e][1][step], value, 200, corner_align(e));
        if (was != step)
            for (int line = 0; line < 2; ++line)
                if (corner_node[e][line][step]) op1f_show(corner_node[e][line][step], 1);
    }
    corner_shown[e] = step;
    corner_param[e] = param;
    int n = 0;
    while (value[n] && n < 15) { corner_value[e][n] = value[n]; ++n; }
    corner_value[e][n] = 0;
}

static void update_corners(int off) {
    if (!corner_ready) return;
    if (off) {                               // switched off: no corners under the notice
        for (int e = 0; e < 4; ++e) corner_put(e, -1, corner_param[e], corner_value[e]);
        return;
    }
    u32 ms = fr->ms;
    if (!corner_init) {
        corner_init = 1;
        for (int i = 0; i < P_COUNT; ++i) corner_prev[i] = pv[i];
        for (int e = 0; e < 4; ++e) { corner_touch[e] = ms - 10000u; corner_shift[e] = 0; }
    }
    for (int i = 0; i < P_COUNT; ++i) {
        if (pv[i] != corner_prev[i]) {
            corner_prev[i] = pv[i];
            corner_touch[i & 3] = ms;
            corner_shift[i & 3] = i >= 4 ? 1 : 0;
        }
    }
    int shift = fr->shift ? 1 : 0;
    if (corner_was_shift && !shift)          // released: shift halves fade from here
        for (int e = 0; e < 4; ++e) { corner_touch[e] = ms; corner_shift[e] = 1; }
    corner_was_shift = shift;
    for (int e = 0; e < 4; ++e) {
        int half = shift ? 1 : corner_shift[e];
        int step;
        if (shift) step = 0;
        else {
            u32 age = ms - corner_touch[e];
            if (age < 900u) step = 0;
            else if (age < 1275u) step = 1;
            else if (age < 1650u) step = 2;
            else if (age < 2025u) step = 3;
            else if (age < 2400u) step = 4;
            else step = -1;
        }
        int param = e + (half ? 4 : 0);
        char value[16];
        if (param == P_KIT) {
            const char* name = TYMPAN_PRESET_CAPS[clampi(pv[param], 0, 29)];
            int n = 0; while (name[n] && n < 15) { value[n] = name[n]; ++n; } value[n] = 0;
        } else {
            int v = clampi(pv[param], 0, 100), n = 0, tens = 0;
            while (v >= 10) { v -= 10; ++tens; }
            if (tens >= 10) value[n++] = '1';
            if (tens) value[n++] = (char)('0' + (tens >= 10 ? tens - 10 : tens));
            value[n++] = (char)('0' + v);
            value[n] = 0;
        }
        corner_put(e, step, param, value);
    }
}

#include "tympan_seed.inc"

// ---------------------------------------------------------------- frame
extern "C" void tympan_frame(const Op1fFrame* now) OP1F_NAMED("tympan_frame");
extern "C" void tympan_frame(const Op1fFrame* now) {
    if (!now || now->bytes < (u32)FRAME_LEVEL_4) return;
    static u32 inited = 0;
    if (!inited) {
        inited = 1;
        for (u32 s = 0; s < 8u; ++s) { seen_kit[s] = 99u; edit_base[s] = 0u; }
    }
    // Base 76 has no drum op1f_riding (that is base 78): a successful
    // op1f_more_get is the ride test (OP1F_NOT_HERE otherwise).
    for (u32 slot = 0; slot < 8u; ++slot) {
        int kit = 0, lock = 0;
        if (op1f_more_get(&op1f_card_tympan, ASK, place_of(slot), P_KIT, &kit) != 0) { seen_kit[slot] = 99u; continue; }
        kit = clampi(kit, 0, 29);
        if ((u32)kit != seen_kit[slot]) {
            set_kit(slot, kit);   // saved-sound load / pick: display only, macros as saved
            if (slot == shown_slot) { kit_turn_rem = 0; for (int e = 0; e < 4; ++e) turn_acc[e][0] = turn_acc[e][1] = 0; }
        }
        if (op1f_more_get(&op1f_card_tympan, ASK, place_of(slot), P_LOCK, &lock) == 0)
            edit_copy[slot].flags = (u8)((edit_copy[slot].flags & ~TYMPAN_LOCK) | (lock ? TYMPAN_LOCK : 0));
    }
    if (now->disk) return;
    seed_frame();   // display thread, one chunked step a frame (v16.1)
    seed_paint(now);   // bottom progress line while writing; gone = done
    u32 how = shown_flags, where = shown_slot;
    say_page(how, where);
    if (now->page != &op1f_card_tympan || where >= 8u || !(how & (u32)OP1F_SHOWN_UP)) return;
    if (op1f_hold_1) op1f_page_hold(&op1f_card_tympan, ((how & (u32)OP1F_SHOWN_OFF) || (page.tried && !picture)) ? 1u : 0u);  // base 33; doc changes force full redraw by base
    if (!page.tried) {
        page.tried = 1;
        picture = op1f_picture(&op1f_card_tympan, "tympan.svg");
        if (picture) {
            theme_init();
            corners_make_texts();
            page.cache_kit = -1;
        } else
            op1f_log(1, LOG_FILE, 3, "tympan: its picture could not be made; T1 shows the base's blank page with its name");
    }
    if (!page.stood)
        page.stood = op1f_page_stand_in(&op1f_card_tympan, ASK, picture) != 0;
    for (;;) {
        u32 was = op1f_mask();
        if (clicks_read == clicks_next) { op1f_unmask(was); break; }
        Click c = clicks[clicks_read & 15u];
        clicks_read = clicks_read + 1u;
        op1f_unmask(was);
        if (c.slot == where) apply_click(where, c.axis);
    }
    spend_turns(where);
    fr = now;
    fslot = where;
    for (u32 i = 0; i < (u32)P_COUNT; ++i) {
        int v = 0;
        // v14.3: unmodulated, like the blob. more_heard kept an
        // LFO'd corner permanently lit with scrolling numbers, and
        // showed the LFO kit while the header showed the stored one;
        // turns edit the stored value, so corners show it.
        if (op1f_more_get(&op1f_card_tympan, ASK, place_of(where), store_of((int)i), &v) != 0) v = 0;
        pv[i] = v;
    }
    if (picture && page.cache_kit != (int)edit_base[where]) {
        page.cache_kit = (int)edit_base[where];
        for (int e = 0; e < 5; ++e)
            op1f_text_set(picture, THEME_PRESET[e],
                          TYMPAN_PRESET_CAPS[edit_base[where] < 30u ? edit_base[where] : 0u],
                          220, OP1F_CENTRE);
    }
    if (picture) theme_apply(edit_copy[where].spare);
    if (picture) update_corners((how & (u32)OP1F_SHOWN_OFF) ? 1 : 0);
    if (now->canvas && !(how & (u32)OP1F_SHOWN_OFF)) {
        paint_scene();
        if (!picture) {
            const char* name = TYMPAN_PRESET_CAPS[edit_base[where] < 30u ? edit_base[where] : 0u];
            op1f_paint_box(now->canvas, 0, 0, 170, 32, OP1F_COLOUR(0, 0, 0));
            int w = op1f_paint_text(now->canvas, 0, -40, name, GREY_R[0], 2);
            op1f_paint_text(now->canvas, 240 - w / 2, 12, name, GREY_R[0], 2);
            op1f_paint_text(now->canvas, 20, 12, "TYMPAN", GREY_R[1], 2);
            op1f_paint_line(now->canvas, 20, 34, 460, 34, 1, GREY_R[3]);
        }
    }
    if ((how & (u32)OP1F_SHOWN_OFF) && now->canvas) { if (op1f_frame_held(now)) op1f_paint_box(now->canvas, BLOB_X, BLOB_Y, BLOB_W, BLOB_H, OP1F_COLOUR(0, 0, 0)); blob.painted_ok[0]=blob.painted_ok[1]=0; }
    if ((how & (u32)OP1F_SHOWN_OFF) && now->canvas)
        op1f_paint_text(now->canvas, 164, 103, "switched off", OP1F_COLOUR(0xcc, 0x1f, 0x00), 2);
}
