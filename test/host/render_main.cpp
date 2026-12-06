// Characterization harness for cz_render: plays scripted notes through every factory
// voice, with the line modes and chorus types forced through the edit path, and prints
// one FNV-1a hash per scenario. Structural refactors must leave every hash unchanged;
// numeric changes are judged with --raw DIR (the samples, for listening and diffing).
#include <stdio.h>
#include <string.h>
#include "build_r6e_card.h"
#include "cz.h"

extern "C" void cz_render(const Op1fVoiceBlock* now);
extern "C" void cz_reset(unsigned slot, unsigned voice, void* state);
extern "C" const Op1fCard op1f_card_cz = { 0 };
extern u32 cz_host_render_cycles;          // what the render guard sees a render cost (cz.cpp)

enum { FRAMES = 128, ON_BLOCKS = 240, OFF_BLOCKS = 160, STATE_BYTES = 10240 };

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

struct Scenario { char name[64]; unsigned slot; int values[8]; int note; int force_mode; int force_chorus; unsigned cost; };

static unsigned long long play(const Scenario& sc, FILE* raw) {
    static unsigned char state[STATE_BYTES] __attribute__((aligned(32)));
    static int out[FRAMES * 2];
    if (sc.force_mode >= 0 || sc.force_chorus >= 0) {
        CzVoice v = CZ_FACTORY[sc.values[P_VOICE]];
        if (sc.force_mode >= 0) v.mode = (u8)sc.force_mode;
        if (sc.force_chorus >= 0) v.chType = (u8)sc.force_chorus;
        cz_publish(sc.slot, &v);
    }
    cz_reset(sc.slot, 0, state);
    Op1fVoiceBlock b;
    memset(&b, 0, sizeof b);
    b.bytes = 52; b.slot = sc.slot; b.voice = 0; b.frames = FRAMES; b.rate = 88200;
    b.out = out; b.values = sc.values; b.step = note_step(sc.note); b.velocity = 100 << 24; b.state = state;
    unsigned long long h = 14695981039346656037ull;
    cz_host_render_cycles = sc.cost;
    for (int k = 0; k < ON_BLOCKS + OFF_BLOCKS; ++k) {
        b.events = k == 0 ? (unsigned)(OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS) : k == ON_BLOCKS ? (unsigned)OP1F_VOICE_ENDS : 0u;
        cz_render(&b);
        h = fnv(h, out, FRAMES * 2);
        if (raw) fwrite(out, 4, FRAMES * 2, raw);
    }
    return h;
}

int main(int argc, char** argv) {
    const char* raw_dir = argc > 2 && !strcmp(argv[1], "--raw") ? argv[2] : 0;
    static const int NOTES[3] = { 36, 60, 96 };
    static const int RATES[3] = { 0, 50, 100 };
    Scenario sc;
    int count = 0;
    unsigned long long all = 14695981039346656037ull;
    for (int pass = 0; pass < 4; ++pass)                   // pass 3: the voices added after the first fifteen
    for (int p = pass == 3 ? 15 : 0; p < (pass == 3 ? (int)CZ_VOICE_COUNT : 15); ++p)
    for (int a = 0; a < (pass == 0 || pass == 3 ? 9 : pass == 1 ? 12 : 1); ++a) {
        memset(&sc, 0, sizeof sc);
        int base[8] = { 62, 50, 57, 40, p, 10, 50, 80 };
        memcpy(sc.values, base, sizeof base);
        sc.force_mode = -1; sc.force_chorus = -1; sc.note = 60;
        if (pass == 0 || pass == 3) {                      // the factory voice as it is: notes x envelope rates
            sc.slot = 7;                                   // slot 7 is never published: CZ_FACTORY by the knob
            sc.note = NOTES[a % 3];
            sc.values[P_RATE] = RATES[a / 3];
            sc.values[P_CHORUS] = 100;
            sc.values[P_VIB] = a == 4 ? 100 : 10;
            snprintf(sc.name, sizeof sc.name, "factory p%02d note%d rate%d", p, sc.note, sc.values[P_RATE]);
        } else if (pass == 2) {                            // every render over the guard: the economy way throughout
            sc.slot = 7;
            sc.values[P_CHORUS] = 100;
            sc.cost = 100000;
            snprintf(sc.name, sizeof sc.name, "economy p%02d", p);
        } else {                                           // through the edit path: modes x chorus types
            sc.slot = (unsigned)(a % 7);
            sc.force_mode = a % 4;
            sc.force_chorus = a / 4;
            sc.values[P_DCW] = 100;
            sc.values[P_DETUNE] = 70;
            snprintf(sc.name, sizeof sc.name, "edited  p%02d mode%d chorus%d", p, sc.force_mode, sc.force_chorus);
        }
        FILE* raw = 0;
        if (raw_dir) {
            char path[512];
            snprintf(path, sizeof path, "%s/%03d.raw", raw_dir, count);
            raw = fopen(path, "wb");
        }
        unsigned long long h = play(sc, raw);
        if (raw) fclose(raw);
        printf("%03d %016llx %s\n", count++, h, sc.name);
        all = fnv(all, (const int*)&h, 2);
    }
    printf("all %016llx\n", all);
    return 0;
}
