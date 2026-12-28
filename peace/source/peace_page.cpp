// peace's page v6: header in firmware letters over pure black, and
// Stillwater -- modal interference on a pond surface, chosen by
// Alex over the v5 rings. Eight modes are radial waves from one
// source, couple is a second source, Bayer-dithered ripples in a
// low-res picture mask built in slices (Tympan's route, calmed). No permanent labels, no bars, no encoder dots. Corner
// word and value (SVG text) reveal on turn, hold ~900 ms, fade by
// 2.4 s; shift shows the shift halves. Plain HELP held shows the
// mapping overlay (SVG text); shift+HELP is left to the stock guide.
// The macros deform the surface:
//   bloom    wavefront reach and modal arrival span after a note
//   material damping with distance, overtones dim
//   geometry wavelength
//   couple   second source separation and strength (interference)
//   decay    ripple persistence
//   body     source strength and core
//   room     reflected wavefront ring
// Shift+press toggles still (decay frozen; surface frozen, bone core).
// Turns are intercepted for the anchor lattice: 2 units a detent,
// {0,100} plus anchor +/- 2n, no windup, anchor always reachable.
// Shift+blue turns voices (3 detents each) and loads that voice's
// anchors, as loading its preset would; tweaks are lost on voice
// change, save the sound first to keep them.
#include "build_r6e_card.h"
#include "peace.h"
extern "C" const Op1fCard op1f_card_peace OP1F_NAMED("op1f_card_peace");
enum { ASK = 0, FRAME_LEVEL_4 = 40 };
// Per-voice ink ramps (bright..faint), Field palette colours only.
// bell blue-grey, bowl ochre, glass pale cyan, hum grey, chime warm
// bone, vessel teal, halo dusty blue, deep dark blue.
static const unsigned VOICE_INK[8][4] = {
  { OP1F_COLOUR(0xc3,0xd6,0xdc), OP1F_COLOUR(0x8f,0xb0,0xba), OP1F_COLOUR(0x4c,0x7d,0xa8), OP1F_COLOUR(0x2b,0x42,0x61) },
  { OP1F_COLOUR(0xcd,0xd0,0xc2), OP1F_COLOUR(0xad,0x89,0x59), OP1F_COLOUR(0x8a,0x65,0x3c), OP1F_COLOUR(0x5e,0x55,0x4b) },
  { OP1F_COLOUR(0xe8,0xf2,0xf0), OP1F_COLOUR(0xa8,0xc8,0xc4), OP1F_COLOUR(0x5e,0x8a,0x8c), OP1F_COLOUR(0x33,0x56,0x5e) },
  { OP1F_COLOUR(0xcd,0xd0,0xc2), OP1F_COLOUR(0xa2,0xa4,0xa6), OP1F_COLOUR(0x5b,0x66,0x70), OP1F_COLOUR(0x37,0x3d,0x42) },
  { OP1F_COLOUR(0xf0,0xe6,0xd2), OP1F_COLOUR(0xd8,0xb8,0x84), OP1F_COLOUR(0xad,0x89,0x59), OP1F_COLOUR(0x6e,0x58,0x3c) },
  { OP1F_COLOUR(0xc8,0xe0,0xd4), OP1F_COLOUR(0x7f,0xb0,0x9a), OP1F_COLOUR(0x3e,0x8f,0x79), OP1F_COLOUR(0x24,0x52,0x46) },
  { OP1F_COLOUR(0xd6,0xde,0xe8), OP1F_COLOUR(0x9a,0xae,0xc4), OP1F_COLOUR(0x5c,0x74,0x94), OP1F_COLOUR(0x34,0x44,0x5c) },
  { OP1F_COLOUR(0xa8,0xbc,0xd4), OP1F_COLOUR(0x6e,0x8c,0xae), OP1F_COLOUR(0x3c,0x60,0x87), OP1F_COLOUR(0x1e,0x34,0x4e) } };
static const unsigned BONE = OP1F_COLOUR(0xcd,0xd0,0xc2);
static int clampi(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static u32 udiv(u32 a,u32 b){u32 q=0,r=0;if(!b)return 0;for(int i=31;i>=0;--i){r=(r<<1)|((a>>i)&1u);if(r>=b){r-=b;q|=1u<<i;}}return q;}
static int sdiv(int a,int b){if(!b)return 0;u32 q=udiv((u32)(a<0?-a:a),(u32)(b<0?-b:b));return (a<0)!=(b<0)?-(int)q:(int)q;}

static volatile u32 shown_slot = 8, shown_flags;
static volatile u32 help_held;  // plain HELP down on this page (overlay)
struct Click { u32 slot, axis; };
static Click clicks[16];
static volatile u32 clicks_next, clicks_read;
static volatile int turn_acc[4][2];
static int turn_rem[4][2];
// Corner readout touch comes only from encoder turns spent here,
// never from heard-value change: the preset LFO sweeps heard bloom
// continuously and must not retrigger/refresh the readout (v11 fault).
static int corner_pending[4], corner_pending_shift[4];
enum { COUNTS_PER_DETENT = 1024 };
static int lattice_move(int cur, int anchor, int detents, int* clamped) {
    int p = anchor & 1, v = clampi(cur, 0, 100); *clamped = 0;
    while (detents > 0) { if (v >= 100) { *clamped = 1; break; } ++v; if (v < 100 && (v & 1) != p) ++v; --detents; }
    while (detents < 0) { if (v <= 0) { *clamped = 1; break; } --v; if (v > 0 && (v & 1) != p) --v; ++detents; }
    return v;
}
extern "C" void peace_shown(unsigned where, unsigned how) OP1F_NAMED("peace_shown");
extern "C" void peace_shown(unsigned where, unsigned how) {
    u32 visible = (how & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) == (u32)OP1F_SHOWN_UP;
    u32 was = op1f_mask();
    if (where != shown_slot || !visible) {
        clicks_read = clicks_next;
        for (int e = 0; e < 4; ++e) turn_acc[e][0] = turn_acc[e][1] = turn_rem[e][0] = turn_rem[e][1] = 0;
    }
    if (!visible) help_held = 0;
    if (where < 8u) peace_act_level[where] = 0;  // what sounded behind another page is not news
    shown_slot = where; shown_flags = how;
    op1f_unmask(was);
}
extern "C" int peace_input(const Op1fInput* e) OP1F_NAMED("peace_input");
extern "C" int peace_input(const Op1fInput* e) {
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
        return 1;
    }
    if (e->key == 0u) {  // HELP: plain hold shows our overlay, stock
        if (e->what == (u32)OP1F_DOWN) { help_held = 1; return 1; }  // ours on this page
        if (e->what == (u32)OP1F_UP) { help_held = 0; return 1; }
        return 0;  // shift+HELP: stock guide, untouched
    }
    if (e->key < 54u || e->key > 57u) return 0;
    if (e->what == (u32)OP1F_UP) return 1;
    if (e->what != (u32)OP1F_DOWN && e->what != (u32)OP1F_DOWN_SHIFT) return 0;
    u32 was = op1f_mask(); u32 at = clicks_next;
    if (at - clicks_read < 16u) {
        clicks[at & 15u].slot = shown_slot;
        clicks[at & 15u].axis = (e->key - 54u) + (e->what == (u32)OP1F_DOWN_SHIFT ? 8u : 0u);
        clicks_next = at + 1u;
    }
    op1f_unmask(was);
    return 1;
}

static PeaceVoice edit_copy[8];
static u32 edit_base[8], seen_voice[8];
static struct { u32 tried, stood; int cache_voice; } page;
static void* picture;
static void publish(u32 slot) { peace_publish(slot, &edit_copy[slot]); }
static void voice_copy(PeaceVoice& dst, const PeaceVoice& src) {
    const u32* s = (const u32*)&src; u32* d = (u32*)&dst;
    for (u32 i = 0; i < sizeof(PeaceVoice) / 4u; ++i) d[i] = s[i];
}
static int anchor_of(int voice, int param) {
    const PeaceVoice& v = PEACE_FACTORY[voice];
    const int a[P_COUNT] = { v.anchor[0], v.anchor[1], v.anchor[2], v.anchor[3],
                             voice, v.anchor[4], v.anchor[5], v.anchor[6] };
    return a[param];
}
static void set_voice(u32 slot, int voice, int load_anchors) {
    voice = clampi(voice, 0, 7);
    u8 still = (u8)(edit_copy[slot].flags & PEACE_STILL);
    seen_voice[slot] = (u32)voice; edit_base[slot] = (u32)voice;
    voice_copy(edit_copy[slot], PEACE_FACTORY[voice]);
    edit_copy[slot].flags = still;
    publish(slot);
    if (load_anchors) {
        for (int i = 0; i < P_COUNT; ++i)
            op1f_param_set(&op1f_card_peace, ASK, slot, (unsigned)i, anchor_of(voice, i));
        for (int e = 0; e < 4; ++e) turn_rem[e][0] = turn_rem[e][1] = 0;
    }
}
static int take_turn(int e, int sh) {
    u32 was = op1f_mask(); int c = turn_acc[e][sh]; turn_acc[e][sh] = 0; op1f_unmask(was);
    return c;
}
static void spend_turns(u32 slot) {
    for (int e = 0; e < 4; ++e) for (int sh = 0; sh < 2; ++sh) {
        int c = take_turn(e, sh); if (!c) continue;
        int total = turn_rem[e][sh] + c;
        int unit = (e == 0 && sh) ? 3 * COUNTS_PER_DETENT : COUNTS_PER_DETENT;
        int delta = sdiv(total, unit);
        turn_rem[e][sh] = total - delta * unit;
        if (!delta) continue;
        int param = e + (sh ? 4 : 0), cur = 0;
        if (op1f_param_get(&op1f_card_peace, ASK, slot, (unsigned)param, &cur) != 0) continue;
        corner_pending[e] = 1; corner_pending_shift[e] = sh;
        if (param == P_VOICE) {
            int want = clampi(cur + delta, 0, 7);
            if (want != cur + delta) turn_rem[e][sh] = 0;
            if (want != cur) set_voice(slot, want, 1);
            continue;
        }
        int clamped = 0;
        int want = lattice_move(cur, anchor_of((int)edit_base[slot], param), delta, &clamped);
        if (clamped) turn_rem[e][sh] = 0;
        if (want != cur) op1f_param_set(&op1f_card_peace, ASK, slot, (unsigned)param, want);
    }
}

// corners (tympan treatment, simplified: no per-engine word change)
enum { CORNER_STEPS = 5 };
static const char* CORNER_WORD[8] = { "BLOOM","MATERIAL","GEOMETRY","COUPLE",
                                      "VOICE","DECAY","BODY","ROOM" };
static const char* CORNER_PART[4][2][CORNER_STEPS] = {
  {{"peaceC0W0","peaceC0W1","peaceC0W2","peaceC0W3","peaceC0W4"},
   {"peaceC0V0","peaceC0V1","peaceC0V2","peaceC0V3","peaceC0V4"}},
  {{"peaceC1W0","peaceC1W1","peaceC1W2","peaceC1W3","peaceC1W4"},
   {"peaceC1V0","peaceC1V1","peaceC1V2","peaceC1V3","peaceC1V4"}},
  {{"peaceC2W0","peaceC2W1","peaceC2W2","peaceC2W3","peaceC2W4"},
   {"peaceC2V0","peaceC2V1","peaceC2V2","peaceC2V3","peaceC2V4"}},
  {{"peaceC3W0","peaceC3W1","peaceC3W2","peaceC3W3","peaceC3W4"},
   {"peaceC3V0","peaceC3V1","peaceC3V2","peaceC3V3","peaceC3V4"}} };
static int corner_shift[4], corner_init, corner_was_shift;
static u32 corner_touch[4];
static void* corner_node[4][2][CORNER_STEPS];
static int corner_shown[4], corner_param[4], corner_ready;
static void* help_node[9];
static int help_shown = -1;
static const char* HELP_LINE[9] = {
  "BLOOM", "MATERIAL", "GEOMETRY", "COUPLE",
  "S+VOICE", "S+DECAY", "S+BODY", "S+ROOM",
  "S+PRESS: STILL" };
static char corner_value[4][16];
static unsigned corner_align(int e) { return (e == 1 || e == 3) ? (unsigned)OP1F_RIGHT : (unsigned)OP1F_LEFT; }
static void corners_make_texts() {
    for (int e = 0; e < 4; ++e) {
        corner_shown[e] = -1; corner_param[e] = -1; corner_value[e][0] = 0;
        for (int line = 0; line < 2; ++line)
            for (int s = 0; s < CORNER_STEPS; ++s) {
                op1f_text_set(picture, CORNER_PART[e][line][s], "", 200, corner_align(e));
                corner_node[e][line][s] = op1f_text_node(picture, CORNER_PART[e][line][s]);
                if (corner_node[e][line][s]) op1f_show(corner_node[e][line][s], 0);
            }
    }
    for (int i = 0; i < 9; ++i) {
        char id[12] = { 'p','e','a','c','e','H','e','l','p',(char)('0'+i),0,0 };
        op1f_text_set(picture, id, HELP_LINE[i], 200, OP1F_LEFT);
        help_node[i] = op1f_text_node(picture, id);
        if (help_node[i]) op1f_show(help_node[i], 0);
    }
    help_shown = 0;
    corner_ready = 1;
}
static void update_help() {
    int want = help_held ? 1 : 0;
    if (want == help_shown || !corner_ready) return;
    help_shown = want;
    for (int i = 0; i < 9; ++i) if (help_node[i]) op1f_show(help_node[i], want);
}
static int corner_same(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; } return *a == *b;
}
static void corner_put(int e, int step, int param, const char* value) {
    if (step == corner_shown[e] && param == corner_param[e] && corner_same(value, corner_value[e])) return;
    int was = corner_shown[e];
    if (was >= 0 && was != step)
        for (int line = 0; line < 2; ++line)
            if (corner_node[e][line][was]) op1f_show(corner_node[e][line][was], 0);
    if (step >= 0) {
        op1f_text_set(picture, CORNER_PART[e][0][step], CORNER_WORD[param], 200, corner_align(e));
        op1f_text_set(picture, CORNER_PART[e][1][step], value, 200, corner_align(e));
        if (was != step)
            for (int line = 0; line < 2; ++line)
                if (corner_node[e][line][step]) op1f_show(corner_node[e][line][step], 1);
    }
    corner_shown[e] = step; corner_param[e] = param;
    int n = 0; while (value[n] && n < 15) { corner_value[e][n] = value[n]; ++n; } corner_value[e][n] = 0;
}
static const Op1fFrame* fr;
static int pv[P_COUNT];  // heard (LFO-swept) values, pond only
static int kv[P_COUNT];  // knob positions, corner readouts only
static u32 fslot;
static void update_corners(int off) {
    if (!corner_ready) return;
    if (off) { for (int e = 0; e < 4; ++e) corner_put(e, -1, corner_param[e], corner_value[e]); return; }
    u32 ms = fr->ms;
    if (!corner_init) {
        corner_init = 1;
        for (int e = 0; e < 4; ++e) { corner_touch[e] = ms - 10000u; corner_shift[e] = 0; }
    }
    // Touch only from encoder turns (corner_pending, set in
    // spend_turns). Heard values (pv) move under the stock LFO on
    // any destination the user assigns; they deform the pond but
    // never touch the readout, and the readout shows knob position
    // (kv, op1f_param_get), not the LFO-swept heard value.
    for (int e = 0; e < 4; ++e)
        if (corner_pending[e]) {
            corner_pending[e] = 0;
            corner_touch[e] = ms; corner_shift[e] = corner_pending_shift[e];
        }
    int shift = fr->shift ? 1 : 0;
    if (corner_was_shift && !shift)
        for (int e = 0; e < 4; ++e) { corner_touch[e] = ms; corner_shift[e] = 1; }
    corner_was_shift = shift;
    for (int e = 0; e < 4; ++e) {
        int half = shift ? 1 : corner_shift[e], step;
        if (shift) step = 0;
        else {
            u32 age = ms - corner_touch[e];
            step = age < 900u ? 0 : age < 1275u ? 1 : age < 1650u ? 2 : age < 2025u ? 3 : age < 2400u ? 4 : -1;
        }
        int param = e + (half ? 4 : 0);
        char value[16];
        if (param == P_VOICE) {
            const char* name = PEACE_PRESET_CAPS[clampi(kv[param], 0, 7)];
            int n = 0; while (name[n] && n < 15) { value[n] = name[n]; ++n; } value[n] = 0;
        } else {
            int v = clampi(kv[param], 0, 100), n = 0, tens = 0;
            while (v >= 10) { v -= 10; ++tens; }
            if (tens >= 10) value[n++] = '1';
            if (tens) value[n++] = (char)('0' + (tens >= 10 ? tens - 10 : tens));
            value[n++] = (char)('0' + v); value[n] = 0;
        }
        corner_put(e, step, param, value);
    }
}

// Stillwater: modal interference on a pond surface. The eight modes
// are radial waves from one source; couple adds a second source
// whose separation is the doublet split made visible, and the two
// wavefields interfere. Density is Bayer-dithered (screen character
// varies by voice, as Tympan's engines do) into a low-res picture
// mask, built in four horizontal slices over four frames into a back
// buffer and blitted with op1f_paint_mask -- Tympan's route, calmed.
// Still at idle: the mask is cached and only blitted; a note sends
// the wavefront out and advances ripple time; knobs re-form it.
//
// Cost shape: the wavefield is radial, so one 208-entry profile
// F(r) = sum of modes (speed from ratio, weight from gain,
// arrival from onset order, damping from material) is computed per
// build (208 x 8 sine reads), then each grid cell is two profile
// lookups (source one, source two) plus integer sqrt. Grid cell is
// 4 px, bilinearly expanded to pixels against the dither screen.
// No variable division in the pixel loop, nothing allocated.
//
// Macro map: bloom = wavefront reach and modal arrival span,
// material = damping with distance and overtone dimming,
// geometry = wavelength, couple = second-source separation and
// strength, decay = ripple persistence, body = source strength
// and core, room = reflected wavefront ring(s), still = surface
// frozen at a developed ripple, bone core.
enum { POND_X = 120, POND_Y = 62, POND_W = 240, POND_H = 128,
       POND_CELL = 4, POND_GW = POND_W / POND_CELL + 1,
       POND_GH = POND_H / POND_CELL + 1, POND_R = 208,
       POND_CX = 240, POND_CY = 126 };
static unsigned char pond_mask[1][POND_W * POND_H];  // v11 single buffer: slices build in place, paint on swap
static short pond_grid[POND_GH][POND_GW];
static int pond_profile[POND_R];
struct PondSnap {
    int bloom, material, geometry, couple, decay, body, room;
    int voice, still, help, age_ms, rest, amp, sep, couple_w, room_r;
    PeaceMode modes[8];
};
static struct {
    int built, front, slice, dirty;
    PondSnap snap;
    unsigned ink;        // ink of the front mask
    int last[P_COUNT]; int last_voice, last_still, last_help, last_live;
    u32 version; u32 painted_ver[2]; unsigned painted_ink[2]; int painted_ok[2];
} pond;
static u32 note_ms, notes_seen[8];
static int note_live;
static int level_smooth;
static int still_was, still_frozen_age;
// Stops at 255. So below, every mode at or above the note draws at one
// wavelength and only the subs draw longer; the overtones tell in weight,
// arrival and speed. Stillwater was chosen looking like that: starting at
// 1 << 20 draws each overtone at its own wavelength, dimmer and patchier.
static int isqrt_i(int v) {
    int r = 0, bit = 1 << 14;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}
// log2(ratio) in q8, ratio_q10 with 1024 = 1.0. Integer only.
static int log2_q8(int ratio_q10) {
    int v = ratio_q10, bits = 0;
    while (v >= 2048) { v >>= 1; ++bits; }
    while (v < 1024) { v <<= 1; --bits; }
    return bits * 256 + ((v - 1024) >> 2);
}
static const unsigned char POND_BAYER[4][4] = {
    {0,128,32,160},{192,64,224,96},{48,176,16,144},{240,112,208,80} };
static const unsigned char POND_CLUSTER[4][4] = {
    {192,80,96,208},{64,0,16,112},{176,48,32,128},{240,160,144,224} };
static const unsigned char POND_DIAG[4][4] = {
    {0,80,160,240},{96,176,192,16},{128,208,32,112},{224,48,64,144} };
static const unsigned char POND_ROWS[4][4] = {
    {0,32,16,48},{128,160,144,176},{64,96,80,112},{192,224,208,240} };
static const unsigned char POND_CHECK[4][4] = {
    {0,16,128,144},{32,48,160,176},{192,208,64,80},{224,240,96,112} };
// bell bayer, bowl cluster, glass diag, hum rows, chime bayer,
// vessel check, halo diag, deep cluster
static const unsigned char (*pond_screen(int voice))[4] {
    return voice == 1 || voice == 7 ? POND_CLUSTER
         : voice == 2 || voice == 6 ? POND_DIAG
         : voice == 3 ? POND_ROWS
         : voice == 5 ? POND_CHECK : POND_BAYER;
}
static const short POND_SINE[256] = {
0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,10278,11039,11793,
12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,21403,22005,22594,
23170,23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,28510,28898,29268,29621,29956,
30273,30571,30852,31113,31356,31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,
32767,32757,32728,32678,32609,32521,32412,32285,32137,31971,31785,31580,31356,31113,30852,30571,
30273,29956,29621,29268,28898,28510,28105,27683,27245,26790,26319,25832,25329,24811,24279,23731,
23170,22594,22005,21403,20787,20159,19519,18868,18204,17530,16846,16151,15446,14732,14010,13279,
12539,11793,11039,10278,9512,8739,7962,7179,6393,5602,4808,4011,3212,2410,1608,804,
0,-804,-1608,-2410,-3212,-4011,-4808,-5602,-6393,-7179,-7962,-8739,-9512,-10278,-11039,-11793,
-12539,-13279,-14010,-14732,-15446,-16151,-16846,-17530,-18204,-18868,-19519,-20159,-20787,-21403,-22005,-22594,
-23170,-23731,-24279,-24811,-25329,-25832,-26319,-26790,-27245,-27683,-28105,-28510,-28898,-29268,-29621,-29956,
-30273,-30571,-30852,-31113,-31356,-31580,-31785,-31971,-32137,-32285,-32412,-32521,-32609,-32678,-32728,-32757,
-32767,-32757,-32728,-32678,-32609,-32521,-32412,-32285,-32137,-31971,-31785,-31580,-31356,-31113,-30852,-30571,
-30273,-29956,-29621,-29268,-28898,-28510,-28105,-27683,-27245,-26790,-26319,-25832,-25329,-24811,-24279,-23731,
-23170,-22594,-22005,-21403,-20787,-20159,-19519,-18868,-18204,-17530,-16846,-16151,-15446,-14732,-14010,-13279,
-12539,-11793,-11039,-10278,-9512,-8739,-7962,-7179,-6393,-5602,-4808,-4011,-3212,-2410,-1608,-804 };
// radius by grid cell, dx -204..148 step 4 (couple source shifted)
static const unsigned char POND_RTAB[33][89] = {
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,135,132,130,127,125,122,120,118,116,114,112,110,108,107,105,104,103,102,101,100,100,99,99,99,99,99,100,100,101,102,103,104,105,107,108,110,112,114,116,118,120,122,125,127,130,132,135,138,141,143,143,143,143,143,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,142,139,136,133,130,127,125,122,119,117,114,112,110,108,106,104,102,100,99,97,96,95,94,93,93,92,92,92,92,92,93,93,94,95,96,97,99,100,102,104,106,108,110,112,114,117,119,122,125,127,130,133,136,139,142,143,143,143,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,135,132,129,126,123,120,117,115,112,110,107,105,103,100,98,97,95,93,92,90,89,88,87,87,86,86,86,86,86,87,87,88,89,90,92,93,95,97,98,100,103,105,107,110,112,115,117,120,123,126,129,132,135,138,141,143,143,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,134,131,128,125,122,119,116,113,110,108,105,102,100,98,95,93,91,89,88,86,85,84,82,82,81,80,80,80,80,80,81,82,82,84,85,86,88,89,91,93,95,98,100,102,105,108,110,113,116,119,122,125,128,131,134,138,141,143,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,134,131,128,124,121,118,115,112,109,106,103,100,98,95,93,90,88,86,84,82,81,79,78,77,76,75,74,74,74,74,74,75,76,77,78,79,81,82,84,86,88,90,93,95,98,100,103,106,109,112,115,118,121,124,128,131,134,138,141,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,134,131,128,124,121,118,114,111,108,105,102,99,96,93,91,88,86,83,81,79,77,75,74,72,71,70,69,68,68,68,68,68,69,70,71,72,74,75,77,79,81,83,86,88,91,93,96,99,102,105,108,111,114,118,121,124,128,131,134,138,141,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,142,138,135,131,128,124,121,117,114,110,107,104,101,97,94,91,88,86,83,80,78,75,73,71,69,67,66,64,63,62,62,61,61,61,62,62,63,64,66,67,69,71,73,75,78,80,83,86,88,91,94,97,101,104,107,110,114,117,121,124,128,131,135,138,142,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,139,136,132,128,125,121,118,114,111,107,104,100,97,94,91,87,84,81,78,76,73,70,68,66,64,62,60,59,57,56,56,55,55,55,56,56,57,59,60,62,64,66,68,70,73,76,78,81,84,87,91,94,97,100,104,107,111,114,118,121,125,128,132,136,139,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,130,126,122,119,115,111,108,104,101,97,94,90,87,84,81,77,74,71,69,66,63,61,59,56,55,53,52,50,50,49,49,49,50,50,52,53,55,56,59,61,63,66,69,71,74,77,81,84,87,90,94,97,101,104,108,111,115,119,122,126,130,133,137,141,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,139,135,131,127,124,120,116,113,109,105,102,98,94,91,87,84,80,77,74,71,67,64,62,59,56,54,51,49,47,46,45,44,43,43,43,44,45,46,47,49,51,54,56,59,62,64,67,71,74,77,80,84,87,91,94,98,102,105,109,113,116,120,124,127,131,135,139,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,129,126,122,118,114,110,107,103,99,95,92,88,85,81,77,74,70,67,64,61,57,54,52,49,46,44,42,40,39,38,37,37,37,38,39,40,42,44,46,49,52,54,57,61,64,67,70,74,77,81,85,88,92,95,99,103,107,110,114,118,122,126,129,133,137,141,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,139,135,131,128,124,120,116,112,108,104,101,97,93,89,85,82,78,74,71,67,64,60,57,53,50,47,44,41,38,36,34,32,31,30,30,30,31,32,34,36,38,41,44,47,50,53,57,60,64,67,71,74,78,82,85,89,93,97,101,104,108,112,116,120,124,128,131,135,139,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,142,138,134,130,126,122,118,115,111,107,103,99,95,91,87,84,80,76,72,68,65,61,57,54,50,47,43,40,37,34,31,29,27,25,24,24,24,25,27,29,31,34,37,40,43,47,50,54,57,61,65,68,72,76,80,84,87,91,95,99,103,107,111,115,118,122,126,130,134,138,142,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,129,125,121,117,113,109,106,102,98,94,90,86,82,78,74,70,66,63,59,55,51,48,44,40,37,33,30,27,24,22,20,18,18,18,20,22,24,27,30,33,37,40,44,48,51,55,59,63,66,70,74,78,82,86,90,94,98,102,106,109,113,117,121,125,129,133,137,141,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,129,125,121,117,113,109,105,101,97,93,89,85,81,77,73,69,65,61,57,53,49,46,42,38,34,30,27,23,20,17,14,13,12,13,14,17,20,23,27,30,34,38,42,46,49,53,57,61,65,69,73,77,81,85,89,93,97,101,105,109,113,117,121,125,129,133,137,141,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,140,136,132,128,124,120,116,112,108,104,100,96,92,88,84,80,76,72,68,64,60,56,52,48,44,40,36,33,29,25,21,17,13,10,7,6,7,10,13,17,21,25,29,33,36,40,44,48,52,56,60,64,68,72,76,80,84,88,92,96,100,104,108,112,116,120,124,128,132,136,140,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,140,136,132,128,124,120,116,112,108,104,100,96,92,88,84,80,76,72,68,64,60,56,52,48,44,40,36,32,28,24,20,16,12,8,4,0,4,8,12,16,20,24,28,32,36,40,44,48,52,56,60,64,68,72,76,80,84,88,92,96,100,104,108,112,116,120,124,128,132,136,140,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,140,136,132,128,124,120,116,112,108,104,100,96,92,88,84,80,76,72,68,64,60,56,52,48,44,40,36,33,29,25,21,17,13,10,7,6,7,10,13,17,21,25,29,33,36,40,44,48,52,56,60,64,68,72,76,80,84,88,92,96,100,104,108,112,116,120,124,128,132,136,140,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,129,125,121,117,113,109,105,101,97,93,89,85,81,77,73,69,65,61,57,53,49,46,42,38,34,30,27,23,20,17,14,13,12,13,14,17,20,23,27,30,34,38,42,46,49,53,57,61,65,69,73,77,81,85,89,93,97,101,105,109,113,117,121,125,129,133,137,141,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,129,125,121,117,113,109,106,102,98,94,90,86,82,78,74,70,66,63,59,55,51,48,44,40,37,33,30,27,24,22,20,18,18,18,20,22,24,27,30,33,37,40,44,48,51,55,59,63,66,70,74,78,82,86,90,94,98,102,106,109,113,117,121,125,129,133,137,141,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,142,138,134,130,126,122,118,115,111,107,103,99,95,91,87,84,80,76,72,68,65,61,57,54,50,47,43,40,37,34,31,29,27,25,24,24,24,25,27,29,31,34,37,40,43,47,50,54,57,61,65,68,72,76,80,84,87,91,95,99,103,107,111,115,118,122,126,130,134,138,142,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,139,135,131,128,124,120,116,112,108,104,101,97,93,89,85,82,78,74,71,67,64,60,57,53,50,47,44,41,38,36,34,32,31,30,30,30,31,32,34,36,38,41,44,47,50,53,57,60,64,67,71,74,78,82,85,89,93,97,101,104,108,112,116,120,124,128,131,135,139,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,129,126,122,118,114,110,107,103,99,95,92,88,85,81,77,74,70,67,64,61,57,54,52,49,46,44,42,40,39,38,37,37,37,38,39,40,42,44,46,49,52,54,57,61,64,67,70,74,77,81,85,88,92,95,99,103,107,110,114,118,122,126,129,133,137,141,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,139,135,131,127,124,120,116,113,109,105,102,98,94,91,87,84,80,77,74,71,67,64,62,59,56,54,51,49,47,46,45,44,43,43,43,44,45,46,47,49,51,54,56,59,62,64,67,71,74,77,80,84,87,91,94,98,102,105,109,113,116,120,124,127,131,135,139,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,137,133,130,126,122,119,115,111,108,104,101,97,94,90,87,84,81,77,74,71,69,66,63,61,59,56,55,53,52,50,50,49,49,49,50,50,52,53,55,56,59,61,63,66,69,71,74,77,81,84,87,90,94,97,101,104,108,111,115,119,122,126,130,133,137,141,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,139,136,132,128,125,121,118,114,111,107,104,100,97,94,91,87,84,81,78,76,73,70,68,66,64,62,60,59,57,56,56,55,55,55,56,56,57,59,60,62,64,66,68,70,73,76,78,81,84,87,91,94,97,100,104,107,111,114,118,121,125,128,132,136,139,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,142,138,135,131,128,124,121,117,114,110,107,104,101,97,94,91,88,86,83,80,78,75,73,71,69,67,66,64,63,62,62,61,61,61,62,62,63,64,66,67,69,71,73,75,78,80,83,86,88,91,94,97,101,104,107,110,114,117,121,124,128,131,135,138,142,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,134,131,128,124,121,118,114,111,108,105,102,99,96,93,91,88,86,83,81,79,77,75,74,72,71,70,69,68,68,68,68,68,69,70,71,72,74,75,77,79,81,83,86,88,91,93,96,99,102,105,108,111,114,118,121,124,128,131,134,138,141,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,134,131,128,124,121,118,115,112,109,106,103,100,98,95,93,90,88,86,84,82,81,79,78,77,76,75,74,74,74,74,74,75,76,77,78,79,81,82,84,86,88,90,93,95,98,100,103,106,109,112,115,118,121,124,128,131,134,138,141,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,134,131,128,125,122,119,116,113,110,108,105,102,100,98,95,93,91,89,88,86,85,84,82,82,81,80,80,80,80,80,81,82,82,84,85,86,88,89,91,93,95,98,100,102,105,108,110,113,116,119,122,125,128,131,134,138,141,143,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,135,132,129,126,123,120,117,115,112,110,107,105,103,100,98,97,95,93,92,90,89,88,87,87,86,86,86,86,86,87,87,88,89,90,92,93,95,97,98,100,103,105,107,110,112,115,117,120,123,126,129,132,135,138,141,143,143,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,142,139,136,133,130,127,125,122,119,117,114,112,110,108,106,104,102,100,99,97,96,95,94,93,93,92,92,92,92,92,93,93,94,95,96,97,99,100,102,104,106,108,110,112,114,117,119,122,125,127,130,133,136,139,142,143,143,143,143,143,143,143,143,143,143},
{143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,143,141,138,135,132,130,127,125,122,120,118,116,114,112,110,108,107,105,104,103,102,101,100,100,99,99,99,99,99,100,100,101,102,103,104,105,107,108,110,112,114,116,118,120,122,125,127,130,132,135,138,141,143,143,143,143,143,143,143,143,143,143,143,143} };
static void pond_profile_build(const PondSnap& q) {
    int weight[8]; u32 inc[8]; u32 phase0[8]; int wsum = 0;
    int geom_factor = 179 + ((q.geometry * 200) >> 7);  // q8, .70..1.31
    int arrive_span = 250 + q.bloom * 18;
    for (int i = 0; i < 8; ++i) {
        const PeaceMode& md = q.modes[i];
        int rank = 0;
        for (int j = 0; j < 8; ++j)
            if (q.modes[j].onset_idx < md.onset_idx) ++rank;
        int arrive_at = (arrive_span * rank) >> 3;
        int dur = 180 + q.bloom * 5;
        int arrived = 256;
        if (!q.rest) {
            int t = q.age_ms - arrive_at;
            arrived = t <= 0 ? 0 : t >= dur ? 256 : sdiv(t * 256, dur);
            arrived = 90 + (((arrived * arrived) >> 8) * 166 >> 8);
        }
        int w = isqrt_i(md.gain) * 28;
        int lg = log2_q8(md.ratio_q10);
        if (lg > 0) {  // material dims overtones
            int dim = (q.material * lg) >> 10;
            if (dim > 120) dim = 120;
            w = w * (256 - dim) >> 8;
        }
        weight[i] = w * arrived >> 8;
        wsum += weight[i];
        int sqrt_ratio = isqrt_i(md.ratio_q10 << 6);  // q8 sqrt(ratio), 255 at most
        inc[i] = (u32)(((300000 * geom_factor) >> 8) * sqrt_ratio);
        u32 omega = 820000u + (u32)(lg * 1335);       // phase / ms
        phase0[i] = (u32)md.pan * 16777216u - (u32)q.age_ms * omega;
    }
    int scale = wsum > 0 ? sdiv(65536, wsum) : 0;      // q8 normalise
    int wf = 34 + sdiv(q.age_ms * (90 + q.bloom), 1000);
    if (q.rest) wf = 150;
    for (int r = 0; r < POND_R; ++r) {
        if (r >= 144) { pond_profile[r] = 0; continue; }
        int sum = 0;
        for (int i = 0; i < 8; ++i)
            if (weight[i])
                sum += weight[i] * (POND_SINE[((phase0[i] + inc[i] * (u32)r) >> 24) & 255u] >> 7);
        int f = (sum >> 8) * scale >> 8;               // ~ -256..256
        int damp = 256 - ((r * (70 + q.material)) >> 8);
        if (damp < 0) damp = 0;
        int env = 256;
        if (r > wf) { env = 256 - ((r - wf) << 2); if (env < 0) env = 0; }
        if (r > 92) { int e = (128 - r) * 7; if (e < env) env = e < 0 ? 0 : e; }
        pond_profile[r] = f * damp >> 8;
        pond_profile[r] = pond_profile[r] * env >> 8;
    }
    // Crest normalise: modal phases cancel at some ages; keep the
    // surface brightness steady and let the bands move instead.
    int peak = 0;
    for (int r = 0; r < 144; ++r) {
        int a = pond_profile[r] < 0 ? -pond_profile[r] : pond_profile[r];
        if (a > peak) peak = a;
    }
    if (peak > 0) {
        int gain = sdiv(230 * 256, peak);
        if (gain > 512) gain = 512;
        for (int r = 0; r < 144; ++r)
            pond_profile[r] = pond_profile[r] * gain >> 8;
    }
    (void)wf;
}
// One horizontal slice of the mask (rows y0..y1 of the pond box).
static void pond_build_slice(const PondSnap& q, unsigned char* mask, int y0, int y1) {
    int gy0 = y0 >> 2, gy1 = (y1 - 1) / POND_CELL + 2;
    if (gy1 > POND_GH) gy1 = POND_GH;
    for (int gy = gy0; gy < gy1; ++gy) {
        int y = POND_Y + gy * POND_CELL;
        (void)y;
        int sep_steps = (q.sep + 2) >> 2;
        for (int gx = 0; gx < POND_GW; ++gx) {
            int r1 = POND_RTAB[gy][gx + 21];
            int r2 = POND_RTAB[gy][gx + 21 - sep_steps];
            int val = pond_profile[r1] + (pond_profile[r2] * q.couple_w >> 8);
            int a = val < 0 ? -val : val;
            int dens = ((a * a >> 8) - 8) * q.amp >> 8;
            if (q.room > 5 && !q.rest) {
                int dr = r1 - q.room_r; if (dr < 0) dr = -dr;
                if (dr < 3) dens += (q.room * 3 >> 2) - dr * 8;
                if (q.room > 66) {
                    int dr2 = r1 - (q.room_r - 14); if (dr2 < 0) dr2 = -dr2;
                    if (dr2 < 3) dens += (q.room >> 2) - dr2 * 6;
                }
            }
            pond_grid[gy][gx] = (short)(dens < 0 ? 0 : dens > 212 ? 212 : dens);
        }
    }
    const unsigned char (*mat)[4] = pond_screen(q.voice);
    for (int y = y0; y < y1; ++y) {
        int gy = y >> 2, fy = y & 3;
        const short* r0 = pond_grid[gy];
        const short* r1 = pond_grid[gy + 1 < POND_GH ? gy + 1 : gy];
        unsigned char* out = mask + y * POND_W;
        int t0 = mat[y & 3][0] + 8, t1 = mat[y & 3][1] + 8;
        int t2 = mat[y & 3][2] + 8, t3 = mat[y & 3][3] + 8;
        int left = r0[0] + (((r1[0] - r0[0]) * fy) >> 2);
        for (int gx = 0; gx < POND_W / 4; ++gx, out += 4) {
            int right = r0[gx + 1] + (((r1[gx + 1] - r0[gx + 1]) * fy) >> 2);
            int d = right - left;
            if (left <= 8 && right <= 8) { out[0]=out[1]=out[2]=out[3]=0; left = right; continue; }
            int dens0 = left, dens1 = left + (d >> 2);
            int dens2 = left + (d >> 1), dens3 = left + ((d * 3) >> 2);
            out[0] = dens0 > t0 ? (unsigned char)(64 + ((dens0 * 3) >> 2)) : 0;
            out[1] = dens1 > t1 ? (unsigned char)(64 + ((dens1 * 3) >> 2)) : 0;
            out[2] = dens2 > t2 ? (unsigned char)(64 + ((dens2 * 3) >> 2)) : 0;
            out[3] = dens3 > t3 ? (unsigned char)(64 + ((dens3 * 3) >> 2)) : 0;
            left = right;
        }
    }
}
static void paint_scene() {
    int bloom = clampi(pv[P_BLOOM], 0, 100), material = clampi(pv[P_MATERIAL], 0, 100);
    int geometry = clampi(pv[P_GEOMETRY], 0, 100), couple = clampi(pv[P_COUPLE], 0, 100);
    int decay = clampi(pv[P_DECAY], 0, 100), body = clampi(pv[P_BODY], 0, 100);
    int room = clampi(pv[P_ROOM], 0, 100);
    int still = (edit_copy[fslot].flags & PEACE_STILL) ? 1 : 0;
    int voice = clampi((int)edit_base[fslot], 0, 7);
    u32 ms = fr->ms;
    u32 was = op1f_mask();
    int level = (int)peace_act_level[fslot]; peace_act_level[fslot] = 0;
    op1f_unmask(was);
    level_smooth += (level - level_smooth) >> 3;
    if (level_smooth < 0) level_smooth = 0;
    // A note sends a wavefront out, at most every two seconds: a busy
    // hand must not make the pond flicker. The level alone starts one
    // too, for a note whose bloom outlasts the check below.
    u32 notes = peace_act_notes[fslot];
    int begun = notes != notes_seen[fslot]; notes_seen[fslot] = notes;
    int fresh = note_live ? begun && ms - note_ms > 2000u : begun || level > 900;
    if (fresh) {
        note_live = 1; note_ms = ms;
        if (still) still_frozen_age = 900;
    }
    if (note_live && level_smooth < 60 && ms - note_ms > 600u) note_live = 0;
    if (still && !still_was)
        still_frozen_age = note_live ? (int)(ms - note_ms) : 900;
    still_was = still;
    int age = note_live ? (int)(ms - note_ms) : 1250;
    if (still) age = still_frozen_age;
    // dirty: anything that re-forms the surface, or ripple time
    // advancing while a note rings (and still is off).
    if (!pond.built) pond.dirty = 1;
    int cur[P_COUNT];
    cur[P_BLOOM] = bloom; cur[P_MATERIAL] = material; cur[P_GEOMETRY] = geometry;
    cur[P_COUPLE] = couple; cur[P_VOICE] = voice; cur[P_DECAY] = decay;
    cur[P_BODY] = body; cur[P_ROOM] = room;
    for (int i = 0; i < P_COUNT; ++i)
        if (cur[i] != pond.last[i]) { pond.last[i] = cur[i]; pond.dirty = 1; }
    if (voice != pond.last_voice || still != pond.last_still
        || (help_held ? 1 : 0) != pond.last_help || note_live != pond.last_live) {
        pond.last_voice = voice; pond.last_still = still;
        pond.last_help = help_held ? 1 : 0; pond.last_live = note_live;
        pond.dirty = 1;
    }
    if (note_live && !still) pond.dirty = 1;
    if (pond.slice == 0 && pond.dirty) {
        PondSnap& q = pond.snap;
        q.bloom = bloom; q.material = material; q.geometry = geometry;
        q.couple = couple; q.decay = decay; q.body = body; q.room = room;
        q.voice = voice; q.still = still; q.help = help_held ? 1 : 0;
        q.age_ms = age; q.rest = note_live ? 0 : 1;
        for (int i = 0; i < 8; ++i) q.modes[i] = edit_copy[fslot].modes[i];
        q.sep = (couple * 9) >> 4;                     // 0..56 px
        q.couple_w = 40 + ((couple * 140) >> 7);       // 40..149 q8
        q.room_r = 54 + sdiv(age, 28); if (q.room_r > 88) q.room_r = 88;
        int tau = 700 + decay * 28;
        int persist = note_live ? sdiv(256 * tau, tau + age) : 0;
        int amp = 92 + (persist * (190 + body) >> 8) + (still ? 36 : 0);
        amp += level_smooth >> 9;
        if (amp > 255) amp = 255;
        if (help_held) amp = amp * 3 >> 3;
        q.amp = amp;
        pond_profile_build(q);
        pond.dirty = 0;
        pond.slice = 1;
    }
    if (pond.slice > 0) {
        int y0 = (pond.slice - 1) * (POND_H / 4);
        pond_build_slice(pond.snap, pond_mask[0], y0, y0 + POND_H / 4);
        if (++pond.slice > 4) {
            pond.slice = 0; pond.front ^= 1; pond.built = 1;
            pond.version += 1u;
            pond.ink = VOICE_INK[pond.snap.voice][1];
        }
    }
    // Held picture (base 33, Tympan's route): the pond bbox is pure
    // black ground only, so erasing it and repainting the mask is
    // the identical picture. Unchanged front in this buffer: no
    // paint at all -- idle costs nothing, playing paints every
    // fourth frame when the sliced build swaps.
    unsigned pic = op1f_frame_picture(fr) & 1u;
    int is_held = op1f_frame_held(fr) != 0;
    if (pond.built && (!is_held || !pond.painted_ok[pic]
                       || pond.painted_ver[pic] != pond.version
                       || pond.painted_ink[pic] != pond.ink)) {
        if (is_held && !help_held)  // help text lives in the bbox: no erase
            op1f_paint_box(fr->canvas, POND_X, POND_Y, POND_W, POND_H,
                           OP1F_COLOUR(0, 0, 0));
        op1f_paint_mask(fr->canvas, POND_X, POND_Y, POND_W, POND_H,
                        pond_mask[0], POND_W, pond.ink);
        // Source point, and the couple source when it separates.
        int core = 3 + sdiv(body, 28) + (level_smooth >> 12);
        if (core > 8) core = 8;
        op1f_paint_box(fr->canvas, POND_CX - (core >> 1), POND_CY - (core >> 1),
                       core, core, still ? BONE : VOICE_INK[voice][note_live ? 0 : 1]);
        int sep = (couple * 9) >> 4;
        if (sep > 10 && !help_held)
            op1f_paint_box(fr->canvas, POND_CX + sep - 1, POND_CY - 1, 3, 3,
                           VOICE_INK[voice][2]);
        pond.painted_ver[pic] = pond.version;
        pond.painted_ink[pic] = pond.ink;
        pond.painted_ok[pic] = 1;
    }
}

extern "C" void peace_frame(const Op1fFrame* now) OP1F_NAMED("peace_frame");
extern "C" void peace_frame(const Op1fFrame* now) {
    if (!now || now->bytes < (u32)FRAME_LEVEL_4) return;
    static u32 inited = 0;
    if (!inited) { inited = 1; for (u32 s = 0; s < 8u; ++s) { seen_voice[s] = 99u; edit_base[s] = 0u; } }
    u32 riding = op1f_riding(&op1f_card_peace, ASK);
    for (u32 slot = 0; slot < 8u; ++slot) {
        if (!(riding & (1u << slot))) {  // another engine: still ends here
            seen_voice[slot] = 99u; edit_copy[slot].flags = 0; continue;
        }
        int voice = 0;
        if (op1f_param_get(&op1f_card_peace, ASK, slot, P_VOICE, &voice) != 0) continue;
        voice = clampi(voice, 0, 7);
        if ((u32)voice != seen_voice[slot]) set_voice(slot, voice, 0);
    }
    if (now->disk) return;
    u32 how = shown_flags, where = shown_slot;
    if (now->page != &op1f_card_peace || where >= 8u || !(how & (u32)OP1F_SHOWN_UP)) return;
    if (!page.tried) {
        page.tried = 1;
        picture = op1f_picture(&op1f_card_peace, "peace.svg");
        if (picture) {
            op1f_text_set(picture, "peaceBrand", "PEACE", 0, OP1F_LEFT);
            corners_make_texts();
            page.cache_voice = -1;
        }
    }
    if (!page.stood) page.stood = op1f_page_stand_in(&op1f_card_peace, ASK, picture) != 0;
    if (op1f_hold_1) op1f_page_hold(&op1f_card_peace, ((how & (u32)OP1F_SHOWN_OFF) || help_held || (page.tried && !picture)) ? 1u : 0u);
    spend_turns(where);
    for (;;) {
        u32 was = op1f_mask();
        if (clicks_read == clicks_next) { op1f_unmask(was); break; }
        Click c = clicks[clicks_read & 15u]; clicks_read = clicks_read + 1u;
        op1f_unmask(was);
        if (c.slot == where && (c.axis & 8u)) {
            edit_copy[where].flags ^= (u8)PEACE_STILL;
            publish(where);
        }
    }
    fr = now; fslot = where;
    for (u32 i = 0; i < (u32)P_COUNT; ++i) {
        int v = 0;
        if (op1f_param_heard(&op1f_card_peace, ASK, where, i, &v) != 0
            && op1f_param_get(&op1f_card_peace, ASK, where, i, &v) != 0) v = 0;
        pv[i] = v;
        int k = kv[i];
        if (op1f_param_get(&op1f_card_peace, ASK, where, i, &k) == 0) kv[i] = k;
    }
    if (picture && page.cache_voice != (int)edit_base[where]) {
        page.cache_voice = (int)edit_base[where];
        op1f_text_set(picture, "peacePresetName",
                      PEACE_PRESET_CAPS[edit_base[where] < 8u ? edit_base[where] : 0u],
                      220, OP1F_CENTRE);
    }
    if (now->canvas && !(how & (u32)OP1F_SHOWN_OFF)) {
        update_help();
        paint_scene();
        update_corners(help_held ? 1 : 0);
    }
    if ((how & (u32)OP1F_SHOWN_OFF) && now->canvas) {
        pond.painted_ok[0] = pond.painted_ok[1] = 0;
        update_corners(1);
        op1f_paint_text(now->canvas, 164, 103, "switched off", OP1F_COLOUR(0xcc, 0x1f, 0x00), 2);
    }
}
