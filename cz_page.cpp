// cz's page (see cz.cpp for the sound): one picture, cz.svg, with five scenes
// in it — the panel and one scene a knob, as the pack's design has it. The
// panel is home. Three rules, the same in every scene:
//   - a press goes to that knob's scene (blue the wave, ochre the envelope,
//     grey the lines, red the chorus); the knob of the scene you are in comes
//     home. A press never edits;
//   - a turn edits one of four values, and a turn with shift held one of four
//     more (on the panel the unit's own values 1-4 and 5-8);
//   - the legend at the foot names what each knob turns, and flips to the
//     shift layer while shift is held.
// On the panel the turns go to the unit, whose knobs are the sound's eight
// values; in a scene the pack takes the turns itself and edits the voice's
// definition (kept per slot in this file and published to the sound, see
// cz.h) or, for the values that are knobs wherever you are (detune, vibrato
// depth, chorus mix, envelope rate, balance, level), sets the knob's value
// through the base.
//
// The scenes' still parts are the picture; what moves is moved with
// op1f_move and op1f_show, the words are set into the picture's placeholders
// with op1f_text_set, and the traces that are redrawn whole (the wave, the
// envelope's line, the lines' waves, the chorus's waves) are painted on the
// frame's canvas over the picture, as fret paints its wave.

#include "build_r6e_card.h"
#include "cz.h"

extern "C" const Op1fCard op1f_card_cz OP1F_NAMED("op1f_card_cz");

enum { ASK = 0, FRAME_LEVEL_4 = 40, SAID_MOST = 16 };
enum { SCENE_PANEL = 0, SCENE_WAVE = 1, SCENE_ENV = 2, SCENE_LINES = 3, SCENE_CHORUS = 4 };

static const char LOG_FILE[] = "op1f/cz_page.cpp";
static const char WAVE_NAME[8][12] = { "SAW", "SQUARE", "PULSE", "DOUBLE SINE", "SAW-PULSE", "RES I", "RES II", "RES III" };
static const char WAVE_SHORT[8][7] = { "SAW", "SQR", "PLS", "DSN", "SWP", "R I", "R II", "R III" };
static const char MODE_NAME[4][8] = { "SINGLE", "DUAL", "RING", "NOISE" };

static const unsigned INK = OP1F_COLOUR(0xa8, 0xc8, 0xcf);
static const unsigned DIMC = OP1F_COLOUR(0x54, 0x70, 0x7a);
static const unsigned OCHREC = OP1F_COLOUR(0xc9, 0x9a, 0x5b);
static const unsigned REDC = OP1F_COLOUR(0xe5, 0x28, 0x17);

// The picture's text parts that come in numbered rows.
static const char* const GLYPH_PART[8] = { "czGlyphName0", "czGlyphName1", "czGlyphName2", "czGlyphName3",
                                           "czGlyphName4", "czGlyphName5", "czGlyphName6", "czGlyphName7" };
static const char* const STEP_PART[8] = { "czStepName0", "czStepName1", "czStepName2", "czStepName3",
                                          "czStepName4", "czStepName5", "czStepName6", "czStepName7" };

// The traces: 48 segments across, and the phase a point advances to show four
// cycles (the wave scene) or three (the lines scene) over the row.
enum { TRACE_SEGMENTS = 48 };
static const u32 TRACE_FOUR_CYCLES = 357913942u;           // 2^32 / 12
static const u32 TRACE_THREE_CYCLES = 268435456u;          // 2^32 / 16

// ---------------------------------------------------------------- small helpers (frame thread)

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// v wrapped into 0..n-1, for a turn's possibly negative step count; worked
// unsigned, as the base offers no signed remainder name.
static u32 wrap_n(int v, u32 n) {
    u32 x = (u32)(v + (int)(n << 12));
    return x - cz_udiv(x, n) * n;
}

struct Str {
    char buf[36];
    u32 at;
    Str() : at(0) { buf[0] = 0; }
    void put(const char* s) { while (*s && at < 34u) buf[at++] = *s++; buf[at] = 0; }
    void num(u32 n) {
        char d[8];
        u32 k = 0;
        if (!n) { put("0"); return; }
        while (n && k < 8u) { u32 t = 0; while (n >= 10u) { n -= 10u; ++t; } d[k++] = (char)('0' + n); n = t; }
        while (k) { char c[2] = { d[--k], 0 }; put(c); }
    }
    void snum(int n) { if (n < 0) { put("-"); num((u32)-n); } else num((u32)n); }
    void signed_n(int n) { if (n > 0) put("+"); snum(n); }
};

// A text set into the picture, only when it changes (the base reads a set
// that changes nothing as a reason to draw again). Each slot keeps its own
// copy of the part's name: a name may be built in a caller's buffer.
enum { TEXT_SLOTS = 80, TEXT_NAME_MOST = 24, TEXT_VALUE_MOST = 36 };
struct TextSlot { char name[TEXT_NAME_MOST]; char last[TEXT_VALUE_MOST]; };
static TextSlot text_cache[TEXT_SLOTS];
static u32 text_count;
static void* picture;

static int streq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static void copy_text(char* to, const char* from, u32 room) {
    u32 k = 0;
    while (from[k] && k + 1u < room) { to[k] = from[k]; ++k; }
    to[k] = 0;
}

static TextSlot* text_slot(const char* name) {
    for (u32 i = 0; i < text_count; ++i) if (streq(text_cache[i].name, name)) return &text_cache[i];
    if (text_count >= (u32)TEXT_SLOTS) return 0;
    TextSlot* s = &text_cache[text_count++];
    copy_text(s->name, name, TEXT_NAME_MOST);
    s->last[0] = 0;
    return s;
}

static void set_text(const char* name, const char* value, int width, unsigned align) {
    if (!picture) return;
    TextSlot* slot = text_slot(name);
    if (slot && streq(slot->last, value)) return;
    if (op1f_text_set(picture, name, value, width, align) > 0 && slot) copy_text(slot->last, value, TEXT_VALUE_MOST);
}

static void move_to(void* part, int dx, int dy) {
    if (!part) return;
    int m[9] = { 1024, 0, 0, 0, 1024, 0, dx * 1024, dy * 1024, 1024 };
    op1f_move(part, m);
}
static void scale_x_about(void* part, int sx, int about) {   // sx in 1024ths
    if (!part) return;
    int m[9] = { sx, 0, 0, 0, 1024, 0, about * 1024 - about * sx, 0, 1024 };
    op1f_move(part, m);
}
static void scale_y_about(void* part, int sy, int about) {
    if (!part) return;
    int m[9] = { 1024, 0, 0, 0, sy, 0, 0, about * 1024 - about * sy, 1024 };
    op1f_move(part, m);
}
static void show_part(void* part, int on) { if (part) op1f_show(part, on); }

// ---------------------------------------------------------------- what shown and input leave

static volatile u32 shown_slot = 8, shown_flags;
static volatile u32 scene_word = 0;                        // the scene, read by the input function
static int turn_acc[4][2];                                 // counts taken by input, spent by the frame
static int turn_rem[4][2];
struct Click { u32 slot, axis; };
static Click clicks[16];
static volatile u32 clicks_next, clicks_read;

extern "C" void cz_shown(unsigned where, unsigned how) OP1F_NAMED("cz_shown");
extern "C" void cz_shown(unsigned where, unsigned how) {
    u32 visible = (how & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) == (u32)OP1F_SHOWN_UP;
    u32 was = op1f_mask();
    if (where != shown_slot || !visible) clicks_read = clicks_next;
    shown_slot = where;
    shown_flags = how;
    op1f_unmask(was);
}

extern "C" int cz_input(const Op1fInput* e) OP1F_NAMED("cz_input");
extern "C" int cz_input(const Op1fInput* e) {
    if (!e || e->bytes < (u32)FRAME_LEVEL_4 || e->thread != (u32)OP1F_KEY_THREAD || !e->mine
        || shown_slot >= 8u || (shown_flags & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) != (u32)OP1F_SHOWN_UP) return 0;
    if (e->what == (u32)OP1F_TURN && e->key < 4u) {
        if (scene_word == (u32)SCENE_PANEL) return 0;      // on the panel the unit turns the values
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

static CzVoice edit_copy[8];
static u32 edit_base[8];
static u32 seen_voice[8];
static struct {
    u32 inited, tried, stood;
    u32 scene, edit_line, env_tab, env_step, preview;
    void* group[5];
    void* sig[2];
    void* dcw_bar[2];
    void* rail[8];
    void* rail_cap;
    void* chorus_bar;
    void* glyph_a, * glyph_b, * glyph_dim;
    void* env_dot[8];
    void* env_sel, * env_play;
    void* mode_sel;
    u32 lfo_phase;                                         // the chorus scene's own sweep
    u32 said, lines;
    int cache_voice;                                       // what the header last named, -1 for none
    u32 cache_scene;
    int cache_dcw_bar[2], cache_rail[8], cache_cap, cache_chorus;
    int cache_sig;
    int cache_glyph_a, cache_glyph_b, cache_glyph_dim;     // the wave scene's glyph marks, -1 for none drawn
    int cache_env_dy[8];                                   // the envelope scene's dots
    int cache_mode;                                        // the lines scene's mode mark
    u32 act_stamp, act_ms;                                 // the sound's last render count, and when it moved
    u32 cost_ms;                                           // when the render's cost was last logged
} page;

static void bind() {
    page.group[0] = op1f_node(picture, "czPanel");
    page.group[1] = op1f_node(picture, "czWave");
    page.group[2] = op1f_node(picture, "czEnv");
    page.group[3] = op1f_node(picture, "czLines");
    page.group[4] = op1f_node(picture, "czChorus");
    page.sig[0] = op1f_node(picture, "czSig1");
    page.sig[1] = op1f_node(picture, "czSig2");
    page.dcw_bar[0] = op1f_node(picture, "czDcwBar1");
    page.dcw_bar[1] = op1f_node(picture, "czDcwBar2");
    char id[] = "czRail0";
    for (u32 i = 0; i < 8u; ++i) { id[6] = (char)('0' + i); page.rail[i] = op1f_node(picture, id); }
    page.rail_cap = op1f_node(picture, "czRailCap");
    page.chorus_bar = op1f_node(picture, "czChorusBar");
    page.glyph_a = op1f_node(picture, "czGlyphSelA");
    page.glyph_b = op1f_node(picture, "czGlyphSelB");
    page.glyph_dim = op1f_node(picture, "czGlyphDim");
    char ed[] = "czEnvDot0";
    for (u32 i = 0; i < 8u; ++i) { ed[8] = (char)('0' + i); page.env_dot[i] = op1f_node(picture, ed); }
    page.env_sel = op1f_node(picture, "czEnvSel");
    page.env_play = op1f_node(picture, "czEnvPlay");
    page.mode_sel = op1f_node(picture, "czModeSel");
    for (u32 i = 1; i < 5u; ++i) show_part(page.group[i], 0);
    show_part(page.glyph_dim, 0);
    show_part(page.env_play, 0);
    // the words that never change
    set_text("czBrand", "CZ", 0, OP1F_LEFT);
    set_text("czEnvWord", "ENV", 0, OP1F_LEFT);
    set_text("czChWord", "CHORUS", 0, OP1F_LEFT);
    set_text("czBoxT00", "DCO", 84, OP1F_CENTRE);
    set_text("czBoxT01", "DCW", 84, OP1F_CENTRE);
    set_text("czBoxT02", "DCA", 84, OP1F_CENTRE);
    set_text("czBoxT10", "DCO", 84, OP1F_CENTRE);
    set_text("czBoxT11", "DCW", 84, OP1F_CENTRE);
    set_text("czBoxT12", "DCA", 84, OP1F_CENTRE);
    set_text("czBoxV02", "ENV", 84, OP1F_CENTRE);
    set_text("czBoxV12", "ENV", 84, OP1F_CENTRE);
    for (u32 i = 0; i < 8u; ++i) set_text(GLYPH_PART[i], WAVE_SHORT[i], 42, OP1F_CENTRE);
    set_text("czMode0", "SINGLE", 76, OP1F_CENTRE);
    set_text("czMode1", "DUAL", 76, OP1F_CENTRE);
    set_text("czMode2", "RING", 76, OP1F_CENTRE);
    set_text("czMode3", "NOISE", 76, OP1F_CENTRE);
    set_text("czLineTag1", "1", 0, OP1F_LEFT);
    set_text("czLineTag2", "2", 0, OP1F_LEFT);
    set_text("czChL", "L", 0, OP1F_LEFT);
    set_text("czChR", "R", 0, OP1F_RIGHT);
    set_text("czChFoot", "THE DELAYED COPY SWEEPS THE DRY", 0, OP1F_LEFT);
    page.cache_voice = -1;
    page.cache_scene = 99;
    for (u32 i = 0; i < 2u; ++i) page.cache_dcw_bar[i] = -1;
    for (u32 i = 0; i < 8u; ++i) page.cache_rail[i] = -1;
    page.cache_cap = -1;
    page.cache_chorus = -1;
    page.cache_sig = -1;
    page.cache_glyph_a = page.cache_glyph_b = page.cache_glyph_dim = -1;
    for (u32 i = 0; i < 8u; ++i) page.cache_env_dy[i] = 9999;
    page.cache_mode = -1;
}

// The render's cost, every 16 s while anything sounded: the audio thread may
// not log, so the page takes the guard's peak (cz.cpp, the cost guard) and
// says it. Beside the base's own line for the engine, this one says how
// often the guard stepped in.
enum { COST_LOG_MS = 16000 };

static void say_cost(u32 ms) {
    if (ms - page.cost_ms < (u32)COST_LOG_MS) return;
    page.cost_ms = ms;
    u32 was = op1f_mask();
    u32 peak = cz_act_peak_cycles;
    cz_act_peak_cycles = 0;
    op1f_unmask(was);
    if (peak) op1f_log(3, LOG_FILE, 4, "cz: costliest render %u cycles in the last 16 s; the cost guard has stepped in %u times",
                       peak, (u32)cz_act_trips);
}

static void say_page(u32 how, u32 where) {
    u32 up = how & (u32)OP1F_SHOWN_UP, off = how & (u32)OP1F_SHOWN_OFF;
    u32 said = up ? (up | off | ((where & 7u) << 4)) : 0u;
    if (said == page.said) return;
    page.said = said;
    if (++page.lines > (u32)SAID_MOST) return;
    if (up) op1f_log(3, LOG_FILE, 1, "cz: its page is on the screen for synth %u, switched %s", (where & 7u) + 1u, off ? "off" : "on");
    else op1f_log(3, LOG_FILE, 2, "cz: its page is no longer on the screen");
}

// ---------------------------------------------------------------- edits

static void publish(u32 slot) { cz_publish(slot, &edit_copy[slot]); }

static void param_add(u32 slot, u32 index, int delta) {
    int v = 0;
    if (op1f_param_get(&op1f_card_cz, ASK, slot, index, &v) != 0) return;
    int nv = clampi(v + delta, 0, index == (u32)P_VOICE ? CZ_VOICE_COUNT - 1 : 100);
    if (nv != v) op1f_param_set(&op1f_card_cz, ASK, slot, index, nv);
}

// A definition's field moved by delta and held to 0..most: whether it changed.
static bool nudge(u8& field, int delta, int most) {
    int moved = clampi((int)field + delta, 0, most);
    if (moved == (int)field) return false;
    field = (u8)moved;
    return true;
}

// One knob's spent steps for this frame: the coarse count and the fine.
static int take_steps(u32 axis, int fine) {
    u32 was = op1f_mask();
    int counts = turn_acc[axis][fine];
    turn_acc[axis][fine] = 0;
    op1f_unmask(was);
    int total = turn_rem[axis][fine] + counts;
    int steps = (int)cz_udiv((u32)(total < 0 ? -total : total), 1024u);
    if (total < 0) steps = -steps;
    turn_rem[axis][fine] = total - steps * 1024;
    return steps;
}

// A press goes to its knob's scene, the same from anywhere: blue the wave,
// ochre the envelope, grey the lines, red the chorus; the knob of the scene
// you are in comes home. No press edits anything.
static void apply_click(u32 axis) {
    u32 to = axis + 1u;
    page.scene = page.scene == to ? (u32)SCENE_PANEL : to;
}

// A signed field moved by delta and held to lo..hi: whether it changed.
static bool nudge_signed(i8& field, int delta, int lo, int hi) {
    int moved = clampi((int)field + delta, lo, hi);
    if (moved == (int)field) return false;
    field = (i8)moved;
    return true;
}

// The sustain point moved by delta through none, 1..8 (255 then 0..7), the
// end pushed up so that it never comes before it.
static bool move_sustain(CzEnv& e, int delta) {
    int at = e.sus == (u8)CZ_NO_SUSTAIN ? -1 : (int)e.sus;
    int moved = clampi(at + delta, -1, 7);
    if (moved == at) return false;
    e.sus = moved < 0 ? (u8)CZ_NO_SUSTAIN : (u8)moved;
    if (moved >= 0 && (int)e.end < moved) e.end = (u8)moved;
    return true;
}

// The end point moved by delta through 1..8, the sustain point pulled down
// with it so that it never comes after it.
static bool move_end(CzEnv& e, int delta) {
    int moved = clampi((int)e.end + delta, 0, 7);
    if (moved == (int)e.end) return false;
    e.end = (u8)moved;
    if (cz_has_sustain(e) && (int)e.sus > moved) e.sus = (u8)moved;
    return true;
}

// The turns of a scene: steps[] are the plain turns, alt[] the turns with
// shift held, a second set of four values (the legend names both).
static void apply_turns(u32 slot) {
    CzVoice& def = edit_copy[slot];
    int steps[4], alt[4];
    for (u32 a = 0; a < 4u; ++a) { steps[a] = take_steps(a, 0); alt[a] = take_steps(a, 1); }
    u32 scene = page.scene;
    if (scene == (u32)SCENE_WAVE) {
        if (alt[2]) page.edit_line = (u32)clampi((int)page.edit_line + alt[2], 0, 1);
        CzLineDef& ld = def.line[page.edit_line];
        if (steps[0]) {
            ld.wave1 = (u8)wrap_n((int)ld.wave1 + steps[0], 8u);
            if (cz_is_resonant(ld.wave1) && cz_is_resonant(ld.wave2)) ld.wave2 = CZ_WAVE_NONE;   // the CZ's rule
            publish(slot);
        }
        if (steps[1]) {
            // the second waveform's list: none, then the families the first allows
            int list[9], n = 0;
            list[n++] = CZ_WAVE_NONE;
            for (int f = 0; f < 8; ++f) if (!(cz_is_resonant(ld.wave1) && cz_is_resonant((u32)f))) list[n++] = f;
            int at = 0;
            for (int i = 0; i < n; ++i) if (list[i] == (int)ld.wave2) at = i;
            at = (int)wrap_n(at + steps[1], (u32)n);
            ld.wave2 = (u8)list[at];
            publish(slot);
        }
        if (steps[2]) page.preview = (u32)clampi((int)page.preview + steps[2] * 2, 0, 99);
        if (nudge(ld.amt, steps[3] * 2, 99)) publish(slot);
        if (nudge(ld.kf, alt[0], 9)) publish(slot);
        if (nudge_signed(ld.penv, alt[1] * 2, -99, 99)) publish(slot);
    } else if (scene == (u32)SCENE_ENV) {
        if (alt[2]) page.edit_line = (u32)clampi((int)page.edit_line + alt[2], 0, 1);
        if (alt[3]) page.env_tab = (u32)clampi((int)page.env_tab + alt[3], 0, 1);
        CzEnv& e = page.env_tab ? def.line[page.edit_line].dca : def.line[page.edit_line].dcw;
        if (steps[1]) page.env_step = wrap_n((int)page.env_step + steps[1], 8u);
        CzStep& st = e.step[page.env_step];
        if (nudge(st.level, steps[0] * 3, 99)) publish(slot);
        if (nudge(st.rate, steps[2] * 3, 99)) publish(slot);
        if (steps[3]) param_add(slot, P_RATE, steps[3] * 2);
        if (alt[0] && move_sustain(e, alt[0])) publish(slot);
        if (alt[1] && move_end(e, alt[1])) publish(slot);
    } else if (scene == (u32)SCENE_LINES) {
        if (nudge(def.line[0].level, steps[0] * 2, 99)) publish(slot);
        if (nudge(def.line[1].level, steps[1] * 2, 99)) publish(slot);
        if (steps[2]) param_add(slot, P_DETUNE, steps[2]);
        if (steps[3]) {
            def.mode = (u8)wrap_n((int)def.mode + steps[3], 4u);
            publish(slot);
        }
        if (alt[0]) param_add(slot, P_BALANCE, alt[0] * 2);
        if (alt[1]) param_add(slot, P_LEVEL, alt[1] * 2);
    } else if (scene == (u32)SCENE_CHORUS) {
        if (nudge(def.chRate, steps[0] * 2, 99)) publish(slot);
        if (nudge(def.chDepth, steps[1] * 2, 99)) publish(slot);
        if (steps[2]) param_add(slot, P_VIB, steps[2] * 2);
        if (steps[3]) param_add(slot, P_CHORUS, steps[3] * 2);
        if (nudge(def.vibRate, alt[0] * 2, 99)) publish(slot);
        if (nudge(def.vibDelay, alt[1] * 2, 99)) publish(slot);
        if (nudge(def.chType, alt[3], 2)) publish(slot);
    }
}

// ---------------------------------------------------------------- painting

static const Op1fFrame* fr;
static int pv[P_COUNT];
static u32 fslot;
static int ffresh;

static void combo_str(Str& s, const CzLineDef& ld) {
    s.put(WAVE_SHORT[ld.wave1 & 7u]);
    if (cz_has_second_wave(ld)) { s.put("+"); s.put(WAVE_SHORT[ld.wave2 & 7u]); }
}

static void paint_panel() {
    const CzVoice& def = edit_copy[fslot];
    for (u32 li = 0; li < 2u; ++li) {
        const CzLineDef& ld = def.line[li];
        Str s;
        combo_str(s, ld);
        set_text(li ? "czBoxV10" : "czBoxV00", s.buf, 84, OP1F_CENTRE);
        u32 n;
        if (li == 0u && ffresh) n = (cz_act_d * 99u) >> 15;
        else n = cz_udiv((u32)pv[P_DCW] * (u32)ld.amt, 100u);
        Str v;
        v.num(n);
        set_text(li ? "czBoxV11" : "czBoxV01", v.buf, 84, OP1F_CENTRE);
        int sx = (int)((n * 1057u) >> 10);
        if (sx > 1024) sx = 1024;
        if (page.cache_dcw_bar[li] != sx) { page.cache_dcw_bar[li] = sx; scale_x_about(page.dcw_bar[li], sx, 150); }
    }
    for (u32 i = 0; i < 8u; ++i) {
        int sy = (int)(((u32)def.line[0].dcw.step[i].level * 1057u) >> 10);
        if (sy < 4) sy = 4;
        if (page.cache_rail[i] != sy) { page.cache_rail[i] = sy; scale_y_about(page.rail[i], sy, 150); }
    }
    if (ffresh && cz_act_step < 8u) {
        u32 step = cz_act_step;
        int sy = page.cache_rail[step];
        int top = 150 - ((58 * sy) >> 10);
        int key = (int)(step * 2048u) + top;
        if (page.cache_cap != key) {
            page.cache_cap = key;
            move_to(page.rail_cap, (int)step * 10, top - 6 - 84);
            show_part(page.rail_cap, 1);
        }
    } else if (page.cache_cap != -2) { page.cache_cap = -2; show_part(page.rail_cap, 0); }
    int csx = (int)(((u32)pv[P_CHORUS] * 1057u) >> 10);
    if (csx > 1024) csx = 1024;
    if (page.cache_chorus != csx) { page.cache_chorus = csx; scale_x_about(page.chorus_bar, csx, 374); }
    int dx = ffresh ? (int)cz_udiv((fr->ms % 1152u) * 262u, 1152u) : 0;
    if (page.cache_sig != dx) {
        page.cache_sig = dx;
        move_to(page.sig[0], dx, 0);
        move_to(page.sig[1], dx, 0);
    }
    Str a;
    a.put("1 - ");
    combo_str(a, def.line[0]);
    set_text("czLine1Info", a.buf, 0, OP1F_LEFT);
    Str b;
    b.put("2 - ");
    combo_str(b, def.line[1]);
    b.put(" - ");
    b.signed_n(pv[P_DETUNE] - 50);
    b.put(" CENTS");
    set_text("czLine2Info", b.buf, 0, OP1F_RIGHT);
}

// A row of TRACE_SEGMENTS + 1 points, y[] in -32768..32767, drawn as lines
// across `len` pixels from x0 about `mid`, `amp` pixels at full scale. x is
// stepped exactly (x0 + i * len / TRACE_SEGMENTS) without dividing.
static void paint_trace(void* canvas, const int* y, int x0, int len, int mid, int amp, unsigned colour) {
    int px = x0, py = mid, x = x0, rem = 0;
    for (u32 i = 0; i <= (u32)TRACE_SEGMENTS; ++i) {
        int yy = mid - ((y[i] * amp) >> 15);
        if (i) op1f_paint_line(canvas, px, py, x, yy, 1, colour);
        px = x;
        py = yy;
        for (rem += len; rem >= (int)TRACE_SEGMENTS; rem -= (int)TRACE_SEGMENTS) ++x;
    }
}

static void trace_wave(void* canvas, u32 wave, u32 d, int x0, int len, int mid, int amp, unsigned colour, u32 phase_step) {
    int y[TRACE_SEGMENTS + 1];
    cz_display_trace(wave, d, phase_step, y, (u32)TRACE_SEGMENTS + 1u);
    paint_trace(canvas, y, x0, len, mid, amp, colour);
}

static void paint_wave() {
    const CzVoice& def = edit_copy[fslot];
    const CzLineDef& ld = def.line[page.edit_line];
    if (fr->canvas) {
        u32 d = (page.edit_line == 0u && ffresh) ? cz_act_d : (u32)page.preview * 331u;
        trace_wave(fr->canvas, ld.wave1 & 7u, d, 30, 420, 100, 36, INK, TRACE_FOUR_CYCLES);
        if (cz_has_second_wave(ld)) trace_wave(fr->canvas, ld.wave2 & 7u, d, 30, 420, 100, 22, DIMC, TRACE_FOUR_CYCLES);
    }
    if (page.cache_glyph_a != (int)ld.wave1) { page.cache_glyph_a = (int)ld.wave1; move_to(page.glyph_a, (int)ld.wave1 * 54, 0); }
    int second = cz_has_second_wave(ld) ? (int)ld.wave2 : -1;
    if (page.cache_glyph_b != second) {
        page.cache_glyph_b = second;
        show_part(page.glyph_b, second >= 0);
        if (second >= 0) move_to(page.glyph_b, second * 54, 0);
    }
    int dim = cz_is_resonant(ld.wave1) ? 1 : 0;           // a resonant first wave rules out a resonant second
    if (page.cache_glyph_dim != dim) { page.cache_glyph_dim = dim; show_part(page.glyph_dim, dim); }
    Str f;
    f.put("FIRST ");
    f.put(WAVE_NAME[ld.wave1 & 7u]);
    set_text("czFirstName", f.buf, 0, OP1F_LEFT);
    Str s;
    s.put("SECOND ");
    s.put(cz_has_second_wave(ld) ? WAVE_NAME[ld.wave2 & 7u] : "-");
    set_text("czSecondName", s.buf, 0, OP1F_LEFT);
    Str c;
    c.put("COMBO ");
    c.num((ld.wave1 & 7u) + 1u);
    c.put("+");
    c.num(cz_has_second_wave(ld) ? (ld.wave2 & 7u) + 1u : 0u);
    set_text("czComboText", c.buf, 0, OP1F_RIGHT);
}

static void paint_env() {
    const CzVoice& def = edit_copy[fslot];
    const CzEnv& e = page.env_tab ? def.line[page.edit_line].dca : def.line[page.edit_line].dcw;
    int ys[9];
    for (u32 i = 0; i < 8u; ++i) {
        int dy = -(int)cz_udiv((u32)e.step[i].level * 108u, 99u);
        ys[i] = 172 + dy;
        if (page.cache_env_dy[i] != dy) { page.cache_env_dy[i] = dy; move_to(page.env_dot[i], 0, dy); }
        Str s;
        s.num(i + 1u);
        if (i == e.sus) s.put(" S");
        if (i == e.end) s.put(" E");
        set_text(STEP_PART[i], s.buf, 36, OP1F_CENTRE);
    }
    if (fr->canvas) {
        int px = 22, py = 172;
        for (u32 i = 0; i < 8u; ++i) {
            int x = 34 + (int)i * 52;
            op1f_paint_line(fr->canvas, px, py, x, ys[i], 1, INK);
            px = x;
            py = ys[i];
        }
        op1f_paint_line(fr->canvas, px, py, 452, ys[e.end <= 7u ? e.end : 7u], 1, INK);
    }
    move_to(page.env_sel, (int)page.env_step * 52, page.cache_env_dy[page.env_step]);
    Str info;
    info.put("STEP ");
    info.num(page.env_step + 1u);
    info.put(" - RATE ");
    info.num(e.step[page.env_step].rate);
    info.put(" - LEVEL ");
    info.num(e.step[page.env_step].level);
    set_text("czEnvInfo", info.buf, 0, OP1F_LEFT);
    Str tab;
    tab.put(page.env_tab ? "DCA - LINE " : "DCW - LINE ");
    tab.num(page.edit_line + 1u);
    set_text("czEnvTab", tab.buf, 0, OP1F_RIGHT);
    int play = ffresh && page.env_tab == 0u && page.edit_line == 0u && cz_act_dur > 0u;
    show_part(page.env_play, play);
    if (play) {
        u32 step = cz_act_step > 7u ? 7u : cz_act_step;
        u32 within = cz_act_dur > cz_act_remain ? cz_act_dur - cz_act_remain : 0u;
        int x = 22 + (int)(step * 52u) + (int)cz_udiv(52u * within, cz_act_dur);
        int y = 172 - (int)cz_udiv(cz_act_env * 108u, 32767u);
        move_to(page.env_play, x - 34, y - 100);
    }
}

static void paint_lines() {
    const CzVoice& def = edit_copy[fslot];
    if (fr->canvas) {
        u32 d[2];
        for (u32 li = 0; li < 2u; ++li) {
            d[li] = (li == 0u && ffresh) ? cz_act_d : cz_udiv((u32)def.line[li].amt * 331u * (u32)pv[P_DCW], 100u);
            if (d[li] > 32767u) d[li] = 32767u;
        }
        if (def.mode == CZ_MODE_RING) {                   // ring: the product, braided at the middle
            int w0[TRACE_SEGMENTS + 1], w1[TRACE_SEGMENTS + 1];
            cz_display_trace(def.line[0].wave1 & 7u, d[0], TRACE_THREE_CYCLES, w0, (u32)TRACE_SEGMENTS + 1u);
            cz_display_trace(def.line[1].wave1 & 7u, d[1], TRACE_THREE_CYCLES, w1, (u32)TRACE_SEGMENTS + 1u);
            for (u32 i = 0; i <= (u32)TRACE_SEGMENTS; ++i) w0[i] = (w0[i] * w1[i]) >> 15;
            paint_trace(fr->canvas, w0, 56, 388, 112, 34, INK);
        } else {
            trace_wave(fr->canvas, def.line[0].wave1 & 7u, d[0], 56, 388, 84, 24, INK, TRACE_THREE_CYCLES);
            if (def.mode == CZ_MODE_NOISE) {              // noise: line 2 is a freckle field
                u32 rnd = 12345u + (fr->ms / 90u) * 7919u;
                for (u32 j = 0; j < 36u; ++j) {
                    rnd = rnd * 1664525u + 1013904223u;
                    u32 rx = rnd >> 8;
                    rx -= cz_udiv(rx, 388u) * 388u;
                    u32 ry = rnd >> 16;
                    ry -= cz_udiv(ry, 41u) * 41u;
                    int x = 56 + (int)rx;
                    int y = 140 + (int)ry - 20;
                    op1f_paint_box(fr->canvas, x, y, 2, 2, DIMC);
                }
            } else {
                trace_wave(fr->canvas, def.line[1].wave1 & 7u, d[1], 56, 388, 140, 24, def.mode == CZ_MODE_SINGLE ? DIMC : OCHREC,
                           TRACE_THREE_CYCLES);
            }
        }
    }
    if (page.cache_mode != (int)def.mode) { page.cache_mode = (int)def.mode; move_to(page.mode_sel, (int)def.mode * 88, 0); }
    Str dt;
    dt.put("DETUNE ");
    dt.signed_n(pv[P_DETUNE] - 50);
    dt.put(" CENTS");
    set_text("czDetuneText", dt.buf, 0, OP1F_LEFT);
    Str mx;
    mx.put("LVL ");
    mx.num(def.line[0].level);
    mx.put(" / ");
    mx.num(def.line[1].level);
    set_text("czMixText", mx.buf, 0, OP1F_RIGHT);
}

static void paint_chorus() {
    const CzVoice& def = edit_copy[fslot];
    page.lfo_phase += (20u + (u32)def.chRate * 3u) * 715827u;
    if (fr->canvas && def.chType != 0u) {
        int lfo = cz_sine_read(page.lfo_phase);
        int off = (int)((((lfo * (int)def.chDepth) >> 15)) * 6500000);
        if (def.chType == 1u) off /= 2;
        int px1 = 70, py1 = 104, px2 = 70, py2 = 104;
        for (u32 i = 0; i <= 48u; ++i) {
            u32 phase = i * 178956971u;
            int x = 70 + (int)cz_udiv(i * 320u, 48u);
            int y1 = 104 - ((cz_sine_read(phase) * 34) >> 15);
            int y2 = 104 - ((cz_sine_read(phase + (u32)off) * 34) >> 15);
            if (i) {
                op1f_paint_line(fr->canvas, px1, py1, x, y1, 1, INK);
                op1f_paint_line(fr->canvas, px2, py2, x, y2, 1, DIMC);
            }
            px1 = x; py1 = y1; px2 = x; py2 = y2;
        }
        u32 prog = page.lfo_phase >> 24;
        int dx = 70 + (int)((prog * 320u) >> 8);
        int dy = 104 - ((cz_sine_read(page.lfo_phase) * 34) >> 15);
        op1f_paint_box(fr->canvas, dx, dy - 2, 5, 5, REDC);
    } else if (fr->canvas) {
        int px = 70, py = 104;
        for (u32 i = 0; i <= 48u; ++i) {
            u32 phase = i * 178956971u;
            int x = 70 + (int)cz_udiv(i * 320u, 48u);
            int y = 104 - ((cz_sine_read(phase) * 34) >> 15);
            if (i) op1f_paint_line(fr->canvas, px, py, x, y, 1, INK);
            px = x; py = y;
        }
    }
    Str st;
    st.put("CHORUS ");
    if (def.chType) { st.put("ON - "); st.num(def.chType); }
    else st.put("OFF");
    set_text("czChState", st.buf, 0, OP1F_LEFT);
    Str ra;
    ra.put("RATE ");
    ra.num(def.chRate);
    set_text("czChRate", ra.buf, 0, OP1F_LEFT);
    Str de;
    de.put("DEPTH ");
    de.num(def.chDepth);
    set_text("czChDepth", de.buf, 0, OP1F_LEFT);
    Str vb;
    vb.put("VIB ");
    vb.num((u32)pv[P_VIB]);
    set_text("czVibText", vb.buf, 0, OP1F_RIGHT);
}

// The legend at the foot: what each knob turns in this scene, and with shift
// held what it turns then. A value that no scene draws elsewhere follows its
// name. "-" marks a knob that turns nothing. A cell holds about ten of the
// unit's characters (8.8 px each in 98 px), the value included.
static const char* const LEGEND[5][2][4] = {
    { { "DCW", "RATE", "DETUNE", "CHORUS" }, { "VOICE", "VIB", "BAL", "LEVEL" } },
    { { "FIRST", "SECOND", "BEND", "AMOUNT" }, { "KEY FLW", "PITCH", "LINE", "-" } },
    { { "LEVEL", "STEP", "STEP RATE", "ENV RATE" }, { "SUSTAIN", "END", "LINE", "DCW/DCA" } },
    { { "LINE 1 LVL", "LINE 2 LVL", "DETUNE", "MODE" }, { "BAL", "LEVEL", "-", "-" } },
    { { "RATE", "DEPTH", "VIB DEPTH", "MIX" }, { "VIB RT", "VIB DLY", "-", "TYPE" } },
};
static const char* const KEY_PART[4] = { "czKey0", "czKey1", "czKey2", "czKey3" };

static void paint_legend(int shift) {
    u32 scene = page.scene < 5u ? page.scene : 0u;
    u32 layer = shift ? 1u : 0u;
    const CzVoice& def = edit_copy[fslot];
    const CzLineDef& ld = def.line[page.edit_line];
    for (u32 k = 0; k < 4u; ++k) {
        Str s;
        s.put(LEGEND[scene][layer][k]);
        int v = -1000;
        if (scene == (u32)SCENE_PANEL) v = pv[layer * 4u + k];
        else if (scene == (u32)SCENE_WAVE) {
            if (!layer && k == 2u) v = (int)page.preview;
            else if (!layer && k == 3u) v = ld.amt;
            else if (layer && k == 0u) v = ld.kf;
            else if (layer && k == 1u) { s.put(" "); s.signed_n(ld.penv); }
            else if (layer && k == 2u) v = (int)page.edit_line + 1;
        } else if (scene == (u32)SCENE_LINES) {
            if (layer && k < 2u) v = pv[k ? P_LEVEL : P_BALANCE];
        } else if (scene == (u32)SCENE_CHORUS) {
            if (layer && k == 0u) v = def.vibRate;
            else if (layer && k == 1u) v = def.vibDelay;
        }
        if (v != -1000) { s.put(" "); s.snum(v); }
        set_text(KEY_PART[k], s.buf, 104, OP1F_LEFT);
    }
    set_text("czKeyShift", shift ? "SHIFT" : " ", 0, OP1F_LEFT);
}

// ---------------------------------------------------------------- the frame

extern "C" void cz_frame(const Op1fFrame* now) OP1F_NAMED("cz_frame");
extern "C" void cz_frame(const Op1fFrame* now) {
    if (!now || now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.inited) {
        page.inited = 1;
        for (u32 s = 0; s < 8u; ++s) { seen_voice[s] = 99u; edit_base[s] = 0u; }
        page.preview = 62;
        page.cache_voice = -1;
        page.cache_scene = 99u;
    }
    // the definitions follow the sounds, whether or not the page is up
    u32 riding = op1f_riding(&op1f_card_cz, ASK);
    for (u32 slot = 0; slot < 8u; ++slot) {
        if (!(riding & (1u << slot))) { seen_voice[slot] = 99u; continue; }
        int voice = 0;
        if (op1f_param_get(&op1f_card_cz, ASK, slot, P_VOICE, &voice) != 0) continue;
        voice = clampi(voice, 0, CZ_VOICE_COUNT - 1);
        if ((u32)voice != seen_voice[slot]) {
            seen_voice[slot] = (u32)voice;
            edit_base[slot] = (u32)voice;
            cz_voice_copy(edit_copy[slot], CZ_FACTORY[voice]);
            publish(slot);
        }
    }
    say_cost(now->ms);
    if (now->disk) return;
    u32 how = shown_flags, where = shown_slot;
    say_page(how, where);
    if (now->page != &op1f_card_cz || where >= 8u || !(how & (u32)OP1F_SHOWN_UP)) return;
    if (!page.tried) {
        page.tried = 1;
        picture = op1f_picture(&op1f_card_cz, "cz.svg");
        if (picture) bind();
        else op1f_log(1, LOG_FILE, 3, "cz: its picture could not be made; T1 shows the base's blank page with its name");
    }
    if (picture && !page.stood) page.stood = op1f_page_stand_in(&op1f_card_cz, ASK, picture) != 0;
    for (;;) {
        u32 was = op1f_mask();
        if (clicks_read == clicks_next) { op1f_unmask(was); break; }
        Click c = clicks[clicks_read & 15u];
        clicks_read = clicks_read + 1u;
        op1f_unmask(was);
        if (c.slot == where) apply_click(c.axis);
    }
    if (page.scene != (u32)SCENE_PANEL) apply_turns(where);
    else {
        u32 was = op1f_mask();
        for (u32 a = 0; a < 4u; ++a) { turn_acc[a][0] = 0; turn_acc[a][1] = 0; }
        op1f_unmask(was);
    }
    scene_word = page.scene;
    fr = now;
    fslot = where;
    for (u32 i = 0; i < (u32)P_COUNT; ++i) {
        int v = 0;
        if (op1f_param_heard(&op1f_card_cz, ASK, where, i, &v) != 0 && op1f_param_get(&op1f_card_cz, ASK, where, i, &v) != 0) v = 0;
        pv[i] = v;
    }
    if (cz_act_stamp != page.act_stamp) { page.act_stamp = cz_act_stamp; page.act_ms = now->ms; }
    ffresh = (now->ms - page.act_ms < 700u && cz_act_slot == where) ? 1 : 0;
    if (picture) {
        if (page.cache_voice != (int)edit_base[where]) {
            page.cache_voice = (int)edit_base[where];
            set_text("czPresetName", CZ_PRESET_CAPS[edit_base[where] < (u32)CZ_VOICE_COUNT ? edit_base[where] : 0u], 220, OP1F_CENTRE);
        }
        if (page.cache_scene != page.scene) {
            for (u32 i = 0; i < 5u; ++i) show_part(page.group[i], i == page.scene);
            page.cache_scene = page.scene;
        }
        Str sn;
        if (page.scene == (u32)SCENE_PANEL) sn.put("PANEL");
        else if (page.scene == (u32)SCENE_WAVE) { sn.put("WAVE - LINE "); sn.num(page.edit_line + 1u); }
        else if (page.scene == (u32)SCENE_ENV) { sn.put("ENV - LINE "); sn.num(page.edit_line + 1u); }   // DCW or DCA: czEnvTab
        else if (page.scene == (u32)SCENE_LINES) sn.put("LINES");
        else sn.put("CHORUS");
        set_text("czSceneName", sn.buf, 0, OP1F_RIGHT);
        if (page.scene == (u32)SCENE_PANEL) paint_panel();
        else if (page.scene == (u32)SCENE_WAVE) paint_wave();
        else if (page.scene == (u32)SCENE_ENV) paint_env();
        else if (page.scene == (u32)SCENE_LINES) paint_lines();
        else paint_chorus();
        paint_legend(now->shift ? 1 : 0);
    }
    if ((how & (u32)OP1F_SHOWN_OFF) && now->canvas)
        op1f_paint_text(now->canvas, 164, 103, "switched off", OP1F_COLOUR(0xcc, 0x1f, 0x00), 2);
}
