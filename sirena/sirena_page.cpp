// sirena's page (see sirena.cpp for the sound): one picture, sirena.svg,
// carrying only the header — the brand and the preset's name set into
// its placeholders with op1f_text_set, in the firmware's own letters
// exactly as cz sets its header — and the solid painted whole on the
// canvas over it. One object — a sirenaed wireframe solid, turning —
// and nothing that reads as a labeled control: no parameter names, no
// values, no bars. The four encoder colours sit as dots under the
// solid. The knobs deform the object and the animation is the
// modulation readout:
//
//   open  (blue)  folds the sirenas: closed, the solid contracts around
//                 a small dark core; open, it unfolds and the core
//                 brightens up the blue ramp.
//   tear  (ochre) fractures it: vertices drift off their corners,
//                 edges jitter and some turn red.
//   swell (grey)  wobbles the tumble: speed and axis wander with the
//                 modulation, so its rate is legible.
//   fog   (red)   leaves ghost solids trailing the rotation.
//
// With shift held the outline thickens and the core inverts — the shift
// row (voice, pump, wow, echo) is visible as a state of the object, not
// as labels. The pump breathes in the solid's scale, read from the
// sound. Pressing a knob freezes the tumble; shift+press is the one
// binary, shatter: the sirenas blow outward and the echo rises with them.
// There are no deep pages; eight values are the whole interface, and
// turning always goes to the unit.

#include "build_r6e_card.h"
#include "sirena.h"
#include "sirena_solids.inc"

extern "C" const Op1fCard op1f_card_sirena OP1F_NAMED("op1f_card_sirena");

enum { ASK = 0, FRAME_LEVEL_4 = 40, SAID_MOST = 16 };
static const char LOG_FILE[] = "op1f/sirena_page.cpp";
static const int COLX[4] = { 70, 180, 290, 400 };

// the unit's palette ramps, for the canvas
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
static const unsigned DOTS[4] = {
    OP1F_COLOUR(0x4c, 0x7d, 0xa8), OP1F_COLOUR(0xad, 0x89, 0x59),
    OP1F_COLOUR(0xa2, 0xa4, 0xa6), OP1F_COLOUR(0xe5, 0x28, 0x17) };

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

// ---------------------------------------------------------------- what shown and input leave

static volatile u32 shown_slot = 8, shown_flags;
struct Click { u32 slot, axis; };                 // axis 0..3, +8 with shift
static Click clicks[16];
static volatile u32 clicks_next, clicks_read;

extern "C" void sirena_shown(unsigned where, unsigned how) OP1F_NAMED("sirena_shown");
extern "C" void sirena_shown(unsigned where, unsigned how) {
    u32 visible = (how & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) == (u32)OP1F_SHOWN_UP;
    u32 was = op1f_mask();
    if (where != shown_slot || !visible) clicks_read = clicks_next;
    shown_slot = where;
    shown_flags = how;
    op1f_unmask(was);
}

extern "C" int sirena_input(const Op1fInput* e) OP1F_NAMED("sirena_input");
extern "C" int sirena_input(const Op1fInput* e) {
    if (!e || e->bytes < (u32)FRAME_LEVEL_4 || e->thread != (u32)OP1F_KEY_THREAD || !e->mine
        || shown_slot >= 8u || (shown_flags & ((u32)OP1F_SHOWN_UP | (u32)OP1F_SHOWN_COVERED)) != (u32)OP1F_SHOWN_UP) return 0;
    if (e->key < 54u || e->key > 57u) return 0;    // turns go to the unit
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

// ---------------------------------------------------------------- the page's own state

static SirenaVoice edit_copy[8];
static u32 edit_base[8];
static u32 seen_voice[8];
static u32 frozen;                                 // the tumble held still

static struct {
    u32 tried, stood;
    u32 said, lines;
    u32 last_ms;
    u32 yaw;                                       // rotation, a whole turn is 2^32
    int pitch;                                     // tilt, sine units
    int cache_voice;                               // what the header last named, -1 for none
} page;

static void* picture;

static void publish(u32 slot) { sirena_publish(slot, &edit_copy[slot], edit_base[slot]); }

static void voice_copy(SirenaVoice& dst, const SirenaVoice& src) {
    const u32* s = (const u32*)&src;
    u32* d = (u32*)&dst;
    u32 words = (u32)sizeof(SirenaVoice) / 4u;
    for (u32 i = 0; i < words; ++i) d[i] = s[i];
    const u8* sb = (const u8*)&src + words * 4u;
    u8* db = (u8*)&dst + words * 4u;
    for (u32 i = words * 4u; i < (u32)sizeof(SirenaVoice); ++i) *db++ = *sb++;
}

static void say_page(u32 how, u32 where) {
    u32 up = how & (u32)OP1F_SHOWN_UP, off = how & (u32)OP1F_SHOWN_OFF;
    u32 said = up ? (up | off | ((where & 7u) << 4)) : 0u;
    if (said == page.said) return;
    page.said = said;
    if (++page.lines > (u32)SAID_MOST) return;
    if (up) op1f_log(3, LOG_FILE, 1, "sirena: its page is on the screen for synth %u, switched %s", (where & 7u) + 1u, off ? "off" : "on");
    else op1f_log(3, LOG_FILE, 2, "sirena: its page is no longer on the screen");
}

static void apply_click(u32 slot, u32 axis_word) {
    if (axis_word & 8u) {                          // shift+press: shatter
        edit_copy[slot].flags ^= (u8)SIRENA_SHATTER;
        publish(slot);
    } else {
        frozen ^= 1u;                              // press: hold the tumble
    }
}

// ---------------------------------------------------------------- painting

static const Op1fFrame* fr;
static int pv[P_COUNT];
static u32 fslot;

// one solid, projected: vertices rotated by yaw and pitch, scaled, and
// fractured outward by tear. Writes screen points and depths.
struct Pt { int x, y, z; };
static void project(const SirenaSolid& s, u32 yaw, int pitch_sin, int pitch_cos,
                    int radius, int tear, int shatter, u32 ms, Pt* pts) {
    int cy = sirena_sine_read(yaw + 0x40000000u);
    int sy = sirena_sine_read(yaw);
    for (u32 i = 0; i < s.nv; ++i) {
        int x = s.v[i][0], y = s.v[i][1], z = s.v[i][2];
        // fracture: a fixed direction a vertex, growing with tear, with
        // a jitter once tearing hard
        int fr_amt = sdiv(tear * tear, 100) + (shatter ? 55 : 0);
        if (fr_amt > 0) {
            u32 h = (i + 1u) * 2654435761u;
            int dx = (int)((h >> 8) & 63u) - 32;
            int dy = (int)((h >> 16) & 63u) - 32;
            int dz = (int)((h >> 24) & 63u) - 32;
            if (tear > 55) {
                u32 j = h ^ (ms >> 4) * 40503u;
                dx += (int)((j >> 8) & 15u) - 8;
                dy += (int)((j >> 16) & 15u) - 8;
            }
            x += sdiv(dx * fr_amt, 64);
            y += sdiv(dy * fr_amt, 64);
            z += sdiv(dz * fr_amt, 64);
        }
        int rx = (x * cy + z * sy) >> 15;
        int rz = (z * cy - x * sy) >> 15;
        int ry = (y * pitch_cos - rz * pitch_sin) >> 15;
        int rz2 = (y * pitch_sin + rz * pitch_cos) >> 15;
        int persp = 256 + (rz2 >> 1);              // near vertices a little larger
        pts[i].x = 240 + sdiv(rx * radius * persp, 25600);
        pts[i].y = 108 + sdiv(ry * radius * persp * 78, 2560000);
        pts[i].z = rz2;
    }
}

static void draw_edges(const SirenaSolid& s, const Pt* pts, int tear,
                       int width, int ghost_step) {
    for (u32 e = 0; e < s.ne; ++e) {
        const Pt& a = pts[s.e[e][0]];
        const Pt& b = pts[s.e[e][1]];
        unsigned colour;
        if (ghost_step >= 0) {
            colour = GREY_R[ghost_step > 4 ? 4 : ghost_step];
        } else if (tear > 52 && (e % 5u) == 2u) {
            colour = RED_R[tear > 78 ? 0 : 1];
        } else if (tear > 30 && (e % 7u) == 3u) {
            colour = OCHRE_R[1];
        } else {
            int depth = (a.z + b.z) >> 1;         // -100..100, near is bright
            colour = GREY_R[depth > 34 ? 0 : depth > -20 ? 1 : depth > -64 ? 2 : 3];
        }
        op1f_paint_line(fr->canvas, a.x, a.y, b.x, b.y, width, colour);
    }
}

static void paint_scene() {
    const SirenaVoice& def = edit_copy[fslot];
    int open = clampi(pv[P_OPEN], 0, 100);
    int tear = clampi(pv[P_TEAR], 0, 100);
    int swell = clampi(pv[P_SWELL], 0, 100);
    int fog = clampi(pv[P_FOG], 0, 100);
    int shatter = (def.flags & SIRENA_SHATTER) ? 1 : 0;
    u32 ms = fr->ms;
    u32 dt = page.last_ms ? ms - page.last_ms : 16u;
    if (dt > 100u) dt = 100u;
    page.last_ms = ms;

    // the tumble: base speed, wobbling with swell; frozen on press
    if (!frozen) {
        int wob = (sirena_sine_read(ms * 1193046u) * swell) >> 15;   // -100..100
        int speed = 900 + swell * 14 + wob * 9;                      // yaw units a ms, thousands
        if (speed < 60) speed = 60;
        page.yaw += (u32)(speed * (int)dt) * 977u;
    }
    int pitch_amp = 9000 + swell * 130;
    int pitch_sin = (sirena_sine_read(ms * 715827u + 0x20000000u) * pitch_amp) >> 15;
    if (pitch_sin > 24000) pitch_sin = 24000;
    if (pitch_sin < -24000) pitch_sin = -24000;
    int pitch_cos = 32767 - sdiv(pitch_sin * pitch_sin, 65536);

    // aperture and breath: open unfolds, the pump compresses, notes pulse
    int pump = (int)sirena_act_pump;                // 6000..32767
    int env = (int)sirena_act_env;
    int radius = 54 + sdiv(open * 50, 100);
    radius = sdiv(radius * (23000 + (pump >> 2)), 32767);
    radius += sdiv(env, 9000);
    if (shatter) radius = sdiv(radius * 112, 100);

    const SirenaSolid& solid = SIRENA_SOLIDS[def.solid < 5u ? def.solid : 0u];
    Pt pts[12], ghost_pts[12], core_pts[12];

    // ghost solids trailing the rotation, more and further as fog rises
    if (fog > 10) {
        int ghosts = fog > 62 ? 2 : 1;
        for (int gi = ghosts; gi >= 1; --gi) {
            u32 gyaw = page.yaw - (u32)(gi * (6 + fog / 4)) * 16777216u;
            project(solid, gyaw, pitch_sin, pitch_cos,
                    sdiv(radius * (100 - gi * 7), 100), tear / 2, shatter, ms, ghost_pts);
            for (u32 i = 0; i < solid.nv; ++i) {
                ghost_pts[i].x += gi * sdiv(fog, 6);
                ghost_pts[i].y -= gi * 3;
            }
            draw_edges(solid, ghost_pts, tear, 1, 2 + gi);
        }
    }

    // the core: a small octahedron inside, brightening as the solid opens
    {
        const SirenaSolid& core = SIRENA_SOLIDS[0];
        int core_r = 4 + sdiv(open * 20, 100);
        core_r = sdiv(core_r * (23000 + (pump >> 2)), 32767);
        project(core, page.yaw * 2u + 0x20000000u, pitch_sin, pitch_cos,
                core_r, 0, 0, ms, core_pts);
        unsigned core_colour = fr->shift ? RED_R[1]
                               : BLUE_R[open > 66 ? 0 : open > 38 ? 1 : open > 14 ? 2 : 3];
        for (u32 e = 0; e < core.ne; ++e) {
            const Pt& a = core_pts[core.e[e][0]];
            const Pt& b = core_pts[core.e[e][1]];
            op1f_paint_line(fr->canvas, a.x, a.y, b.x, b.y, 1, core_colour);
        }
        // spokes from core to shell once open enough to read as one object
        if (open > 30 && solid.nv == core.nv) {
            project(solid, page.yaw, pitch_sin, pitch_cos, radius, tear, shatter, ms, pts);
            for (u32 i = 0; i < solid.nv; ++i)
                op1f_paint_line(fr->canvas, core_pts[i].x, core_pts[i].y,
                                pts[i].x, pts[i].y, 1, BLUE_R[2]);
        }
    }

    // the solid itself; shift thickens the outline
    project(solid, page.yaw, pitch_sin, pitch_cos, radius, tear, shatter, ms, pts);
    draw_edges(solid, pts, tear, fr->shift ? 2 : 1, -1);
    // vertex squares, swelling a little with the note
    int vs = env > 18000 ? 3 : 2;
    for (u32 i = 0; i < solid.nv; ++i) {
        unsigned colour = (tear > 60 && (i % 4u) == 1u) ? RED_R[0]
                        : pts[i].z > 0 ? GREY_R[0] : GREY_R[2];
        op1f_paint_box(fr->canvas, pts[i].x - vs / 2, pts[i].y - vs / 2, vs, vs, colour);
    }
    if (shatter) {
        // sparks off the fracture
        for (u32 i = 0; i < 10u; ++i) {
            u32 h = (i + 1u) * 2246822519u ^ (ms >> 5) * 3266489917u;
            int x = 240 + (int)((h >> 8) & 255u) - 128;
            int y = 108 + (int)((h >> 18) & 127u) - 64;
            op1f_paint_line(fr->canvas, x - 2, y, x + 2, y, 1, RED_R[i & 1u]);
            op1f_paint_line(fr->canvas, x, y - 2, x, y + 2, 1, RED_R[i & 1u]);
        }
    }

    // a ground line, and sparse square stars that fog takes away
    op1f_paint_line(fr->canvas, 20, 182, 460, 182, 1, GREY_R[3]);
    if (fog < 70) {
        static const int STARS[14][2] = {
            { 42, 52 }, { 96, 140 }, { 130, 44 }, { 388, 58 }, { 432, 128 },
            { 356, 40 }, { 64, 96 }, { 420, 168 }, { 168, 158 }, { 318, 162 },
            { 452, 84 }, { 28, 160 }, { 210, 38 }, { 286, 44 } };
        int n = fog < 35 ? 14 : 7;
        for (int i = 0; i < n; ++i)
            op1f_paint_box(fr->canvas, STARS[i][0], STARS[i][1], 2, 2, GREY_R[2]);
    }
}

// ---------------------------------------------------------------- the frame

extern "C" void sirena_frame(const Op1fFrame* now) OP1F_NAMED("sirena_frame");
extern "C" void sirena_frame(const Op1fFrame* now) {
    if (!now || now->bytes < (u32)FRAME_LEVEL_4) return;
    static u32 inited = 0;
    if (!inited) {
        inited = 1;
        for (u32 s = 0; s < 8u; ++s) { seen_voice[s] = 99u; edit_base[s] = 0u; }
    }
    u32 riding = op1f_riding(&op1f_card_sirena, ASK);
    for (u32 slot = 0; slot < 8u; ++slot) {
        if (!(riding & (1u << slot))) { seen_voice[slot] = 99u; continue; }
        int voice = 0;
        if (op1f_param_get(&op1f_card_sirena, ASK, slot, P_VOICE, &voice) != 0) continue;
        voice = clampi(voice, 0, 9);
        if ((u32)voice != seen_voice[slot]) {
            seen_voice[slot] = (u32)voice;
            edit_base[slot] = (u32)voice;
            voice_copy(edit_copy[slot], SIRENA_FACTORY[voice]);
            publish(slot);
        }
    }
    if (now->disk) return;
    u32 how = shown_flags, where = shown_slot;
    say_page(how, where);
    if (now->page != &op1f_card_sirena || where >= 8u || !(how & (u32)OP1F_SHOWN_UP)) return;
    if (!page.tried) {
        page.tried = 1;
        picture = op1f_picture(&op1f_card_sirena, "sirena.svg");
        if (picture) {
            // the word that never changes, as cz sets its brand
            op1f_text_set(picture, "sirenaBrand", "SIRENA", 0, OP1F_LEFT);
            page.cache_voice = -1;
        } else
            op1f_log(1, LOG_FILE, 3, "sirena: its picture could not be made; T1 shows the base's blank page with its name");
    }
    if (!page.stood)
        page.stood = op1f_page_stand_in(&op1f_card_sirena, ASK, picture) != 0;
    for (;;) {
        u32 was = op1f_mask();
        if (clicks_read == clicks_next) { op1f_unmask(was); break; }
        Click c = clicks[clicks_read & 15u];
        clicks_read = clicks_read + 1u;
        op1f_unmask(was);
        if (c.slot == where) apply_click(where, c.axis);
    }
    fr = now;
    fslot = where;
    for (u32 i = 0; i < (u32)P_COUNT; ++i) {
        int v = 0;
        if (op1f_param_heard(&op1f_card_sirena, ASK, where, i, &v) != 0
            && op1f_param_get(&op1f_card_sirena, ASK, where, i, &v) != 0) v = 0;
        pv[i] = v;
    }
    if (picture && page.cache_voice != (int)edit_base[where]) {
        // the sound's name, centred in the header as cz names its preset
        page.cache_voice = (int)edit_base[where];
        op1f_text_set(picture, "sirenaPresetName",
                      SIRENA_PRESET_CAPS[edit_base[where] < 10u ? edit_base[where] : 0u],
                      220, OP1F_CENTRE);
    }
    if (now->canvas && !(how & (u32)OP1F_SHOWN_OFF)) {
        paint_scene();
        if (!picture) {
            // no picture: the header in the base's pixel letters instead
            const char* name = SIRENA_PRESET_CAPS[edit_base[where] < 10u ? edit_base[where] : 0u];
            op1f_paint_box(now->canvas, 0, 0, 170, 32, OP1F_COLOUR(0, 0, 0));
            int w = op1f_paint_text(now->canvas, 0, -40, name, GREY_R[0], 2);
            op1f_paint_text(now->canvas, 240 - w / 2, 12, name, GREY_R[0], 2);
            op1f_paint_text(now->canvas, 20, 12, "SIRENA", GREY_R[1], 2);
            op1f_paint_line(now->canvas, 20, 34, 460, 34, 1, GREY_R[3]);
        }
        // the encoder dots under the solid, larger squares while shift held
        for (u32 a = 0; a < 4u; ++a) {
            int s = now->shift ? 9 : 7;
            op1f_paint_box(now->canvas, COLX[a] - s / 2, 196 - s / 2, s, s, DOTS[a]);
        }
    }
    if ((how & (u32)OP1F_SHOWN_OFF) && now->canvas)
        op1f_paint_text(now->canvas, 164, 103, "switched off", OP1F_COLOUR(0xcc, 0x1f, 0x00), 2);
}
