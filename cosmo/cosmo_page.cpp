// cosmo's page (see cosmo.cpp for the sound), painted by the pack on the base's blank page, in two pages of its own:
//
//   page one, the squiggle: the wave the sound plays, as a fat line, drawn at the bend the note has right now. The
//   eight values are in the picture, not written on it: BEND is the handle on the wave's knee, WAVE the row of
//   eight glyphs with its slider, SWEEP the little curve the bend travels along, KEY the keyboard's tilt, DETUNE the
//   second line slipping away from the first, DOUBLE how solid that line is, CHORUS the red echo, VIB the quiver.
//   The unit turns these (they are the sound's eight knobs); a corner word per knob names it, and flips to the
//   shift layer's while shift is held.
//
//   page two, one encoder press away: eight more settings that the card has no room for (cosmo.h, CosExtra). The
//   pack takes the turns here. They are drawn in the same manner: the response curve of BEND, SWEEP's length, the
//   range of DETUNE, the stereo spread, the velocity's reach, the chorus and vibrato rates.
//
// Two rules hold on both pages. A press on any encoder swaps the page, and a press never edits anything. Shift
// with a press is the unit's. The only words ever painted are the four corner words (and a touched knob's word goes
// white for a moment); no number is shown.

#include "build_r6e_card.h"
#include "cosmo.h"

extern "C" const Op1fCard op1f_card_cosmo OP1F_NAMED("op1f_card_cosmo");

enum { ASK = 0, FRAME_LEVEL_4 = 40, SAID_MOST = 16, SEGMENTS = 64, GLYPH_POINTS = 13 };

static const char LOG_FILE[] = "op1f/cosmo_page.cpp";

static const char* const WORD[2][2][4] = {                 // page, layer, knob (blue, ochre, grey, red)
    { { "BEND", "SWEEP", "DETUNE", "CHORUS" }, { "WAVE", "KEY", "DOUBLE", "VIB" } },
    { { "CURVE", "SETTLE", "SPAN", "CH RATE" }, { "PARTNER", "VELOCITY", "SPREAD", "VIB RATE" } },
};

struct Rgb { int r, g, b; };
static const Rgb BLUE = { 0x4c, 0x9b, 0xe0 }, OCHRE = { 0xf0, 0xa6, 0x40 }, GREY = { 0xc8, 0xcc, 0xce }, RED = { 0xff, 0x4b, 0x2b };
static const Rgb WHITE = { 0xf2, 0xf6, 0xf7 }, DIM = { 0x2a, 0x3a, 0x40 }, MID = { 0x4a, 0x60, 0x68 };
static const Rgb KNOB[4] = { BLUE, OCHRE, GREY, RED };

static unsigned colour(const Rgb& c) { return OP1F_COLOUR(c.r, c.g, c.b); }
// `to` shown at t/256 over `from`, as the page has no transparency: a thing that steps back is the colour part way to dark.
static unsigned mixed(const Rgb& from, const Rgb& to, int t) {
    t = t < 0 ? 0 : t > 256 ? 256 : t;
    return OP1F_COLOUR(from.r + (((to.r - from.r) * t) >> 8), from.g + (((to.g - from.g) * t) >> 8), from.b + (((to.b - from.b) * t) >> 8));
}

// ---------------------------------------------------------------- small helpers (frame thread)

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// What shown and input leave for the frame.
static volatile u32 shown_slot = 8, shown_flags;
static volatile u32 page_word = 0;                         // the page, read by the input function
static int turn_acc[4][2];                                 // counts taken by input, spent by the frame
static int turn_rem[4][2];
struct Click { u32 slot, axis; };
static Click clicks[16];
static volatile u32 clicks_next, clicks_read;

extern "C" void cosmo_shown(unsigned where, unsigned how) OP1F_NAMED("cosmo_shown");
extern "C" void cosmo_shown(unsigned where, unsigned how) {
    u32 visible = (how & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) == (u32)OP1F_SHOWN_UP;
    u32 was = op1f_mask();
    if (where != shown_slot || !visible) clicks_read = clicks_next;
    shown_slot = where;
    shown_flags = how;
    op1f_unmask(was);
}

extern "C" int cosmo_input(const Op1fInput* e) OP1F_NAMED("cosmo_input");
extern "C" int cosmo_input(const Op1fInput* e) {
    if (!e || e->bytes < (u32)FRAME_LEVEL_4 || e->thread != (u32)OP1F_KEY_THREAD || !e->mine
        || shown_slot >= 8u || (shown_flags & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) != (u32)OP1F_SHOWN_UP) return 0;
    if (e->what == (u32)OP1F_TURN && e->key < 4u) {
        if (page_word == 0u) return 0;                     // on page one the unit turns the values
        u32 was = op1f_mask();
        int& acc = turn_acc[e->key][e->shift ? 1 : 0];
        acc += e->turn;
        if (acc > 400000) acc = 400000;
        if (acc < -400000) acc = -400000;
        op1f_unmask(was);
        return 1;
    }
    if (e->shift || e->key < 54u || e->key > 57u) return 0;
    if (e->what == (u32)OP1F_UP) return 1;
    if (e->what != (u32)OP1F_DOWN) return 0;
    u32 was = op1f_mask();
    u32 at = clicks_next;
    if (at - clicks_read < 16u) {
        clicks[at & 15u].slot = shown_slot;
        clicks[at & 15u].axis = e->key - 54u;
        clicks_next = at + 1u;
    }
    op1f_unmask(was);
    return 1;
}

// ---------------------------------------------------------------- the page's own state

static CosExtra extra_copy[8];
static u32 extra_seen;                                     // the slots that rode cosmo at the last frame
static struct {
    u32 inited, stood, said, lines;
    u32 pg;                                                // 0 the squiggle, 1 page two
    u32 touch_ms;                                          // when a knob last turned (page two), and which:
    int touch_axis, touch_layer;
    u32 act_stamp, act_ms;                                 // the sound's last render count, and when it moved
    u32 cost_ms;                                           // when the render's cost was last logged
    u32 last_ms;
    u32 slip;                                              // line 2's drift against line 1, a phase
    u32 scroll;                                            // the wave's own drift
    u32 ch_phase, vib_phase;                               // page two's pendulum and zigzag
    const char* word[4];                                   // the words set into the picture (by address)
    int hot[4];
    void* node_word[4], * node_hot[4], * node_off;
    int off_shown;
} page;

static int pv[P_COUNT];
static void* picture;
static const Op1fFrame* fr;
static u32 fslot;
static int ffresh;

// The render's cost, every 16 s while anything sounded: the audio thread may not log, so the page takes the guard's
// peak (cosmo.cpp, the cost guard) and says it.
enum { COST_LOG_MS = 16000 };

static void say_cost(u32 ms) {
    if (ms - page.cost_ms < (u32)COST_LOG_MS) return;
    page.cost_ms = ms;
    u32 was = op1f_mask();
    u32 peak = cosmo_act_peak_cycles;
    cosmo_act_peak_cycles = 0;
    op1f_unmask(was);
    if (peak) op1f_log(3, LOG_FILE, 4, "cosmo: costliest render %u cycles in the last 16 s; the cost guard has stepped in %u times",
                       peak, (u32)cosmo_act_trips);
}

static void say_page(u32 how, u32 where) {
    u32 up = how & (u32)OP1F_SHOWN_UP, off = how & (u32)OP1F_SHOWN_OFF;
    u32 said = up ? (up | off | ((where & 7u) << 4)) : 0u;
    if (said == page.said) return;
    page.said = said;
    if (++page.lines > (u32)SAID_MOST) return;
    if (up) op1f_log(3, LOG_FILE, 1, "cosmo: its page is on the screen for synth %u, switched %s", (where & 7u) + 1u, off ? "off" : "on");
    else op1f_log(3, LOG_FILE, 2, "cosmo: its page is no longer on the screen");
}

// ---------------------------------------------------------------- edits (page two)

static int take_steps(u32 axis, int fine) {
    u32 was = op1f_mask();
    int counts = turn_acc[axis][fine];
    turn_acc[axis][fine] = 0;
    op1f_unmask(was);
    int total = turn_rem[axis][fine] + counts;
    int steps = (int)cos_udiv((u32)(total < 0 ? -total : total), 1024u);
    if (total < 0) steps = -steps;
    turn_rem[axis][fine] = total - steps * 1024;
    return steps;
}

// The turns of page two: knob a turns setting 2a, with shift 2a + 1 (cosmo.h). Two steps of the setting a click.
static void apply_turns(u32 slot) {
    CosExtra& x = extra_copy[slot];
    bool changed = false;
    for (u32 a = 0; a < 4u; ++a)
        for (u32 layer = 0; layer < 2u; ++layer) {
            int steps = take_steps(a, (int)layer);
            if (!steps) continue;
            u8& field = x.v[a * 2u + layer];
            int moved = clampi((int)field + steps * 2, 0, 100);
            if (moved != (int)field) { field = (u8)moved; changed = true; }
            page.touch_axis = (int)a;
            page.touch_layer = (int)layer;
            page.touch_ms = fr->ms;
        }
    if (changed) cosmo_extra_publish(slot, &x);
}

// ---------------------------------------------------------------- painting

static void disc(void* cv, int cx, int cy, int r, unsigned c) {
    for (int dy = -r; dy <= r; ++dy) {
        int w = 0;
        while ((w + 1) * (w + 1) + dy * dy <= r * r) ++w;
        op1f_paint_box(cv, cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}

static void ring(void* cv, int cx, int cy, int r, int width, unsigned c) {
    static const int P[12][2] = { { 64, 0 }, { 55, 32 }, { 32, 55 }, { 0, 64 }, { -32, 55 }, { -55, 32 }, { -64, 0 }, { -55, -32 },
                                  { -32, -55 }, { 0, -64 }, { 32, -55 }, { 55, -32 } };
    for (int i = 0; i < 12; ++i) {
        int j = i == 11 ? 0 : i + 1;
        op1f_paint_line(cv, cx + ((P[i][0] * r) >> 6), cy + ((P[i][1] * r) >> 6), cx + ((P[j][0] * r) >> 6), cy + ((P[j][1] * r) >> 6), width, c);
    }
}

static void dashed_v(void* cv, int x, int y0, int y1, unsigned c) {
    int a = y0 < y1 ? y0 : y1, b = y0 < y1 ? y1 : y0;
    for (int y = a; y < b; y += 6) op1f_paint_line(cv, x, y, x, y + 3 < b ? y + 3 : b, 1, c);
}

// A trace of `n` points across x0..x1 (y given -32768..32767 about `mid`, `amp` pixels at full scale), as lines.
static void trace(void* cv, const int* y, int n, int x0, int x1, int mid, int amp, int width, unsigned c, int dx, const int* wobble) {
    int px = 0, py = 0;
    for (int i = 0; i < n; ++i) {
        int x = x0 + (int)cos_udiv((u32)((x1 - x0) * i), (u32)(n - 1)) + dx;
        int yy = mid - ((y[i] * amp) >> 15) + (wobble ? wobble[i] : 0);
        if (i) op1f_paint_line(cv, px, py, x, yy, width, c);
        px = x;
        py = yy;
    }
}

// KEY's picture and VELOCITY's: eight bars, the lit one the note playing now.
static void bars(void* cv, int x0, int y0, int h, const int* level_q15, int lit, unsigned col, unsigned lit_col) {
    for (int k = 0; k < 8; ++k) {
        int bh = clampi((level_q15[k] * h) >> 16, 3, h);
        op1f_paint_box(cv, x0 + k * 20, y0 + h - bh, 17, bh, k == lit ? lit_col : col);
    }
}

// The words live in the picture (cosmo.svg): per corner a placeholder in the knob's colour and one in white that
// takes over while the knob was touched. The text is written again only when it changed.
static const char* const WORD_PART[4] = { "cosWord0", "cosWord1", "cosWord2", "cosWord3" };
static const char* const HOT_PART[4] = { "cosHot0", "cosHot1", "cosHot2", "cosHot3" };
static void set_word(int a, const char* w, bool hot) {
    if (!picture || !page.node_word[a]) return;
    const unsigned align = a >= 2 ? (unsigned)OP1F_RIGHT : (unsigned)OP1F_LEFT;
    if (page.word[a] != w) {
        op1f_text_set(picture, WORD_PART[a], w, 0, align);
        op1f_text_set(picture, HOT_PART[a], w, 0, align);
        page.word[a] = w;
    }
    if (page.hot[a] != (int)hot) {
        op1f_show(page.node_word[a], hot ? 0 : 1);
        op1f_show(page.node_hot[a], hot ? 1 : 0);
        page.hot[a] = (int)hot;
    }
}

static void paint_page(void* cv, u32 slot, int shift) {
    const CosExtra& x = extra_copy[slot];
    const int pg = (int)page.pg, layer = shift ? 1 : 0;
    const u32 age = fr->ms - page.touch_ms;
    const bool touched = page.pg == 1u && age < 1400u;
    // a knob's thing is at full strength on its own layer and steps back on the other
    const int FULL = 256, BACK = 90;
    #define STRENGTH(layer_of_knob) ((layer_of_knob) == layer ? FULL : BACK)
    // (a macro, so that it reads as the sentence it is: STRENGTH(1) is how strongly a shift layer's thing is drawn)

    // header: two dots for the page, a third, red, for shift
    disc(cv, 232, 12, 3, pg == 0 ? colour(WHITE) : colour(DIM));
    disc(cv, 246, 12, 3, pg == 1 ? colour(WHITE) : colour(DIM));
    if (shift) disc(cv, 262, 12, 3, colour(RED));

    // the four corner words, in the firmware's own letters (set into the picture only when they change)
    for (int a = 0; a < 4; ++a) {
        bool hot = touched && page.touch_axis == a && page.touch_layer == layer;
        set_word(a, WORD[pg][layer][a], hot);
    }

    // the wave: the sound's bend, as it is now
    const int x0 = 34, x1 = 446, mid = 108, amp = 50;
    u32 pos1 = ((u32)pv[P_WAVE] * 20972u) >> 10;
    u32 pos2 = pos1 + (((u32)x.v[X_PARTNER] * 1966u) >> 8);
    u32 ceiling = cosmo_bend_ceiling((u32)pv[P_BEND], x.v[X_CURVE]);
    u32 d;
    if (ffresh) d = cosmo_act_d;
    else d = (ceiling * cosmo_follow((u32)pv[P_SWEEP], 32767u, 32767u)) >> 15;
    if (d > 32767u) d = 32767u;
    int oct = ffresh ? cosmo_octaves(cosmo_act_step) : 0;
    u32 cyc_q8 = (u32)(410 + clampi(oct + 5, 0, 14) * 40);
    u32 phase_step = cyc_q8 * 174763u;                      // cyc cycles over SEGMENTS: 2^32 x cyc / SEGMENTS

    int ghost[SEGMENTS + 1], w1[SEGMENTS + 1], w2[SEGMENTS + 1], quiver[SEGMENTS + 1];
    cosmo_display_wave(COS_WAVE_SAW, 0u, page.scroll, phase_step, ghost, (u32)SEGMENTS + 1u);
    cosmo_display_morph(pos1, d, page.scroll, phase_step, w1, (u32)SEGMENTS + 1u);
    int dbl = pv[P_DOUBLE], cho = pv[P_CHORUS], vib = pv[P_VIB];
    if (dbl > 0) cosmo_display_morph(pos2, d, page.scroll + page.slip, phase_step, w2, (u32)SEGMENTS + 1u);
    for (int i = 0; i <= SEGMENTS; ++i) {
        int s = cosmo_sine_read(page.vib_phase + (u32)i * 469762048u);   // about seven cycles across
        quiver[i] = (s * vib * 3) >> 20;                    // up to about nine pixels at VIB 100
    }
    unsigned axis_c = colour(DIM);
    op1f_paint_line(cv, x0 - 8, mid, x1 + 8, mid, 1, axis_c);
    op1f_paint_line(cv, x1 + 2, mid - 3, x1 + 8, mid, 1, axis_c);
    op1f_paint_line(cv, x1 + 2, mid + 3, x1 + 8, mid, 1, axis_c);
    trace(cv, ghost, SEGMENTS + 1, x0, x1, mid, (amp * 77) >> 8, 1, colour(DIM), 0, 0);
    if (dbl > 0) {                                          // grey: line 2, its solidness DOUBLE
        int width = 1 + ((dbl * 3) >> 6);
        trace(cv, w2, SEGMENTS + 1, x0, x1, mid, amp, width, mixed(DIM, GREY, ((60 + dbl * 2) * STRENGTH(1)) >> 8), 0, quiver);
    }
    if (cho > 0) {                                          // red: the chorus echo, sliding with its own rate
        int swing = (cosmo_sine_read(page.ch_phase) >> 11) + 16;   // 0..32
        trace(cv, w1, SEGMENTS + 1, x0, x1, mid, amp, 2, mixed(DIM, RED, ((50 + cho * 2) * STRENGTH(0)) >> 8), (cho * (4 + (swing >> 1)) * 655) >> 16, quiver);
    }
    trace(cv, w1, SEGMENTS + 1, x0, x1, mid, amp, 5, colour(WHITE), 0, quiver);

    // blue: the handle on the knee (the lowest point of the wave nearest the middle), with a dashed guide to the axis
    {
        int best = SEGMENTS / 2, by = -1000000;
        int span = clampi((int)cos_udiv(256u * (u32)SEGMENTS, cyc_q8), 8, SEGMENTS);
        for (int i = SEGMENTS / 2 - span / 2; i <= SEGMENTS / 2 + span / 2; ++i) {
            int yy = -w1[clampi(i, 0, SEGMENTS)];
            if (yy > by) { by = yy; best = i; }
        }
        int hx = x0 + (int)cos_udiv((u32)((x1 - x0) * best), (u32)SEGMENTS);
        int hy = mid - ((w1[best] * amp) >> 15) + quiver[best];
        unsigned blue = mixed(DIM, BLUE, pg == 0 ? STRENGTH(0) : 120);
        dashed_v(cv, hx, mid, hy, blue);
        disc(cv, hx, hy, (touched && page.touch_axis == 0) ? 8 : 6, blue);
        ring(cv, hx, hy, 11, 1, blue);
    }

    // the ladder: eight glyphs, the one the WAVE value is on lit, its slider beneath (page two adds line 2's mark)
    {
        const int gx = pg == 0 ? 20 : 112, gy = 30, gw = 13, gp = 5;
        u32 here = pos1 & 2047u;
        for (int k = 0; k < 8; ++k) {
            int g[GLYPH_POINTS];
            cosmo_display_wave((u32)k, 24576u, 0u, 357913942u, g, (u32)GLYPH_POINTS);
            int near_ = (int)(((here + 1024u - ((u32)k << 8)) & 2047u)) - 1024; near_ = near_ < 0 ? -near_ : near_;   // 256 a place
            int lit = near_ < 256 ? 256 - near_ : 0;
            unsigned c = lit > 128 ? mixed(MID, BLUE, pg == 0 ? (layer ? 256 : 220) : 160) : colour(MID);
            int px = 0, py = 0;
            for (int i = 0; i < GLYPH_POINTS; ++i) {
                int xx = gx + k * (gw + gp) + ((gw * i * 341) >> 12);
                int yy = gy + 5 - ((g[i] * 5) >> 15);
                if (i) op1f_paint_line(cv, px, py, xx, yy, lit > 128 ? 2 : 1, c);
                px = xx;
                py = yy;
            }
        }
        int tx = gx + (int)((here * (u32)(gw + gp)) >> 8) + gw / 2;
        if (pos1 == 2047u) tx = gx + gw / 2;
        unsigned tc = (!touched && pg == 0 && layer == 1) ? colour(BLUE) : mixed(DIM, BLUE, pg == 0 ? 190 : 120);
        for (int r = 0; r < 5; ++r) op1f_paint_box(cv, tx - 4 + r, gy + 20 - r, 9 - 2 * r, 1, tc);
        if (pg == 1) {                                      // line 2's mark: hollow, where PARTNER puts it
            int tp = gx + (int)(((pos2 & 2047u) * (u32)(gw + gp)) >> 8) + gw / 2;
            op1f_paint_line(cv, tp - 4, gy + 20, tp + 4, gy + 20, 1, colour(GREY));
            op1f_paint_line(cv, tp - 4, gy + 20, tp, gy + 15, 1, colour(GREY));
            op1f_paint_line(cv, tp + 4, gy + 20, tp, gy + 15, 1, colour(GREY));
        }
    }

    // ochre, bottom left: the curve the bend travels along over a note, and a white dot for the note now
    {
        const int sx = 20, sy = 164, sw = 96, sh = 28;
        // the settling the engine does, one block at a time (SETTLE's own time constant), 43 blocks a step: 32 steps are
        // about two seconds. Slower settling stretches the curve, so SETTLE shows on the page as the curve itself.
        u32 curve_u[33];
        {
            const u32 c = cosmo_decay((u32)x.v[X_SWEEP_TIME]);
            u32 u = 32767u;
            for (int i = 0; i <= 32; ++i) {
                curve_u[i] = u;
                for (int n = 0; n < 43; ++n) u = (u * c) >> 15;
            }
        }
        for (int i = 1; i <= 32; ++i)                       // the settling itself, dim: SETTLE reads here even where SWEEP is 50 and the bend does not move
            op1f_paint_line(cv, sx + ((sw * (i - 1)) >> 5), sy + sh - (int)((curve_u[i - 1] * (u32)sh) >> 15),
                            sx + ((sw * i) >> 5), sy + sh - (int)((curve_u[i] * (u32)sh) >> 15), 1, mixed(DIM, OCHRE, 70));
        int px = sx, py = 0;
        for (int i = 0; i <= 32; ++i) {
            int y = sy + sh - (int)((cosmo_follow((u32)pv[P_SWEEP], curve_u[i], 32767u) * (u32)sh) >> 15);
            int xx = sx + ((sw * i) >> 5);
            if (i) op1f_paint_line(cv, px, py, xx, y, 2, mixed(DIM, OCHRE, pg == 0 ? STRENGTH(0) : 150));
            px = xx;
            py = y;
        }
        u32 u_now = ffresh ? cosmo_act_u : 32767u, h_now = ffresh ? cosmo_act_h : 32767u;
        int at = 0;
        while (at < 32 && curve_u[at] > u_now) ++at;
        int dx = sx + ((sw * at) >> 5);
        int dy = sy + sh - (int)((cosmo_follow((u32)pv[P_SWEEP], u_now, h_now) * (u32)sh) >> 15);
        disc(cv, dx, dy, (touched && page.touch_axis == 1 && page.touch_layer == 0) ? 6 : 4, colour(WHITE));
    }

    // ochre, bottom middle: KEY's tilt (page one) or VELOCITY's reach (page two): eight bars
    {
        int lvl[8];
        int lit = -1;
        if (pg == 0) {
            for (int k = 0; k < 8; ++k) lvl[k] = clampi(32767 + (pv[P_KEY] - 50) * (k - 4) * 98, 4096, 49151);
            if (ffresh) lit = clampi(cosmo_octaves(cosmo_act_step) + 4, 0, 7);
            bars(cv, 170, 166, 28, lvl, lit, mixed(DIM, OCHRE, STRENGTH(1) * 200 / 256), colour(WHITE));
        } else {
            int vel_lit = ffresh ? clampi((int)((cosmo_act_velocity * 8u) >> 7), 0, 7) : -1;
            for (int k = 0; k < 8; ++k) {
                int vel7 = 12 + k * 16;
                int open = clampi(32767 + (vel7 - 90) * x.v[X_VELOCITY] * 4, 4096, 65535);
                lvl[k] = open;
                op1f_paint_box(cv, 170 + k * 20 + 8 - (vel7 >> 5), 160, 1 + (vel7 >> 4), 1 + (vel7 >> 5), colour(MID));
            }
            bars(cv, 170, 170, 26, lvl, vel_lit, mixed(DIM, OCHRE, STRENGTH(1) * 200 / 256), colour(WHITE));
        }
    }

    // grey: the ruler DETUNE's dot sits on (both pages); page two adds SPAN's bracket and SPREAD's pair of dots
    {
        const int rx = 330, rw = 130, ry = 40;
        op1f_paint_line(cv, rx, ry, rx + rw, ry, 1, colour(DIM));
        for (int i = 0; i <= 10; ++i) {
            int tx = rx + ((rw * i * 410) >> 12);
            op1f_paint_line(cv, tx, ry - ((i == 0 || i == 5 || i == 10) ? 4 : 2), tx, ry, 1, colour(MID));
        }
        int half = (int)(((cosmo_span_q8((u32)x.v[X_SPAN]) * (u32)(rw / 2)) >> 10));
        int mid_x = rx + rw / 2;
        if (pg == 1) op1f_paint_line(cv, mid_x - half, ry + 7, mid_x + half, ry + 7, 3, mixed(DIM, GREY, STRENGTH(0)));
        int det = ((pv[P_DETUNE] - 50) * half * 1311) >> 16;
        disc(cv, mid_x + det, ry, 3, pg == 0 ? mixed(DIM, GREY, STRENGTH(0)) : colour(GREY));
        int spr = (x.v[X_SPREAD] * (rw / 2) * 655) >> 16;
        if (pg == 1) disc(cv, mid_x, ry + 22, 3, colour(WHITE));
        if (pg == 1 && spr > 0) {
            ring(cv, mid_x - spr, ry + 22, 3, 1, mixed(DIM, GREY, STRENGTH(1)));
            disc(cv, mid_x + spr, ry + 22, 3, mixed(DIM, GREY, STRENGTH(1)));
        }
    }

    // page two, red: CH RATE's pendulum, VIB RATE's zigzag, both at their own rates
    if (pg == 1) {
        const int pxm = 372, pym = 160;
        int a = cosmo_sine_read(page.ch_phase);             // -32767..32767: the swing
        int reach = 12 + ((x.v[X_CH_RATE] * 14) >> 6) + ((x.v[X_CH_RATE] * 14) >> 7);   // the faster, the wider it swings
        int bx = pxm + ((a * reach) >> 15), by = pym + 26 - (((a < 0 ? -a : a) * 6) >> 15);
        op1f_paint_line(cv, pxm, pym, bx, by, 1, mixed(DIM, RED, STRENGTH(0)));
        disc(cv, bx, by, (touched && page.touch_axis == 3 && page.touch_layer == 0) ? 6 : 4, mixed(DIM, RED, 120 + STRENGTH(0) / 2));
        int px = 0, py = 0;
        for (int i = 0; i <= 24; ++i) {
            int xx = 420 + i * 2;
            int yy = 184 + (cosmo_sine_read(page.vib_phase + (u32)i * (178956971u * (2u + (((u32)x.v[X_VIB_RATE] * 5u) >> 6)))) * 7 >> 15);   // more teeth the faster
            if (i) op1f_paint_line(cv, px, py, xx, yy, 2, mixed(DIM, RED, STRENGTH(1)));
            px = xx;
            py = yy;
        }
    }
    #undef STRENGTH
}

// ---------------------------------------------------------------- the frame

extern "C" void cosmo_frame(const Op1fFrame* now) OP1F_NAMED("cosmo_frame");
extern "C" void cosmo_frame(const Op1fFrame* now) {
    if (!now || now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.inited) {
        page.inited = 1;
        for (u32 s = 0; s < 8u; ++s) for (u32 i = 0; i < (u32)X_COUNT; ++i) extra_copy[s].v[i] = COS_EXTRA_NEUTRAL.v[i];
        page.touch_ms = now->ms - 10000u;
        page.last_ms = now->ms;
    }
    // page two's settings follow the slot: back to neutral when the slot stops riding cosmo
    u32 riding = op1f_riding(&op1f_card_cosmo, ASK);
    for (u32 slot = 0; slot < 8u; ++slot) {
        u32 bit = 1u << slot;
        if ((extra_seen & bit) && !(riding & bit)) {
            for (u32 i = 0; i < (u32)X_COUNT; ++i) extra_copy[slot].v[i] = COS_EXTRA_NEUTRAL.v[i];
            cosmo_extra_publish(slot, &extra_copy[slot]);
        }
    }
    extra_seen = riding & 255u;
    say_cost(now->ms);
    if (now->disk) return;
    u32 how = shown_flags, where = shown_slot;
    say_page(how, where);
    if (now->page != &op1f_card_cosmo || where >= 8u || !(how & (u32)OP1F_SHOWN_UP)) return;
    if (!picture) {
        picture = op1f_picture(&op1f_card_cosmo, "cosmo.svg");
        if (picture) {
            // a placeholder becomes a text at its first use, so the texts are made first and their parts taken after
            for (int a = 0; a < 4; ++a) {
                op1f_text_set(picture, WORD_PART[a], WORD[0][0][a], 0, a >= 2 ? (unsigned)OP1F_RIGHT : (unsigned)OP1F_LEFT);
                op1f_text_set(picture, HOT_PART[a], WORD[0][0][a], 0, a >= 2 ? (unsigned)OP1F_RIGHT : (unsigned)OP1F_LEFT);
                page.word[a] = WORD[0][0][a];
                page.node_word[a] = op1f_text_node(picture, WORD_PART[a]);
                page.node_hot[a] = op1f_text_node(picture, HOT_PART[a]);
                page.hot[a] = 1;                           // not what the next set_word wants: it sets the parts
            }
            op1f_text_set(picture, "cosOff", "switched off", 0, (unsigned)OP1F_CENTRE);
            page.node_off = op1f_text_node(picture, "cosOff");
            if (page.node_off) op1f_show(page.node_off, 0);
        }
    }
    if (picture && !page.stood) page.stood = op1f_page_stand_in(&op1f_card_cosmo, ASK, picture) != 0;
    for (;;) {
        u32 was = op1f_mask();
        if (clicks_read == clicks_next) { op1f_unmask(was); break; }
        Click c = clicks[clicks_read & 15u];
        clicks_read = clicks_read + 1u;
        op1f_unmask(was);
        if (c.slot == where) page.pg ^= 1u;                 // any encoder: the other page
    }
    fr = now;
    fslot = where;
    if (page.pg) apply_turns(where);
    else {
        u32 was = op1f_mask();
        for (u32 a = 0; a < 4u; ++a) { turn_acc[a][0] = 0; turn_acc[a][1] = 0; turn_rem[a][0] = 0; turn_rem[a][1] = 0; }
        op1f_unmask(was);
    }
    page_word = page.pg;
    for (u32 i = 0; i < (u32)P_COUNT; ++i) {
        int v = 0;
        if (op1f_param_heard(&op1f_card_cosmo, ASK, where, i, &v) != 0 && op1f_param_get(&op1f_card_cosmo, ASK, where, i, &v) != 0) v = 0;
        pv[i] = v;
    }
    if (cosmo_act_stamp != page.act_stamp) { page.act_stamp = cosmo_act_stamp; page.act_ms = now->ms; }
    ffresh = (now->ms - page.act_ms < 700u && cosmo_act_slot == where) ? 1 : 0;
    // the drifts: line 2 slips against line 1 at DETUNE's pace, the wave scrolls, the rates turn on page two's pendulum
    u32 dt = now->ms - page.last_ms;
    if (dt > 100u) dt = 100u;
    page.last_ms = now->ms;
    const CosExtra& x = extra_copy[where];
    int det_q8 = ((((pv[P_DETUNE] - 50) * (int)cosmo_span_q8(x.v[X_SPAN])) >> 8) * 5243) >> 10;   // 256 for DETUNE's reach, times 5.12
    page.slip += (u32)((det_q8 * 5872) * (int)dt);
    page.scroll += 770000u * dt;                            // the wave drifts about 0.18 of a cycle a second
    page.ch_phase += cosmo_ch_step(x.v[X_CH_RATE]) * 88u * dt;
    page.vib_phase += cosmo_vib_step(x.v[X_VIB_RATE]) * 88u * dt;
    if (now->canvas) paint_page(now->canvas, where, now->shift ? 1 : 0);
    int off = (how & (u32)OP1F_SHOWN_OFF) ? 1 : 0;
    if (page.node_off && off != page.off_shown) { op1f_show(page.node_off, off); page.off_shown = off; }
}
