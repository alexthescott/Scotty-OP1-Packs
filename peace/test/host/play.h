// Plays notes through peace_render on a desktop: one voice, knobs in the engine's own order.
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "peace.cpp"

static unsigned char memory[VOICE_BYTES] __attribute__((aligned(32)));
#define STATE (*(PeaceState*)memory)

static unsigned note_step(int note) { return (unsigned)(21426141.0 * pow(2.0, (note - 69) / 12.0) + 0.5); }

struct Player {
    int knobs[8], out[FRAMES * 2];
    Op1fVoiceBlock b;
    explicit Player(int voice) {
        const u8* a = PEACE_FACTORY[voice].anchor;
        const int at[8] = { a[0], a[1], a[2], a[3], voice, a[4], a[5], a[6] };
        memcpy(knobs, at, sizeof knobs);
        memset(&b, 0, sizeof b);
        b.bytes = 52; b.slot = 7; b.frames = FRAMES; b.rate = 88200;
        b.out = out; b.values = knobs; b.state = memory;
    }
    // A new note on a fresh voice; `seed` not 0 gives it another draw of its per-note variation.
    void begin(int note, int velocity, u32 seed) {
        peace_reset(7, 0, memory);
        b.step = note_step(note); b.velocity = velocity << 24;
        b.events = OP1F_VOICE_FRESH; peace_render(&b);
        if (seed) STATE.rng = seed * 2654435761u;
        b.events = OP1F_VOICE_BEGINS; peace_render(&b);
        b.events = 0;
    }
    void block() { peace_render(&b); }
    int peak() const {
        int most = 0;
        for (int i = 0; i < FRAMES * 2; ++i) { int s = abs(out[i] >> 16); if (s > most) most = s; }
        return most;
    }
};
