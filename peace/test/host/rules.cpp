// What the manual and the comments promise, measured. Built with overflow and bounds checks that stop it.
#include "play.h"

static double step_hz(unsigned step) { return step * 88200.0 / 4294967296.0; }

static int failed;
static void rule(bool holds, const char* what, double got) {
    printf("%-4s  %s (%.1f)\n", holds ? "ok" : "FAIL", what, got);
    if (!holds) failed = 1;
}

// Mono level near `hz` over 32,768 frames from block `from` of the recording.
static double x[1024 * FRAMES];
static void record(Player& p, int blocks) {
    for (int k = 0; k < blocks; ++k) {
        for (int i = 0; i < FRAMES; ++i) x[k * FRAMES + i] = (p.out[2 * i] >> 16) + (p.out[2 * i + 1] >> 16);
        p.block();
    }
}
static double level(int from, double hz) {
    double most = 0;
    for (double f = hz * 0.997; f <= hz * 1.003; f += fmax(0.5, hz * 0.0005)) {
        const double w = 2 * M_PI * f / 88200, turn = 2 * cos(w);
        double a = 0, b = 0;
        for (int i = 0; i < 32768; ++i) {
            const double s = x[from * FRAMES + i] * (0.5 - 0.5 * cos(2 * M_PI * i / 32768)) + turn * a - b;
            b = a; a = s;
        }
        const double m = sqrt(a * a + b * b - turn * a * b);
        if (m > most) most = m;
    }
    return most;
}
static double db(double a, double b) { return 20 * log10((a + 1e-9) / (b + 1e-9)); }

static void headroom() {  // every corner of the knobs, notes 12 to 119; the checks of the build run along
    int most = 0, factory = 0;
    for (int voice = 0; voice < 8; ++voice)
        for (int corner = 0; corner <= 128; ++corner) {
            Player p(voice);
            if (corner < 128) for (int i = 0; i < 7; ++i) p.knobs[i < 4 ? i : i + 1] = (corner >> i & 1) * 100;
            for (int s = 0; s < 2; ++s) {
                p.begin(corner == 128 ? 60 : 12 + (corner * 13 + voice * 5 + s * 7) % 108, 127, (u32)(corner * 2 + s + 1));
                for (int k = 0; k < 900; ++k) {
                    p.block();
                    int& to = corner == 128 ? factory : most;
                    if (p.peak() > to) to = p.peak();
                }
            }
        }
    rule(most < 24000, "the peak with the knobs at their ends stays clear of full scale", most);
    rule(factory < 12000, "the peak of the factory sounds", factory);
}

static void loudest_note() {  // bell's loud corner, many draws: here the pan and sway product passed an int
    int most = 0;
    for (u32 s = 1; s <= 400; ++s) {
        Player p(0);
        p.knobs[P_BLOOM] = 100; p.knobs[P_MATERIAL] = 0; p.knobs[P_COUPLE] = 100;
        p.knobs[P_DECAY] = 100; p.knobs[P_BODY] = 100; p.knobs[P_ROOM] = 0;
        p.begin(60, 127, s);
        for (int k = 0; k < 2000; ++k) { p.block(); if (!(k & 7) && p.peak() > most) most = p.peak(); }
    }
    rule(most < 24000, "400 draws of the loudest corner, none overflows", most);
}

static void still_holds() {
    static PeaceVoice voice; voice = PEACE_FACTORY[4];
    peace_publish(7, &voice);
    Player p(4); p.begin(60, 100, 0);
    for (int k = 0; k < 1500; ++k) p.block();
    int before[8]; memcpy(before, STATE.level, sizeof before);
    voice.flags = PEACE_STILL; peace_publish(7, &voice);
    for (int k = 0; k < 1500; ++k) p.block();
    int off = 0;
    for (int m = 0; m < 8; ++m) off += abs(STATE.level[m] - before[m]);
    rule(off == 0, "still keeps every mode at the level it had", off);
    voice.flags = 0; peace_publish(7, &voice);
    for (int k = 0; k < 500; ++k) p.block();
    rule(STATE.level[0] < before[0], "and letting go of it lets the note decay on", STATE.level[0] - before[0]);
    edit_on[7] = 0;
}

static void knobs_arrive() {
    Player p(0); p.begin(60, 100, 0);
    static const int TO[5] = { 60, 100, 40, 0, 46 };
    int off = 0;
    for (int i = 0; i < 5; ++i) {
        p.knobs[P_MATERIAL] = TO[i];
        for (int k = 0; k < 300; ++k) p.block();
        off += abs(smoothed(&STATE, P_MATERIAL) - TO[i]);
    }
    rule(off == 0, "a knob turned under a held note ends where it was turned to", off);
}

static double fundamental(int voice, int knob, int value, double* over_tone, int mode) {
    Player p(voice); p.knobs[knob] = value; p.begin(60, 100, 0);
    record(p, 600);
    const double f0 = step_hz(p.b.step), f = level(200, f0);
    if (over_tone) *over_tone = db(level(200, f0 * PEACE_FACTORY[voice].modes[mode].ratio_q10 / 1024.0), f);
    return f;
}

static void knob_meanings() {
    const double at0 = fundamental(0, P_BLOOM, 0, 0, 0), at20 = fundamental(0, P_BLOOM, 20, 0, 0);
    rule(fabs(db(at0, at20)) < 3, "bell: bloom 0 is as loud as bloom 20, in dB", db(at0, at20));
    double low, high;
    fundamental(0, P_BODY, 0, &low, 4); fundamental(0, P_BODY, 100, &high, 4);
    rule(high < low - 3, "bell: more body, less of the overtone against the note, in dB", high - low);
    fundamental(0, P_MATERIAL, 0, &low, 4); fundamental(0, P_MATERIAL, 100, &high, 4);
    rule(high < low - 3, "bell: more material, less of the overtone, in dB", high - low);
    // deep keeps its lowest sub last in the list: material must not take it for a high partial
    double sub[2];
    for (int i = 0; i < 2; ++i) {
        Player p(7); p.knobs[P_MATERIAL] = i * 100; p.begin(72, 100, 0); record(p, 1000);
        sub[i] = level(600, step_hz(p.b.step) * 0.25);
    }
    rule(fabs(db(sub[1], sub[0])) < 1.5, "deep: material leaves the 0.25 sub alone, in dB", db(sub[1], sub[0]));
}

static void velocity_is_the_units() {  // docs/level-9.md: the unit applies it, an engine must not
    static int soft[600 * FRAMES * 2]; int off = 0;
    for (int pass = 0; pass < 2; ++pass) {
        Player p(0); p.begin(60, pass ? 127 : 1, 0);
        for (int k = 0; k < 600; ++k, p.block()) {
            if (!pass) memcpy(soft + k * FRAMES * 2, p.out, sizeof p.out);
            else off += memcmp(soft + k * FRAMES * 2, p.out, sizeof p.out) != 0;
        }
    }
    rule(off == 0, "velocity 1 and 127 come out alike, for the unit to scale, blocks that differ", off);
}

static void top_notes() {  // chime's 5.404 partial on C8 is 22.6 kHz: it came back at 572 Hz
    Player p(4); p.begin(108, 100, 0); record(p, 400);
    const double f0 = step_hz(p.b.step), back = level(60, 5534 / 1024.0 * f0 - 22050);
    rule(db(back, level(60, f0)) < -60, "chime C8: nothing folds down under the note, in dB", db(back, level(60, f0)));
}

static void for_the_page() {
    const u32 notes = peace_act_notes[7];
    Player p(2); p.begin(60, 100, 0);
    for (int k = 0; k < 300; ++k) p.block();
    rule(peace_act_notes[7] == notes + 1, "a note is counted once for the page", peace_act_notes[7] - notes);
    rule(peace_act_level[7] > 900 && peace_act_level[0] == 0, "and its level is its own slot's", peace_act_level[7]);
}

int main() {
    headroom(); loudest_note(); still_holds(); knobs_arrive(); knob_meanings(); velocity_is_the_units(); top_notes(); for_the_page();
    return failed;
}
