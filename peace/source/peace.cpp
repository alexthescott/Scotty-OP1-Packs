// peace v11: performance pass on v10, audio bit-identical in DSP
// arithmetic. Delay line 32768->16384 entries (echo taps at 9100/
// 13100 frames, so identical audio; write stream halved), voice
// memory 73728->40960 B, dead dc/echo_lp state removed, frame-loop
// clamps removed under a proven bound (worst modal sum >>4 <= 7199
// over all voices/tilts/couple/wander/sway extremes, dry+wet <
// 8000: clamps never triggered), peak level sampled every 16 frames
// (page only), dl/phase base pointers hoisted to locals (compiler
// was reloading dl base through v every frame pair: -1050 avg).
// A modal resonator with the excitation removed, for the
// OP-1 Field (levels 9 and 10). Eight modes, each a doublet pair --
// two close frequencies, the split a real bell or bowl mode shows
// when its symmetry is imperfect, heard as slow beating. No strike:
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
// render. Declared 40000 cycles a voice call.
#include "build_r6e_card.h"
#include "peace.h"
extern "C" const Op1fCard op1f_card_peace OP1F_NAMED("op1f_card_peace");
#include "peace_tables.inc"
#include "peace_presets.inc"

enum { ASK = 0, FRAMES = 128, BLOCK_LEVEL_9 = 52 };
enum { DL_LINE = 16384, VOICE_BYTES = 40960 };  // v11, was 32768/73728

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int sine_near(const short* tab, u32 phase) __attribute__((always_inline));
static inline int sine_near(const short* tab, u32 phase) { return tab[phase >> 23]; }
int peace_sine_read(u32 phase) {
    u32 idx = phase >> 23, frac = (phase >> 7) & 0xffffu;
    int a = PEACE_SINE[idx], b = PEACE_SINE[(idx + 1u) & 511u];
    return a + (((b - a) * (int)(frac >> 1)) >> 15);
}

static const int PEACE_SINE32[512] = {0,402,804,1206,1608,2009,2410,2811,3212,3612,4011,4410,4808,5205,5602,5998,6393,6786,7179,7571,7962,8351,8739,9126,9512,9896,10278,10659,11039,11417,11793,12167,12539,12910,13279,13645,14010,14372,14732,15090,15446,15800,16151,16499,16846,17189,17530,17869,18204,18537,18868,19195,19519,19841,20159,20475,20787,21096,21403,21705,22005,22301,22594,22884,23170,23452,23731,24007,24279,24547,24811,25072,25329,25582,25832,26077,26319,26556,26790,27019,27245,27466,27683,27896,28105,28310,28510,28706,28898,29085,29268,29447,29621,29791,29956,30117,30273,30424,30571,30714,30852,30985,31113,31237,31356,31470,31580,31685,31785,31880,31971,32057,32137,32213,32285,32351,32412,32469,32521,32567,32609,32646,32678,32705,32728,32745,32757,32765,32767,32765,32757,32745,32728,32705,32678,32646,32609,32567,32521,32469,32412,32351,32285,32213,32137,32057,31971,31880,31785,31685,31580,31470,31356,31237,31113,30985,30852,30714,30571,30424,30273,30117,29956,29791,29621,29447,29268,29085,28898,28706,28510,28310,28105,27896,27683,27466,27245,27019,26790,26556,26319,26077,25832,25582,25329,25072,24811,24547,24279,24007,23731,23452,23170,22884,22594,22301,22005,21705,21403,21096,20787,20475,20159,19841,19519,19195,18868,18537,18204,17869,17530,17189,16846,16499,16151,15800,15446,15090,14732,14372,14010,13645,13279,12910,12539,12167,11793,11417,11039,10659,10278,9896,9512,9126,8739,8351,7962,7571,7179,6786,6393,5998,5602,5205,4808,4410,4011,3612,3212,2811,2410,2009,1608,1206,804,402,0,-402,-804,-1206,-1608,-2009,-2410,-2811,-3212,-3612,-4011,-4410,-4808,-5205,-5602,-5998,-6393,-6786,-7179,-7571,-7962,-8351,-8739,-9126,-9512,-9896,-10278,-10659,-11039,-11417,-11793,-12167,-12539,-12910,-13279,-13645,-14010,-14372,-14732,-15090,-15446,-15800,-16151,-16499,-16846,-17189,-17530,-17869,-18204,-18537,-18868,-19195,-19519,-19841,-20159,-20475,-20787,-21096,-21403,-21705,-22005,-22301,-22594,-22884,-23170,-23452,-23731,-24007,-24279,-24547,-24811,-25072,-25329,-25582,-25832,-26077,-26319,-26556,-26790,-27019,-27245,-27466,-27683,-27896,-28105,-28310,-28510,-28706,-28898,-29085,-29268,-29447,-29621,-29791,-29956,-30117,-30273,-30424,-30571,-30714,-30852,-30985,-31113,-31237,-31356,-31470,-31580,-31685,-31785,-31880,-31971,-32057,-32137,-32213,-32285,-32351,-32412,-32469,-32521,-32567,-32609,-32646,-32678,-32705,-32728,-32745,-32757,-32765,-32767,-32765,-32757,-32745,-32728,-32705,-32678,-32646,-32609,-32567,-32521,-32469,-32412,-32351,-32285,-32213,-32137,-32057,-31971,-31880,-31785,-31685,-31580,-31470,-31356,-31237,-31113,-30985,-30852,-30714,-30571,-30424,-30273,-30117,-29956,-29791,-29621,-29447,-29268,-29085,-28898,-28706,-28510,-28310,-28105,-27896,-27683,-27466,-27245,-27019,-26790,-26556,-26319,-26077,-25832,-25582,-25329,-25072,-24811,-24547,-24279,-24007,-23731,-23452,-23170,-22884,-22594,-22301,-22005,-21705,-21403,-21096,-20787,-20475,-20159,-19841,-19519,-19195,-18868,-18537,-18204,-17869,-17530,-17189,-16846,-16499,-16151,-15800,-15446,-15090,-14732,-14372,-14010,-13645,-13279,-12910,-12539,-12167,-11793,-11417,-11039,-10659,-10278,-9896,-9512,-9126,-8739,-8351,-7962,-7571,-7179,-6786,-6393,-5998,-5602,-5205,-4808,-4410,-4011,-3612,-3212,-2811,-2410,-2009,-1608,-1206,-804,-402};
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
volatile u32 peace_act_stamp, peace_act_level;

struct PeaceState {
    u32 phase[16];       // doublet pair per mode
    int level[8];        // modal level q15, decays toward floor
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
    // the hot state and delay line for the same sets. Padding the
    // table to offset 2328 measured -690 strict avg (pad sweep in
    // PROOF.md); audio unchanged.
    char pad_sine[2064];
    int sine[512];  // word entries, filled in peace_reset
    short dl[DL_LINE];
};
static_assert(sizeof(PeaceState) <= (u32)VOICE_BYTES, "voice memory");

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
    int bloom = clampi(v->sm[P_BLOOM] >> 8, 0, 100);
    int material = clampi(v->sm[P_MATERIAL] >> 8, 0, 100);
    int geometry = clampi(v->sm[P_GEOMETRY] >> 8, 0, 100);
    int couple = clampi(v->sm[P_COUPLE] >> 8, 0, 100);
    int decay = clampi(v->sm[P_DECAY] >> 8, 0, 100);
    int body = clampi(v->sm[P_BODY] >> 8, 0, 100);
    int room = clampi(v->sm[P_ROOM] >> 8, 0, 100);
    int vel = (int)((now->velocity >> 24) & 127u);
    int vel_g = 14000 + vel * 140;               // mild velocity, no strike to scale
    if (vel_g > 32767) vel_g = 32767;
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
    u32 step[16]; int gain_l[8], gain_r[8]; int arrive0 = 0;
    int mat_step = clampi(10 + ((material - (int)def.anchor[1]) >> 2), 0, 20);
    int body_step = clampi(10 - ((body - (int)def.anchor[5]) >> 2), 0, 20);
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
        // geometry: stiffness stretch, upper modes pulled sharp
        int ratio = (int)md.ratio_q10;
        int stretch = (d_geo * (ratio - 1024)) >> 9;
        ratio += stretch;
        if (ratio < 128) ratio = 128;
        u32 base_step = ((now->step >> 8) * (u32)ratio) >> 2;
        base_step = (u32)((int)base_step + (((int)base_step * v->detune) >> 15));
        u32 delta = (base_step >> 12) * (u32)split_cents * 578u >> 8;
        step[m * 2] = (base_step - delta) << 1;   // half-rate render
        step[m * 2 + 1] = (base_step + delta) << 1;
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
        int tau_idx = clampi((int)md.tau_idx + v->tau_jit + (d_decay >> 2) - (d_mat * m >> 5), 0, 63);
        int floor_lvl = ((int)md.floor_pct * 328); if (floor_lvl > 32767) floor_lvl = 32767;
        int lvl = v->level[m];
        if (!still && arrive >= 32767) {
            int coeff = PEACE_DECAY[tau_idx];
            lvl = floor_lvl + (int)(((lvl - floor_lvl) * coeff) >> 15);
        } else if (age_eff && lvl < 32767) {
            lvl += (32767 - lvl) >> 4;           // rise toward full while blooming
            if (lvl > 32767) lvl = 32767;
        }
        v->level[m] = lvl;
        if (m == 0) arrive0 = arrive;
        int g = ((int)md.gain * 500 * arrive >> 15);
        g = (g * v->jit[m]) >> 15;
        g = (g * lvl) >> 15;
        g = (g * (int)tilt_m[m]) >> 12;
        g = (g * (int)tilt_b[m]) >> 12;
        g = (g * vel_g) >> 15;
        g = (g * v->gain_jit) >> 15;
        int pan = clampi((int)md.pan + v->pan_jit + ((couple - 50) >> 2), -70, 70);
        gain_l[m] = (((g * (70 - pan) * 234) >> 15) * wl) >> 15;
        gain_r[m] = (((g * (70 + pan) * 234) >> 15) * wr) >> 15;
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
    const int* tab = v->sine; short* dl = v->dl; u32* phase = v->phase;
    u32 dl_at = v->dl_at;
    int wet_l = v->wet_l, wet_r = v->wet_r, wet_inc_l = 0, wet_inc_r = 0;
    int lp_l = v->lp_l, lp_r = v->lp_r;
    int peak = 0; int nz = 0;  // v4: shimmer value cached between noise updates
    int prev_l = v->prev_l, prev_r = v->prev_r, cur_l = prev_l, cur_r = prev_r;
    for (u32 k = 0; k < (u32)FRAMES; k += 2u) {
        int sl, sr;
        {
            int al = 0, ar = 0;
#define PEACE_MODE_INTERP(M) do { \
                u32 ph = phase[(M) * 2]; \
                int a0 = tab[ph >> 23], a1 = tab[((ph >> 23) + 1u) & 511u]; \
                int a = a0 + (((a1 - a0) * (int)((ph >> 8) & 0x7fffu)) >> 15); \
                phase[(M) * 2] += step[(M) * 2]; \
                u32 pb = phase[(M) * 2 + 1]; \
                int b0 = tab[pb >> 23], b1 = tab[((pb >> 23) + 1u) & 511u]; \
                int b = b0 + (((b1 - b0) * (int)((pb >> 8) & 0x7fffu)) >> 15); \
                phase[(M) * 2 + 1] += step[(M) * 2 + 1]; \
                int s = (a * 7 + b) >> 3; \
                al += (s * gain_l[M]) >> 13; \
                ar += (s * gain_r[M]) >> 13; } while (0)
#define PEACE_MODE_NEAREST(M) do { \
                u32 ph = phase[(M) * 2]; \
                int s = tab[ph >> 23]; \
                phase[(M) * 2] += step[(M) * 2]; \
                al += (s * gain_l[M]) >> 13; \
                ar += (s * gain_r[M]) >> 13; } while (0)
            PEACE_MODE_INTERP(0); PEACE_MODE_INTERP(1);
            PEACE_MODE_NEAREST(2); PEACE_MODE_NEAREST(3);
            PEACE_MODE_NEAREST(4); PEACE_MODE_NEAREST(5);
            PEACE_MODE_NEAREST(6); PEACE_MODE_NEAREST(7);
#undef PEACE_MODE_INTERP
#undef PEACE_MODE_NEAREST
            // v10 gain staging: al>>1 put the fundamental alone at
            // ~44500, past int16 -- clamp16 hard-clipped every cycle
            // (3rd harmonic -15 dB, flat tops, crest 1.16: the
            // bowstring/abrasive read). Preset volume near minimum
            // hid the level. al>>4 + volume x8 = same loudness, no
            // clip even at macro extremes (worst-mode bound ~16300).
            cur_l = al >> 4; cur_r = ar >> 4;
            sl = (prev_l + cur_l) >> 1; sr = (prev_r + cur_r) >> 1;
            prev_l = cur_l; prev_r = cur_r;
        }
        lp_l += ((sl - lp_l) * lp_a) >> 14;
        lp_r += ((sr - lp_r) * lp_a) >> 14;
        if (!(k & 3u)) {
            v->rng = v->rng * 1664525u + 1013904223u;
            int white = (int)(v->rng >> 16) - 32768;
            v->noise_lp += (white - v->noise_lp) >> 5;
            nz = (v->noise_lp * shim) >> 15;
        }
        lp_l += nz; lp_r += nz;
        int dry_l = lp_l, dry_r = lp_r;
        short dlv = (short)((dry_l + dry_r) >> 1);
        dl[dl_at] = dlv;
        if (!(k & 15u)) {
            int ech = dl[(dl_at - 9100u) & (u32)(DL_LINE - 1)];
            int ech_r = dl[(dl_at - 13100u) & (u32)(DL_LINE - 1)];
            int tl = (ech * room_wet) >> 15;
            int tr = (ech_r * room_wet) >> 15;
            wet_inc_l = (tl - wet_l) >> 4;
            wet_inc_r = (tr - wet_r) >> 4;
        }
        wet_l += wet_inc_l; wet_r += wet_inc_r;
        dl_at = (dl_at + 1u) & (u32)(DL_LINE - 1);
        int cl = dry_l + wet_l;
        int cr = dry_r + wet_r;
        if (!(k & 15u)) { int pk = cl < 0 ? -cl : cl; if (pk > peak) peak = pk; }
        out[2u * k] = cl << 16;
        out[2u * k + 1u] = cr << 16;
        // odd frame: dry unchanged, wet advances, dl repeats dry
        dl[dl_at] = dlv;
        wet_l += wet_inc_l; wet_r += wet_inc_r;
        dl_at = (dl_at + 1u) & (u32)(DL_LINE - 1);
        cl = dry_l + wet_l;
        cr = dry_r + wet_r;
        out[2u * k + 2u] = cl << 16;
        out[2u * k + 3u] = cr << 16;
    }
    v->dl_at = dl_at; v->wet_l = wet_l; v->wet_r = wet_r;
    v->lp_l = lp_l; v->lp_r = lp_r;
    v->prev_l = prev_l; v->prev_r = prev_r;
    peace_act_stamp += 1u;
    peace_act_level = (u32)peak;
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
    for (u32 i = 0; i < 512u; ++i) v->sine[i] = PEACE_SINE32[i];
}
