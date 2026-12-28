// Shared between peace.cpp (sound) and peace_page.cpp (page).
// Peace is a modal resonator with the excitation removed: eight modes
// (the first two doublet pairs: two close frequencies, the beating split
// of a real bell/bowl mode), whose energy arrives scattered over time
// instead of in a strike. The unit ADSR is the player's envelope;
// the engine only voices how each mode blooms in and decays toward
// its sustain floor, so even a fast unit attack has no strike in it.
#pragma once
typedef unsigned int u32;
typedef unsigned long long u64;
typedef unsigned short u16;
typedef unsigned char u8;
typedef signed char i8;

enum { PEACE_STILL = 1 };  // shift+press: freeze modal decay (unsaved)

struct PeaceMode {
    short ratio_q10;  // 1024 = 1.0
    u8 gain;          // 0..99
    u8 tau_idx;       // decay table index
    u8 onset_idx;     // bloom-arrival table index
    u8 floor_pct;     // sustain floor, % of gain
    i8 pan;           // -50..50
    u8 over;          // 0 for a mode at or below the note, then 1, 2, ...
};                    // up the distinct partials: what material and body tilt by
struct PeaceVoice {
    PeaceMode modes[8];
    u8 anchor[7];     // bloom material geometry couple decay body room
    u8 flags;
};
enum { P_BLOOM=0, P_MATERIAL=1, P_GEOMETRY=2, P_COUPLE=3,
       P_VOICE=4, P_DECAY=5, P_BODY=6, P_ROOM=7, P_COUNT=8 };
extern const PeaceVoice PEACE_FACTORY[8];
extern const char PEACE_PRESET_CAPS[8][16];
const PeaceVoice* peace_voice_of(unsigned slot);
void peace_publish(unsigned slot, const PeaceVoice* voice);
// By slot, written by render: the peak since the page last cleared it
// (0..32767), and notes begun.
extern volatile u32 peace_act_level[8], peace_act_notes[8];
