// Shared between tympan.cpp (the sound) and tympan_page.cpp (the page).
// TYMPAN is a synthesized drum kit in the CR-78 lineage: no samples,
// tight and thin by default, opening up under the knobs. Keys follow
// the stock Field drum layout ONE TO ONE (v13; TE drum utility +
// TE standard-layout diagram -- 11 named slots + D kick + numbered
// 08-14 + unlabeled black + bass 1-5; see key-placement/README):
//   F kick      F# kick alt   G snare     G# snare alt
//   A rim       A# clap/snap  B tambourine C shaker (08)
//   C# closed   D kick long   D# open hat E clave/wood (10)
//   F low tom   F# ride       G mid tom   G# crash
//   A hi tom    A# cowbell    B guiro (14) C..E bass 1-5 (C2-E2)
// Note-anchored at 53, clamp-free for every MIDI note (v12 clamped
// notes <24, so synth octave -3 made the first white keys one
// sound). Odd octave shifts on a synth slot rotate the kit by 12
// -- unavoidable from phase step alone; presets ship octave 0.
// Eight values: transient (click and attack), decay (the 78's
// tightness, opened up), body (tuning and weight) and age (drive,
// dust and darkening) on the knobs, each anchored at the value its
// kit was voiced at; with shift kit, metal, space and human (accent
// variation). Click blue = next engine (shift+click previous,
// position preserved), shift+turn blue = kit within engine,
// press E2-E4 chokes; shift+press E2-E4 is the vintage lock: macro travel is clamped to the
// strict 1978 ranges whatever the knobs say (an edit-buffer state,
// not saved in a sound -- see README).
#pragma once

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef signed char i8;

enum { TYMPAN_LOCK = 1, TYMPAN_SOFT = 2 };

struct TympanKit {
    u8 kick_f, kick_dec, kick_click, snare_f;   // Hz, 0..99, 0..99, Hz-100
    u8 snare_dec, snare_noise, hat_dec, hat_tone;
    u8 metal_f, tom_f, tom_dec, clap_dec;       // metal base Hz/4, tom Hz
    u8 drive, tone, dust, echo_amt;
    u8 echo_t, metal_amt, crush, room;              // echo_t ms/4
    u8 trans0, decay0, body0, age0;             // macro anchors
    u8 flags, shape, tune0, spare;              // spare: engine, 0 = 78, 1 = organ-rhythm
};

enum { P_TRANSIENT = 0, P_DECAY = 1, P_BODY = 2, P_AGE = 3,
       P_KIT = 4, P_METAL = 5, P_SPACE = 6, P_HUMAN = 7, P_COUNT = 8,
       P_LOCK = 8, P_DRIVE = 9, P_MORE = 10 };  // B: drive APPENDED 9, space 6 kept dead (append-only)
inline int tympan_drive_anchor(int kit) {  // PORTA-AGE: clean 20, aged 12, TEMPLE 16
    return kit == 29 ? 16 : (kit==5||kit==10||kit==17||kit==28) ? 12 : 20;
}

extern const TympanKit TYMPAN_FACTORY[30];  // five chronological bands of six
extern const char TYMPAN_PRESET_CAPS[30][16];

const TympanKit* tympan_kit_of(unsigned slot);
// member-wise copy: no memcpy, no alignment assumption
inline void tympan_kit_copy(TympanKit& d, const TympanKit& s) {
    d.kick_f=s.kick_f; d.kick_dec=s.kick_dec; d.kick_click=s.kick_click; d.snare_f=s.snare_f;
    d.snare_dec=s.snare_dec; d.snare_noise=s.snare_noise; d.hat_dec=s.hat_dec; d.hat_tone=s.hat_tone;
    d.metal_f=s.metal_f; d.tom_f=s.tom_f; d.tom_dec=s.tom_dec; d.clap_dec=s.clap_dec;
    d.drive=s.drive; d.tone=s.tone; d.dust=s.dust; d.echo_amt=s.echo_amt;
    d.echo_t=s.echo_t; d.metal_amt=s.metal_amt; d.crush=s.crush; d.room=s.room;
    d.trans0=s.trans0; d.decay0=s.decay0; d.body0=s.body0; d.age0=s.age0;
    d.flags=s.flags; d.shape=s.shape; d.tune0=s.tune0; d.spare=s.spare;
}
void tympan_publish(unsigned slot, const TympanKit* kit);
void tympan_choke(unsigned slot);                            // page -> sound, momentary

extern volatile u32 tympan_act_stamp;           // render calls
extern volatile u32 tympan_act_env;             // last hit envelope 0..32767
extern volatile u32 tympan_act_type;            // last key struck 0..23
extern volatile u32 tympan_hit_stamp, tympan_hit_type, tympan_hit_vel;

int tympan_sine_read(u32 phase);
