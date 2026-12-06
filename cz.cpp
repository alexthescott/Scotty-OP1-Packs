// The example pack `cz`: a synth engine of level 9 (docs/level-9.md) in the
// manner of the Casio CZ-5000: phase distortion. It changes no place of the
// firmware and names no address of it. The page lives in cz_page.cpp; the
// shared definitions are in cz.h; the tables and factory voices are made by
// gen_cz.py (cz_tables.inc, cz_presets.inc).
//
// What the owner meets: `cz` in the unit's engine list (shift and T1 on a
// synth sound), and a folder `cz` of its fifteen sounds in the sound list.
// A voice is two lines, each DCO -> DCW -> DCA as on the CZ: the DCO reads a
// cosine with its phase bent by the waveform's own map, the DCW envelope's
// level is the amount of the bend (at 0 the line is a sine, at 99 the full
// waveform), and the resonant waveforms are a windowed sine whose inner
// cycle count, 1 to 16, rides the same envelope. The eight knob values are
// macros over the voice's definition (see cz.h). The unit's own envelope,
// play mode, glide, effect and LFOs work on it as on any engine; the CZ's
// own amplitude shaping is the lines' DCA envelopes inside.
//
// The sound, one line, one frame: the phase advances by the note's step (the
// line's own step carries the vibrato, the pitch envelope and, for line 2,
// the detune). The waveform is the cosine read at the distorted phase:
//   saw        a two-piece phase map whose breakpoint closes with the bend
//   square     a plateau map: the phase lingers at the peaks, then whips on
//   pulse      the plateau map with its crossing pulled earlier as it bends
//   double sine the phase pushed forward mid-cycle: the octave grows
//   saw-pulse  the saw's map on the first half, the plateau on the second
//   resonance  a window (falling, triangle, trapezoid) over a sine of 1 to
//              16 cycles to the note's one, blended in with the bend
// Two waveforms of one DCO sound on alternate cycles, as the CZ's do; a
// resonant waveform may not pair with a resonant one, as on the CZ. The DCW
// amount the bend sees is the envelope's level times the line's amount,
// the knob's amount, the key follow and the velocity. The lines then mix by
// the voice's mode (single, dual, ring: the two waves multiplied, noise:
// line 1 amplitude-modulated by noise under line 2's envelope) and pass
// through the voice's stereo chorus (one delay line a channel, in the
// voice's memory; type 1 moves the two together, type 2 against).
//
// Simplifications against a real CZ-5000, stated plainly: the phase maps'
// ratios are worked out once a block from the block's first distortion, not
// once a frame; the pitch envelope is one amount per line, its shape the
// line's DCW envelope, not an eight-step envelope of its own; ring and
// noise modulation are at the lines' outputs rather than inside the DCOs;
// the chorus is per voice, not one for the whole sound.
//
// On the audio thread render allocates nothing, writes no line, calls
// nothing and divides nothing by a variable (the two divisions it needs, at
// a step's start and once a block for a map's ratios, are worked out by
// shifts and subtractions below). Everything is worked in whole numbers.

#include "build_r6e_card.h"
#include "cz.h"

extern "C" const Op1fCard op1f_card_cz OP1F_NAMED("op1f_card_cz");

#include "cz_tables.inc"
#include "cz_presets.inc"

enum { ASK = 0, FRAMES = 128, BLOCK_LEVEL_9 = 52 };
enum { CH_LINE = 2048, VOICE_BYTES = 10240 };

// ---------------------------------------------------------------- helpers

static int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static u32 held_u(int v, int least, int most) { return (u32)(v < least ? least : v > most ? most : v); }

// a / b by shifts and subtractions (b never 0 here), as in pluck's length.
static u32 udiv32(u32 a, u32 b) {
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= 1u << i; }
    }
    return q;
}
static int sdiv32(int a, u32 b) { return a < 0 ? -(int)udiv32((u32)-a, b) : (int)udiv32((u32)a, b); }

// x * r / 65536 with x a 16-bit phase part and r a ratio in 65536ths (at most
// about 19): the products stay in 32 bits because x is split in two.

// The sine of a phase (a whole cycle is 2^32), from the 512-point table with
// a straight line between points. The cosine is the same a quarter on.
static inline int sine_here(const short* tab, u32 phase) __attribute__((always_inline));
static inline int sine_here(const short* tab, u32 phase) {
    u32 idx = phase >> 23;
    u32 frac = (phase >> 7) & 0xffffu;
    int a = tab[idx], b = tab[(idx + 1u) & 511u];
    return a + (((b - a) * (int)(frac >> 1)) >> 15);
}

int cz_sine_read(u32 phase) { return sine_here(CZ_SINE, phase); }

// ---------------------------------------------------------------- the definitions the sound plays

static CzVoice edit_store[8][2];
static volatile u32 edit_live[8];
static volatile u32 edit_on[8];

const CzVoice* cz_voice_of(unsigned slot) {
    if (slot >= 8u || !edit_on[slot]) return &CZ_FACTORY[0];
    return &edit_store[slot][edit_live[slot] & 1u];
}

void cz_publish(unsigned slot, const CzVoice* voice) {
    if (slot >= 8u) return;
    cz_voice_copy(edit_store[slot][(edit_live[slot] & 1u) ^ 1u], *voice);
    edit_live[slot] = (edit_live[slot] & 1u) ^ 1u;         // one word: the sound takes the new copy whole
    edit_on[slot] = 1;
}

volatile u32 cz_act_stamp, cz_act_slot, cz_act_env, cz_act_step, cz_act_remain, cz_act_dur, cz_act_d;

// ---------------------------------------------------------------- envelopes

struct CzEnvState {
    int level_q8;                                          // the level, in 256ths of a 0..32767 level
    int inc_q8;                                            // its change a frame
    u32 remain, dur;                                       // the frames left in this step, of this many
    u8 step, state;                                        // state: 0 at rest, 1 the key down, 2 let go
    u8 spare[2];
};

static void env_goto(CzEnvState& e, const CzEnv& def, u32 step, u32 rate_scale) {
    e.step = (u8)step;
    if (step > 7u || step > def.end) { e.state = 0; e.inc_q8 = 0; e.remain = 0; e.dur = 1; return; }
    u32 ri = def.step[step].rate;
    if (ri > 99u) ri = 99u;
    u32 dur = (CZ_ENV_DUR[ri] * rate_scale) >> 8;
    if (!dur) dur = 1;
    int target = def.step[step].level * 331;
    if (target > 32767) target = 32767;
    e.inc_q8 = sdiv32((target << 8) - e.level_q8, dur);
    e.remain = dur;
    e.dur = dur;
}

static void env_start(CzEnvState& e, const CzEnv& def, u32 rate_scale) {
    e.level_q8 = 0;
    e.state = 1;
    env_goto(e, def, 0, rate_scale);
}

static void env_release(CzEnvState& e, const CzEnv& def, u32 rate_scale) {
    if (!e.state) return;
    e.state = 2;
    if (def.sus != 255u && e.step <= def.sus) {
        if (def.sus >= def.end) { e.state = 0; e.inc_q8 = 0; e.remain = 0; }
        else env_goto(e, def, def.sus + 1u, rate_scale);
    }
}

// One block of an envelope, worked out once for the block: the envelope is
// straight lines between its steps' levels, so the block's course is its
// level at the block's start and at its end, and the loop below adds the
// difference a frame at a time. A step that ends inside the block is landed
// on exactly and the next begun; the one corner that can fall inside a
// block is straightened, which at these rates (the fastest step is 176
// frames, the block 128) is not a difference an ear finds. The envelope's
// state is left as it stands at the block's end. acc and delta are the
// loop's words: acc in 8192ths of a level, delta what a frame adds.
static void env_block(CzEnvState& e, const CzEnv& def, u32 rate_scale, int& acc, int& delta) {
    int start = e.level_q8;
    u32 left = (u32)FRAMES;
    while (e.state && e.remain <= left) {
        left -= e.remain;
        int target = def.step[e.step].level * 331;
        if (target > 32767) target = 32767;
        e.level_q8 = target << 8;
        if (e.state == 1 && def.sus != 255u && e.step == def.sus) { e.inc_q8 = 0; e.remain = 0; break; }
        if (e.step >= def.end) { e.state = 0; e.inc_q8 = 0; e.remain = 0; break; }
        env_goto(e, def, e.step + 1u, rate_scale);
    }
    if (e.state && e.remain > left) {
        e.level_q8 += e.inc_q8 * (int)left;
        if (e.level_q8 < 0) e.level_q8 = 0;
        if (e.level_q8 > (32767 << 8)) e.level_q8 = 32767 << 8;
        e.remain -= left;
    }
    acc = start << 7;
    delta = e.level_q8 - start;
}


// ---------------------------------------------------------------- waveforms

enum { WK_SEG = 0, WK_PLATEAU = 1, WK_DBL = 2, WK_SAWPULSE = 3, WK_RES = 4 };
struct WavePrep {
    u32 kind;
    u32 bx, by, r1, r2;                                    // the saw's two-piece map (and saw-pulse's first half)
    u32 rbx, rby, rr1, rr2;                                // the plateau's map (and saw-pulse's second half)
    u32 wp, invw, invr;                                    // the plateau's crossing and the halves' scales
    u32 dd, winkind;                                       // double sine's push; the resonance's window
};

static u32 ratio16(u32 num, u32 den) { return udiv32(num << 16, den); }   // num/den in 65536ths, num at most 65535

static inline void prep_wave(WavePrep& p, u32 fam, u32 d) __attribute__((always_inline));
static inline void prep_wave(WavePrep& p, u32 fam, u32 d) {
    p.kind = 0;
    p.bx = 0; p.by = 0; p.r1 = 0; p.r2 = 0;
    p.rbx = 0; p.rby = 0; p.rr1 = 0; p.rr2 = 0;
    p.wp = 0; p.invw = 0; p.invr = 0;
    p.winkind = 0;
    p.dd = 0;
    if (fam == 0u || fam == 4u) {                          // saw (and saw-pulse's first half)
        p.kind = fam == 0u ? (u32)WK_SEG : (u32)WK_SAWPULSE;
        p.bx = 32768u - ((d * 30802u) >> 15);              // the breakpoint: a half at no bend, 0.03 of a cycle at full
        p.by = 32768u;
        p.r1 = ratio16(p.by, p.bx) >> 4;
        p.r2 = ratio16(32768u, 65536u - p.bx) >> 4;
    }
    if (fam == 1u || fam == 2u || fam == 4u) {             // the plateau (square, pulse, saw-pulse's second half)
        if (fam != 4u) p.kind = (u32)WK_PLATEAU;
        u32 push = (d * 29491u) >> 15;                     // 0.45 of a cycle in 65536ths, by the bend
        p.rbx = 32768u + push;
        p.rby = 32768u - push;
        p.rr1 = ratio16(p.rby, p.rbx) >> 4;
        p.rr2 = ratio16(65536u - p.rby, 65536u - p.rbx) >> 4;
        p.wp = fam == 2u ? 32768u - ((d * 22938u) >> 15) : 32768u;   // the pulse's crossing comes earlier
        p.invw = ratio16(65535u, p.wp) >> 4;
        p.invr = ratio16(65535u, 65536u - p.wp) >> 4;
    }
    if (fam == 3u) {                                       // double sine
        p.kind = (u32)WK_DBL;
        p.dd = d + ((d * 13107u) >> 16);                   // the bend, and a fifth more
    }
    if (fam >= 5u) {                                       // the resonances
        p.kind = (u32)WK_RES;
        p.winkind = fam - 5u;
    }
}

// The plateau's inner map: slow, then a whip through the rest.
static inline u32 plateau_r(const WavePrep& p, u32 u16) __attribute__((always_inline));
static inline u32 plateau_r(const WavePrep& p, u32 u16) {
    return u16 < p.rbx ? (u16 * p.rr1) >> 12 : p.rby + (((u16 - p.rbx) * p.rr2) >> 12);
}

struct CzLineState {
    u32 phase;
    CzEnvState dcw, dca;
    u8 res_n, parity;                                      // the resonance's latched count; which waveform sounds
    u8 spare[2];
    WavePrep prep[2];                                      // the block's maps, one a waveform of the pair
};

static inline int wave_eval(const short* tab, const WavePrep& p, u32 ph, u32 res_n, u32 d) __attribute__((always_inline));
static inline int wave_eval(const short* tab, const WavePrep& p, u32 ph, u32 res_n, u32 d) {
    if (p.kind == (u32)WK_SEG) {
        u32 t16 = ph >> 16;
        u32 phi16 = t16 < p.bx ? (t16 * p.r1) >> 12 : p.by + (((t16 - p.bx) * p.r2) >> 12);
        return sine_here(tab, (phi16 << 16) + 0x40000000u);
    }
    if (p.kind == (u32)WK_PLATEAU) {
        u32 t16 = ph >> 16;
        u32 u16 = t16 < p.wp ? (t16 * p.invw) >> 12 : ((t16 - p.wp) * p.invr) >> 12;
        u32 r = plateau_r(p, u16);
        u32 phi16 = t16 < p.wp ? (r >> 1) : 32768u + (r >> 1);
        return sine_here(tab, (phi16 << 16) + 0x40000000u);
    }
    if (p.kind == (u32)WK_DBL) {
        u32 x16 = ph >> 16;
        u32 pr = x16 * (65536u - x16);                     // the phase's push, most at the cycle's middle
        u32 shift = (pr >> 8) * (p.dd >> 7);
        return sine_here(tab, ph + shift + 0x40000000u);
    }
    if (p.kind == (u32)WK_SAWPULSE) {
        u32 half = ph >> 31;
        u32 h16 = (ph & 0x7fffffffu) >> 15;
        u32 v = half == 0u ? (h16 < p.bx ? (h16 * p.r1) >> 12 : p.by + (((h16 - p.bx) * p.r2) >> 12))
                           : plateau_r(p, h16);
        u32 phi16 = half ? 32768u + (v >> 1) : (v >> 1);
        return sine_here(tab, (phi16 << 16) + 0x40000000u);
    }
    // the resonances: the window over the inner sine, blended in with the bend
    u32 t16 = ph >> 16;
    u32 win;
    if (p.winkind == 0u) win = (65535u - t16) >> 1;                       // falling
    else if (p.winkind == 1u) { u32 tr = t16 < 32768u ? t16 : 65535u - t16; win = tr > 32767u ? 32767u : tr; }
    else {                                                                // trapezoid: up, across, down
        u32 up = (t16 * 5u) >> 1, dn = ((65535u - t16) * 5u) >> 1;
        win = up < dn ? up : dn;
        if (win > 32767u) win = 32767u;
    }
    int res = ((int)win * (int)tab[(ph * res_n) >> 23]) >> 15;
    int plain = sine_here(tab, ph + 0x40000000u);
    return (int)(((int)(32767u - d) * plain) >> 15) + (int)(((int)d * res) >> 15);
}

// One point of a waveform for the page's drawings: the same maps, worked out
// for the one point (slowly, with the divider: the display thread only).
int cz_display_wave(unsigned fam, u32 d, u32 phase) {
    WavePrep p;
    CzLineState s;
    s.phase = phase;
    s.parity = 0;
    u32 res_n = 1u + ((d * 15u + 16384u) >> 15);
    if (res_n > 16u) res_n = 16u;
    prep_wave(p, fam & 7u, d);
    return wave_eval(CZ_SINE, p, s.phase, res_n, d);
}

// An envelope's working copy, held by the render for one block (see
// cz_render): its state, its points and its steps, all in the render's own
// words, so the loop reads nothing of the definition per frame.
struct CzEnvHere {
    int level, inc;
    u32 remain, dur;
    u8 step, state, sus, end;
    CzStep steps[8];
};

static inline u32 env_here_run(CzEnvHere& e, u32 rate_scale) __attribute__((always_inline));
static inline u32 env_here_run(CzEnvHere& e, u32 rate_scale) {
    if (e.state && e.remain) {
        e.level += e.inc;
        if (e.level < 0) e.level = 0;
        if (e.level > (32767 << 8)) e.level = 32767 << 8;
        if (--e.remain == 0u) {
            if (e.state == 1 && e.sus != 255u && e.step == e.sus) e.inc = 0;   // the sustain: hold
            else if (e.step >= e.end) { e.state = 0; e.inc = 0; }
            else {
                ++e.step;
                u32 ri = e.steps[e.step].rate;
                if (ri > 99u) ri = 99u;
                u32 dur = (CZ_ENV_DUR[ri] * rate_scale) >> 8;
                if (!dur) dur = 1;
                int target = e.steps[e.step].level * 331;
                if (target > 32767) target = 32767;
                e.inc = sdiv32((target << 8) - e.level, dur);
                e.remain = dur;
                e.dur = dur;
            }
        }
    }
    return (u32)e.level >> 8;
}

// ---------------------------------------------------------------- the voice's memory

struct CzVoiceState {
    CzLineState line[2];
    u32 vib_phase, vib_age, ch_lfo, noise, sounding, ch_at;
    short sine[512];                                       // the voice's own copy of the sine table, made at
                                                           // FRESH: the table's home in the pack is far slower
                                                           // to read per frame than the voice's memory
    short ch_line[2][CH_LINE];
};
static_assert(sizeof(CzVoiceState) <= (u32)VOICE_BYTES, "the voice's memory is what the ask says");

static void copy_sine_table(CzVoiceState* v) {
    const u32* from = (const u32*)CZ_SINE;
    u32* to = (u32*)v->sine;
    for (u32 i = 0; i < 256u; ++i) to[i] = from[i];
}

struct LineBlock {
    u32 step;                                              // the line's own step for this block
    u32 amt;                                               // the DCW amount as played, 0..32767
    int level_q;                                           // the line's level in 32767ths
};

static LineBlock prep_line(const CzVoice& def, const CzLineState& s, u32 li, u32 step, const int* val,
                           int vib_cents) {
    const CzLineDef& ld = def.line[li];
    LineBlock b;
    int cents = vib_cents + (int)(((int)ld.penv * (int)(s.dcw.level_q8 >> 8)) >> 15);
    if (li == 1u) cents += val[P_DETUNE] - 50;
    u32 adj = (step >> 16) * held_u(cents < 0 ? -cents : cents, 0, 250) * 38u;   // the step's share of the cents
    b.step = cents < 0 ? step - adj : step + adj;
    u32 amt = (held_u(val[P_DCW], 0, 100) * 331u * (held_u(ld.amt, 0, 99) * 331u)) >> 15;
    if (amt > 32767u) amt = 32767u;
    u32 r = step, oct = 0;                                 // the key follow: octaves over middle C's step
    while (r >= 25480916u && oct < 9u) { r >>= 1; ++oct; }
    int kf_q = 32767 - (int)(held_u(ld.kf, 0, 9) * oct * 819u);
    if (kf_q < 4096) kf_q = 4096;
    amt = (amt * (u32)kf_q) >> 15;
    b.amt = amt;
    b.level_q = (int)(held_u(ld.level, 0, 99) * 331u);
    return b;
}

static inline int chorus_read(const short* line, u32 at, u32 delay_q8) __attribute__((always_inline));
static inline int chorus_read(const short* line, u32 at, u32 delay_q8) {
    u32 whole = delay_q8 >> 8;
    u32 frac = delay_q8 & 255u;
    int a = line[(at - whole) & (u32)(CH_LINE - 1)];
    int b = line[(at - whole - 1u) & (u32)(CH_LINE - 1)];
    return a + (((b - a) * (int)frac) >> 8);
}

extern "C" void cz_render(const Op1fVoiceBlock* now) OP1F_NAMED("cz_render");
extern "C" void cz_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    CzVoiceState* v = (CzVoiceState*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || v == 0) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return;
    }
    const int* val = now->values;
    const CzVoice& def = edit_on[now->slot & 7u] ? *cz_voice_of(now->slot & 7u) : CZ_FACTORY[held_u(val[P_VOICE], 0, 14)];
    u32 rate_scale = ((150u - held_u(val[P_RATE], 0, 100)) * 655u) >> 8;
    if (now->events & (u32)OP1F_VOICE_FRESH) {
        copy_sine_table(v);
        v->sounding = 0;
        v->vib_age = 0;
        v->noise = 0x9e3779b9u + now->voice * 977u;
        for (u32 li = 0; li < 2u; ++li) {
            v->line[li].dcw.state = 0;
            v->line[li].dca.state = 0;
            v->line[li].parity = 0;
            v->line[li].res_n = 1;
        }
    }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        v->sounding = 1;
        v->vib_age = 0;
        cz_act_slot = now->slot;
        for (u32 li = 0; li < 2u; ++li) {
            v->line[li].phase = 0;
            v->line[li].parity = 0;
            v->line[li].res_n = 1;
            env_start(v->line[li].dcw, def.line[li].dcw, rate_scale);
            env_start(v->line[li].dca, def.line[li].dca, rate_scale);
        }
    }
    if (now->events & (u32)OP1F_VOICE_ENDS) {
        for (u32 li = 0; li < 2u; ++li) {
            env_release(v->line[li].dcw, def.line[li].dcw, rate_scale);
            env_release(v->line[li].dca, def.line[li].dca, rate_scale);
        }
    }
    if (!v->sounding) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return;
    }
    // the vibrato, once a block: its depth in cents, faded in over its delay
    v->vib_phase += CZ_VIB_INC[held_u(def.vibRate, 0, 99)] * (u32)FRAMES;
    v->vib_age += (u32)FRAMES;
    u32 delay_smp = held_u(def.vibDelay, 0, 99) * 882u;
    u32 fade_q = delay_smp == 0u || v->vib_age >= delay_smp ? 32767u : udiv32(v->vib_age << 15, delay_smp);
    int vib_cents = ((sine_here(v->sine, v->vib_phase) * (int)held_u(val[P_VIB], 0, 100)) >> 15);
    vib_cents = (vib_cents * (int)fade_q) >> 15;
    // the velocity's share of the bend: a fixed key's word is near full
    u32 vel_q = 19660u + ((u32)(now->velocity >> 24) & 127u) * 103u;
    if (vel_q > 32767u) vel_q = 32767u;
    // each line's block: its step, its amount, its maps at the block's first bend
    LineBlock lb[2];
    WavePrep wp[2][2];
    for (u32 li = 0; li < 2u; ++li) {
        lb[li] = prep_line(def, v->line[li], li, now->step, val, vib_cents);
        lb[li].amt = (lb[li].amt * vel_q) >> 15;
        u32 d0 = ((v->line[li].dcw.level_q8 >> 8) * lb[li].amt) >> 15;
        prep_wave(wp[li][0], def.line[li].wave1 & 7u, d0);
        prep_wave(wp[li][1], def.line[li].wave2 > 7u ? (def.line[li].wave1 & 7u) : (def.line[li].wave2 & 7u), d0);
    }
    // The envelopes' courses for this block, and the loop's own words for
    // everything it touches per frame. The base counts a render's cycles,
    // and this machine charges for bulk: measured with the envelopes, the
    // waves and the mix interleaved over array-indexed state, one render
    // cost over 100,000 cycles and the base switched the engine off.
    int acc_w0, dlt_w0, acc_a0, dlt_a0, acc_w1, dlt_w1, acc_a1, dlt_a1;
    env_block(v->line[0].dcw, def.line[0].dcw, rate_scale, acc_w0, dlt_w0);
    env_block(v->line[0].dca, def.line[0].dca, rate_scale, acc_a0, dlt_a0);
    env_block(v->line[1].dcw, def.line[1].dcw, rate_scale, acc_w1, dlt_w1);
    env_block(v->line[1].dca, def.line[1].dca, rate_scale, acc_a1, dlt_a1);
    u32 amt0 = lb[0].amt, amt1 = lb[1].amt;
    u32 mode = def.mode > 3u ? 1u : def.mode;
    int bal = (int)held_u(val[P_BALANCE], 0, 100);
    int g1 = (150 - bal) * 218, g2 = (50 + bal) * 218;     // the lines' shares, in 32767ths
    int level_q = (int)(held_u(val[P_LEVEL], 0, 100) * 331u);
    // the chorus, once a block: its sweep for this block
    u32 ch_type = held_u(def.chType, 0, 2);
    v->ch_lfo += (CZ_VIB_INC[held_u(def.chRate, 0, 99)] >> 1) * (u32)FRAMES;
    int mod_q8 = (sine_here(v->sine, v->ch_lfo) * (int)held_u(def.chDepth, 0, 99) * 4) >> 7;
    u32 delay_l = (u32)(256000 + mod_q8), delay_r = (u32)(256000 + (ch_type == 2u ? -mod_q8 : mod_q8 / 2));
    if (delay_l < 51200u) delay_l = 51200u;
    if (delay_r < 51200u) delay_r = 51200u;
    u32 dlw = delay_l >> 8, drw = delay_r >> 8;            // the chorus reads whole frames (no interpolation)
    int mix_q = (int)(held_u(val[P_CHORUS], 0, 100) * 331u);
    u32 at = v->ch_at;
    u32 ph0 = v->line[0].phase, ph1 = v->line[1].phase;
    u32 par0 = v->line[0].parity, par1 = v->line[1].parity;
    u32 rn0 = v->line[0].res_n, rn1 = v->line[1].res_n;
    u32 has20 = def.line[0].wave2 <= 7u ? 1u : 0u, has21 = def.line[1].wave2 <= 7u ? 1u : 0u;
    WavePrep w0 = wp[0][par0 & 1u], w1 = wp[1][par1 & 1u];
    u32 step0 = lb[0].step, step1 = lb[1].step;
    int lvl0 = lb[0].level_q, lvl1 = lb[1].level_q;
    u32 noise = v->noise;
    const short* tab = v->sine;
    u32 last_d = 0;
    for (u32 k = 0; k < (u32)FRAMES; ++k) {
        acc_w0 += dlt_w0;
        acc_a0 += dlt_a0;
        acc_w1 += dlt_w1;
        acc_a1 += dlt_a1;
        u32 d0 = (((u32)(acc_w0 >> 15)) * amt0) >> 15;
        u32 d1 = (((u32)(acc_w1 >> 15)) * amt1) >> 15;
        int amp0 = acc_a0 >> 15, amp1 = acc_a1 >> 15;
        int wv0 = wave_eval(tab, w0, ph0, rn0, d0);
        int wv1 = wave_eval(tab, w1, ph1, rn1, d1);
        u32 before = ph0;
        ph0 += step0;
        if (ph0 < before) {
            if (has20) { par0 ^= 1u; w0 = wp[0][par0 & 1u]; }
            u32 n = 1u + ((d0 * 15u + 16384u) >> 15);
            rn0 = n > 16u ? 16u : n;
        }
        before = ph1;
        ph1 += step1;
        if (ph1 < before) {
            if (has21) { par1 ^= 1u; w1 = wp[1][par1 & 1u]; }
            u32 n = 1u + ((d1 * 15u + 16384u) >> 15);
            rn1 = n > 16u ? 16u : n;
        }
        last_d = d0;
        int s0 = ((wv0 * amp0) >> 15);
        s0 = (s0 * lvl0) >> 15;
        int dry;
        if (mode == 0u) {
            dry = (s0 * g1) >> 15;
        } else if (mode == 2u) {                           // ring: the waves multiplied, line 1's envelope over them
            int ring = (wv0 * wv1) >> 15;
            ring = (ring * amp0) >> 15;
            ring = (ring * lvl0) >> 15;
            dry = (ring * g1) >> 15;
        } else if (mode == 3u) {                           // noise: line 1 under noise shaped by line 2's envelope
            noise = noise * 1664525u + 1013904223u;
            int nval = (int)(noise >> 16) - 32768;
            int dq = ((amp1 * lvl1) >> 15);
            dq = (dq * g2) >> 15;
            int mod = 16384 + ((nval * dq) >> 16);
            dry = (s0 * g1) >> 15;
            dry = (dry * mod) >> 15;
        } else {                                           // dual
            int s1 = ((wv1 * amp1) >> 15);
            s1 = (s1 * lvl1) >> 15;
            dry = clamp16(((s0 * g1) >> 15) + ((s1 * g2) >> 15));
        }
        dry = clamp16(dry);
        v->ch_line[0][at] = (short)dry;                    // one line written: both taps read it
        int ol = dry, orr = dry;                           // at their own delays — a second line
        if (ch_type != 0u && mix_q > 0) {                  // would hold the same frames
            int wl = v->ch_line[0][(at - dlw) & (u32)(CH_LINE - 1)];
            int wr = v->ch_line[0][(at - drw) & (u32)(CH_LINE - 1)];
            ol = clamp16(dry + ((wl * mix_q) >> 16));
            orr = clamp16(dry + ((wr * mix_q) >> 16));
        }
        at = (at + 1u) & (u32)(CH_LINE - 1);
        out[2u * k] = clamp16((ol * level_q) >> 15) << 16;
        out[2u * k + 1u] = clamp16((orr * level_q) >> 15) << 16;
    }
    v->ch_at = at;
    v->noise = noise;
    v->line[0].phase = ph0;
    v->line[1].phase = ph1;
    v->line[0].parity = (u8)par0;
    v->line[1].parity = (u8)par1;
    v->line[0].res_n = (u8)rn0;
    v->line[1].res_n = (u8)rn1;
    cz_act_stamp += 1u;
    cz_act_env = (u32)(acc_w0 >> 15);
    cz_act_d = last_d;
    cz_act_step = v->line[0].dcw.step;
    cz_act_remain = v->line[0].dcw.remain;
    cz_act_dur = v->line[0].dcw.dur;
}

// On the display thread at the frame after a voice was handed to the engine,
// before that voice's next render (build_r6e_card.h, Op1fEngine::reset): its
// memory cleared, the chorus line above all, and its sine table laid in. The
// header does not promise OP1F_VOICE_FRESH also comes when a reset exists, so
// the table is not left to the render's FRESH branch alone.
extern "C" void cz_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("cz_reset");
extern "C" void cz_reset(unsigned slot, unsigned voice, void* state) {
    (void)slot;
    (void)voice;
    if (state == 0) return;
    u32* words = (u32*)state;
    for (u32 i = 0; i < (u32)VOICE_BYTES / 4u; ++i) words[i] = 0;
    copy_sine_table((CzVoiceState*)state);
}
