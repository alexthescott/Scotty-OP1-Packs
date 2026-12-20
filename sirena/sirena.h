// Shared between sirena.cpp (the sound, on the audio thread) and
// sirena_page.cpp (the page, on the display and key threads). A voice's
// whole definition is one SirenaVoice: an FM pair with feedback blended with phase distortion (the
// modulator bends the carrier, the carrier bends itself, and its own
// sine bends its phase), an optional
// detuned second carrier, a sub and a breath of noise; filtered
// distortion (drive before a resonant lowpass);
// modulation (wow, drift, vibrato, pitch-shifted self-layers); a pump
// (compression-style ducking); and space (a feedback echo whose return
// re-enters before the drive, so the echoes are damaged too). The eight
// knob values of a sound are the four macros (open the filter, tear the
// drive and feedback, swell the modulation, fog the space), each
// anchored at the value the factory sound was voiced at, and with shift
// voice, pump, wow and echo. There are no deep pages: eight values are the whole interface.
#pragma once

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef signed char i8;

enum { SIRENA_SHATTER = 1, SIRENA_FREEZE = 2, SIRENA_NOFOLLOW = 4,
       SIRENA_PUMPOFF = 8, SIRENA_LAYER_OFF = 16 };

struct SirenaVoice {
    u8 ratio, index, ifloor, fb;  // modulator ratio in 16ths, index peak/floor, feedback
    u8 stack, detune, sub, noise; // second carrier on/off, its detune cents, sub, noise
    u8 drive, fold, tame, solid;  // drive; fold and tame are reserved (the wavefold and the tame pole were cut
                                  // for cycles and nothing reads them); which solid the page draws
    u8 cutoff, reso, fenv, follow, fdec;  // the filter (fenv in index steps)
    u8 layer, layrate, vib, wow;  // self-layer amount/rate, vibrato cents, wow
    u8 pump, pumprate, echo, echot;       // pump depth/rate, echo amount, echo time /4ms
    u8 damp, verb, atk, dec;
    u8 sus, rel;
    i8 bend;                      // pitch bend into the note, tenths of a semitone
    u8 open0, tear0, swell0, fog0;        // the macro anchors
    u8 flags;
    u8 pd;                        // phase-distortion blend against the FM
    u8 spare;
};
// 39 bytes, no alignment: copy it bytewise (sirena_publish does), never as words.
static_assert(sizeof(SirenaVoice) == 39, "gen_sirena.py FIELDS and the voice tables are 39 values a voice");

// The engine's parameters, in the order of the card.
enum { P_OPEN = 0, P_TEAR = 1, P_SWELL = 2, P_FOG = 3,
       P_VOICE = 4, P_PUMP = 5, P_WOW = 6, P_ECHO = 7, P_COUNT = 8 };

// The ten factory voices (sirena_presets.inc, made by gen_sirena.py) and
// their names as the page shows them.
extern const SirenaVoice SIRENA_FACTORY[10];
extern const char SIRENA_PRESET_CAPS[10][16];

// The edit buffers: the page keeps the working copy of each slot's voice and
// publishes it here; the sound reads the published copy, whole, once a block.
const SirenaVoice* sirena_voice_of(unsigned slot);
void sirena_publish(unsigned slot, const SirenaVoice* voice, unsigned voice_index);

// What the sound last did, for the page's animation.
extern volatile u32 sirena_act_stamp;   // a count of render calls
extern volatile u32 sirena_act_slot;    // the slot of the last voice that began
extern volatile u32 sirena_act_env;     // the amp envelope out, 0..32767
extern volatile u32 sirena_act_pump;    // the pump gain now, 0..32767

int sirena_sine_read(u32 phase);
