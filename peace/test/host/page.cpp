// Runs the page beside the sound on a desktop, painting into a plain 480 x 220 picture, and holds a few promises of
// the manual. The letters are not drawn here.
#include "play.h"
extern "C" {
void peace_frame(const Op1fFrame* now);
void peace_shown(unsigned where, unsigned how);
int peace_input(const Op1fInput* e);
}

static unsigned short screen[220][480];
static int knob[8], failed;
static unsigned riding_now = 1u << 7;
extern "C" {
extern const Op1fCard op1f_card_peace = { 1 };
extern const unsigned op1f_hold_1 = 1;
unsigned op1f_mask() { return 0; }
void op1f_unmask(unsigned) {}
unsigned op1f_riding(const Op1fCard*, unsigned) { return riding_now; }
int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knob[i]; return 0; }
int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knob[i]; return 0; }
int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int value) { knob[i] = value; return 0; }
int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
int op1f_page_hold(const Op1fCard*, unsigned) { return 1; }
void* op1f_picture(const Op1fCard*, const char*) { return screen; }
void op1f_show(void*, int) {}
int op1f_text_set(void*, const char*, const char*, int, unsigned) { return 1; }
void* op1f_text_node(void*, const char*) { return screen; }
void op1f_paint_box(void*, int x, int y, int w, int h, unsigned colour) {
    for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) screen[j][i] = (unsigned short)colour;
}
void op1f_paint_mask(void*, int x, int y, int w, int h, const unsigned char* cover, int stride, unsigned colour) {
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) {
        const unsigned c = cover[j * stride + i];
        if (c) screen[y + j][x + i] = (unsigned short)(((colour >> 11) * c / 255) << 11
                                      | (((colour >> 5) & 63) * c / 255) << 5 | ((colour & 31) * c / 255));
    }
}
int op1f_paint_text(void*, int, int, const char*, unsigned, int) { return 1; }
}

static void rule(bool holds, const char* what, int got) {
    printf("%-4s  %s (%d)\n", holds ? "ok" : "FAIL", what, got);
    if (!holds) failed = 1;
}
static u32 frames;
static void frame() {
    Op1fFrame f; memset(&f, 0, sizeof f);
    f.bytes = 40; f.frame = ++frames; f.ms = 1000 + frames * 50 / 3; f.page = &op1f_card_peace; f.canvas = screen;
    memset(screen, 0, sizeof screen);
    peace_frame(&f);
}
static int moving(int count) {
    static unsigned short before[220][480]; int moved = 0;
    while (count--) { memcpy(before, screen, sizeof screen); frame(); moved += memcmp(before, screen, sizeof screen) != 0; }
    return moved;
}
static void press(unsigned what, unsigned key, int turn, unsigned shift) {
    Op1fInput e; memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = what; e.key = key; e.turn = turn; e.shift = shift; e.mine = 1; e.thread = OP1F_KEY_THREAD;
    peace_input(&e);
}
static bool still_on() { return (peace_voice_of(7)->flags & PEACE_STILL) != 0; }

int main() {
    Player p(0); memcpy(knob, p.knobs, sizeof knob);
    peace_shown(7, OP1F_SHOWN_UP);
    for (int i = 0; i < 60; ++i) frame();
    int moved = moving(60);
    rule(moved == 0, "the pond is still before a note, frames that moved", moved);
    p.begin(60, 100, 0);
    moved = 0;
    for (int i = 0; i < 60; ++i) { for (int k = 0; k < 11; ++k) p.block(); moved += moving(1); }
    rule(moved > 10, "a note moves it, frames of 60 that moved", moved);
    // the key let go, the unit's envelope ended, render no longer called, however loud the last block was
    for (int i = 0; i < 180; ++i) frame();
    moved = moving(120);
    rule(moved == 0, "and it comes to rest when no voice sounds, frames that moved", moved);
    press(OP1F_TURN, 0, 1024 * 3 * 5, 1); frame();
    press(OP1F_TURN, 0, 1024 * 3 * 5, 1); frame();
    rule(knob[P_VOICE] == 7, "a fast turn of voice past the last ends on the last", knob[P_VOICE]);
    press(OP1F_DOWN_SHIFT, 54, 0, 1); press(OP1F_UP, 54, 0, 1); frame();
    rule(still_on(), "shift and a knob's press set still", still_on());
    riding_now = 0; frame(); riding_now = 1u << 7; frame();
    rule(!still_on(), "still ends when the slot takes another engine", still_on());
    return failed;
}
