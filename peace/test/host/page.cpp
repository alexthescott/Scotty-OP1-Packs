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
void op1f_paint_block(void*, int x, int y, int w, int h, const unsigned short* pixels, int stride, int key) {
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i)
        if (pixels[j * stride + i] != key) screen[y + j][x + i] = pixels[j * stride + i];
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
static int lit() { int n = 0; for (int y = 0; y < 220; ++y) for (int x = 0; x < 480; ++x) n += screen[y][x] != 0; return n; }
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
    rule(lit() > 2000, "at rest the figure stays on the screen, pixels lit", lit());
    press(OP1F_DOWN, 0, 0, 0); frame();
    rule(lit() == 0, "under the help the pond makes room for the words, pixels lit", lit());
    press(OP1F_UP, 0, 0, 0); frame();
    rule(lit() > 2000, "and comes back after it", lit());
    // each knob, end to end, must show; and no two voices may look alike
    static unsigned short one[8][220][480];
    int least = 1 << 30;
    p.begin(60, 100, 0);
    for (int i = 0; i < 60; ++i) { for (int k = 0; k < 11; ++k) p.block(); frame(); }
    press(OP1F_DOWN_SHIFT, 54, 0, 1); press(OP1F_UP, 54, 0, 1);  // still: time must not be what differs
    for (int i = 0; i < 8; ++i) {
        if (i == P_VOICE) continue;
        const int was = knob[i]; int differ = 0;
        for (int end = 0; end < 2; ++end) {
            knob[i] = end * 100;
            for (int f = 0; f < 12; ++f) { for (int k = 0; k < 11; ++k) p.block(); frame(); }
            memcpy(one[end], screen, sizeof screen);
        }
        for (int y = 0; y < 220; ++y) for (int x = 0; x < 480; ++x) differ += one[0][y][x] != one[1][y][x];
        knob[i] = was;
        printf("      knob %d changes %d pixels\n", i, differ);
        if (differ < least) least = differ;
    }
    rule(least > 1500, "every knob shows on the pond, pixels the least of them changes", least);
    for (int v = 0; v < 8; ++v) {
        const u8* a = PEACE_FACTORY[v].anchor; const int at[8] = { a[0], a[1], a[2], a[3], v, a[4], a[5], a[6] };
        memcpy(knob, at, sizeof knob); for (int k = 0; k < 12; ++k) frame();
        memcpy(one[v], screen, sizeof screen);
    }
    least = 1 << 30;
    for (int v = 0; v < 8; ++v) for (int w = 0; w < v; ++w) {
        int differ = 0;  // in shape, whatever the ink: all are bone under still
        for (int y = 0; y < 220; ++y) for (int x = 0; x < 480; ++x) differ += one[v][y][x] != one[w][y][x];
        if (differ < least) least = differ;
    }
    rule(least > 5000, "no two voices draw alike, pixels the closest two differ in", least);
    press(OP1F_DOWN_SHIFT, 54, 0, 1); press(OP1F_UP, 54, 0, 1); frame();
    memcpy(knob, p.knobs, sizeof knob); frame();
    press(OP1F_TURN, 0, 1024 * 3 * 5, 1); frame();
    press(OP1F_TURN, 0, 1024 * 3 * 5, 1); frame();
    rule(knob[P_VOICE] == 7, "a fast turn of voice past the last ends on the last", knob[P_VOICE]);
    press(OP1F_DOWN_SHIFT, 54, 0, 1); press(OP1F_UP, 54, 0, 1); frame();
    rule(still_on(), "shift and a knob's press set still", still_on());
    riding_now = 0; frame(); riding_now = 1u << 7; frame();
    rule(!still_on(), "still ends when the slot takes another engine", still_on());
    return failed;
}
