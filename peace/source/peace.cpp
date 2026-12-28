// A modal resonator with the excitation removed, for the
// OP-1 Field (levels 9 and 10). Eight modes. The first two are
// doublet pairs -- two close frequencies, the split a real bell or
// bowl mode shows when its symmetry is imperfect, heard as slow
// beating; the other six are single sines, for their cost. No strike:
// each mode's energy arrives over its own scattered onset (bloom),
// then decays at its own rate toward a sustain floor. The unit ADSR
// is the player's envelope and works as on any engine; the modal
// bloom/decay is voicing inside the resonator, so a fast unit attack
// still contains no strike transient, and a slow unit attack simply
// adds to the bloom. Factory sounds ship with the unit value LFO
// engaged on bloom.
//
// Macros are resonator parameters, after modal-synthesis practice:
//   bloom    energy-arrival time (excitation, removed and stretched)
//   material damping slope vs frequency + tone tilt (Chromaphone's
//            Material: high partials die faster or slower than low)
//   geometry inharmonicity stretch (stiffness: upper modes pulled
//            sharp, string -> beam -> plate)
//   couple   doublet split / beating depth and stereo radiation
// Shift: voice, decay (base modal T60 scale), body (size: low-mode
// weight + radiation lowpass), room (feedback echo). Shift+press:
// still -- modal decay frozen while held notes ring (unsaved mode).
//
// Render contract: synth, 128 frames at 88.2 kHz. Freestanding,
// integer only, no allocation/logging/division by a variable in
// render. Declared 40000 cycles a voice call. Levels: a factory sound
// peaks near 9400 of 32767 at its own knobs and about 14200 with the
// knobs at their ends, so the frame loop needs no clamp
// (peace/test holds both).
#include "build_r6e_card.h"
#include "peace.h"
extern "C" const Op1fCard op1f_card_peace OP1F_NAMED("op1f_card_peace");
#include "peace_tables.inc"
#include "peace_presets.inc"

enum { ASK = 0, FRAMES = 128, BLOCK_LEVEL_9 = 52 };
enum { DL_LINE = 16384, VOICE_BYTES = 40960 };
// A mode's frequency, as (step >> 14) * ratio_q10 >> 16: modes fade out
// from 17 to 20 kHz. Unfaded, a mode above 22 kHz wrapped to a low,
// unrelated pitch (chime's 5.4 partial on C8 came back at 572 Hz).
enum { MODE_TOP = 928, MODE_FADE = 139 };
// The unit scales a note by its velocity (docs/level-9.md), so the engine
// does not. This is what it did at velocity 100 while it still did.
enum { ENGINE_GAIN = 28000 };
enum { LEVEL_RISEN = 31784 };  // 97 %: a mode has arrived and may decay

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static PeaceVoice edit_store[8][2];
static volatile u32 edit_live[8];
static volatile u32 edit_on[8];
const PeaceVoice* peace_voice_of(unsigned slot) {
    if (slot >= 8u || !edit_on[slot]) return &PEACE_FACTORY[0];
    return &edit_store[slot][edit_live[slot] & 1u];
}
void peace_publish(unsigned slot, const PeaceVoice* voice) {
    if (slot >= 8u) return;
    PeaceVoice* to = &edit_store[slot][(edit_live[slot] & 1u) ^ 1u];
    const u32* from = (const u32*)voice; u32* at = (u32*)to;
    for (u32 i = 0; i < (sizeof(PeaceVoice) + 3u) / 4u; ++i) at[i] = from[i];
    edit_live[slot] = (edit_live[slot] & 1u) ^ 1u;
    edit_on[slot] = 1;
}
volatile u32 peace_act_level[8], peace_act_notes[8];

struct PeaceState {
    u32 phase[16];       // doublet pair per mode
    int level[8];        // modal level q15, decays toward floor
    u32 risen;           // bit m: mode m reached its level this note
    u32 age;             // blocks since note-on
    u32 rng;
    int lp_l, lp_r;      // radiation lowpass
    int jit[8];          // per-note modal gain jitter (tubes vary)
    int sm[8];           // smoothed parameter values (q8)
    int noise_lp, noise_lvl;  // faint strike-tail shimmer, decays
    // v8 per-note tube variation: staggered arrival, detune, pan,
    // gain, decay and slow amplitude wander. Benchmark tubes enter
    // at different times/levels/places and breathe; v7 chord notes
    // arrived together, equal and centred = train horn.
    u32 delay; int detune, pan_jit, gain_jit, tau_jit;
    int wander, wander_tgt;
    // v9 pendulum sway: a hanging tube swings and rotates, so its
    // radiation toward the listener breathes at ~1-2 Hz. Benchmark
    // envelope spectrum peaks in the 1-2 Hz band; v8 wander was
    // stereo-asymmetric (mono heard a quarter of it) and slower, so
    // single-note AM measured 0.32 vs benchmark 0.55-0.82.
    u32 sway_phase, sway_inc;
    int prev_l, prev_r;
    u32 dl_at;
    int wet_l, wet_r;
    u32 sounding;
    // v4: cache separation. L1 D is 16 KiB 2-way, 32 B lines; with
    // the sine table right behind the hot fields its lines fought
    // the hot state and delay line for the same sets. Where the table
    // begins was picked by a sweep in the emulator's strict timing:
    // a new field above takes its bytes from this pad.
    char pad_sine[2060];
    int sine[513];  // word entries and the first again, filled in peace_reset
    short dl[DL_LINE];
    int mix[FRAMES];      // the block at half rate, left and right in turn
};
static_assert(sizeof(PeaceState) <= (u32)VOICE_BYTES, "voice memory");
static_assert(__builtin_offsetof(PeaceState, sine) == 2308, "the sine table moved: see pad_sine");

// A smoothed value, 0..100. Rounded: rising, the smoothing's shift stops up
// to 15/256 short, and cutting that off left every upward turn one step low.
static inline int smoothed(const PeaceState* v, int index) { return clampi((v->sm[index] + 128) >> 8, 0, 100); }

// The sample loops, each out of line with the registers to itself. As
// one loop over all eight modes nearly every phase, step and gain came
// off the stack for every sample. They run at half rate: PAIRS samples
// a block, and the frame between two is their mean.
enum { PAIRS = FRAMES / 2 };
struct ModeGain { int l, r; };

// A doublet, interpolated: the two modes that carry the note.
__attribute__((noinline)) static void add_doublet(const int* tab, u32* phase, const u32* step, ModeGain g, int* mix) {
    u32 pa = phase[0], pb = phase[1];
    const u32 sa = step[0], sb = step[1];
    for (u32 k = 0; k < (u32)PAIRS; ++k, mix += 2) {
        const int* at = tab + (pa >> 23);
        const int* bt = tab + (pb >> 23);
        int a0 = at[0], a1 = at[1];
        int a = a0 + (((a1 - a0) * (int)((pa >> 8) & 0x7fffu)) >> 15);
        int b0 = bt[0], b1 = bt[1];
        int b = b0 + (((b1 - b0) * (int)((pb >> 8) & 0x7fffu)) >> 15);
        int s = (a * 7 + b) >> 3;
        pa += sa; pb += sb;
        mix[0] += (s * g.l) >> 13;
        mix[1] += (s * g.r) >> 13;
    }
    phase[0] = pa; phase[1] = pb;
}
// One overtone, a single sine by its nearest entry.
__attribute__((noinline)) static void add_single(const int* tab, u32* phase, u32 step, ModeGain g, int* mix) {
    u32 ph = *phase;
    for (u32 k = 0; k < (u32)PAIRS; ++k, mix += 2) {
        int s = tab[ph >> 23];
        ph += step;
        mix[0] += (s * g.l) >> 13;
        mix[1] += (s * g.r) >> 13;
    }
    *phase = ph;
}
// The radiation lowpass and the shimmer, in place.
__attribute__((noinline)) static void radiate(PeaceState* v, int lp_a, int shim) {
    int* mix = v->mix;
    int lp_l = v->lp_l, lp_r = v->lp_r, prev_l = v->prev_l, prev_r = v->prev_r;
    u32 rng = v->rng; int noise_lp = v->noise_lp;
    for (u32 n = 0; n < (u32)PAIRS / 2u; ++n) {
        rng = rng * 1664525u + 1013904223u;
        noise_lp += ((int)(rng >> 16) - 32768 - noise_lp) >> 5;
        const int nz = (noise_lp * shim) >> 15;
        for (u32 k = 0; k < 2u; ++k, mix += 2) {
            int cur_l = mix[0] >> 4, cur_r = mix[1] >> 4;
            lp_l += ((((prev_l + cur_l) >> 1) - lp_l) * lp_a) >> 14;
            lp_r += ((((prev_r + cur_r) >> 1) - lp_r) * lp_a) >> 14;
            prev_l = cur_l; prev_r = cur_r;
            lp_l += nz; lp_r += nz;
            mix[0] = lp_l; mix[1] = lp_r;
        }
    }
    v->lp_l = lp_l; v->lp_r = lp_r; v->prev_l = prev_l; v->prev_r = prev_r;
    v->rng = rng; v->noise_lp = noise_lp;
}
// The echo and the way out. The line is whole blocks long and written a
// block at a time, so only its two taps can wrap, and those are read once
// in 16 frames.
static_assert(DL_LINE % FRAMES == 0, "the echo line holds whole blocks");
__attribute__((noinline)) static void send_out(PeaceState* v, int room_wet, int* out) {
    const int* mix = v->mix;
    int wet_l = v->wet_l, wet_r = v->wet_r;
    u32 at = v->dl_at;
    short* line = v->dl + at;
    for (u32 n = 0; n < (u32)FRAMES / 16u; ++n, at += 16u) {
        const int inc_l = (((v->dl[(at - 9100u) & (u32)(DL_LINE - 1)] * room_wet) >> 15) - wet_l) >> 4;
        const int inc_r = (((v->dl[(at - 13100u) & (u32)(DL_LINE - 1)] * room_wet) >> 15) - wet_r) >> 4;
        for (u32 k = 0; k < 8u; ++k, mix += 2, line += 2, out += 4) {
            const int l = mix[0], r = mix[1];
            line[0] = line[1] = (short)((l + r) >> 1);
            wet_l += inc_l; wet_r += inc_r;
            out[0] = (l + wet_l) << 16; out[1] = (r + wet_r) << 16;
            wet_l += inc_l; wet_r += inc_r;
            out[2] = (l + wet_l) << 16; out[3] = (r + wet_r) << 16;
        }
    }
    v->wet_l = wet_l; v->wet_r = wet_r;
    v->dl_at = at & (u32)(DL_LINE - 1);
}

extern "C" void peace_render(const Op1fVoiceBlock* now) OP1F_NAMED("peace_render");
extern "C" void peace_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    PeaceState* v = (PeaceState*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || v == 0) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return;
    }
    const int* val = now->values;
    const PeaceVoice& def = edit_on[now->slot & 7u] ? *peace_voice_of(now->slot & 7u)
                                                    : PEACE_FACTORY[clampi(val[P_VOICE], 0, 7)];
    if (now->events & (u32)OP1F_VOICE_FRESH) {
        v->sounding = 0; v->age = 0;
        v->rng = 0x9e3779b9u + now->voice * 977u;
        v->lp_l = v->lp_r = v->wet_l = v->wet_r = 0;
        for (int m = 0; m < 8; ++m) v->level[m] = 0;
    }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        v->sounding = 1; v->age = 0;
        for (int i = 0; i < 16; ++i) {  // scattered phases, no coherent spike
            v->rng = v->rng * 1664525u + 1013904223u;
            v->phase[i] = v->rng;
        }
        for (int m = 0; m < 8; ++m) v->level[m] = 0;
        v->risen = 0;
        peace_act_notes[now->slot & 7u] += 1u;
        for (int m = 0; m < 8; ++m) {
            v->rng = v->rng * 1664525u + 1013904223u;
            v->jit[m] = 23500 + (int)((v->rng >> 16) & 8191u);
        }
        v->noise_lp = 0; v->noise_lvl = 32767;
        v->rng = v->rng * 1664525u + 1013904223u;
        int bloom0 = clampi(val[P_BLOOM], 0, 100);
        v->delay = ((v->rng >> 16) * (u32)(bloom0 * 3)) >> 16;
        v->rng = v->rng * 1664525u + 1013904223u;
        v->detune = (int)((v->rng >> 16) & 127u) - 64;      // +-3.4 cents
        v->pan_jit = (int)((v->rng >> 23) & 95u) - 48;
        v->rng = v->rng * 1664525u + 1013904223u;
        v->gain_jit = 24576 + (int)((v->rng >> 16) & 8191u); // 0.75..1.0
        v->tau_jit = (int)((v->rng >> 29) & 7u) - 3;
        v->wander = 0; v->wander_tgt = 0;
        v->rng = v->rng * 1664525u + 1013904223u;
        v->sway_phase = v->rng;
        v->rng = v->rng * 1664525u + 1013904223u;
        // 1.05..1.95 Hz in the C4..C5 band, sqrt(pitch) outside it:
        // longer (lower) tubes swing slower.
        u32 inc = 6540000u + ((v->rng >> 16) * 86u);
        u32 st = now->step;
        for (int i = 0; i < 6 && st >= 25480916u; ++i) { st >>= 1; inc = (inc * 181u) >> 7; }
        for (int i = 0; i < 6 && st < 12740458u; ++i) { st <<= 1; inc = (inc * 181u) >> 8; }
        v->sway_inc = inc;
    }
    if (!v->sounding) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return;
    }
    v->age += 1u;
    // v3: smooth every parameter (tau ~23 ms). Unsmoothed values
    // carried 107 Hz AM sidebands in capture (unit LFO / value
    // stepping), a measured organ-sheen contributor.
    if (v->age == 1u) for (int i = 0; i < 8; ++i) v->sm[i] = val[i] << 8;
    for (int i = 0; i < 8; ++i) v->sm[i] += (((val[i] << 8) - v->sm[i]) >> 4);
    int bloom = smoothed(v, P_BLOOM);
    int material = smoothed(v, P_MATERIAL);
    int geometry = smoothed(v, P_GEOMETRY);
    int couple = smoothed(v, P_COUPLE);
    int decay = smoothed(v, P_DECAY);
    int body = smoothed(v, P_BODY);
    int room = smoothed(v, P_ROOM);
    int still = (def.flags & PEACE_STILL) ? 1 : 0;

    // slow wander: new target ~4x/s, smoothed tau ~0.35 s, +-30%
    if ((v->age & 127u) == 0u) {
        v->rng = v->rng * 1664525u + 1013904223u;
        v->wander_tgt = (int)((v->rng >> 16) & 19660u) - 9830;
    }
    v->wander += (v->wander_tgt - v->wander) >> 7;
    u32 age_eff = v->age > v->delay ? v->age - v->delay : 0;
    // pendulum sway radiation: common-mode breathing (mono hears it,
    // unlike v8 wander) plus a smaller opposite stereo component.
    // Depth rides couple (coupling to the room/air); ramped in over
    // ~0.75 s so bloom/attack character is untouched; still freezes
    // the swing as it freezes decay.
    if (!still) v->sway_phase += v->sway_inc + (u32)(v->wander * 40);
    // anchor depth 26% (offline draw sweep: AM mean 0.66, min 0.48;
    // 18% gave min 0.37, phase-dependent), couple travel around it
    int sway_depth = clampi(8500 + (couple - (int)def.anchor[3]) * 90, 2500, 12000);
    if (age_eff < 512u) sway_depth = (sway_depth * (int)age_eff) >> 9;
    int sway_sin = v->sine[v->sway_phase >> 23];
    int sway_sin2 = v->sine[(v->sway_phase >> 22) & 511u];
    int sway_wave = (sway_sin * 3 + sway_sin2) >> 2;  // not metronomic
    int sway_common = (sway_depth * sway_wave) >> 15;
    int sway_stereo = sway_common >> 2;
    int wl = 32767 + v->wander + sway_common + sway_stereo;
    int wr = 32767 - (v->wander >> 1) + sway_common - sway_stereo;
    // per-mode block parameters
    for (int i = 0; i < (int)FRAMES; ++i) v->mix[i] = 0;
    int arrive0 = 0;
    int mat_step = clampi(10 + ((material - (int)def.anchor[1]) >> 2), 0, 20);
    int body_step = clampi(10 + ((body - (int)def.anchor[5]) >> 2), 0, 20);
    int split_cents = (couple * couple) >> 9;    // v3: shallow beating
    if (split_cents > 12) split_cents = 12;
    const short* tilt_m = PEACE_TILT[mat_step];
    const short* tilt_b = PEACE_TILT[body_step];
    int d_bloom = bloom - (int)def.anchor[0];
    int d_mat = material - (int)def.anchor[1];
    int d_geo = geometry - (int)def.anchor[2];
    int d_decay = decay - (int)def.anchor[4];
    for (int m = 0; m < 8; ++m) {
        const PeaceMode& md = def.modes[m];
        int over = (int)md.over;  // how far above the note, 0 = at or below
        // geometry: stiffness stretch, upper modes pulled sharp
        int ratio = (int)md.ratio_q10;
        int stretch = (d_geo * (ratio - 1024)) >> 9;
        ratio += stretch;
        if (ratio < 128) ratio = 128;
        u32 base_step = ((now->step >> 8) * (u32)ratio) >> 2;
        // base_step * detune >> 15 in two halves: whole, it overflows
        // an int for every mode above about 690 Hz.
        base_step += (u32)((int)(base_step >> 15) * v->detune
                           + (((int)(base_step & 32767u) * v->detune) >> 15));
        u32 delta = (base_step >> 12) * (u32)split_cents * 578u >> 8;
        const u32 step[2] = { (base_step - delta) << 1, (base_step + delta) << 1 };  // half rate
        int top = (int)(((now->step >> 14) * (u32)ratio) >> 16);
        // modal level: bloom arrival (smoothstep) x decay to floor.
        // Onset table index shifts with bloom macro travel.
        int onset_idx = clampi((int)md.onset_idx + (d_bloom >> 1), 0, 63);
        u32 onset = PEACE_ONSET[onset_idx];
        int arrive;
        if (age_eff >= onset) arrive = 32767;
        else {
            u32 t = age_eff * PEACE_ONSET_INV[onset_idx];  // q15, no division
            int ti = (int)(t >> 7);              // 0..255
            arrive = (ti * ti * (765 - 2 * ti)) >> 9;
        }
        int tau_idx = clampi((int)md.tau_idx + v->tau_jit + (d_decay >> 2) - (d_mat * over >> 5), 0, 63);
        int floor_lvl = ((int)md.floor_pct * 328); if (floor_lvl > 32767) floor_lvl = 32767;
        // Rise toward full while blooming, and after a short bloom go on
        // until risen (else bloom 0 leaves the note 5 dB low). Then decay.
        // Still holds the level where it is: it must not raise it.
        int lvl = v->level[m];
        if (arrive < 32767 || (!(v->risen & (1u << m)) && lvl < (int)LEVEL_RISEN)) {
            if (age_eff) lvl += (32767 - lvl) >> 4;
        } else {
            v->risen |= 1u << m;
            if (!still) {
                int coeff = PEACE_DECAY[tau_idx];
                lvl = floor_lvl + (int)(((lvl - floor_lvl) * coeff) >> 15);
            }
        }
        v->level[m] = lvl;
        if (m == 0) arrive0 = arrive;
        int g = ((int)md.gain * 500 * arrive >> 15);
        g = (g * v->jit[m]) >> 15;
        g = (g * lvl) >> 15;
        g = (g * (int)tilt_m[over]) >> 12;
        g = (g * (int)tilt_b[over]) >> 12;
        g = (g * (int)ENGINE_GAIN) >> 15;
        g = (g * v->gain_jit) >> 15;
        if (top > (int)MODE_TOP - (int)MODE_FADE)
            g = top >= (int)MODE_TOP ? 0 : (g * (((int)MODE_TOP - top) * 235)) >> 15;
        int pan = clampi((int)md.pan + v->pan_jit + ((couple - 50) >> 2), -70, 70);
        // Unsigned: a loud note panned hard at the top of its sway passes
        // 2^31 here, and as an int it came out negative, a loud pop. The
        // ceiling keeps sine * gain inside an int in the loop below.
        ModeGain gain = { (int)(((u32)((g * (70 - pan) * 234) >> 15) * (u32)wl) >> 15),
                          (int)(((u32)((g * (70 + pan) * 234) >> 15) * (u32)wr) >> 15) };
        if (gain.l > 65535) gain.l = 65535;
        if (gain.r > 65535) gain.r = 65535;
        // A mode that has died away costs nothing but its phase: most
        // overtones are gone within a second or two of a held note.
        u32* phase = v->phase + m * 2;
        if ((gain.l | gain.r) == 0) {
            phase[0] += step[0] * (u32)PAIRS;
            if (m < 2) phase[1] += step[1] * (u32)PAIRS;
        } else if (m < 2) add_doublet(v->sine, phase, step, gain, v->mix);
        else add_single(v->sine, phase, step[0], gain, v->mix);
    }
    // radiation lowpass. v1 coeff exceeded 1.0 at every anchor
    // (pole negative: HF overshoot/peaking, part of the abrasive
    // read); v2 keeps coeff <= 0.92, body still darkens with travel.
    int lp_a = clampi(8600 - body * 88, 2400, 8600);  // v10 darker radiation still
    int room_wet = room * 28;  // v10: room repeats quieter still (comb/metallic)
    // shimmer: faint filtered noise, blooms with mode 0, decays
    // tau ~0.9 s; level tied to material. Real chime tails carry
    // broadband air a pure sine bank lacks (centroid evidence).
    if (!still) v->noise_lvl = (v->noise_lvl * 32714) >> 15;
    int shim = ((material >> 2) * arrive0 >> 15) * v->noise_lvl >> 15;
    // v10 gain staging: the mix goes on at >> 4. At >> 1 the fundamental
    // alone passed int16 and was hard-clipped every cycle (3rd harmonic
    // -15 dB, flat tops: the bowstring read), hidden by a low preset volume.
    radiate(v, lp_a, shim);
    send_out(v, room_wet, now->out);
    int peak = 0;
    for (u32 k = 0; k < (u32)FRAMES * 2u; k += 32u) {
        int s = out[k] >> 16; if (s < 0) s = -s;
        if (s > peak) peak = s;
    }
    // For the page, which takes and clears it each frame: the loudest of
    // this slot's voices, and 0 once none is rendered.
    volatile u32* act = &peace_act_level[now->slot & 7u];
    if ((u32)peak > *act) *act = (u32)peak;
}
extern "C" void peace_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("peace_reset");
extern "C" void peace_reset(unsigned slot, unsigned voice, void* state) {
    (void)slot; (void)voice;
    if (state == 0) return;
    u32* words = (u32*)state;
    for (u32 i = 0; i < (u32)VOICE_BYTES / 4u; ++i) words[i] = 0;
    // v4: word-entry sine table filled here (display thread), not in
    // render: word loads beat short sign-extend in the modal loop.
    PeaceState* v = (PeaceState*)state;
    for (u32 i = 0; i < 512u; ++i) v->sine[i] = PEACE_SINE[i];
    v->sine[512] = v->sine[0];
}
