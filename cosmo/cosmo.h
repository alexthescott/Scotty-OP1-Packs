// Shared between cosmo.cpp (the sound, on the audio thread) and cosmo_page.cpp
// (the page, on the display and key threads).
//
// Cosmo is a phase distortion synth in the manner of the Casio CZ, with the
// CZ's own envelopes left out: the unit's ADSR shapes the amplitude, as it
// does for every engine, and the one thing the engine adds over a note is how
// far the phase is bent (see cosmo.cpp, "the bend over a note").
//
// A sound is its eight knob values, the engine's parameters. A second page,
// one encoder press away, holds eight more settings (CosExtra) that the card
// has no room for: they live in the slot's RAM edit buffer, start neutral, and
// go back to neutral when the slot stops riding Cosmo.
#pragma once

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef signed char i8;

// The waveform ring: the families the WAVE value scans, in order. The value
// morphs between neighbours, and the ring closes (past res III comes saw).
enum { COS_WAVE_SAW = 0, COS_WAVE_SQUARE = 1, COS_WAVE_PULSE = 2, COS_WAVE_DOUBLE_SINE = 3, COS_WAVE_SAW_PULSE = 4,
       COS_WAVE_RES_FALLING = 5, COS_WAVE_RES_TRIANGLE = 6, COS_WAVE_RES_TRAPEZOID = 7, COS_WAVES = 8 };
inline bool cos_is_resonant(u32 wave) { return wave >= (u32)COS_WAVE_RES_FALLING && wave < (u32)COS_WAVES; }

// A 0..99 or 0..100 setting times this is (very nearly) a Q15 fraction: 100 x 328 = 32800, clamped where it matters.
enum { COS_UNIT_Q15 = 328 };

// The engine's parameters, in the order of the card: the four knobs, then the four knobs with shift.
enum { P_BEND = 0, P_SWEEP = 1, P_DETUNE = 2, P_CHORUS = 3, P_WAVE = 4, P_KEY = 5, P_DOUBLE = 6, P_VIB = 7, P_COUNT = 8 };

// Page two's settings, a knob each (the turn layer is the even ones: X_CURVE, X_SWEEP_TIME, X_SPAN, X_CH_RATE; the
// shift layer the odd). All 0..100. Neutral is where the sound is as if the page did not exist.
enum { X_CURVE = 0,        // how the BEND value maps to the bend: 0 soft (early), 50 straight, 100 hard (late)
       X_PARTNER = 1,      // line 2's wave, this far on the ring from line 1's, 0..3 places
       X_SWEEP_TIME = 2,   // how long the bend takes to settle over a note: 0 quick, 100 slow
       X_VELOCITY = 3,     // how much the key's velocity opens the bend: 0 not at all
       X_SPAN = 4,         // how far DETUNE reaches: 0 a few cents either way, 100 about 200
       X_SPREAD = 5,       // line 2 moved away from line 1 in the stereo field
       X_CH_RATE = 6,      // the chorus sweep's rate
       X_VIB_RATE = 7,     // the vibrato's rate
       X_COUNT = 8 };
struct __attribute__((aligned(4))) CosExtra { u8 v[X_COUNT]; };
static_assert(sizeof(CosExtra) == 8, "two words");
extern const CosExtra COS_EXTRA_NEUTRAL;

// The page keeps the working copy of each slot's page-two settings and publishes it here; the sound reads the live
// copy for one block. Publishing copies into the slot's other buffer and then turns one word, as the audio thread
// outranks the display thread on the unit's one core.
const CosExtra* cosmo_extra_of(unsigned slot);
void cosmo_extra_publish(unsigned slot, const CosExtra* extra);

// What the sound last did, for the page's animation: single words, written by cosmo_render, read by the frame function.
extern volatile u32 cosmo_act_stamp;               // a count of render calls: moving while any voice sounds
extern volatile u32 cosmo_act_slot;                // the slot of the last voice that rendered
extern volatile u32 cosmo_act_d;                   // line 1's distortion as played, 0..32767
extern volatile u32 cosmo_act_u;                   // the bend's settling: 32767 at the key's start, falling to 0
extern volatile u32 cosmo_act_h;                   // 32767 while the key is down, falling to 0 after it
extern volatile u32 cosmo_act_step;                // the note's phase step (a whole cycle is 2^32)
extern volatile u32 cosmo_act_velocity;            // the key's velocity, 0..127
extern volatile u32 cosmo_act_peak_cycles;         // the costliest render since the page last took it (the cost guard)
extern volatile u32 cosmo_act_trips;               // how often the cost guard has put renders into economy

// a / b by shifts and subtractions: the pack may not call the runtime's divider. 0 when b is 0.
inline u32 cos_udiv(u32 a, u32 b) {
    if (!b) return 0;
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= 1u << i; }
    }
    return q;
}

// The bend left after a note's start: the settling states u (1 at the start, falling) and h (1 while the key is
// down, falling after) and the SWEEP value (50 none; above, the bend follows the note down; below, it opens),
// as a Q15 share of the ceiling. The page draws with the same function the sound plays.
u32 cosmo_follow(u32 sweep, u32 u_q15, u32 h_q15);

// A point of the settling curve: the u that `i` of 64 steps stands for (an exponential from 1 to 0.018), Q15.
u32 cosmo_settle_at(u32 i);
u32 cosmo_decay(u32 sweep_time);                   // the share of the bend left after one block at a SWEEP TIME (0..100), Q15

// Points of the wave at ring position `pos_q8` (0..2047, 256 a place) and distortion d (0..32767), from `phase0` in
// steps of phase_step (a whole cycle is 2^32), -32768..32767 each. Display thread only (it divides).
void cosmo_display_morph(u32 pos_q8, u32 d, u32 phase0, u32 phase_step, int* out, u32 points);
// The same for a single family of the ring.
void cosmo_display_wave(unsigned wave, u32 d, u32 phase0, u32 phase_step, int* out, u32 points);

int cosmo_sine_read(u32 phase);                    // the sine of a phase (a whole cycle is 2^32), -32767..32767
u32 cosmo_bend_ceiling(u32 bend, u32 curve);       // BEND (0..100) bent by CURVE (0..100), Q15
int cosmo_octaves(u32 note_step);                  // the note's octaves over C5 (negative below), -5..9
u32 cosmo_ch_step(u32 rate);                       // the chorus sweep's phase step a frame at a CH RATE (0..100)
u32 cosmo_vib_step(u32 rate);                      // the vibrato's, at a VIB RATE
u32 cosmo_span_q8(u32 span);                       // DETUNE's reach at a SPAN: 64 (a quarter) to 1024 (four times) of 256
