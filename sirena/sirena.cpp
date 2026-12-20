// The example pack `sirena`: an original synth engine of levels 9 and 10
// (docs/level-9.md, docs/level-10.md). Five core sounds in chord and lead
// pairs on one FM-with-feedback core: the modulator bends the carrier and
// the carrier bends itself, so one index knob travels from glass to
// tearing. Around it, the Paul Institute chain: filtered distortion
// (drive before a resonant lowpass), a pump
// (compression-style ducking), pitch-shifted self-layers (detuned copies
// of the part haunting it), and a feedback echo whose return re-enters
// before the drive, so the echoes are damaged too. It changes no place
// of the firmware and names no address of it. The page lives in
// sirena_page.cpp; the shared definitions are in sirena.h; the tables and
// factory voices are made by gen_sirena.py.
//
// What the owner meets: `sirena` in the unit's engine list (shift and T1
// on a synth sound), and a folder `sirena` of its ten sounds in the sound
// list. Eight values and no more: the four knobs are open (the filter),
// tear (drive and feedback), swell (the modulation) and fog (the space),
// each anchored at the value its factory sound was voiced at; with shift
// they are voice, pump, wow and echo. The unit's own envelope, play
// mode, glide, effect and LFOs work on it as on any engine; the factory
// sounds ship with the unit's value LFO engaged.
//
// The cycle budget is a design constraint, not an afterthought: one FM
// pair (plus an optional detuned carrier), one drive evaluation, one
// filter, and the wet reads (two taps of the shared line for the
// self-layer, two for the echo) every 32nd frame by default, every frame
// in the clean build. On the audio thread render allocates
// nothing, writes no line, calls nothing and divides nothing by a
// variable (the filter's one division a block is shift-and-subtract).
// Everything is worked in whole numbers.
//
// The engine is as clean as the cycle budget allows. The rough edges the first draft had
// (table-lookup oscillators, half-rate holds, a stair-stepped drive, wet
// reads at a thirty-second rate, a hot output into a hard clip) are kept
// as switches: compile with -DSIRENA_CRUNCH=N, the sum of the bits below
// (31 is all of them, the first draft's sound; 0 is fully clean but does
// not fit the cycle budget today).

#include "build_r6e_card.h"
#include "sirena.h"

extern "C" const Op1fCard op1f_card_sirena OP1F_NAMED("op1f_card_sirena");

// Crunch switches (sum of bits; 0 is the clean engine).
//   1  NEAR   oscillators read the 512-point table without interpolation
//   2  HOLD   phase distortion, second carrier, sub and noise at half / quarter rate
//   4  DRIVE  the drive shaper reads its table without interpolation
//   8  WET    layers and echo read every 32nd frame and ramp between (an aliased,
//             sample-rate-reduced haunting), the echo return held between reads
//  16  HOT    output 6 dB hotter into a hard clip
// The default is 9 (NEAR and WET on). Measured in the emulator the fully
// clean engine (0) costs 67.5k cycles a voice on average against the 40,000
// declared, because every table read and every wet tap is a read from the
// voice's slow memory; NEAR (interpolated oscillators, +9k) and WET (per-frame
// wet taps, +22k) are what do not fit. The first draft's own sound is 31.
#ifndef SIRENA_CRUNCH
#define SIRENA_CRUNCH 9
#endif
enum { CRUNCH_NEAR = 1, CRUNCH_HOLD = 2, CRUNCH_DRIVE = 4, CRUNCH_WET = 8, CRUNCH_HOT = 16 };
#define CRUNCH(bit) ((SIRENA_CRUNCH) & (bit))

#include "sirena_tables.inc"
#include "sirena_presets.inc"

enum { ASK = 0, FRAMES = 128, BLOCK_LEVEL_9 = 52 };
enum { DL_LINE = 32768, DL_MASK = DL_LINE - 1, VOICE_BYTES = 73728, LAYER_BASE = 1400 };

// ---------------------------------------------------------------- helpers

static inline int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static u32 held_u(int v, int least, int most) { return (u32)(v < least ? least : v > most ? most : v); }

static u32 udiv32(u32 a, u32 b) {
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= 1u << i; }
    }
    return q;
}
static int sdiv32(int a, u32 b) { return a < 0 ? -(int)udiv32((u32)-a, b) : (int)udiv32((u32)a, b); }

static inline int sine_interp(const short* tab, u32 phase) __attribute__((always_inline));
static inline int sine_interp(const short* tab, u32 phase) {
    u32 idx = phase >> 23;
    u32 frac = (phase >> 7) & 0xffffu;
    int a = tab[idx], b = tab[(idx + 1u) & 511u];
    return a + (((b - a) * (int)(frac >> 1)) >> 15);
}
int sirena_sine_read(u32 phase) { return sine_interp(SIRENA_SINE, phase); }

static inline int sine_near(const short* tab, u32 phase) __attribute__((always_inline));
static inline int sine_near(const short* tab, u32 phase) { return tab[phase >> 23]; }

// The oscillators' reader: interpolated unless the crunch asks for the raw table.
static inline int osc(const short* tab, u32 phase) __attribute__((always_inline));
static inline int osc(const short* tab, u32 phase) {
    return CRUNCH(CRUNCH_NEAR) ? sine_near(tab, phase) : sine_interp(tab, phase);
}

// The shaper: gain into a tanh table, a little asymmetry for even harmonics.
// 32768 is 1.0; the table covers -4..4 in 512 steps (t >> 9), interpolated
// on the low nine bits (one guard point past the end).
static inline int drive_eval(const short* tab, int x, int gain_q8, int asym) __attribute__((always_inline));
static inline int drive_eval(const short* tab, int x, int gain_q8, int asym) {
    int t = ((x * gain_q8) >> 8) + asym;
    if (t > 131071) t = 131071;
    if (t < -131072) t = -131072;
    u32 u = (u32)(t + 131072);
    int a = tab[u >> 9];
    int y = a;
    if (!CRUNCH(CRUNCH_DRIVE)) y = a + (((tab[(u >> 9) + 1u] - a) * (int)(u & 511u)) >> 9);
    return clamp16(y - (asym >> 2));
}

// The output's knee: soft above three quarters of full scale, then the clamp.
static inline int soft_out(int x) __attribute__((always_inline));
static inline int soft_out(int x) {
    if (CRUNCH(CRUNCH_HOT)) return clamp16(x);
    if (x > 24576) x = 24576 + ((x - 24576) >> 2);
    else if (x < -24576) x = -24576 + ((x + 24576) >> 2);
    return clamp16(x);
}

// ---------------------------------------------------------------- the definitions the sound plays

static SirenaVoice edit_store[8][2];
static volatile u32 edit_live[8];
static volatile u32 edit_on[8];

const SirenaVoice* sirena_voice_of(unsigned slot) {
    if (slot >= 8u || !edit_on[slot]) return &SIRENA_FACTORY[0];
    return &edit_store[slot][edit_live[slot] & 1u];
}

// A byte copy: SirenaVoice is 39 bytes with no alignment, so a word loop
// would run one byte past both ends (into the neighbouring buffer).
void sirena_publish(unsigned slot, const SirenaVoice* voice, unsigned voice_index) {
    (void)voice_index;
    if (slot >= 8u) return;
    SirenaVoice* to = &edit_store[slot][(edit_live[slot] & 1u) ^ 1u];
    const u8* from = (const u8*)voice;
    u8* at = (u8*)to;
    for (u32 i = 0; i < (u32)sizeof(SirenaVoice); ++i) at[i] = from[i];
    __asm__ __volatile__("" ::: "memory");   // the copy is whole before the flip
    edit_live[slot] = (edit_live[slot] & 1u) ^ 1u;
    edit_on[slot] = 1;
}

volatile u32 sirena_act_stamp, sirena_act_slot, sirena_act_env, sirena_act_pump;

// ---------------------------------------------------------------- envelopes
struct EnvState {
    int level_q8, inc_q8;
    u32 remain;
    int peak_q8;
    u8 stage;
    u8 spare[3];
};

static int sustain_q8(unsigned sus) { return (int)(held_u((int)sus, 0, 99) * 331u > 32767u ? 32767u : held_u((int)sus, 0, 99) * 331u) << 8; }

static void env_to(EnvState& e, u8 stage, int target_q8, u32 rate) {
    e.stage = stage;
    u32 dur = SIRENA_ENV_DUR[held_u((int)rate, 0, 99)];
    e.inc_q8 = sdiv32(target_q8 - e.level_q8, dur);
    e.remain = dur;
}
static void env_begin(EnvState& e, const SirenaVoice& def) {
    e.level_q8 = 0;
    e.peak_q8 = 32767 << 8;
    env_to(e, 1, e.peak_q8, def.atk);
}
// The brightness envelope blooms in behind the amp instead of peaking
// with it: slower than the amp attack and capped below full, so the
// index and cutoff are not at their brightest on the loudest sample.
static void env_begin_bloom(EnvState& e, const SirenaVoice& def) {
    e.level_q8 = 0;
    e.peak_q8 = 23500 << 8;
    env_to(e, 1, e.peak_q8, (u32)clampi((int)def.atk - 16, 20, 88));
}
static void env_let_go(EnvState& e, const SirenaVoice& def) {
    if (e.stage) env_to(e, 4, 0, def.rel);
}
static void env_block(EnvState& e, unsigned sus, unsigned dec_rate, int& acc, int& delta) {
    int start = e.level_q8;
    u32 left = (u32)FRAMES;
    while ((e.stage == 1 || e.stage == 2 || e.stage == 4) && e.remain <= left) {
        left -= e.remain;
        if (e.stage == 1) {
            e.level_q8 = e.peak_q8;
            env_to(e, 2, sustain_q8(sus), dec_rate);
        } else if (e.stage == 2) {
            e.level_q8 = sustain_q8(sus);
            e.stage = 3; e.inc_q8 = 0; e.remain = 0;
        } else {
            e.level_q8 = 0; e.stage = 0; e.inc_q8 = 0; e.remain = 0;
        }
    }
    if ((e.stage == 1 || e.stage == 2 || e.stage == 4) && e.remain > left) {
        e.level_q8 += e.inc_q8 * (int)left;
        if (e.level_q8 < 0) e.level_q8 = 0;
        if (e.level_q8 > (32767 << 8)) e.level_q8 = 32767 << 8;
        e.remain -= left;
    }
    acc = start << 7;
    delta = e.level_q8 - start;
}

// ---------------------------------------------------------------- the voice's memory

struct SirenaState {
    u32 car_phase, car2_phase, mod_phase, sphase;
    EnvState amp, filt;
    int ic1, ic2;
    int noise_lp;
    int fb_y;                              // the carrier's last word, for feedback
    u32 rng, drift_rng;
    int drift;
    u32 wow_phase, vib_phase, lay_phase, pump_phase;
    int bend_q4;
    int bloom;                             // feedback/drive bloom, 8192..32767
    u32 age;
    int dc_y;                              // the mean, Q8
    u32 dl_at;
    int echo_lp, echo_fb_sig;              // held feedback, re-enters before the drive
    int wet_l, wet_r;                      // (the crunch's ramped wet)
    u32 sounding;
    short sine[512];
    short drive[514];
    short dl[DL_LINE];                     // self-layers and echo share this line
};
static_assert(sizeof(SirenaState) <= (u32)VOICE_BYTES, "the voice's memory is what the ask says");

// A pitch moved by cents (-400..400): the ratio from a table of 2^(c/1200),
// one point per 16 cents, interpolated linearly (error under 0.02 cent), and
// applied to the step in two halves so that no bits of a low note are lost.
static u32 step_cents(u32 step, int cents) {
    cents = clampi(cents, -400, 399) + 400;
    u32 i = (u32)cents >> 4, f = (u32)cents & 15u;
    int r = (int)SIRENA_PITCH[i] + (((int)SIRENA_PITCH[i + 1u] - (int)SIRENA_PITCH[i]) * (int)f >> 4);
    int d = r - 65536;                                   // the ratio less one, Q16
    u32 hi = step >> 16, lo = step & 0xffffu;
    return step + (u32)((int)hi * d + (((int)lo * d) >> 16));
}

// What one block's sample loop is given, all worked out once a block.
struct Loop {
    u32 step, mod_step, car2_step, sstep;
    int idx85, fb_q, pd_mix, gain_q8, asym, sub_g, noise_g, stack;
    int a1, a2, a3;
    int filt_env;
    int amp_acc, amp_inc;
    int idle;                                // the amp is done: only the wet tail runs
    int lay_on, lay_w, lay_dw, lay_mix, lay_gain_l, verb_mix;
    int echo_on, echo_samp, echo_off_r, echo_wet, echo_fb, damp_a;
    u32 lay_phase, lay_inc;                  // the crunch's wander phase and rate
    int lay_depth;
};

static void render_loop(SirenaState* v, const Loop& b, int* __restrict out) __attribute__((noinline));
static void render_loop(SirenaState* v, const Loop& b, int* __restrict out) {
    const short* tab = v->sine;
    const short* dtab = v->drive;
    short* dl = v->dl;
    u32 car_ph = v->car_phase, car2_ph = v->car2_phase, mod_ph = v->mod_phase, sph = v->sphase;
    int ic1 = v->ic1, ic2 = v->ic2, nlp = v->noise_lp, fb_y = v->fb_y;
    u32 rng = v->rng, dl_at = v->dl_at;
    int echo_lp = v->echo_lp, echo_fb_sig = v->echo_fb_sig;
    int dcy = v->dc_y;
    int amp_acc = b.amp_acc;
    int lay_w = b.lay_w;
    int dust_sig = 0, pd_sig = 0, sub_sig = 0, car2_sig = 0;
    int wet_l = v->wet_l, wet_r = v->wet_r, wet_inc_l = 0, wet_inc_r = 0;
    (void)wet_inc_l; (void)wet_inc_r; (void)dust_sig; (void)pd_sig; (void)sub_sig; (void)car2_sig;

    for (u32 k = 0; k < (u32)FRAMES; ++k) {
        int dry = 0;
        if (!b.idle) {
            amp_acc += b.amp_inc;
            int amp = amp_acc >> 15;

            // the FM pair: modulator, then carrier bent by it and by itself
            int mod = osc(tab, mod_ph);
            mod_ph += b.mod_step;
            if (b.pd_mix && (!CRUNCH(CRUNCH_HOLD) || !(k & 1u))) pd_sig = osc(tab, car_ph);
            int sum = mod + ((fb_y * b.fb_q) >> 12) + ((pd_sig * b.pd_mix) >> 12);
            u32 bend = (u32)((sum * b.idx85) >> 6) << 8;
            int car = osc(tab, car_ph + bend);
            car_ph += b.step;
            fb_y = car;
            int mix = car - (car >> 2);
            if (b.stack) {
                if (!CRUNCH(CRUNCH_HOLD) || !(k & 1u)) car2_sig = osc(tab, car2_ph + bend);
                car2_ph += b.car2_step;
                mix += car2_sig >> 1;
            }
            if (b.sub_g && (!CRUNCH(CRUNCH_HOLD) || !(k & 1u))) sub_sig = osc(tab, sph);
            sph += b.sstep;
            mix += (sub_sig * b.sub_g) >> 15;

            if (b.noise_g && (!CRUNCH(CRUNCH_HOLD) || !(k & 3u))) {
                rng = rng * 1664525u + 1013904223u;
                int white = (int)(rng >> 16) - 32768;
                nlp += (white - nlp) >> 3;
                dust_sig = ((nlp * b.noise_g) >> 12) * b.filt_env >> 15;
            }
            mix += dust_sig;

            // the echo's return joins here, before the drive, so every
            // repeat is driven and filtered again
            int driven = drive_eval(dtab, mix + echo_fb_sig, b.gain_q8, b.asym);

            int v3 = driven - ic2;
            int v1 = ((b.a1 * ic1) >> 14) + ((b.a2 * v3) >> 14);
            int v2 = ic2 + ((b.a2 * ic1) >> 14) + ((b.a3 * v3) >> 14);
            ic1 = clampi(2 * v1 - ic1, -90000, 90000);
            ic2 = clampi(2 * v2 - ic2, -90000, 90000);
            int filt = clamp16(v2);

            // amp envelope and the pump, folded into one course
            dry = CRUNCH(CRUNCH_HOT) ? clamp16((filt * amp) >> 14) : (filt * amp) >> 15;
            // the dc blocker (a leaky mean, about 14 Hz, held in Q8 so that it
            // has no dead zone) on the dry sound before it feeds the line
            dcy += ((dry * 256) - dcy) >> 10;
            dry = clamp16(dry - (dcy >> 8));
        }

        // the shared line: self-layer taps (wandering reads, the part
        // haunting itself a few cents off) and the echo tap; written every frame
        dl[dl_at] = (short)dry;
#if SIRENA_CRUNCH & 8
        // the first draft: taps read every 32nd frame, whole samples, the
        // wet ramped between reads, the echo return held between reads
        if (!(k & 31u)) {
            int lay_l = 0, lay_r = 0, ech = 0, ech_r = 0;
            if (b.lay_on) {
                int wander = (sine_near(tab, b.lay_phase + k * b.lay_inc) * b.lay_depth) >> 15;
                lay_l = dl[(dl_at - (u32)(LAYER_BASE + wander)) & DL_MASK];
                lay_r = dl[(dl_at - (u32)(LAYER_BASE - wander)) & DL_MASK];
            }
            if (b.echo_on) {
                ech = dl[(dl_at - (u32)b.echo_samp) & DL_MASK];
                ech_r = dl[(dl_at - (u32)(b.echo_samp + b.echo_off_r)) & DL_MASK];
                if (!b.idle) {
                    echo_lp += ((ech - echo_lp) * b.damp_a) >> 15;
                    echo_fb_sig = (echo_lp * b.echo_fb) >> 15;
                }
            } else echo_fb_sig = 0;
            int target_l = ((lay_l * b.lay_gain_l) >> 15) + ((ech * b.echo_wet) >> 15);
            int target_r = ((lay_r * b.lay_mix) >> 15) + ((lay_l * b.verb_mix) >> 15) + ((ech_r * b.echo_wet) >> 15);
            wet_inc_l = (target_l - wet_l) >> 5;
            wet_inc_r = (target_r - wet_r) >> 5;
        }
        wet_l += wet_inc_l;
        wet_r += wet_inc_r;
#else
        // a tap of the line is read every frame; the layer's two reads
        // are fractional (the wander is a fixed-point delay), the echo's whole
        int lay_l = 0, lay_r = 0, ech = 0, ech_r = 0;
        if (b.lay_on) {
            int pl = (LAYER_BASE << 8) + (lay_w >> 8), pr = (LAYER_BASE << 8) - (lay_w >> 8);
            lay_w += b.lay_dw;
            u32 il = (u32)(pl >> 8), ir = (u32)(pr >> 8);
            int fl = pl & 255, fr = pr & 255;
            int al = dl[(dl_at - il) & DL_MASK], bl = dl[(dl_at - il - 1u) & DL_MASK];
            int ar = dl[(dl_at - ir) & DL_MASK], br = dl[(dl_at - ir - 1u) & DL_MASK];
            lay_l = al + (((bl - al) * fl) >> 8);
            lay_r = ar + (((br - ar) * fr) >> 8);
        }
        if (b.echo_on) {
            ech = dl[(dl_at - (u32)b.echo_samp) & DL_MASK];
            ech_r = dl[(dl_at - (u32)(b.echo_samp + b.echo_off_r)) & DL_MASK];
            if (!b.idle) {
                echo_lp += ((ech - echo_lp) * b.damp_a) >> 15;
                echo_fb_sig = (echo_lp * b.echo_fb) >> 15;
            }
        } else echo_fb_sig = 0;
        wet_l = ((lay_l * b.lay_gain_l) >> 15) + ((ech * b.echo_wet) >> 15);
        wet_r = ((lay_r * b.lay_mix) >> 15) + ((lay_l * b.verb_mix) >> 15) + ((ech_r * b.echo_wet) >> 15);
#endif
        dl_at = (dl_at + 1u) & (u32)DL_MASK;
        out[2u * k] = (int)((u32)soft_out(dry + wet_l) << 16);
        out[2u * k + 1u] = (int)((u32)soft_out(dry + wet_r) << 16);
    }

    v->car_phase = car_ph; v->car2_phase = car2_ph; v->mod_phase = mod_ph; v->sphase = sph;
    v->fb_y = fb_y;
    v->ic1 = ic1; v->ic2 = ic2; v->noise_lp = nlp;
    v->rng = rng;
    v->dl_at = dl_at;
    v->echo_lp = echo_lp; v->echo_fb_sig = echo_fb_sig;
    v->wet_l = wet_l; v->wet_r = wet_r;
    v->dc_y = dcy;
}

extern "C" void sirena_render(const Op1fVoiceBlock* now) OP1F_NAMED("sirena_render");
extern "C" void sirena_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    SirenaState* v = (SirenaState*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || v == 0) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return;
    }
    const int* val = now->values;
    // The voice's definition, copied whole once a block: the page may publish
    // at any moment, and a block must not play half of one and half of the next.
    SirenaVoice def;
    {
        const SirenaVoice* src = edit_on[now->slot & 7u] ? sirena_voice_of(now->slot & 7u)
                                                         : &SIRENA_FACTORY[held_u(val[P_VOICE], 0, 9)];
        const u8* from = (const u8*)src;
        u8* to = (u8*)&def;
        for (u32 i = 0; i < (u32)sizeof(SirenaVoice); ++i) to[i] = from[i];
    }
    if (now->events & (u32)OP1F_VOICE_FRESH) {
        const u32* sw = (const u32*)SIRENA_SINE;
        u32* dw = (u32*)v->sine;
        for (u32 i = 0; i < 256u; ++i) dw[i] = sw[i];
        const u32* tw = (const u32*)SIRENA_DRIVE;
        u32* dd = (u32*)v->drive;
        for (u32 i = 0; i < 257u; ++i) dd[i] = tw[i];
        v->sounding = 0;
        v->ic1 = v->ic2 = v->noise_lp = v->fb_y = 0;
        v->rng = 0x9e3779b9u + now->voice * 977u;
        v->drift_rng = 0x85ebca6bu + now->voice * 131u;
        v->drift = 0;
        v->bend_q4 = 0;
        v->age = 0;
        v->dc_y = 0;
        v->echo_lp = v->echo_fb_sig = 0;
        v->wet_l = v->wet_r = 0;
        v->amp.stage = 0;
        v->filt.stage = 0;
    }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        v->sounding = 1;
        sirena_act_slot = now->slot;
        // Phases start scattered, not aligned at zero: every oscillator
        // (and every note of a chord) beginning at the same phase is a
        // coherent spike on the first samples, whatever the envelope.
        v->rng = v->rng * 1664525u + 1013904223u;
        v->car_phase = v->rng;
        v->rng = v->rng * 1664525u + 1013904223u;
        v->car2_phase = v->rng + 0x2c8a3d71u;
        v->rng = v->rng * 1664525u + 1013904223u;
        v->mod_phase = v->rng;
        v->rng = v->rng * 1664525u + 1013904223u;
        v->sphase = v->rng;
        v->fb_y = 0;
        v->ic1 -= v->ic1 >> 1;   // a retriggered voice keeps half its
        v->ic2 -= v->ic2 >> 1;   // filter state, not the whole thump
        v->bend_q4 = (int)def.bend * 160;
        v->bloom = 8192;
        v->age = 0;
        env_begin(v->amp, def);
        env_begin_bloom(v->filt, def);
    }
    if (now->events & (u32)OP1F_VOICE_ENDS) {
        env_let_go(v->amp, def);
        env_let_go(v->filt, def);
    }
    if (!v->sounding) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return;
    }
    v->age += (u32)FRAMES;

    // the macros, travelling from the values the sound was voiced at
    int dopen = clampi(val[P_OPEN], 0, 100) - (int)def.open0;
    int dtear = clampi(val[P_TEAR], 0, 100) - (int)def.tear0;
    int dswell = clampi(val[P_SWELL], 0, 100) - (int)def.swell0;
    int dfog = clampi(val[P_FOG], 0, 100) - (int)def.fog0;
    int vel = (int)((now->velocity >> 24) & 127u);

    int drive = clampi((int)def.drive + dtear + ((vel - 80) >> 3), 0, 99);
    int fb_amt = clampi((int)def.fb + dtear, 0, 99);
    int index_amt = clampi((int)def.index + (dtear >> 1), 0, 99);
    int layer_amt = (def.flags & SIRENA_LAYER_OFF) ? 0
                  : clampi((int)def.layer + dswell, 0, 99);
    int vib_c = clampi((int)def.vib + (dswell >> 1), 0, 60);
    int wow_c_amp = clampi((int)def.wow * 2 + ((clampi(val[P_WOW], 0, 100) - 50) >> 2)
                           + (dswell >> 3), 0, 24);
    int pump_depth = (def.flags & SIRENA_PUMPOFF) ? 0
                   : clampi(clampi(val[P_PUMP], 0, 100) + (dswell >> 2), 0, 99);
    int echo_amt = clampi(clampi(val[P_ECHO], 0, 100) + (dfog >> 1), 0, 99);
    int verb_amt = clampi((int)def.verb + dfog, 0, 99);
    if (def.flags & SIRENA_SHATTER) echo_amt = clampi(echo_amt + 26, 0, 99);

    // pitch: wow and drift, vibrato ramping in, the bend into the note
    const u32 lay_inc = SIRENA_LFO_INC[held_u(def.layrate, 0, 99)];
    const u32 pump_inc = SIRENA_LFO_INC[held_u(def.pumprate, 0, 99)];
    v->wow_phase += SIRENA_LFO_INC[34] * (u32)FRAMES;
    v->vib_phase += SIRENA_LFO_INC[72] * (u32)FRAMES;
    v->lay_phase += lay_inc * (u32)FRAMES;
    v->pump_phase += pump_inc * (u32)FRAMES;
    v->drift_rng = v->drift_rng * 1664525u + 1013904223u;
    v->drift += (int)(v->drift_rng >> 24) - 128;
    v->drift -= v->drift >> 6;
    v->bend_q4 -= v->bend_q4 >> 6;   // a slow scoop into pitch, not a chirp
    int vib_ramp = v->age < 11025u ? 0
                 : v->age > 22050u ? 32767
                 : clampi((int)((v->age - 11025u) * 3u), 0, 32767);
    int cents = ((sine_interp(v->sine, v->wow_phase) * wow_c_amp) >> 15)
              + ((clampi(v->drift >> 7, -35, 35) * wow_c_amp * 41) >> 12)
              + (((sine_interp(v->sine, v->vib_phase) * vib_c) >> 15) * vib_ramp >> 15)
              + (v->bend_q4 >> 4);
    Loop b;
    b.step = step_cents(now->step, cents);
    b.mod_step = (b.step >> 4) * (u32)held_u(def.ratio, 4, 96);
    b.car2_step = step_cents(b.step, (int)def.detune);
    b.sstep = b.step >> 1;

    int gain_q8 = 256 + ((drive * 75) >> 3);
    b.asym = drive * 40;
    b.sub_g = (int)def.sub * 260;
    b.noise_g = (int)def.noise * 900;
    b.stack = def.stack ? 1 : 0;

    // the filter, once a block. Resonance is the voice's own, rising a
    // little as the aperture closes (there is no resonance knob: the
    // eight values are the whole interface).
    int oct = 0;
    { u32 r = now->step; while (r >= 25480916u && oct < 6) { r >>= 1; ++oct; } }
    int follow = (def.flags & SIRENA_NOFOLLOW) ? 0 : (int)def.follow;
    int cut_idx = clampi((int)def.cutoff + ((dopen * 3) >> 2)
                         + (((v->filt.level_q8 >> 8) * (int)def.fenv) >> 15)
                         + ((oct * follow * 683) >> 12)
                         + (((vel - 80) * 683) >> 12), 0, 99);
    int reso = clampi((int)def.reso + (dopen < 0 ? (-dopen >> 2) : 0), 0, 99);
    int g = SIRENA_CUT_G[cut_idx];
    int kk = 32768 - reso * 300;
    if (kk < 2600) kk = 2600;
    b.a1 = (int)udiv32(1u << 28, (u32)(16384 + ((g * (g + kk)) >> 14)));
    b.a2 = (g * b.a1) >> 14;
    b.a3 = (g * b.a2) >> 14;

    // the pump: a ducking pulse once a cycle, recovering between. The
    // gain course is worked once a block and ramped across it.
    int pump_g0, pump_g1;
    {
        u32 ph = v->pump_phase;
        u32 ph1 = ph + pump_inc * (u32)FRAMES;
        int t0 = (int)(ph >> 17);              // 0..32767 through the cycle
        int t1 = (int)(ph1 >> 17);
        int duck0 = ((32767 - t0) * (32767 - t0)) >> 15;
        int duck1 = ((32767 - t1) * (32767 - t1)) >> 15;
        pump_g0 = 32767 - ((duck0 * pump_depth * 26) >> 12);
        pump_g1 = 32767 - ((duck1 * pump_depth * 26) >> 12);
        if (pump_g0 < 6000) pump_g0 = 6000;
        if (pump_g1 < 6000) pump_g1 = 6000;
    }
    sirena_act_pump = (u32)pump_g0;

    // space amounts
    int lay_depth = layer_amt * 5;             // self-layer wander, samples
    b.lay_mix = layer_amt * 170;
    b.lay_on = b.lay_mix > 400;
    b.lay_depth = lay_depth;
    b.lay_phase = v->lay_phase;
    b.lay_inc = lay_inc;
    {   // the wander as a fixed-point delay (Q16 samples), stepped linearly across the block
        int w0 = (sine_interp(v->sine, v->lay_phase) * lay_depth) * 2;
        int w1 = (sine_interp(v->sine, v->lay_phase + lay_inc * (u32)FRAMES) * lay_depth) * 2;
        b.lay_w = w0;
        b.lay_dw = (w1 - w0) >> 7;
    }
    b.echo_samp = clampi((int)def.echot * 176, 800, 31000);
    b.echo_wet = echo_amt * 165;
    b.echo_off_r = (def.flags & SIRENA_SHATTER) ? 977 : 389;
    b.echo_on = b.echo_wet > 300 || (def.flags & SIRENA_FREEZE);
    b.echo_fb = (def.flags & SIRENA_FREEZE) ? 29500
              : (def.flags & SIRENA_SHATTER) ? 17000 : 12500;
    // The return's damping pole runs every frame now (the first draft ran it
    // every thirty-second, and the same numbers made a far duller echo).
    b.damp_a = clampi(26000 - (int)def.damp * 260, 4000, 26000);
    b.verb_mix = verb_amt * 90;
    if (b.verb_mix <= 300 || !b.lay_on) b.verb_mix = 0;   // the room is the self-layer, widened
    b.lay_gain_l = b.lay_mix + b.verb_mix;

    // the envelopes
    int amp_attacking = v->amp.stage == 1;
    b.idle = v->amp.stage == 0;                // done sounding: only the wet tail is read
    int amp_acc, amp_delta, filt_acc, filt_delta;
    env_block(v->amp, def.sus, def.dec, amp_acc, amp_delta);
    env_block(v->filt, 22, def.fdec, filt_acc, filt_delta);
    (void)filt_delta;
    b.filt_env = filt_acc >> 15;
    // the index follows the brightness envelope: it blooms in behind
    // the amp and settles to a body not far below its peak, so the
    // attack is present without the bright stab on top of it
    int idx_now = (int)def.ifloor + (((index_amt - (int)def.ifloor) * b.filt_env) >> 15);
    if (idx_now < 0) idx_now = 0;
    b.idx85 = idx_now * 85;                    // phase offset scale (340 a step, in quarters)
    // Feedback, phase distortion and drive bloom in over the first
    // tens of milliseconds (faster on the fast sounds) and then stay
    // at full strength: the body keeps its tear, only the note-on
    // stops arriving at full strength on sample one.
    {
        int shift = clampi(7 - (((int)def.atk - 48) >> 3), 2, 6);
        v->bloom += (32767 - v->bloom) >> shift;
        if (v->bloom > 32767) v->bloom = 32767;
    }
    b.fb_q = (fb_amt * 110 * v->bloom) >> 15;
    b.pd_mix = ((int)def.pd * 26 * v->bloom) >> 15;
    b.gain_q8 = 256 + (((gain_q8 - 256) * v->bloom) >> 15);

    // The amp attack is eased (smoothstep) rather than linear: no hard
    // corner at note-on or at the peak, so even a fast attack lands
    // round. Decay, sustain and release keep their shape.
    int amp0 = amp_acc >> 15;
    int amp1 = (amp_acc + (amp_delta * 128)) >> 15;
    if (amp_attacking) {
        int t0 = clampi(amp0, 0, 32767) >> 7;
        int t1 = clampi(amp1, 0, 32767) >> 7;
        amp0 = (t0 * t0 * (768 - 2 * t0)) >> 9;
        amp1 = (t1 * t1 * (768 - 2 * t1)) >> 9;
    }
    int gain0 = (int)((amp0 * pump_g0) >> 15);
    int gain1 = (int)((amp1 * pump_g1) >> 15);
    b.amp_acc = gain0 << 15;
    b.amp_inc = (gain1 - gain0) * 256;

    render_loop(v, b, out);

    if (b.idle) { v->dc_y = 0; v->ic1 = v->ic2 = 0; v->fb_y = 0; }
    sirena_act_stamp += 1u;
    sirena_act_env = (u32)clampi(gain1, 0, 32767);
}

extern "C" void sirena_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("sirena_reset");
extern "C" void sirena_reset(unsigned slot, unsigned voice, void* state) {
    (void)slot;
    (void)voice;
    if (state == 0) return;
    u32* words = (u32*)state;
    for (u32 i = 0; i < (u32)VOICE_BYTES / 4u; ++i) words[i] = 0;
}
