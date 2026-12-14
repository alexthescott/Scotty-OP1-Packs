// Characterization harness for cosmo_render: plays scripted notes through every factory sound, at three notes, with
// page two's settings at neutral and pushed, a wave sweep through the ring, and every render over the cost guard,
// and prints one FNV-1a hash per scenario with the sample peak and the share of frames that clip. Structural
// refactors must leave every hash unchanged; numeric changes are judged with --raw DIR (the samples, for listening
// and diffing) and test/diff_raw.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "build_r6e_card.h"
#include "cosmo.h"
#include "sounds.inc"
static const int NSOUNDS = (int)(sizeof SOUND_NAME / sizeof SOUND_NAME[0]);

extern "C" void cosmo_render(const Op1fVoiceBlock* now);
extern "C" void cosmo_reset(unsigned slot, unsigned voice, void* state);
extern "C" const Op1fCard op1f_card_cosmo = { 0 };
extern u32 cosmo_host_render_cycles;       // what the render guard sees a render cost (cosmo.cpp)

enum { FRAMES = 128, ON_BLOCKS = 240, OFF_BLOCKS = 160, STATE_BYTES = 7680 };

static unsigned long long fnv(unsigned long long h, const int* p, unsigned n) {
    const unsigned char* b = (const unsigned char*)p;
    for (unsigned i = 0; i < n * 4u; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    return h;
}

// The step for a MIDI note: A4 = 21,426,141, by doubling and halving and a semitone table.
static unsigned note_step(int note) {
    static const double SEMI[12] = { 1.0, 1.0594630943592953, 1.122462048309373, 1.189207115002721,
        1.2599210498948732, 1.3348398541700344, 1.4142135623730951, 1.4983070768766815,
        1.5874010519681994, 1.681792830507429, 1.7817974362806785, 1.8877486253633868 };
    int rel = note - 69, oct = rel >= 0 ? rel / 12 : -((11 - rel) / 12), semi = rel - oct * 12;
    double s = 21426141.0 * SEMI[semi];
    while (oct > 0) { s *= 2; --oct; }
    while (oct < 0) { s /= 2; ++oct; }
    return (unsigned)(s + 0.5);
}

struct Scenario { char name[64]; unsigned slot; int values[8]; int note; int velocity; int pushed; unsigned cost; };

struct Result { unsigned long long hash; int peak; int clipped; };

static Result play(const Scenario& sc, FILE* raw) {
    static unsigned char state[STATE_BYTES] __attribute__((aligned(32)));
    static int out[FRAMES * 2];
    CosExtra x = COS_EXTRA_NEUTRAL;
    if (sc.pushed) {                                        // page two away from neutral, in every setting
        const unsigned char far[X_COUNT] = { 90, 60, 20, 100, 90, 80, 80, 80 };
        for (int i = 0; i < X_COUNT; ++i) x.v[i] = far[i];
    }
    cosmo_extra_publish(sc.slot, &x);
    cosmo_reset(sc.slot, 0, state);
    Op1fVoiceBlock b;
    memset(&b, 0, sizeof b);
    b.bytes = 52; b.slot = sc.slot; b.voice = 0; b.frames = FRAMES; b.rate = 88200;
    b.out = out; b.values = sc.values; b.step = note_step(sc.note); b.velocity = sc.velocity << 24; b.state = state;
    Result r = { 14695981039346656037ull, 0, 0 };
    cosmo_host_render_cycles = sc.cost;
    for (int k = 0; k < ON_BLOCKS + OFF_BLOCKS; ++k) {
        b.events = k == 0 ? (unsigned)(OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS) : k == ON_BLOCKS ? (unsigned)OP1F_VOICE_ENDS : 0u;
        cosmo_render(&b);
        r.hash = fnv(r.hash, out, FRAMES * 2);
        for (int i = 0; i < FRAMES * 2; ++i) {
            int s = out[i] >> 16, a = s < 0 ? -s : s;
            if (a > r.peak) r.peak = a;
            if (a >= 32767) ++r.clipped;
        }
        if (raw) fwrite(out, 4, FRAMES * 2, raw);
    }
    return r;
}

int main(int argc, char** argv) {
    const char* raw_dir = argc > 2 && !strcmp(argv[1], "--raw") ? argv[2] : 0;
    static const int NOTES[3] = { 36, 60, 96 };
    Scenario sc;
    int count = 0, worst_peak = 0;
    unsigned long long all = 14695981039346656037ull;
    for (int pass = 0; pass < 4; ++pass) {
        int n_sc = pass == 0 ? NSOUNDS * 6 : pass == 1 ? 17 : pass == 2 ? NSOUNDS : 3;
        for (int a = 0; a < n_sc; ++a) {
            memset(&sc, 0, sizeof sc);
            sc.slot = 7; sc.note = 60; sc.velocity = 100;
            if (pass == 0) {                                // each sound: three notes, page two neutral and pushed
                int p = a / 6;
                memcpy(sc.values, SOUND_VALUES[p], sizeof sc.values);
                sc.note = NOTES[(a % 6) % 3];
                sc.pushed = (a % 6) / 3;
                snprintf(sc.name, sizeof sc.name, "sound %-13s note%d %s", SOUND_NAME[p], sc.note, sc.pushed ? "pushed" : "neutral");
            } else if (pass == 1) {                         // the ring swept: WAVE every 6 values, the first sound's others
                memcpy(sc.values, SOUND_VALUES[0], sizeof sc.values);
                sc.values[P_WAVE] = a * 6 + (a == 16 ? 4 : 0);
                sc.values[P_BEND] = 100;
                snprintf(sc.name, sizeof sc.name, "ring wave%d", sc.values[P_WAVE]);
            } else if (pass == 2) {                         // every render over the guard: the economy way throughout
                memcpy(sc.values, SOUND_VALUES[a], sizeof sc.values);
                sc.values[P_CHORUS] = 100;
                sc.cost = 100000;
                snprintf(sc.name, sizeof sc.name, "economy %s", SOUND_NAME[a]);
            } else {                                        // the extremes: everything up, everything down, velocity low
                for (int i = 0; i < 8; ++i) sc.values[i] = a == 0 ? 100 : a == 1 ? 0 : 50;
                sc.velocity = a == 2 ? 1 : 127;
                sc.pushed = a != 1;
                snprintf(sc.name, sizeof sc.name, "extreme %d", a);
            }
            FILE* raw = 0;
            if (raw_dir) {
                char path[512];
                snprintf(path, sizeof path, "%s/%03d.raw", raw_dir, count);
                raw = fopen(path, "wb");
            }
            Result r = play(sc, raw);
            if (raw) fclose(raw);
            if (r.peak > worst_peak) worst_peak = r.peak;
            printf("%03d %016llx peak %5d clip %4d %s\n", count++, r.hash, r.peak, r.clipped, sc.name);
            all = fnv(all, (const int*)&r.hash, 2);
        }
    }
    printf("all %016llx (worst peak %d)\n", all, worst_peak);
    return 0;
}
