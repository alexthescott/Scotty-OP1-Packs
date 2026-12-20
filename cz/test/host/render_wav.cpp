// Renders a factory voice to a WAV file on the host, through the engine's own cz_render, for
// listening and for measuring against a reference (docs/fitting.md). Up to six notes sound at
// once, each its own voice, summed at an eighth of full scale; the unit's own envelope, effect and mix are not
// applied, so the tail ends where the engine's DCA envelopes end it.
//
//   render_wav OUT.wav VOICE VELOCITY KNOBS NOTE:START:LENGTH ...
//     KNOBS     the eight values as dcw,rate,detune,chorus,voice,vib,balance,level (voice is replaced by VOICE)
//     NOTE      MIDI note number; START and LENGTH in seconds
//   Before OUT.wav, any number of --set FIELD=VALUE edit the voice as the page would (published to the
//   slot): l1wave l1wave2 l1amt l1level l2wave l2wave2 l2amt l2level mode chtype chrate chdepth
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "build_r6e_card.h"
#include "cz.h"

extern "C" void cz_render(const Op1fVoiceBlock* now);
extern "C" void cz_reset(unsigned slot, unsigned voice, void* state);
extern "C" const Op1fCard op1f_card_cz = { 0 };

enum { FRAMES = 128, RATE = 88200, VOICES = 6, STATE_BYTES = 7168 };

struct Note { int note; double start, length; };

static unsigned note_step(int note) { return (unsigned)(21426141.0 * pow(2.0, (note - 69) / 12.0) + 0.5); }

static void put32(FILE* f, unsigned v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24 & 255, f); }
static void put16(FILE* f, unsigned v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }

// --set FIELD=VALUE: one field of the voice's definition.
static bool set_field(CzVoice& v, const char* spec) {
    char name[16];
    int value;
    if (sscanf(spec, "%15[a-z0-9]=%d", name, &value) != 2) return false;
    struct { const char* name; u8* field; } fields[] = {
        { "l1wave", &v.line[0].wave1 }, { "l1wave2", &v.line[0].wave2 }, { "l1amt", &v.line[0].amt }, { "l1level", &v.line[0].level },
        { "l2wave", &v.line[1].wave1 }, { "l2wave2", &v.line[1].wave2 }, { "l2amt", &v.line[1].amt }, { "l2level", &v.line[1].level },
        { "mode", &v.mode }, { "chtype", &v.chType }, { "chrate", &v.chRate }, { "chdepth", &v.chDepth },
    };
    for (auto& f : fields) if (!strcmp(f.name, name)) { *f.field = (u8)value; return true; }
    return false;
}

int main(int argc, char** argv) {
    const char* edits[32];                                 // the --set specs, applied once the voice is known
    int edit_count = 0;
    while (argc > 2 && !strcmp(argv[1], "--set") && edit_count < 32) {
        edits[edit_count++] = argv[2];
        argv += 2;
        argc -= 2;
    }
    if (argc < 6) { fprintf(stderr, "usage: render_wav [--set FIELD=VALUE ...] OUT.wav VOICE VELOCITY KNOBS NOTE:START:LENGTH ...\n"); return 2; }
    int voice = atoi(argv[2]), velocity = atoi(argv[3]);
    if (voice < 0 || voice >= CZ_VOICE_COUNT) { fprintf(stderr, "VOICE is 0..%d\n", CZ_VOICE_COUNT - 1); return 2; }
    int values[8];
    if (sscanf(argv[4], "%d,%d,%d,%d,%d,%d,%d,%d", &values[0], &values[1], &values[2], &values[3], &values[4], &values[5],
               &values[6], &values[7]) != 8) { fprintf(stderr, "KNOBS needs eight values\n"); return 2; }
    values[P_VOICE] = voice;
    if (edit_count) {
        CzVoice edited = CZ_FACTORY[voice];
        for (int i = 0; i < edit_count; ++i)
            if (!set_field(edited, edits[i])) { fprintf(stderr, "bad --set %s\n", edits[i]); return 2; }
        cz_publish(7, &edited);
    }
    Note notes[64];
    int count = 0;
    double end = 0;
    for (int i = 5; i < argc && count < 64; ++i) {
        Note& n = notes[count++];
        if (sscanf(argv[i], "%d:%lf:%lf", &n.note, &n.start, &n.length) != 3) { fprintf(stderr, "bad note %s\n", argv[i]); return 2; }
        if (n.start + n.length + 3.0 > end) end = n.start + n.length + 3.0;
    }
    static unsigned char state[VOICES][STATE_BYTES] __attribute__((aligned(32)));
    int owner[VOICES];                                     // which note each voice plays, -1 none
    for (int v = 0; v < VOICES; ++v) { owner[v] = -1; cz_reset(7, (unsigned)v, state[v]); }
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
            cz_render(&blk);
            for (int k = 0; k < FRAMES * 2; ++k) mix[k] += out[k] >> 19;   // an eighth: six voices never clip
            if (i >= 0 && t0 > notes[i].start + notes[i].length + 2.5) owner[v] = -1;   // the release is long over
        }
        for (int k = 0; k < FRAMES * 2; ++k) { int s = mix[k] > 32767 ? 32767 : mix[k] < -32768 ? -32768 : mix[k]; put16(f, (unsigned)(s & 0xffff)); }
    }
    fclose(f);
    return 0;
}
