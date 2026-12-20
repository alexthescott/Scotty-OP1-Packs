// The example pack `cosmo`: a synth engine of level 9 (docs/level-9.md) built around phase distortion, the way the
// Casio CZ makes its sound, and none of its envelope machinery. It changes no place of the firmware and names no
// address of it. The page lives in cosmo_page.cpp; the shared definitions are in cosmo.h; the tables are made by
// gen_cosmo.py (cosmo_tables.inc).
//
// What the owner meets: `cosmo` in the unit's engine list (shift and T1 on a synth sound) and a folder `cosmo` of
// its twenty sounds in the sound list. The unit's own envelope shapes the amplitude, as it does for every engine
// (it is applied to what the engine writes, so the engine applies none); the engine adds how far the sine's phase
// is bent over the note. A sound is its eight knob values.
//
// The sound, one line, one frame: the phase advances by the note's step (with the vibrato and, for line 2, the
// detune). The waveform is the cosine read at the distorted phase:
//   saw        a two-piece phase map whose knee closes with the bend
//   square     a plateau map: the phase lingers at the peaks, then whips on
//   pulse      the plateau map with its crossing pulled earlier as it bends
//   double sine the phase pushed forward mid-cycle: the octave grows
//   saw-pulse  the saw's map on the first half, the plateau on the second
//   resonance  a window (falling, triangle, trapezoid) over a sine of 1 to 16 cycles to the note's one, blended in
//              with the bend
// The eight make a ring, and the WAVE value is a place on it: between two neighbours the line renders both and
// crossfades them, so the wave is a continuous control, not a choice of one. Line 2 reads the ring too, its place
// PARTNER further on (page two), detuned against line 1 and as loud as DOUBLE says; at 0 it is not rendered.
//
// The bend over a note. The amount of distortion is the BEND ceiling, bent by CURVE, tilted by KEY (the bend rises
// or falls with the octave over C5) and opened by the velocity as page two says, times a share the note gives it.
// The share is two numbers that settle: u falls from 1 at the key's start to 0 with a time constant SWEEP TIME sets,
// and h holds at 1 while the key is down and falls away after. With SWEEP above 50 the share follows the note down:
// bright at the start, settling to a fixed fraction of the ceiling, dulling on release; below 50 it opens instead.
// SWEEP's distance from 50 is how much of the ceiling the share moves, so 50 is a static bend. The engine cannot
// read the unit's ADSR (the voice block carries the key's start and end, not the envelope), so this is a shadow of
// one fixed shape, and its length is the pack's own SWEEP TIME, not the sound's decay.
//
// Two lines, then: each is a pass per wave (two between places), one pass that mixes them and spreads them, and one
// for the stereo chorus (one delay line read at two taps, in the voice's memory). On the audio thread render allocates
// nothing, writes no line, calls nothing of the base's and divides nothing at frame rate (the divisions once a
// block are cos_udiv's shifts and subtractions). Everything is worked in whole numbers.

#include "build_r6e_card.h"
#include "cosmo.h"

extern "C" const Op1fCard op1f_card_cosmo OP1F_NAMED("op1f_card_cosmo");

#include "cosmo_tables.inc"

enum { FRAMES = 128, LEVEL_9_BLOCK_BYTES = 52, VOICE_BYTES = 7680, CHORUS_LINE = 2048 };
enum : u32 {
    Q15_MAX = 32767,
    QUARTER_CYCLE = 0x40000000u,                           // a quarter phase on, the sine table reads a cosine
    C5_STEP = 25480916u,                                   // the step of C5 (523 Hz): KEY counts octaves from it
    VIB_DELAY_FRAMES = 15876,                              // the vibrato's fade-in: 180 ms at 88.2 kHz
    CHORUS_DELAY_Q8 = 256000,                              // the chorus taps' centre: 1,000 frames, in 256ths
    CHORUS_DELAY_LEAST_Q8 = 51200,                         // and the nearest they sweep: 200 frames
    CHORUS_DEPTH = 60,                                     // the sweep's reach, 0..99
    SETTLED_Q15 = 13107,                                   // where a closing bend settles: 0.4 of its ceiling
    LINE1_GAIN_Q15 = 18022,                                // line 1 at 0.55 of full scale ...
    LINE2_GAIN_Q15 = 11469,                                // ... and line 2 at 0.35 at most
};

// ---------------------------------------------------------------- helpers

static int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static u32 clamp_u(int v, int least, int most) { return (u32)(v < least ? least : v > most ? most : v); }

// The sine of a phase (a whole cycle is 2^32), from the 512-point table with a straight line between points. The
// cosine is the same a quarter on. Each table word is a point's value (low half) and the slope to the next (high
// half): one read for both ends of the line.
static inline int sine_point(const u32* tab, u32 idx) { return (int)(short)(tab[idx] & 0xffffu); }

static inline int sine_here(const u32* tab, u32 phase) __attribute__((always_inline));
static inline int sine_here(const u32* tab, u32 phase) {
    u32 pair = tab[phase >> 23];
    int value = (int)(short)(pair & 0xffffu), slope = (int)pair >> 16;
    return value + ((slope * (int)((phase >> 8) & 0x7fffu)) >> 15);
}

int cosmo_sine_read(u32 phase) { return sine_here(COS_SINE_PAIR, phase); }
u32 cosmo_ch_step(u32 rate) { return COS_CH_INC[clamp_u((int)rate, 0, 100)]; }
u32 cosmo_vib_step(u32 rate) { return COS_VIB_INC[clamp_u((int)rate, 0, 100)]; }

// ---------------------------------------------------------------- page two's settings, and what the sound last did

const CosExtra COS_EXTRA_NEUTRAL = { { 50, 0, 50, 0, 50, 0, 50, 50 } };

static CosExtra extra_store[8][2];
static volatile u32 extra_live[8];
static volatile u32 extra_on[8];

const CosExtra* cosmo_extra_of(unsigned slot) {
    if (slot >= 8u || !extra_on[slot]) return &COS_EXTRA_NEUTRAL;
    return &extra_store[slot][extra_live[slot] & 1u];
}

void cosmo_extra_publish(unsigned slot, const CosExtra* extra) {
    if (slot >= 8u) return;
    CosExtra& to = extra_store[slot][(extra_live[slot] & 1u) ^ 1u];
    for (u32 i = 0; i < (u32)X_COUNT; ++i) to.v[i] = extra->v[i];
    extra_live[slot] = (extra_live[slot] & 1u) ^ 1u;       // one word: the sound takes the new copy whole
    extra_on[slot] = 1;
}

volatile u32 cosmo_act_stamp, cosmo_act_slot, cosmo_act_d, cosmo_act_u, cosmo_act_h, cosmo_act_step, cosmo_act_velocity;

// ---------------------------------------------------------------- the bend over a note

// The share of the ceiling the note gives its bend, Q15, for SWEEP, u and h (cosmo.h).
u32 cosmo_follow(u32 sweep, u32 u_q15, u32 h_q15) {
    int s = (int)clamp_u((int)sweep, 0, 100) - 50;
    u32 reach = (u32)(s < 0 ? -s : s) * 655u;               // 0 at 50, 32750 at either end
    u32 level;
    if (s >= 0) level = ((SETTLED_Q15 * h_q15) >> 15) + (((Q15_MAX - SETTLED_Q15) * u_q15) >> 15);
    else level = ((Q15_MAX - u_q15) * h_q15) >> 15;
    if (level > Q15_MAX) level = Q15_MAX;
    return (Q15_MAX - reach) + ((reach * level) >> 15);
}

u32 cosmo_decay(u32 sweep_time) { return COS_DECAY[clamp_u((int)sweep_time, 0, 100)]; }
u32 cosmo_settle_at(u32 i) { return COS_SETTLE[i > 64u ? 64u : i]; }

// The BEND value (0..100) as a Q15 ceiling, bent by CURVE: below 50 it rises early (1 - (1-x)^2 at 0), above it
// late (x^2 at 100), the straight value between.
u32 cosmo_bend_ceiling(u32 bend, u32 curve) {
    int x = (int)(clamp_u((int)bend, 0, 100) * (u32)COS_UNIT_Q15);
    if (x > (int)Q15_MAX) x = (int)Q15_MAX;
    int c = (int)clamp_u((int)curve, 0, 100);
    int soft = (int)Q15_MAX - (((int)Q15_MAX - x) * ((int)Q15_MAX - x) >> 15);
    int hard = (x * x) >> 15;
    int out = x;
    if (c < 50) out = x + (((soft - x) * (((50 - c) * 1311) >> 10)) >> 6);   // the share in 64ths: no divide
    else if (c > 50) out = x + (((hard - x) * (((c - 50) * 1311) >> 10)) >> 6);
    return (u32)(out < 0 ? 0 : out > (int)Q15_MAX ? (int)Q15_MAX : out);
}

// ---------------------------------------------------------------- waveforms

// The phase maps' kinds, one a loop of its own in the line pass.
enum { WK_SAW, WK_PLATEAU, WK_DOUBLE_SINE, WK_SAW_PULSE, WK_RES_FALLING, WK_RES_TRIANGLE, WK_RES_TRAPEZOID };

// One waveform's phase map at one distortion, worked out once a block. Phase positions are in 65536ths of a cycle;
// slopes in 4096ths.
struct WavePrep {
    u32 kind;
    u32 saw_knee_x, saw_knee_y, saw_slope_lo, saw_slope_hi;      // saw, and saw-pulse's first half
    u32 plat_knee_x, plat_knee_y, plat_slope_lo, plat_slope_hi;  // the plateau: square, pulse, saw-pulse's second half
    u32 pulse_cross, pulse_scale_lo, pulse_scale_hi;             // where the plateau's halves meet, and their scales
    u32 double_push;                                             // double sine: how far mid-cycle is pushed on
};

static u32 ratio_q12(u32 num, u32 den) { return cos_udiv(num << 16, den) >> 4; }   // num/den in 4096ths, num < 65536

static void prep_wave(WavePrep& p, u32 wave, u32 d) {
    p.kind = 0;
    p.saw_knee_x = 0; p.saw_knee_y = 0; p.saw_slope_lo = 0; p.saw_slope_hi = 0;
    p.plat_knee_x = 0; p.plat_knee_y = 0; p.plat_slope_lo = 0; p.plat_slope_hi = 0;
    p.pulse_cross = 0; p.pulse_scale_lo = 0; p.pulse_scale_hi = 0;
    p.double_push = 0;
    if (wave == (u32)COS_WAVE_SAW || wave == (u32)COS_WAVE_SAW_PULSE) {
        p.kind = wave == (u32)COS_WAVE_SAW ? (u32)WK_SAW : (u32)WK_SAW_PULSE;
        p.saw_knee_x = 32768u - ((d * 30802u) >> 15);      // half a cycle at no bend, 0.03 of one at full
        p.saw_knee_y = 32768u;
        p.saw_slope_lo = ratio_q12(p.saw_knee_y, p.saw_knee_x);
        p.saw_slope_hi = ratio_q12(32768u, 65536u - p.saw_knee_x);
    }
    if (wave == (u32)COS_WAVE_SQUARE || wave == (u32)COS_WAVE_PULSE || wave == (u32)COS_WAVE_SAW_PULSE) {
        if (wave != (u32)COS_WAVE_SAW_PULSE) p.kind = (u32)WK_PLATEAU;
        u32 push = (d * 29491u) >> 15;                     // up to 0.45 of a cycle
        p.plat_knee_x = 32768u + push;
        p.plat_knee_y = 32768u - push;
        p.plat_slope_lo = ratio_q12(p.plat_knee_y, p.plat_knee_x);
        p.plat_slope_hi = ratio_q12(65536u - p.plat_knee_y, 65536u - p.plat_knee_x);
        p.pulse_cross = wave == (u32)COS_WAVE_PULSE ? 32768u - ((d * 22938u) >> 15) : 32768u;   // the pulse's comes earlier
        p.pulse_scale_lo = ratio_q12(65535u, p.pulse_cross);
        p.pulse_scale_hi = ratio_q12(65535u, 65536u - p.pulse_cross);
    }
    if (wave == (u32)COS_WAVE_DOUBLE_SINE) {
        p.kind = (u32)WK_DOUBLE_SINE;
        p.double_push = d + ((d * 13107u) >> 16);          // the bend, and a fifth more
    }
    if (cos_is_resonant(wave)) p.kind = (u32)WK_RES_FALLING + (wave - (u32)COS_WAVE_RES_FALLING);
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

// Whether a kind reads the distortion every frame: only the resonances' blend does; the other maps were prepared
// for the block.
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

// The ring position (0..2047, 256 to a place, closing at 2048) as two neighbours and the share of the second, Q15.
struct RingPlace { u32 first, second, share_q15; };
// `nearest`: the economy way, one pass on whichever place is nearer instead of two crossfaded.
static RingPlace ring_place(u32 pos_q8, bool nearest = false) {
    pos_q8 &= 2047u;
    RingPlace r;
    r.first = pos_q8 >> 8;
    r.second = (r.first + 1u) & 7u;
    u32 f = pos_q8 & 255u;
    r.share_q15 = f << 7;
    if (f < 8u) r.share_q15 = 0;                           // a place's own: one pass, not two
    else if (f > 248u || (nearest && f >= 128u)) { r.first = r.second; r.share_q15 = 0; }
    else if (nearest) r.share_q15 = 0;
    return r;
}

// Points of a waveform for the page's drawings: the same maps as the sound's, worked out once for the trace (with
// the divider: the display thread only).
void cosmo_display_wave(unsigned wave, u32 d, u32 phase0, u32 phase_step, int* out, u32 points) {
    WavePrep p;
    prep_wave(p, wave & 7u, d);
    u32 res_cycles = res_cycles_for(d), phase = phase0;
    for (u32 i = 0; i < points; ++i, phase += phase_step) out[i] = wave_any(COS_SINE_PAIR, p, phase, res_cycles, d);
}

void cosmo_display_morph(u32 pos_q8, u32 d, u32 phase0, u32 phase_step, int* out, u32 points) {
    RingPlace r = ring_place(pos_q8);
    cosmo_display_wave(r.first, d, phase0, phase_step, out, points);
    if (!r.share_q15) return;
    WavePrep p;
    prep_wave(p, r.second, d);
    u32 res_cycles = res_cycles_for(d), phase = phase0;
    for (u32 i = 0; i < points; ++i, phase += phase_step) {
        int b = wave_any(COS_SINE_PAIR, p, phase, res_cycles, d);
        out[i] += ((b - out[i]) * (int)r.share_q15) >> 15;
    }
}

// ---------------------------------------------------------------- the voice's memory

struct CosLineState {
    u32 phase;
    u8 res_cycles;                                         // the resonance's inner cycles, latched at a cycle's start
    u8 spare[3];
    u32 prep_key;                                          // what prep was worked out for (prep_key_of), 0 for nothing
    WavePrep prep[2];                                      // the line's two neighbours' maps, kept while its bend stands
};

struct CosVoiceState {
    CosLineState line[2];
    u32 vib_phase, vib_age, chorus_lfo, sounding, chorus_at;
    u32 u_q15, h_q15, released;                            // the bend's settling (see the top)
    u32 sine[512];                                         // the voice's own copy of the sine table (copy_sine_table)
    short chorus_line[CHORUS_LINE];                        // the dry mix, read back at the chorus's two taps
    short wave[3][FRAMES];                                 // the block's line waves (wave[2] the second of two places)
};
static_assert(sizeof(CosVoiceState) <= (u32)VOICE_BYTES, "the voice's memory is what the ask says");

// The sine table into the voice's memory: in the emulator the table's home in the pack was far slower to read per
// frame than the voice's memory. On the unit six copies may cost more in cache than they save: SINE_IN_VOICE picks
// which table the render reads, for an A/B there (README, "On the unit").
enum { SINE_IN_VOICE = 1 };

static void copy_sine_table(CosVoiceState* v) {
    for (u32 i = 0; i < 512u; ++i) v->sine[i] = COS_SINE_PAIR[i];
}

static inline const u32* sine_table(const CosVoiceState* v) { return SINE_IN_VOICE ? v->sine : COS_SINE_PAIR; }

// ---------------------------------------------------------------- one block, prepared

// The line's phase maps for a bend: worked out again only when the bend or the waves have changed since the last
// block (every block while the bend moves, never while it holds). The bit-serial divisions are the cost spared.
static u32 prep_key_of(const RingPlace& r, u32 d) {
    return 0x80000000u | ((r.first & 7u) << 20) | ((r.second & 7u) << 16) | (d & 0xffffu);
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

static void line_maps(CosLineState& s, const RingPlace& r, u32 d, u32 slack, WavePrep out[2]) {
    u32 key = prep_key_of(r, d);
    u32 kept_d = s.prep_key & 0xffffu;
    bool near = (s.prep_key ^ key) >> 16 == 0u && (d > kept_d ? d - kept_d : kept_d - d) <= slack;
    if (s.prep_key != key && !near) {
        prep_wave(s.prep[0], r.first, d);
        if (r.share_q15) prep_wave(s.prep[1], r.second, d);
        else copy_prep(s.prep[1], s.prep[0]);
        s.prep_key = key;
    }
    copy_prep(out[0], s.prep[0]);                          // onto the stack, which the wave loop reads every frame
    copy_prep(out[1], s.prep[1]);
}

// KEY: the octaves of the note's step over C5, rounded down (C5 is 0, C4 is -1), -5..9.
int cosmo_octaves(u32 note_step) {
    u32 r = note_step;
    int octaves = 0;
    if (note_step >= C5_STEP) {
        while (r >= C5_STEP && octaves < 10) { r >>= 1; ++octaves; }
        --octaves;                                         // C5 itself is 0
    } else {
        while (r < C5_STEP && octaves > -5) { r <<= 1; --octaves; }
    }
    return octaves;
}

// DETUNE's reach: 0..100 of SPAN as a Q8 multiplier of the unit-per-cent value (0.25 at 0, 1 at 50, 4 at 100).
u32 cosmo_span_q8(u32 span) {
    span = clamp_u((int)span, 0, 100);
    return span <= 50u ? 64u + ((span * 3932u) >> 10) : 256u + (((span - 50u) * 15729u) >> 10);
}

// ---------------------------------------------------------------- the line pass

// A line's words while its pass runs.
struct LineRun {
    u32 phase, step, amount, res_cycles;
    int dcw_acc, dcw_delta;                                // the bend's course over the block
    u32 last_d;                                            // the distortion of the block's last frame
};

// Frames of one waveform kind into `out`, the whole block. The sample loops are kept out of line, each with the
// registers to itself.
template <u32 KIND>
__attribute__((noinline)) static void run_wave(LineRun& r, const u32* tab, const WavePrep& p, short* out) {
    u32 phase = r.phase, step = r.step, amount = r.amount, res_cycles = r.res_cycles;
    int acc = r.dcw_acc;
    const int delta = r.dcw_delta;
    u32 d = 0;
    for (u32 k = 0; k < (u32)FRAMES; ++k) {
        acc += delta;
        if (reads_d_per_frame<KIND>()) d = (((u32)(acc >> 15)) * amount) >> 15;
        out[k] = (short)wave_at<KIND>(tab, p, phase, res_cycles, d);
        u32 before = phase;
        phase += step;
        if (phase < before) {                              // a cycle began
            if (!reads_d_per_frame<KIND>()) d = (((u32)(acc >> 15)) * amount) >> 15;
            res_cycles = res_cycles_for(d);
        }
    }
    r.phase = phase;
    r.res_cycles = res_cycles;
    r.dcw_acc = acc;
    r.last_d = (((u32)(acc >> 15)) * amount) >> 15;
}

static void render_kind(LineRun& r, const u32* tab, const WavePrep& p, short* out) {
    switch (p.kind) {
    case WK_SAW: run_wave<WK_SAW>(r, tab, p, out); break;
    case WK_PLATEAU: run_wave<WK_PLATEAU>(r, tab, p, out); break;
    case WK_DOUBLE_SINE: run_wave<WK_DOUBLE_SINE>(r, tab, p, out); break;
    case WK_SAW_PULSE: run_wave<WK_SAW_PULSE>(r, tab, p, out); break;
    case WK_RES_FALLING: run_wave<WK_RES_FALLING>(r, tab, p, out); break;
    case WK_RES_TRIANGLE: run_wave<WK_RES_TRIANGLE>(r, tab, p, out); break;
    default: run_wave<WK_RES_TRAPEZOID>(r, tab, p, out); break;
    }
}

// One line's block into `out`: one pass, or two between places crossfaded (`spare` holds the second). Both passes
// start from the same phase, step and bend, so the line's own words are those of the first.
static void render_line(LineRun& r, const u32* tab, const WavePrep prep[2], u32 share_q15, short* out, short* spare) {
    if (!share_q15) { render_kind(r, tab, prep[0], out); return; }
    LineRun second = r;
    render_kind(r, tab, prep[0], out);
    render_kind(second, tab, prep[1], spare);
    const int b = (int)share_q15, a = (int)Q15_MAX - b;
    for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = (short)((((int)out[k] * a) + ((int)spare[k] * b)) >> 15);
}

// ---------------------------------------------------------------- the mix pass

struct MixBlock {
    int gain1_q15, gain2_q15;                              // the lines' gains
    int mid_q15;                                           // the mix's share kept in the middle: 1 - spread/2
    int side_q15;                                          // spread/2: how far the difference goes to the sides
    bool two;                                              // line 2 sounds
};

// The lines mixed into w0 (the middle, clamped) and w1 (the side: line 1 minus line 2, to be heard in one ear
// and its opposite in the other). Spread 0 is both in the middle; at full line 1 is left and line 2 right.
__attribute__((noinline)) static void mix_lines(const MixBlock& m, short* w0, short* w1) {
    const int g1 = m.gain1_q15, g2 = m.gain2_q15, mid = m.mid_q15, side = m.side_q15;
    if (m.two) {
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            int s1 = ((int)w0[k] * g1) >> 15, s2 = ((int)w1[k] * g2) >> 15;
            w0[k] = (short)clamp16(((s1 + s2) * mid) >> 15);
            w1[k] = (short)(((s1 - s2) * side) >> 15);
        }
    } else {
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            int s1 = ((int)w0[k] * g1) >> 15;
            w0[k] = (short)clamp16((s1 * mid) >> 15);
            w1[k] = (short)((s1 * side) >> 15);
        }
    }
}

// ---------------------------------------------------------------- the chorus and out

struct ChorusBlock {
    bool on;
    u32 tap_left, tap_right;                               // the taps' delays, in whole frames
    int mix_q15;
};

__attribute__((noinline)) static void chorus_out(const ChorusBlock& c, const short* dry, const short* side, short* line, u32& at_io, int* out) {
    u32 at = at_io;
    if (c.on) {
        const u32 tl = c.tap_left, tr = c.tap_right;
        const int mix = c.mix_q15;
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            int d = dry[k], sd = side[k];
            line[at] = (short)d;
            int wl = line[(at - tl) & (u32)(CHORUS_LINE - 1)];
            int wr = line[(at - tr) & (u32)(CHORUS_LINE - 1)];
            at = (at + 1u) & (u32)(CHORUS_LINE - 1);
            out[2u * k] = clamp16(clamp16(d + ((wl * mix) >> 16)) + sd) << 16;
            out[2u * k + 1u] = clamp16(clamp16(d + ((wr * mix) >> 16)) - sd) << 16;
        }
    } else {
        for (u32 k = 0; k < (u32)FRAMES; ++k) {
            int d = dry[k], sd = side[k];
            line[at] = (short)d;
            at = (at + 1u) & (u32)(CHORUS_LINE - 1);
            out[2u * k] = clamp16(d + sd) << 16;
            out[2u * k + 1u] = clamp16(d - sd) << 16;
        }
    }
    at_io = at;
}

// ---------------------------------------------------------------- the cost guard

// The base switches an engine off until the next start when eight renders in a second each run past twice its
// declared cycles (80,000 here), or one runs past 120,000. The guard times every render with the processor's cycle
// counter, as the base does, and when one passes COST_GUARD_CYCLES the next COST_GUARD_RENDERS renders (about 90 ms
// of six voices) run the economy way: no chorus taps (the dry mix in both channels), one pass a line on the nearer
// wave where two would be crossfaded, and a line keeps its phase maps until its bend moves by more than
// ECONOMY_BEND_SLACK. The page logs the peak and how often the guard tripped.
enum : u32 { COST_GUARD_CYCLES = 64000, COST_GUARD_RENDERS = 384, ECONOMY_BEND_SLACK = 1024 };

volatile u32 cosmo_act_peak_cycles, cosmo_act_trips;
static u32 economy_left;                                   // renders left in economy (audio thread only)

#ifdef __bfin__
static inline u32 cycles_now() {
    u32 c;
    asm volatile("%0 = CYCLES;" : "=d"(c) : : "memory");
    return c;
}
#else
// On the host the harness sets what a render costs (cosmo_host_render_cycles), to exercise the guard.
u32 cosmo_host_render_cycles;
static u32 host_clock;
static inline u32 cycles_now() { host_clock += cosmo_host_render_cycles; return host_clock; }   // one render apart
#endif

static bool economy_now() {
    if (!economy_left) return false;
    --economy_left;
    return true;
}

static void account_render(u32 took) {
    if (took > cosmo_act_peak_cycles) cosmo_act_peak_cycles = took;
    if (took > (u32)COST_GUARD_CYCLES) {
        if (!economy_left) cosmo_act_trips += 1u;
        economy_left = COST_GUARD_RENDERS;
    }
}

// ---------------------------------------------------------------- render

static void write_silence(int* out) {
    for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
}

static void take_events(CosVoiceState* v, const Op1fVoiceBlock* now) {
    if (now->events & (u32)OP1F_VOICE_FRESH) {
        copy_sine_table(v);
        v->sounding = 0;
        v->vib_age = 0;
        v->u_q15 = 0;
        v->h_q15 = 0;
        v->released = 0;
        for (u32 li = 0; li < 2u; ++li) {
            v->line[li].res_cycles = 1;
            v->line[li].prep_key = 0;
        }
    }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        v->sounding = 1;
        v->vib_age = 0;
        v->u_q15 = Q15_MAX;
        v->h_q15 = Q15_MAX;
        v->released = 0;
        cosmo_act_slot = now->slot;
        for (u32 li = 0; li < 2u; ++li) {
            v->line[li].phase = 0;
            v->line[li].res_cycles = 1;
        }
    }
    if (now->events & (u32)OP1F_VOICE_ENDS) v->released = 1;
}

// The bend's settling over one block: u falls by the SWEEP TIME share; after the key is let go h falls too, about
// four times as fast.
static void settle_block(CosVoiceState* v, const CosExtra& x) {
    u32 c = COS_DECAY[clamp_u(x.v[X_SWEEP_TIME], 0, 100)];
    v->u_q15 = (v->u_q15 * c) >> 15;
    if (v->released) {
        u32 c2 = (c * c) >> 15, c4 = (c2 * c2) >> 15;
        v->h_q15 = (v->h_q15 * c4) >> 15;
    }
}

// The vibrato for this block, in cents: its depth faded in over its delay.
static int vibrato_cents(CosVoiceState* v, const int* val, const CosExtra& x) {
    v->vib_phase += COS_VIB_INC[clamp_u(x.v[X_VIB_RATE], 0, 100)] * (u32)FRAMES;
    v->vib_age += (u32)FRAMES;
    u32 fade_q15 = v->vib_age >= (u32)VIB_DELAY_FRAMES ? (u32)Q15_MAX : cos_udiv(v->vib_age << 15, VIB_DELAY_FRAMES);
    int cents = (sine_here(sine_table(v), v->vib_phase) * (int)clamp_u(val[P_VIB], 0, 100)) >> 15;
    return (cents * (int)fade_q15) >> 15;
}

// The chorus for this block: its taps where the sweep has them (the right against the left, the CZ's second type).
static ChorusBlock prep_chorus(CosVoiceState* v, const int* val, const CosExtra& x) {
    v->chorus_lfo += COS_CH_INC[clamp_u(x.v[X_CH_RATE], 0, 100)] * (u32)FRAMES;
    int sweep_q8 = (sine_here(sine_table(v), v->chorus_lfo) * (int)CHORUS_DEPTH * 4) >> 7;
    u32 delay_l = (u32)((int)CHORUS_DELAY_Q8 + sweep_q8);
    u32 delay_r = (u32)((int)CHORUS_DELAY_Q8 - sweep_q8);
    if (delay_l < (u32)CHORUS_DELAY_LEAST_Q8) delay_l = CHORUS_DELAY_LEAST_Q8;
    if (delay_r < (u32)CHORUS_DELAY_LEAST_Q8) delay_r = CHORUS_DELAY_LEAST_Q8;
    ChorusBlock c;
    c.mix_q15 = (int)(clamp_u(val[P_CHORUS], 0, 100) * (u32)COS_UNIT_Q15);
    c.on = c.mix_q15 > 0;
    c.tap_left = delay_l >> 8;                             // the taps read whole frames
    c.tap_right = delay_r >> 8;
    return c;
}

static void render_voice(const Op1fVoiceBlock* now, bool economy) {
    CosVoiceState* v = (CosVoiceState*)now->state;
    if (now->bytes < (u32)LEVEL_9_BLOCK_BYTES || v == 0) { write_silence(now->out); return; }
    const int* val = now->values;
    const CosExtra& x = *cosmo_extra_of(now->slot & 7u);
    take_events(v, now);
    if (!v->sounding) { write_silence(now->out); return; }

    // the bend over the note: its course through this block, from the share at the start to the share after the settling
    u32 sweep = clamp_u(val[P_SWEEP], 0, 100);
    u32 follow0 = cosmo_follow(sweep, v->u_q15, v->h_q15);
    settle_block(v, x);
    u32 follow1 = cosmo_follow(sweep, v->u_q15, v->h_q15);

    // the ceiling: BEND bent by CURVE, tilted by KEY, opened by velocity
    u32 amount = cosmo_bend_ceiling((u32)val[P_BEND], x.v[X_CURVE]);
    int octaves = cosmo_octaves(now->step);
    int tilt = (int)Q15_MAX + ((int)clamp_u(val[P_KEY], 0, 100) - 50) * octaves * 98;
    tilt = tilt < 4096 ? 4096 : tilt > 49151 ? 49151 : tilt;
    amount = (amount * (u32)tilt) >> 15;
    int vel7 = (int)((u32)(now->velocity >> 24) & 127u);
    int vopen = (int)Q15_MAX + (vel7 - 90) * (int)clamp_u(x.v[X_VELOCITY], 0, 100) * 4;
    vopen = vopen < 4096 ? 4096 : vopen > 65535 ? 65535 : vopen;
    amount = (amount * (u32)vopen) >> 15;
    if (amount > Q15_MAX) amount = Q15_MAX;

    // the lines' pitch: vibrato on both, line 2 detuned by DETUNE as far as SPAN lets it reach
    int vib_cents = vibrato_cents(v, val, x);
    u32 double_q = clamp_u(val[P_DOUBLE], 0, 100);
    bool two = double_q > 0u;
    u32 pos1 = (clamp_u(val[P_WAVE], 0, 100) * 20972u) >> 10;   // 0..100 over the ring's 2048
    u32 pos2 = pos1 + ((clamp_u(x.v[X_PARTNER], 0, 100) * 1966u) >> 8);
    RingPlace place[2] = { ring_place(pos1, economy), ring_place(pos2, economy) };

    LineRun run[2];
    WavePrep prep[2][2];
    u32 d0 = (follow0 * amount) >> 15;
    for (u32 li = 0; li < (two ? 2u : 1u); ++li) {
        CosLineState& s = v->line[li];
        int cents = vib_cents;
        if (li == 1u) {
            int span = (int)cosmo_span_q8(x.v[X_SPAN]);
            int det = (((int)clamp_u(val[P_DETUNE], 0, 100) - 50) * span) >> 8;
            cents += det > 250 ? 250 : det < -250 ? -250 : det;
        }
        int mag = cents < 0 ? -cents : cents;
        u32 adj = (now->step >> 16) * clamp_u(mag, 0, 500) * 38u;   // the step's share of the cents
        LineRun& r = run[li];
        r.phase = s.phase;
        r.step = cents < 0 ? now->step - adj : now->step + adj;
        r.amount = amount;
        r.res_cycles = s.res_cycles;
        r.dcw_acc = (int)(follow0 << 15);
        r.dcw_delta = ((int)follow1 - (int)follow0) << 8;
        r.last_d = 0;
        line_maps(s, place[li], d0, economy ? (u32)ECONOMY_BEND_SLACK : 0u, prep[li]);
    }
    for (u32 li = 0; li < (two ? 2u : 1u); ++li) {
        render_line(run[li], sine_table(v), prep[li], place[li].share_q15, v->wave[li], v->wave[2]);
        v->line[li].phase = run[li].phase;
        v->line[li].res_cycles = (u8)run[li].res_cycles;
    }

    ChorusBlock chorus = prep_chorus(v, val, x);
    if (economy) chorus.on = false;
    MixBlock mix;
    int spread = (int)clamp_u(x.v[X_SPREAD], 0, 100) * (int)COS_UNIT_Q15;
    if (spread > (int)Q15_MAX) spread = (int)Q15_MAX;
    mix.gain1_q15 = (int)LINE1_GAIN_Q15;
    mix.gain2_q15 = (int)(((u32)(double_q * (u32)COS_UNIT_Q15) * (u32)LINE2_GAIN_Q15) >> 15);
    // the chorus adds up to half its mix of a delayed copy: the dry mix gives that room (a third of the mix) so that
    // the sum does not clip
    int room = chorus.on ? ((chorus.mix_q15 * 11) >> 5) : 0;
    mix.mid_q15 = (((int)Q15_MAX - (spread >> 1)) * ((int)Q15_MAX - room)) >> 15;
    mix.side_q15 = spread >> 1;
    mix.two = two;
    mix_lines(mix, v->wave[0], v->wave[1]);
    chorus_out(chorus, v->wave[0], v->wave[1], v->chorus_line, v->chorus_at, now->out);

    cosmo_act_stamp += 1u;
    cosmo_act_d = run[0].last_d;
    cosmo_act_u = v->u_q15;
    cosmo_act_h = v->h_q15;
    cosmo_act_step = now->step;
    cosmo_act_velocity = (u32)vel7;
}

extern "C" void cosmo_render(const Op1fVoiceBlock* now) OP1F_NAMED("cosmo_render");
extern "C" void cosmo_render(const Op1fVoiceBlock* now) {
    u32 began = cycles_now();
    render_voice(now, economy_now());
    account_render(cycles_now() - began);
}

// On the display thread at the frame after a voice was handed to the engine, before that voice's next render
// (build_r6e_card.h, Op1fEngine::reset): its memory cleared, the chorus line above all, and its sine table laid in.
// The header does not promise OP1F_VOICE_FRESH also comes when a reset exists, so the table is not left to the
// render's FRESH branch alone.
extern "C" void cosmo_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("cosmo_reset");
extern "C" void cosmo_reset(unsigned slot, unsigned voice, void* state) {
    (void)slot;
    (void)voice;
    if (state == 0) return;
    u32* words = (u32*)state;
    for (u32 i = 0; i < (u32)VOICE_BYTES / 4u; ++i) words[i] = 0;
    copy_sine_table((CosVoiceState*)state);
}
