// Characterization harness for sirena_render. Plays scripted notes through every factory
// voice and prints one FNV-1a hash per scenario plus peak / clip / DC stats.
//   render              hashes + stats (compare with goldens.txt)
//   render --raw DIR    also write each scenario's samples
//   render --wav OUT.wav VOICE NOTE [open tear swell fog pump wow echo]   one note, 16-bit stereo wav
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "build_r6e_card.h"
#include "sirena.h"

extern "C" void sirena_render(const Op1fVoiceBlock* now);
extern "C" void sirena_reset(unsigned slot, unsigned voice, void* state);

enum { FRAMES = 128, ON_BLOCKS = 400, OFF_BLOCKS = 400, STATE_BYTES = 73728 };

static unsigned long long fnv(unsigned long long h, const int* p, unsigned n) {
    const unsigned char* b = (const unsigned char*)p;
    for (unsigned i = 0; i < n * 4u; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    return h;
}
static unsigned note_step(int note) { return (unsigned)(21426141.0 * pow(2.0, (note - 69) / 12.0) + 0.5); }

struct Stats { long peak; long clip; double dc; double rms; double hf; };

static unsigned long long play(unsigned voice, int note, const int* knobs, int on_blocks, int off_blocks,
                               FILE* raw, FILE* wav, Stats* st) {
    static unsigned char state[STATE_BYTES] __attribute__((aligned(32)));
    static int out[FRAMES * 2];
    int values[8];
    memcpy(values, knobs, sizeof values);
    values[P_VOICE] = (int)voice;
    sirena_reset(7, 0, state);
    Op1fVoiceBlock b;
    memset(&b, 0, sizeof b);
    b.bytes = 52; b.slot = 7; b.voice = 0; b.frames = FRAMES; b.rate = 88200;
    b.out = out; b.values = values; b.step = note_step(note); b.velocity = 100 << 24; b.state = state;
    unsigned long long h = 14695981039346656037ull;
    memset(st, 0, sizeof *st);
    double sum = 0, sq = 0, hfs = 0; long n = 0; int prev = 0;
    for (int k = 0; k < on_blocks + off_blocks; ++k) {
        b.events = k == 0 ? (unsigned)(OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS) : k == on_blocks ? (unsigned)OP1F_VOICE_ENDS : 0u;
        sirena_render(&b);
        h = fnv(h, out, FRAMES * 2);
        if (raw) fwrite(out, 4, FRAMES * 2, raw);
        for (int i = 0; i < FRAMES * 2; ++i) {
            int s = out[i] >> 16;
            long a = s < 0 ? -s : s;
            if (a > st->peak) st->peak = a;
            if (a >= 32767) ++st->clip;
            if (!(i & 1)) { sum += s; sq += (double)s * s; ++n; double d = s - prev; hfs += d * d; prev = s; }
            if (wav) { unsigned short w = (unsigned short)(s & 0xffff); fwrite(&w, 2, 1, wav); }
        }
    }
    st->dc = n ? sum / n : 0; st->rms = n ? sqrt(sq / n) : 0; st->hf = sq > 0 ? sqrt(hfs / sq) : 0;
    return h;
}

int main(int argc, char** argv) {
    if (argc >= 5 && !strcmp(argv[1], "--wav")) {
        int knobs[8] = { 50, 50, 50, 50, 0, 30, 50, 40 };
        for (int i = 0; i < 7 && 5 + i < argc; ++i) knobs[i < 4 ? i : i + 1] = atoi(argv[5 + i]);
        FILE* f = fopen(argv[2], "wb");
        unsigned voice = (unsigned)atoi(argv[3]); int note = atoi(argv[4]);
        const int on = 300, off = 500;
        long data = (long)(on + off) * FRAMES * 4;
        unsigned hdr[11] = { 0x46464952u, (unsigned)(36 + data), 0x45564157u, 0x20746d66u, 16, 0x00020001u, 88200, 88200 * 4, 0x00100004u, 0x61746164u, (unsigned)data };
        fwrite(hdr, 4, 11, f);
        Stats st; play(voice, note, knobs, on, off, 0, f, &st);
        fclose(f);
        printf("peak %ld clip %ld dc %.1f rms %.0f\n", st.peak, st.clip, st.dc, st.rms);
        return 0;
    }
    const char* raw_dir = argc > 2 && !strcmp(argv[1], "--raw") ? argv[2] : 0;
    static const int NOTES[3] = { 36, 60, 96 };
    // open tear swell fog voice pump wow echo
    static const int KN[4][8] = { { -1, -1, -1, -1, 0, 30, 50, 40 },        // -1 = the voice's own anchor
                                  { 100, 100, 100, 100, 0, 100, 100, 100 },
                                  { 0, 0, 0, 0, 0, 0, 0, 0 },
                                  { 50, 100, 50, 100, 0, 50, 50, 70 } };
    int count = 0;
    unsigned long long all = 14695981039346656037ull;
    for (unsigned p = 0; p < 10; ++p)
    for (int a = 0; a < 12; ++a) {
        int note = NOTES[a % 3], ki = a / 3;
        int knobs[8];
        memcpy(knobs, KN[ki], sizeof knobs);
        for (int i = 0; i < 4; ++i) if (knobs[i] < 0) knobs[i] = (&SIRENA_FACTORY[p].open0)[i];
        FILE* raw = 0;
        if (raw_dir) { char path[512]; snprintf(path, sizeof path, "%s/%03d.raw", raw_dir, count); raw = fopen(path, "wb"); }
        Stats st;
        unsigned long long h = play(p, note, knobs, ON_BLOCKS, OFF_BLOCKS, raw, 0, &st);
        if (raw) fclose(raw);
        printf("%03d %016llx p%d note%d knobs%d peak %5ld clip %4ld dc %7.1f rms %6.0f hf %.3f\n",
               count++, h, p, note, ki, st.peak, st.clip, st.dc, st.rms, st.hf);
        all = fnv(all, (const int*)&h, 2);
    }
    printf("all %016llx\n", all);
    return 0;
}
