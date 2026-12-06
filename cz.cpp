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
//   saw        a two-piece phase map whose knee closes with the bend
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
// through the voice's stereo chorus (one delay line read at two taps, in the
// voice's memory; type 1 moves the taps together, type 2 against).
//
// Simplifications against a real CZ-5000, stated plainly: the phase maps'
// ratios are worked out once a block from the block's first distortion, not
// once a frame; the pitch envelope is one amount per line, its shape the
// line's DCW envelope, not an eight-step envelope of its own; ring and
// noise modulation are at the lines' outputs rather than inside the DCOs;
// the chorus is per voice, not one for the whole sound.
//
// How a block is rendered, for the cost (the base switches an engine off
// that runs over; see the card's `cycles`): the per-block work first (events,
// vibrato, each line's step, amount and phase maps, the envelopes' courses),
// then one pass per line that writes its wave into the voice's scratch, a
// loop made for that one waveform so that it keeps its words in registers,
// then one pass that mixes the lines by the mode, then one that runs the
// chorus and writes `out`. On the audio thread render allocates nothing,
// writes no line, calls nothing of the base's and divides nothing at frame
// rate (the divisions once a block are cz_udiv's shifts and subtractions).
// Everything is worked in whole numbers.

#include "build_r6e_card.h"
#include "cz.h"

extern "C" const Op1fCard op1f_card_cz OP1F_NAMED("op1f_card_cz");

#include "cz_tables.inc"
#include "cz_presets.inc"

enum { FRAMES = 128, LEVEL_9_BLOCK_BYTES = 52, VOICE_BYTES = 7168, CHORUS_LINE = 2048 };
enum : u32 {
    Q15_MAX = 32767,
    QUARTER_CYCLE = 0x40000000u,                           // a quarter phase on, the sine table reads a cosine
    C5_STEP = 25480916u,                                   // the step of C5 (523 Hz): key follow counts octaves up from it
    VIB_DELAY_FRAMES_PER_UNIT = 882,                       // a vibrato delay unit: 10 ms at 88.2 kHz
    CHORUS_DELAY_Q8 = 256000,                              // the chorus taps' centre: 1,000 frames, in 256ths
    CHORUS_DELAY_LEAST_Q8 = 51200,                         // and the nearest they sweep: 200 frames
    VELOCITY_FLOOR_Q15 = 19660,                            // the softest key's share of the bend (0.6) ...
    VELOCITY_STEP_Q15 = 103,                               // ... and what each velocity step adds
    BALANCE_STEP_Q15 = 218,                                // a balance step's share: (150 - 0) x 218 = full
};

// ---------------------------------------------------------------- helpers

static int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static u32 clamp_u(int v, int least, int most) { return (u32)(v < least ? least : v > most ? most : v); }
static int sdiv(int a, u32 b) { return a < 0 ? -(int)cz_udiv((u32)-a, b) : (int)cz_udiv((u32)a, b); }

// The sine of a phase (a whole cycle is 2^32), from the 512-point table with
// a straight line between points. The cosine is the same a quarter on. Each
// table word is a point's value (low half) and the slope to the next (high
// half): one read for both ends of the line.
static inline int sine_point(const u32* tab, u32 idx) { return (int)(short)(tab[idx] & 0xffffu); }

static inline int sine_here(const u32* tab, u32 phase) __attribute__((always_inline));
static inline int sine_here(const u32* tab, u32 phase) {
    u32 pair = tab[phase >> 23];
    int value = (int)(short)(pair & 0xffffu), slope = (int)pair >> 16;
    return value + ((slope * (int)((phase >> 8) & 0x7fffu)) >> 15);
}

int cz_sine_read(u32 phase) { return sine_here(CZ_SINE_PAIR, phase); }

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

enum { ENV_AT_REST = 0, ENV_KEY_DOWN = 1, ENV_LET_GO = 2 };

struct CzEnvState {
    int level_q8;                                          // the level, in 256ths of a 0..32767 level
    int inc_q8;                                            // its change a frame
    u32 remain, dur;                                       // the frames left in this step, of this many
    u8 step, state;                                        // state: ENV_...
    u8 spare[2];
};

// A step's level (0..99) as a 0..32767 level.
static int step_target(const CzEnv& def, u32 step) {
    int target = def.step[step].level * CZ_UNIT_Q15;
    return target > (int)Q15_MAX ? (int)Q15_MAX : target;
}

static void env_rest(CzEnvState& e) { e.state = ENV_AT_REST; e.inc_q8 = 0; e.remain = 0; }

static void env_goto(CzEnvState& e, const CzEnv& def, u32 step, u32 rate_scale) {
    e.step = (u8)step;
    if (step > 7u || step > def.end) { env_rest(e); e.dur = 1; return; }
    u32 dur = (CZ_ENV_DUR[clamp_u(def.step[step].rate, 0, 99)] * rate_scale) >> 8;
    if (!dur) dur = 1;
    e.inc_q8 = sdiv((step_target(def, step) << 8) - e.level_q8, dur);
    e.remain = dur;
    e.dur = dur;
}

static void env_start(CzEnvState& e, const CzEnv& def, u32 rate_scale) {
    e.level_q8 = 0;
    e.state = ENV_KEY_DOWN;
    env_goto(e, def, 0, rate_scale);
}

static void env_release(CzEnvState& e, const CzEnv& def, u32 rate_scale) {
    if (e.state == ENV_AT_REST) return;
    e.state = ENV_LET_GO;
    if (cz_has_sustain(def) && e.step <= def.sus) {
        if (def.sus >= def.end) env_rest(e);
        else env_goto(e, def, def.sus + 1u, rate_scale);
    }
}

// An envelope's course over one block: a straight line from its level at the
// block's start to its level at the block's end, as the words a pass adds up
// (`acc` in 2^15ths of a level, `delta` what a frame adds). Steps that end
// inside the block are landed on exactly and the next begun, so the corners
// fall on the block's edges: at the envelope rate knob's top the shortest
// step is 87 frames against the block's 128, and the course straightened
// over 1.45 ms is not a difference an ear finds. The state is left as it
// stands at the block's end.
struct EnvCourse { int acc, delta; };

static EnvCourse env_block(CzEnvState& e, const CzEnv& def, u32 rate_scale) {
    int start = e.level_q8;
    u32 left = (u32)FRAMES;
    while (e.state != ENV_AT_REST && e.remain <= left) {
        left -= e.remain;
        e.level_q8 = step_target(def, e.step) << 8;
        if (e.state == ENV_KEY_DOWN && cz_has_sustain(def) && e.step == def.sus) { e.inc_q8 = 0; e.remain = 0; break; }
        if (e.step >= def.end) { env_rest(e); break; }
        env_goto(e, def, e.step + 1u, rate_scale);
    }
    if (e.state != ENV_AT_REST && e.remain > left) {
        e.level_q8 += e.inc_q8 * (int)left;
        if (e.level_q8 < 0) e.level_q8 = 0;
        if (e.level_q8 > ((int)Q15_MAX << 8)) e.level_q8 = (int)Q15_MAX << 8;
        e.remain -= left;
    }
    EnvCourse c = { start << 7, e.level_q8 - start };
    return c;
}

// ---------------------------------------------------------------- waveforms

// The phase maps' kinds, one a loop of its own in the line pass.
enum { WK_SAW, WK_PLATEAU, WK_DOUBLE_SINE, WK_SAW_PULSE, WK_RES_FALLING, WK_RES_TRIANGLE, WK_RES_TRAPEZOID };

// One waveform's phase map at one distortion, worked out once a block. Phase
// positions are in 65536ths of a cycle; slopes in 4096ths.
struct WavePrep {
    u32 kind;
    u32 saw_knee_x, saw_knee_y, saw_slope_lo, saw_slope_hi;      // saw, and saw-pulse's first half
    u32 plat_knee_x, plat_knee_y, plat_slope_lo, plat_slope_hi;  // the plateau: square, pulse, saw-pulse's second half
    u32 pulse_cross, pulse_scale_lo, pulse_scale_hi;             // where the plateau's halves meet, and their scales
    u32 double_push;                                             // double sine: how far mid-cycle is pushed on
};

static u32 ratio_q12(u32 num, u32 den) { return cz_udiv(num << 16, den) >> 4; }   // num/den in 4096ths, num < 65536

static void prep_wave(WavePrep& p, u32 wave, u32 d) {
    p.kind = 0;
    p.saw_knee_x = 0; p.saw_knee_y = 0; p.saw_slope_lo = 0; p.saw_slope_hi = 0;
    p.plat_knee_x = 0; p.plat_knee_y = 0; p.plat_slope_lo = 0; p.plat_slope_hi = 0;
    p.pulse_cross = 0; p.pulse_scale_lo = 0; p.pulse_scale_hi = 0;
    p.double_push = 0;
    if (wave == (u32)CZ_WAVE_SAW || wave == (u32)CZ_WAVE_SAW_PULSE) {
        p.kind = wave == (u32)CZ_WAVE_SAW ? (u32)WK_SAW : (u32)WK_SAW_PULSE;
        p.saw_knee_x = 32768u - ((d * 30802u) >> 15);      // half a cycle at no bend, 0.03 of one at full
        p.saw_knee_y = 32768u;
        p.saw_slope_lo = ratio_q12(p.saw_knee_y, p.saw_knee_x);
        p.saw_slope_hi = ratio_q12(32768u, 65536u - p.saw_knee_x);
    }
    if (wave == (u32)CZ_WAVE_SQUARE || wave == (u32)CZ_WAVE_PULSE || wave == (u32)CZ_WAVE_SAW_PULSE) {
        if (wave != (u32)CZ_WAVE_SAW_PULSE) p.kind = (u32)WK_PLATEAU;
        u32 push = (d * 29491u) >> 15;                     // up to 0.45 of a cycle
        p.plat_knee_x = 32768u + push;
        p.plat_knee_y = 32768u - push;
        p.plat_slope_lo = ratio_q12(p.plat_knee_y, p.plat_knee_x);
        p.plat_slope_hi = ratio_q12(65536u - p.plat_knee_y, 65536u - p.plat_knee_x);
        p.pulse_cross = wave == (u32)CZ_WAVE_PULSE ? 32768u - ((d * 22938u) >> 15) : 32768u;   // the pulse's comes earlier
        p.pulse_scale_lo = ratio_q12(65535u, p.pulse_cross);
        p.pulse_scale_hi = ratio_q12(65535u, 65536u - p.pulse_cross);
    }
    if (wave == (u32)CZ_WAVE_DOUBLE_SINE) {
        p.kind = (u32)WK_DOUBLE_SINE;
        p.double_push = d + ((d * 13107u) >> 16);          // the bend, and a fifth more
    }
    if (cz_is_resonant(wave)) p.kind = (u32)WK_RES_FALLING + (wave - (u32)CZ_WAVE_RES_FALLING);
}

// The saw's map: slow to the knee, then the rest of the half cycle.
static inline u32 saw_map(const WavePrep& p, u32 x16) {
    return x16 < p.saw_knee_x ? (x16 * p.saw_slope_lo) >> 12 : p.saw_knee_y + (((x16 - p.saw_knee_x) * p.saw_slope_hi) >> 12);
}

// The plateau's inner map: slow, then a whip through the rest.
static inline u32 plateau_map(const WavePrep& p, u32 x16) {
    return x16 < p.plat_knee_x ? (x16 * p.plat_slope_lo) >> 12 : p.plat_knee_y + (((x16 - p.plat_knee_x) * p.plat_slope_hi) >> 12);
}

static inline int cosine_at(const u32* tab, u32 phi16) { return sine_here(tab, (phi16 << 16) + QUARTER_CYCLE); }

// The resonances' windows over a cycle, 0..32767.
template <u32 KIND> static inline u32 res_window(u32 t16) {
    if (KIND == (u32)WK_RES_FALLING) return (65535u - t16) >> 1;
    if (KIND == (u32)WK_RES_TRIANGLE) { u32 tr = t16 < 32768u ? t16 : 65535u - t16; return tr > 32767u ? 32767u : tr; }
    u32 up = (t16 * 5u) >> 1, down = ((65535u - t16) * 5u) >> 1;    // trapezoid: up, across, down
    u32 win = up < down ? up : down;
    return win > 32767u ? 32767u : win;
}

// Whether a kind reads the distortion every frame: only the resonances' blend
// does; the other maps were prepared for the block.
template <u32 KIND> static inline bool reads_d_per_frame() { return KIND >= (u32)WK_RES_FALLING; }

// One frame of one waveform kind at phase `ph`, distortion `d`.
template <u32 KIND> static inline int wave_at(const u32* tab, const WavePrep& p, u32 ph, u32 res_cycles, u32 d)
    __attribute__((always_inline));
template <u32 KIND> static inline int wave_at(const u32* tab, const WavePrep& p, u32 ph, u32 res_cycles, u32 d) {
    if (KIND == (u32)WK_SAW) return cosine_at(tab, saw_map(p, ph >> 16));
    if (KIND == (u32)WK_PLATEAU) {
        u32 t16 = ph >> 16;
        bool first = t16 < p.pulse_cross;
        u32 u16 = first ? (t16 * p.pulse_scale_lo) >> 12 : ((t16 - p.pulse_cross) * p.pulse_scale_hi) >> 12;
        u32 r = plateau_map(p, u16);
        return cosine_at(tab, first ? (r >> 1) : 32768u + (r >> 1));
    }
    if (KIND == (u32)WK_DOUBLE_SINE) {
        u32 x16 = ph >> 16;
        u32 push = ((x16 * (65536u - x16)) >> 8) * (p.double_push >> 7);   // most at the cycle's middle
        return sine_here(tab, ph + push + QUARTER_CYCLE);
    }
    if (KIND == (u32)WK_SAW_PULSE) {
        u32 h16 = (ph & 0x7fffffffu) >> 15;
        if ((ph >> 31) == 0u) return cosine_at(tab, saw_map(p, h16) >> 1);
        return cosine_at(tab, 32768u + (plateau_map(p, h16) >> 1));
    }
    // the resonances: the window over the inner sine, blended in with the bend
    int res = ((int)res_window<KIND>(ph >> 16) * sine_point(tab, (ph * res_cycles) >> 23)) >> 15;
    int plain = sine_here(tab, ph + QUARTER_CYCLE);
    return (int)(((int)(32767u - d) * plain) >> 15) + (int)(((int)d * res) >> 15);
}

// The resonance's inner cycle count for a distortion: 1 to 16, taken at each cycle's start.
static inline u32 res_cycles_for(u32 d) {
    u32 n = 1u + ((d * 15u + 16384u) >> 15);
    return n > 16u ? 16u : n;
}

static int wave_any(const u32* tab, const WavePrep& p, u32 ph, u32 res_cycles, u32 d) {
    switch (p.kind) {
    case WK_SAW: return wave_at<WK_SAW>(tab, p, ph, res_cycles, d);
    case WK_PLATEAU: return wave_at<WK_PLATEAU>(tab, p, ph, res_cycles, d);
    case WK_DOUBLE_SINE: return wave_at<WK_DOUBLE_SINE>(tab, p, ph, res_cycles, d);
    case WK_SAW_PULSE: return wave_at<WK_SAW_PULSE>(tab, p, ph, res_cycles, d);
    case WK_RES_FALLING: return wave_at<WK_RES_FALLING>(tab, p, ph, res_cycles, d);
    case WK_RES_TRIANGLE: return wave_at<WK_RES_TRIANGLE>(tab, p, ph, res_cycles, d);
    default: return wave_at<WK_RES_TRAPEZOID>(tab, p, ph, res_cycles, d);
    }
}

// Points of a waveform for the page's drawings: the same maps as the sound's,
// worked out once for the trace (with the divider: the display thread only).
void cz_display_trace(unsigned wave, u32 d, u32 phase_step, int* out, u32 points) {
    WavePrep p;
    prep_wave(p, wave & 7u, d);
    u32 res_cycles = res_cycles_for(d), phase = 0;
    for (u32 i = 0; i < points; ++i, phase += phase_step) out[i] = wave_any(CZ_SINE_PAIR, p, phase, res_cycles, d);
}

// ---------------------------------------------------------------- the voice's memory

struct CzLineState {
    u32 phase;
    CzEnvState dcw, dca;
    u8 res_cycles;                                         // the resonance's inner cycles, latched at a cycle's start
    u8 which_wave;                                         // 0 the first waveform sounds this cycle, 1 the second
    u8 spare[2];
    u32 prep_key;                                          // what prep was worked out for (prep_key_of), 0 for nothing
    WavePrep prep[2];                                      // the line's maps, kept while its bend and waves stand
};

struct CzVoiceState {
    CzLineState line[2];
    u32 vib_phase, vib_age, chorus_lfo, noise, sounding, chorus_at;
    u32 sine[512];                                         // the voice's own copy of the sine table (copy_sine_table)
    short chorus_line[CHORUS_LINE];                        // the dry mix, read back at the chorus's two taps
    short wave[2][FRAMES];                                 // the block's line waves; the mix is left in wave[0]
};
static_assert(sizeof(CzVoiceState) <= (u32)VOICE_BYTES, "the voice's memory is what the ask says");

// The sine table into the voice's memory: in the emulator the table's home in
// the pack was far slower to read per frame than the voice's memory. On the
// unit six copies may cost more in cache than they save: SINE_IN_VOICE picks
// which table the render reads, for an A/B there (README, "On the unit").
enum { SINE_IN_VOICE = 1 };

static void copy_sine_table(CzVoiceState* v) {
    for (u32 i = 0; i < 512u; ++i) v->sine[i] = CZ_SINE_PAIR[i];
}

static inline const u32* sine_table(const CzVoiceState* v) { return SINE_IN_VOICE ? v->sine : CZ_SINE_PAIR; }

// ---------------------------------------------------------------- one block, prepared

// The line's phase maps for a bend: worked out again only when the bend or the
// waveforms have changed since the last block (every block while an envelope
// moves, never while it holds). The bit-serial divisions are the cost spared.
static u32 prep_key_of(const CzLineDef& ld, u32 d) {
    return 0x80000000u | ((u32)(ld.wave1 & 7u) << 20) | ((u32)(ld.wave2 & 15u) << 16) | (d & 0xffffu);
}

static void copy_prep(WavePrep& to, const WavePrep& from) {        // field by field: no memcpy to call
    to.kind = from.kind;
    to.saw_knee_x = from.saw_knee_x; to.saw_knee_y = from.saw_knee_y;
    to.saw_slope_lo = from.saw_slope_lo; to.saw_slope_hi = from.saw_slope_hi;
    to.plat_knee_x = from.plat_knee_x; to.plat_knee_y = from.plat_knee_y;
    to.plat_slope_lo = from.plat_slope_lo; to.plat_slope_hi = from.plat_slope_hi;
    to.pulse_cross = from.pulse_cross; to.pulse_scale_lo = from.pulse_scale_lo; to.pulse_scale_hi = from.pulse_scale_hi;
    to.double_push = from.double_push;
}

static void line_maps(CzLineState& s, const CzLineDef& ld, u32 d, u32 slack, WavePrep out[2]) {
    u32 key = prep_key_of(ld, d);
    u32 kept_d = s.prep_key & 0xffffu;
    bool near = (s.prep_key ^ key) >> 16 == 0u && (d > kept_d ? d - kept_d : kept_d - d) <= slack;
    if (s.prep_key != key && !near) {
        prep_wave(s.prep[0], ld.wave1 & 7u, d);
        if (cz_has_second_wave(ld)) prep_wave(s.prep[1], ld.wave2 & 7u, d);
        else copy_prep(s.prep[1], s.prep[0]);
        s.prep_key = key;
    }
    copy_prep(out[0], s.prep[0]);                          // onto the stack, which the wave loop reads every frame
    copy_prep(out[1], s.prep[1]);
}

// A line's settings for the block.
struct LineBlock {
    u32 step;                                              // the line's own step: vibrato, pitch envelope, detune
    u32 amount;                                            // the DCW amount as played, 0..32767
    int level_q15;                                         // the line's level
};

static LineBlock prep_line(const CzVoice& def, const CzLineState& s, u32 li, u32 note_step, const int* val,
                           int vib_cents, u32 velocity_q15) {
    const CzLineDef& ld = def.line[li];
    LineBlock b;
    int cents = vib_cents + (int)(((int)ld.penv * (int)(s.dcw.level_q8 >> 8)) >> 15);
    if (li == 1u) cents += val[P_DETUNE] - 50;
    u32 adj = (note_step >> 16) * clamp_u(cents < 0 ? -cents : cents, 0, 250) * 38u;   // the step's share of the cents
    b.step = cents < 0 ? note_step - adj : note_step + adj;
    u32 amount = (clamp_u(val[P_DCW], 0, 100) * CZ_UNIT_Q15 * (clamp_u(ld.amt, 0, 99) * CZ_UNIT_Q15)) >> 15;
    if (amount > Q15_MAX) amount = Q15_MAX;
    u32 r = note_step, octaves = 0;                        // the key follow: octaves over C5
    while (r >= C5_STEP && octaves < 9u) { r >>= 1; ++octaves; }
    int follow_q15 = (int)Q15_MAX - (int)(clamp_u(ld.kf, 0, 9) * octaves * 819u);
    if (follow_q15 < 4096) follow_q15 = 4096;
    amount = (amount * (u32)follow_q15) >> 15;
    b.amount = (amount * velocity_q15) >> 15;
    b.level_q15 = (int)(clamp_u(ld.level, 0, 99) * CZ_UNIT_Q15);
    return b;
}

// ---------------------------------------------------------------- the line pass

// A line's words while its pass runs.
struct LineRun {
    u32 phase, step, amount, res_cycles, which_wave;
    int dcw_acc, dcw_delta;                                // the DCW envelope's course (EnvCourse)
    u32 last_d;                                            // the distortion of the block's last frame
};

// Frames k.. of one waveform kind into `out`, until the block ends or, when
// the line alternates waveforms, a cycle ends. Answers the next frame. The
// sample loops are kept out of line, each with the registers to itself.
template <u32 KIND>
__attribute__((noinline)) static u32 run_wave(LineRun& r, const u32* tab, const WavePrep& p, bool alternates, short* out, u32 k) {
    u32 phase = r.phase, step = r.step, amount = r.amount, res_cycles = r.res_cycles;
    int acc = r.dcw_acc, delta = r.dcw_delta;
    u32 d = 0;
    while (k < (u32)FRAMES) {
        acc += delta;
        if (reads_d_per_frame<KIND>()) d = (((u32)(acc >> 15)) * amount) >> 15;
        out[k++] = (short)wave_at<KIND>(tab, p, phase, res_cycles, d);
        u32 before = phase;
        phase += step;
        if (phase < before) {                              // a cycle began
            if (!reads_d_per_frame<KIND>()) d = (((u32)(acc >> 15)) * amount) >> 15;
            res_cycles = res_cycles_for(d);
            if (alternates) { r.which_wave ^= 1u; break; }
        }
    }
    r.phase = phase;
    r.res_cycles = res_cycles;
    r.dcw_acc = acc;
    r.last_d = (((u32)(acc >> 15)) * amount) >> 15;
    return k;
}

static void render_line(LineRun& r, const u32* tab, const WavePrep prep[2], bool alternates, short* out) {
    u32 k = 0;
    while (k < (u32)FRAMES) {
        const WavePrep& p = prep[r.which_wave & 1u];
        switch (p.kind) {
        case WK_SAW: k = run_wave<WK_SAW>(r, tab, p, alternates, out, k); break;
        case WK_PLATEAU: k = run_wave<WK_PLATEAU>(r, tab, p, alternates, out, k); break;
        case WK_DOUBLE_SINE: k = run_wave<WK_DOUBLE_SINE>(r, tab, p, alternates, out, k); break;
        case WK_SAW_PULSE: k = run_wave<WK_SAW_PULSE>(r, tab, p, alternates, out, k); break;
        case WK_RES_FALLING: k = run_wave<WK_RES_FALLING>(r, tab, p, alternates, out, k); break;
        case WK_RES_TRIANGLE: k = run_wave<WK_RES_TRIANGLE>(r, tab, p, alternates, out, k); break;
        default: k = run_wave<WK_RES_TRAPEZOID>(r, tab, p, alternates, out, k); break;
        }
    }
}

// ---------------------------------------------------------------- the mix pass

// The two lines' DCA courses, and each line's gain: its level times its
// share of the balance, worked out once a block so a frame multiplies once.
struct MixBlock {
    EnvCourse amp[2];
    int gain_q15[2];
};

// The lines mixed by the mode, a frame at a time, into w0 (clamped).
__attribute__((noinline)) static void mix_lines(u32 mode, const MixBlock& m, short* w0, const short* w1, u32& noise) {
    int acc0 = m.amp[0].acc, acc1 = m.amp[1].acc;
    const int d0 = m.amp[0].delta, d1 = m.amp[1].delta;
    const int gain0 = m.gain_q15[0], gain1 = m.gain_q15[1];
    if (mode == (u32)CZ_MODE_SINGLE) {
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            acc0 += d0;
            int s0 = ((int)w0[k] * (acc0 >> 15)) >> 15;
            w0[k] = (short)clamp16((s0 * gain0) >> 15);
        }
    } else if (mode == (u32)CZ_MODE_RING) {               // the waves multiplied, line 1's envelope over them
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            acc0 += d0;
            int ring = ((int)w0[k] * (int)w1[k]) >> 15;
            ring = (ring * (acc0 >> 15)) >> 15;
            w0[k] = (short)clamp16((ring * gain0) >> 15);
        }
    } else if (mode == (u32)CZ_MODE_NOISE) {              // line 1 under noise shaped by line 2's envelope
        u32 n = noise;
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            acc0 += d0;
            acc1 += d1;
            n = n * 1664525u + 1013904223u;
            int noise_value = (int)(n >> 16) - 32768;
            int depth = ((acc1 >> 15) * gain1) >> 15;
            int mod = 16384 + ((noise_value * depth) >> 16);
            int s0 = ((int)w0[k] * (acc0 >> 15)) >> 15;
            int dry = (s0 * gain0) >> 15;
            w0[k] = (short)clamp16((dry * mod) >> 15);
        }
        noise = n;
    } else {                                               // dual
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            acc0 += d0;
            acc1 += d1;
            int s0 = ((int)w0[k] * (acc0 >> 15)) >> 15;
            int s1 = ((int)w1[k] * (acc1 >> 15)) >> 15;
            w0[k] = (short)clamp16(((s0 * gain0) >> 15) + ((s1 * gain1) >> 15));
        }
    }
}

// ---------------------------------------------------------------- the chorus and out

struct ChorusBlock {
    bool on;
    u32 tap_left, tap_right;                               // the taps' delays, in whole frames
    int mix_q15;
    int level_q15;                                         // the level knob, applied last
};

__attribute__((noinline)) static void chorus_out(const ChorusBlock& c, const short* dry, short* line, u32& at_io, int* out) {
    u32 at = at_io;
    const int level = c.level_q15;
    if (c.on) {
        const u32 tl = c.tap_left, tr = c.tap_right;
        const int mix = c.mix_q15;
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            int d = dry[k];
            line[at] = (short)d;
            int wl = line[(at - tl) & (u32)(CHORUS_LINE - 1)];
            int wr = line[(at - tr) & (u32)(CHORUS_LINE - 1)];
            at = (at + 1u) & (u32)(CHORUS_LINE - 1);
            out[2u * k] = clamp16((clamp16(d + ((wl * mix) >> 16)) * level) >> 15) << 16;
            out[2u * k + 1u] = clamp16((clamp16(d + ((wr * mix) >> 16)) * level) >> 15) << 16;
        }
    } else {
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            int d = dry[k];
            line[at] = (short)d;
            at = (at + 1u) & (u32)(CHORUS_LINE - 1);
            int o = clamp16((d * level) >> 15) << 16;
            out[2u * k] = o;
            out[2u * k + 1u] = o;
        }
    }
    at_io = at;
}

// ---------------------------------------------------------------- the cost guard

// The base switches an engine off until the next start when eight renders in
// a second each run past twice its declared cycles (80,000 here), or one runs
// past 120,000. The guard times every render with the processor's cycle
// counter, as the base does, and when one passes COST_GUARD_CYCLES the next
// COST_GUARD_RENDERS renders (about 90 ms of six voices) run the economy way:
// no chorus taps (the dry mix in both channels), and a line keeps its phase
// maps until its bend moves by more than ECONOMY_BEND_SLACK. The page logs
// the peak and how often the guard tripped (cz_act_peak_cycles, cz_act_trips).
enum : u32 { COST_GUARD_CYCLES = 64000, COST_GUARD_RENDERS = 384, ECONOMY_BEND_SLACK = 1024 };

volatile u32 cz_act_peak_cycles, cz_act_trips;
static u32 economy_left;                                   // renders left in economy (audio thread only)

#ifdef __bfin__
static inline u32 cycles_now() {
    u32 c;
    asm volatile("%0 = CYCLES;" : "=d"(c) : : "memory");
    return c;
}
#else
// On the host the harness sets what a render costs (cz_host_render_cycles), to exercise the guard.
u32 cz_host_render_cycles;
static u32 host_clock;
static inline u32 cycles_now() { host_clock += cz_host_render_cycles; return host_clock; }   // one render apart
#endif

static bool economy_now() {
    if (!economy_left) return false;
    --economy_left;
    return true;
}

static void account_render(u32 took) {
    if (took > cz_act_peak_cycles) cz_act_peak_cycles = took;
    if (took > (u32)COST_GUARD_CYCLES) {
        if (!economy_left) cz_act_trips += 1u;
        economy_left = COST_GUARD_RENDERS;
    }
}

// ---------------------------------------------------------------- render

static void write_silence(int* out) {
    for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
}

static void take_events(CzVoiceState* v, const Op1fVoiceBlock* now, const CzVoice& def, u32 rate_scale) {
    if (now->events & (u32)OP1F_VOICE_FRESH) {
        copy_sine_table(v);
        v->sounding = 0;
        v->vib_age = 0;
        v->noise = 0x9e3779b9u + now->voice * 977u;
        for (u32 li = 0; li < 2u; ++li) {
            v->line[li].dcw.state = ENV_AT_REST;
            v->line[li].dca.state = ENV_AT_REST;
            v->line[li].which_wave = 0;
            v->line[li].res_cycles = 1;
            v->line[li].prep_key = 0;
        }
    }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        v->sounding = 1;
        v->vib_age = 0;
        cz_act_slot = now->slot;
        for (u32 li = 0; li < 2u; ++li) {
            v->line[li].phase = 0;
            v->line[li].which_wave = 0;
            v->line[li].res_cycles = 1;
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
}

// The vibrato for this block, in cents: its depth faded in over its delay.
static int vibrato_cents(CzVoiceState* v, const CzVoice& def, const int* val) {
    v->vib_phase += CZ_VIB_INC[clamp_u(def.vibRate, 0, 99)] * (u32)FRAMES;
    v->vib_age += (u32)FRAMES;
    u32 delay = clamp_u(def.vibDelay, 0, 99) * VIB_DELAY_FRAMES_PER_UNIT;
    u32 fade_q15 = delay == 0u || v->vib_age >= delay ? (u32)Q15_MAX : cz_udiv(v->vib_age << 15, delay);
    int cents = (sine_here(sine_table(v), v->vib_phase) * (int)clamp_u(val[P_VIB], 0, 100)) >> 15;
    return (cents * (int)fade_q15) >> 15;
}

// The chorus for this block: its taps where the sweep has them.
static ChorusBlock prep_chorus(CzVoiceState* v, const CzVoice& def, const int* val) {
    u32 type = clamp_u(def.chType, 0, 2);
    v->chorus_lfo += (CZ_VIB_INC[clamp_u(def.chRate, 0, 99)] >> 1) * (u32)FRAMES;
    int sweep_q8 = (sine_here(sine_table(v), v->chorus_lfo) * (int)clamp_u(def.chDepth, 0, 99) * 4) >> 7;
    u32 delay_l = (u32)((int)CHORUS_DELAY_Q8 + sweep_q8);
    u32 delay_r = (u32)((int)CHORUS_DELAY_Q8 + (type == 2u ? -sweep_q8 : sweep_q8 / 2));
    if (delay_l < (u32)CHORUS_DELAY_LEAST_Q8) delay_l = CHORUS_DELAY_LEAST_Q8;
    if (delay_r < (u32)CHORUS_DELAY_LEAST_Q8) delay_r = CHORUS_DELAY_LEAST_Q8;
    ChorusBlock c;
    c.mix_q15 = (int)(clamp_u(val[P_CHORUS], 0, 100) * CZ_UNIT_Q15);
    c.on = type != (u32)CZ_CHORUS_OFF && c.mix_q15 > 0;
    c.tap_left = delay_l >> 8;                             // the taps read whole frames
    c.tap_right = delay_r >> 8;
    c.level_q15 = (int)(clamp_u(val[P_LEVEL], 0, 100) * CZ_UNIT_Q15);
    return c;
}

static void report_activity(const CzLineState& line0, const LineRun& run0) {
    cz_act_stamp += 1u;
    cz_act_env = (u32)(run0.dcw_acc >> 15);
    cz_act_d = run0.last_d;
    cz_act_step = line0.dcw.step;
    cz_act_remain = line0.dcw.remain;
    cz_act_dur = line0.dcw.dur;
}

static void render_voice(const Op1fVoiceBlock* now, bool economy) {
    CzVoiceState* v = (CzVoiceState*)now->state;
    if (now->bytes < (u32)LEVEL_9_BLOCK_BYTES || v == 0) { write_silence(now->out); return; }
    const int* val = now->values;
    u32 slot = now->slot & 7u;
    const CzVoice& def = edit_on[slot] ? *cz_voice_of(slot) : CZ_FACTORY[clamp_u(val[P_VOICE], 0, CZ_VOICE_COUNT - 1)];
    u32 rate_scale = ((150u - clamp_u(val[P_RATE], 0, 100)) * 655u) >> 8;
    take_events(v, now, def, rate_scale);
    if (!v->sounding) { write_silence(now->out); return; }

    int vib_cents = vibrato_cents(v, def, val);
    u32 velocity_q15 = VELOCITY_FLOOR_Q15 + ((u32)(now->velocity >> 24) & 127u) * VELOCITY_STEP_Q15;
    if (velocity_q15 > Q15_MAX) velocity_q15 = Q15_MAX;

    // each line: its step, amount and maps at the block's first bend, then its envelopes' courses
    LineRun run[2];
    WavePrep prep[2][2];
    MixBlock mix;
    int level_q15[2];
    for (u32 li = 0; li < 2u; ++li) {
        CzLineState& s = v->line[li];
        const CzLineDef& ld = def.line[li];
        LineBlock lb = prep_line(def, s, li, now->step, val, vib_cents, velocity_q15);
        line_maps(s, ld, ((s.dcw.level_q8 >> 8) * lb.amount) >> 15, economy ? (u32)ECONOMY_BEND_SLACK : 0u, prep[li]);
        LineRun& r = run[li];
        r.phase = s.phase;
        r.step = lb.step;
        r.amount = lb.amount;
        r.res_cycles = s.res_cycles;
        r.which_wave = s.which_wave;
        r.last_d = 0;
        level_q15[li] = lb.level_q15;
    }
    for (u32 li = 0; li < 2u; ++li) {
        EnvCourse dcw = env_block(v->line[li].dcw, def.line[li].dcw, rate_scale);
        run[li].dcw_acc = dcw.acc;
        run[li].dcw_delta = dcw.delta;
        mix.amp[li] = env_block(v->line[li].dca, def.line[li].dca, rate_scale);
    }
    int balance = (int)clamp_u(val[P_BALANCE], 0, 100);
    mix.gain_q15[0] = (level_q15[0] * ((150 - balance) * (int)BALANCE_STEP_Q15)) >> 15;
    mix.gain_q15[1] = (level_q15[1] * ((50 + balance) * (int)BALANCE_STEP_Q15)) >> 15;
    ChorusBlock chorus = prep_chorus(v, def, val);
    if (economy) chorus.on = false;

    u32 mode = def.mode > (u32)CZ_MODE_NOISE ? (u32)CZ_MODE_DUAL : def.mode;
    u32 lines_heard = mode == (u32)CZ_MODE_DUAL || mode == (u32)CZ_MODE_RING ? 2u : 1u;   // noise hears only line 2's DCA
    for (u32 li = 0; li < lines_heard; ++li) {
        render_line(run[li], sine_table(v), prep[li], cz_has_second_wave(def.line[li]), v->wave[li]);
        v->line[li].phase = run[li].phase;
        v->line[li].which_wave = (u8)run[li].which_wave;
        v->line[li].res_cycles = (u8)run[li].res_cycles;
    }
    mix_lines(mode, mix, v->wave[0], v->wave[1], v->noise);
    chorus_out(chorus, v->wave[0], v->chorus_line, v->chorus_at, now->out);
    report_activity(v->line[0], run[0]);
}

extern "C" void cz_render(const Op1fVoiceBlock* now) OP1F_NAMED("cz_render");
extern "C" void cz_render(const Op1fVoiceBlock* now) {
    u32 began = cycles_now();
    render_voice(now, economy_now());
    account_render(cycles_now() - began);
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
