// Shared between cz.cpp (the sound, on the audio thread) and cz_page.cpp (the
// page, on the display and key threads). A voice's whole definition is one
// CzVoice: two lines, each a DCO waveform pair, a DCW amount and key follow,
// an eight-step DCW envelope, an eight-step DCA envelope, a level and a pitch
// envelope amount; then the line mode, the chorus and the vibrato. The eight
// knob values of a sound (the engine's parameters) are live macros over the
// definition: dcw amount, envelope rate, detune, chorus mix, voice (which of
// the fifteen factory definitions the sound starts from), vibrato depth,
// line balance and level.
#pragma once

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef signed char i8;

// The definition's own numbers.
enum { CZ_WAVE_SAW = 0, CZ_WAVE_SQUARE = 1, CZ_WAVE_PULSE = 2, CZ_WAVE_DOUBLE_SINE = 3, CZ_WAVE_SAW_PULSE = 4,
       CZ_WAVE_RES_FALLING = 5, CZ_WAVE_RES_TRIANGLE = 6, CZ_WAVE_RES_TRAPEZOID = 7, CZ_WAVE_NONE = 8 };
enum { CZ_MODE_SINGLE = 0, CZ_MODE_DUAL = 1, CZ_MODE_RING = 2, CZ_MODE_NOISE = 3 };
enum { CZ_CHORUS_OFF = 0, CZ_NO_SUSTAIN = 255 };
// A 0..99 setting times this is (very nearly) a Q15 fraction: 99 x 331 = 32769, clamped to 32767 where it matters.
enum { CZ_UNIT_Q15 = 331 };

struct CzStep { u8 rate, level; };                 // a step: rate 0..99, level 0..99
struct CzEnv {
    CzStep step[8];
    u8 sus;                                        // the step that holds while the key is down, or 255 for none
    u8 end;                                        // the last step: the envelope rests at its level
};
struct CzLineDef {
    u8 wave1;                                      // the first waveform, 0..7 (saw, square, pulse, double sine,
                                                   // saw-pulse, resonance i, ii, iii)
    u8 wave2;                                      // the second waveform, 0..7, or 8 for none; the two sound on
                                                   // alternate cycles, as on the machine this is modelled on
    u8 amt;                                        // the line's DCW amount, 0..99
    u8 kf;                                         // the DCW key follow, 0..9
    CzEnv dcw, dca;
    u8 level;                                      // 0..99
    i8 penv;                                       // the pitch envelope: cents at the DCW envelope's peak, -99..99
};
inline bool cz_has_second_wave(const CzLineDef& line) { return line.wave2 < (u8)CZ_WAVE_NONE; }
inline bool cz_has_sustain(const CzEnv& env) { return env.sus != (u8)CZ_NO_SUSTAIN; }
inline bool cz_is_resonant(u32 wave) { return wave >= (u32)CZ_WAVE_RES_FALLING && wave < (u32)CZ_WAVE_NONE; }
// Word-aligned and a whole number of words long: it is copied a word at a time
// (cz_voice_copy), and Blackfin faults on a misaligned word access.
struct __attribute__((aligned(4))) CzVoice {
    CzLineDef line[2];
    u8 mode;                                       // 0 single, 1 dual, 2 ring, 3 noise
    u8 chType, chRate, chDepth;                    // the chorus: off/1/2, rate 0..99, depth 0..99
    u8 vibRate, vibDelay;                          // the vibrato: rate 0..99, delay 0..99 (about 10 ms a unit)
};
static_assert(sizeof(CzVoice) % 4 == 0 && alignof(CzVoice) >= 4, "CzVoice is copied a word at a time");

// A voice definition copied word by word: the base offers no memcpy.
inline void cz_voice_copy(CzVoice& to, const CzVoice& from) {
    const u32* src = (const u32*)&from;
    u32* dst = (u32*)&to;
    for (u32 i = 0; i < (u32)(sizeof(CzVoice) / 4); ++i) dst[i] = src[i];
}

// The engine's parameters, in the order of the card.
enum { P_DCW = 0, P_RATE = 1, P_DETUNE = 2, P_CHORUS = 3, P_VOICE = 4, P_VIB = 5, P_BALANCE = 6, P_LEVEL = 7, P_COUNT = 8 };

// The factory voices (cz_presets.inc, made by gen_cz.py) and their names as the panel shows them.
// The voice value runs 0..CZ_VOICE_COUNT - 1 (recipe.json's "voice" param; gen_cz.py checks they agree).
enum { CZ_VOICE_COUNT = 17 };
extern const CzVoice CZ_FACTORY[CZ_VOICE_COUNT];
extern const char CZ_PRESET_CAPS[CZ_VOICE_COUNT][16];

// The edit buffers: the page keeps the working copy of each slot's voice and
// publishes it here; the sound reads the live copy by reference for one block.
// Publishing copies into the slot's other buffer and then turns one word. The
// audio thread outranks the display thread on the unit's one core, so a render
// never sees a publish begin or end under it.
const CzVoice* cz_voice_of(unsigned slot);
void cz_publish(unsigned slot, const CzVoice* voice);

// What the sound last did, for the page's animation: single words, written by
// cz_render, read by the frame function.
extern volatile u32 cz_act_stamp;                  // a count of render calls: moving while any voice sounds
extern volatile u32 cz_act_slot;                   // the slot of the last voice that began
extern volatile u32 cz_act_env;                    // line 1's DCW envelope out, 0..32767
extern volatile u32 cz_act_step;                   // line 1's DCW envelope: its step
extern volatile u32 cz_act_remain;                 // ... and the samples left in it
extern volatile u32 cz_act_dur;                    // ... of this many
extern volatile u32 cz_act_d;                      // line 1's distortion as played, 0..32767
extern volatile u32 cz_act_peak_cycles;            // the costliest render since the page last took it (cz.cpp's guard)
extern volatile u32 cz_act_trips;                  // how often the cost guard has put renders into economy

// a / b by shifts and subtractions: the pack may not call the runtime's divider. 0 when b is 0.
inline u32 cz_udiv(u32 a, u32 b) {
    if (!b) return 0;
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= 1u << i; }
    }
    return q;
}

// Points of a waveform for the page's drawings: the same phase distortion the
// sound uses, at distortion d (0..32767), from phase 0 in steps of phase_step
// (a whole cycle is 2^32), -32768..32767 each. Display thread only (it divides).
void cz_display_trace(unsigned wave, u32 d, u32 phase_step, int* out, u32 points);
int cz_sine_read(u32 phase);
