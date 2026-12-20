// Renders a sound to a WAV file on the host, through the engine's own cosmo_render, for listening and for
// measuring. Up to six notes sound at once, each its own voice, summed at an eighth of full scale; the unit's own
// envelope, effect and mix are not applied, so the tail is the engine's own (it has no amplitude envelope: the
// voices run until the script's last note and three seconds on).
//
//   render_wav [--extra INDEX=VALUE ...] OUT.wav VELOCITY KNOBS NOTE:START:LENGTH ...
//     KNOBS     the eight values as bend,sweep,detune,chorus,wave,key,double,vib
//     --extra   a page-two setting (0 curve, 1 partner, 2 sweep time, 3 velocity, 4 span, 5 spread, 6 chorus rate,
//               7 vibrato rate)
//     NOTE      MIDI note number; START and LENGTH in seconds
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "build_r6e_card.h"
#include "cosmo.h"

extern "C" void cosmo_render(const Op1fVoiceBlock* now);
extern "C" void cosmo_reset(unsigned slot, unsigned voice, void* state);
extern "C" const Op1fCard op1f_card_cosmo = { 0 };

enum { FRAMES = 128, RATE = 88200, VOICES = 6, STATE_BYTES = 7680 };

struct Note { int note; double start, length; };

static unsigned note_step(int note) { return (unsigned)(21426141.0 * pow(2.0, (note - 69) / 12.0) + 0.5); }

static void put32(FILE* f, unsigned v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24 & 255, f); }
static void put16(FILE* f, unsigned v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }

int main(int argc, char** argv) {
    CosExtra extra = COS_EXTRA_NEUTRAL;
    bool extras = false;
    while (argc > 2 && !strcmp(argv[1], "--extra")) {
        int i, v;
        if (sscanf(argv[2], "%d=%d", &i, &v) != 2 || i < 0 || i >= X_COUNT) { fprintf(stderr, "bad --extra %s\n", argv[2]); return 2; }
        extra.v[i] = (unsigned char)v;
        extras = true;
        argv += 2;
        argc -= 2;
    }
    if (argc < 5) { fprintf(stderr, "usage: render_wav [--extra I=V ...] OUT.wav VELOCITY KNOBS NOTE:START:LENGTH ...\n"); return 2; }
    if (extras) cosmo_extra_publish(7, &extra);
    int velocity = atoi(argv[2]);
    int values[8];
    if (sscanf(argv[3], "%d,%d,%d,%d,%d,%d,%d,%d", &values[0], &values[1], &values[2], &values[3], &values[4], &values[5],
               &values[6], &values[7]) != 8) { fprintf(stderr, "KNOBS needs eight values\n"); return 2; }
    Note notes[64];
    int count = 0;
    double end = 0;
    for (int i = 4; i < argc && count < 64; ++i) {
        Note& n = notes[count++];
        if (sscanf(argv[i], "%d:%lf:%lf", &n.note, &n.start, &n.length) != 3) { fprintf(stderr, "bad note %s\n", argv[i]); return 2; }
        if (n.start + n.length + 3.0 > end) end = n.start + n.length + 3.0;
    }
    static unsigned char state[VOICES][STATE_BYTES] __attribute__((aligned(32)));
    int owner[VOICES];                                     // which note each voice plays, -1 none
    for (int v = 0; v < VOICES; ++v) { owner[v] = -1; cosmo_reset(7, (unsigned)v, state[v]); }
    long blocks = (long)(end * RATE / FRAMES);
    FILE* f = fopen(argv[1], "wb");
    if (!f) { perror(argv[1]); return 1; }
    long data = blocks * FRAMES * 4;
    fwrite("RIFF", 1, 4, f); put32(f, (unsigned)(36 + data)); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 2); put32(f, RATE); put32(f, RATE * 4); put16(f, 4); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, (unsigned)data);
    static int out[FRAMES * 2];
    static int mix[FRAMES * 2];
    bool fresh[VOICES];
    for (int v = 0; v < VOICES; ++v) fresh[v] = true;
    for (long b = 0; b < blocks; ++b) {
        double t0 = (double)b * FRAMES / RATE, t1 = (double)(b + 1) * FRAMES / RATE;
        unsigned events[VOICES] = { 0 };
        for (int i = 0; i < count; ++i) {
            if (notes[i].start >= t0 && notes[i].start < t1) {          // a note begins: the first free voice
                for (int v = 0; v < VOICES; ++v) if (owner[v] < 0) { owner[v] = i; events[v] |= OP1F_VOICE_BEGINS; break; }
            }
            double off = notes[i].start + notes[i].length;
            if (off >= t0 && off < t1)
                for (int v = 0; v < VOICES; ++v) if (owner[v] == i) events[v] |= OP1F_VOICE_ENDS;
        }
        memset(mix, 0, sizeof mix);
        for (int v = 0; v < VOICES; ++v) {
            int i = owner[v];
            Op1fVoiceBlock blk;
            memset(&blk, 0, sizeof blk);
            blk.bytes = 52; blk.slot = 7; blk.voice = (unsigned)v; blk.frames = FRAMES; blk.rate = RATE;
            blk.out = out; blk.values = values; blk.step = i >= 0 ? note_step(notes[i].note) : note_step(60);
            blk.velocity = velocity << 24; blk.state = state[v];
            blk.events = events[v] | (fresh[v] ? (unsigned)OP1F_VOICE_FRESH : 0u);
            fresh[v] = false;
            cosmo_render(&blk);
            for (int k = 0; k < FRAMES * 2; ++k) mix[k] += out[k] >> 19;   // an eighth: six voices never clip
            if (i >= 0 && t0 > notes[i].start + notes[i].length + 2.5) owner[v] = -1;   // well over
        }
        for (int k = 0; k < FRAMES * 2; ++k) { int s = mix[k] > 32767 ? 32767 : mix[k] < -32768 ? -32768 : mix[k]; put16(f, (unsigned)(s & 0xffff)); }
    }
    fclose(f);
    return 0;
}
