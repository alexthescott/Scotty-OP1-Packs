// Host stand-in for open-field's module/build_r6e_card.h: only what peace.cpp and peace_page.cpp use, so both can
// be run on a desktop compiler. The real header's static_asserts assume 32-bit pointers, so it cannot be used here.
#pragma once
#define OP1F_NAMED(name)
struct Op1fCard { unsigned magic; };
enum { OP1F_VOICE_BEGINS = 1, OP1F_VOICE_ENDS = 2, OP1F_VOICE_FRESH = 4 };
struct Op1fVoiceBlock { unsigned bytes, slot, voice, frames, rate; int* out; const int* values;
                        unsigned step; int velocity; unsigned events, period, playing; void* state; };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };
struct Op1fInput { unsigned bytes, what, key; int turn; unsigned mode, screen, shift, mine; const unsigned* record; unsigned thread; };
enum { OP1F_DOWN = 1, OP1F_DOWN_SHIFT = 2, OP1F_UP = 3, OP1F_TURN = 4, OP1F_KEY_THREAD = 1 };
enum { OP1F_SHOWN_UP = 1, OP1F_SHOWN_OFF = 2, OP1F_SHOWN_COVERED = 4 };
enum { OP1F_LEFT = 0, OP1F_CENTRE = 1, OP1F_RIGHT = 2 };
#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
extern "C" {
extern const unsigned op1f_hold_1;
unsigned op1f_mask(); void op1f_unmask(unsigned was);
unsigned op1f_riding(const Op1fCard* card, unsigned ask);
int op1f_param_get(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
int op1f_param_heard(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
int op1f_param_set(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int value);
int op1f_page_stand_in(const Op1fCard* card, unsigned ask, void* document);
int op1f_page_hold(const Op1fCard* card, unsigned redraw);
void* op1f_picture(const Op1fCard* card, const char* name);
void op1f_show(void* part, int on);
int op1f_text_set(void* document, const char* part, const char* text, int width, unsigned align);
void* op1f_text_node(void* document, const char* part);
void op1f_paint_box(void* canvas, int x, int y, int w, int h, unsigned colour);
void op1f_paint_mask(void* canvas, int x, int y, int w, int h, const unsigned char* cover, int stride, unsigned colour);
int op1f_paint_text(void* canvas, int x, int y, const char* text, unsigned colour, int scale);
}
static inline unsigned op1f_frame_held(const Op1fFrame*) { return 0; }  // every frame drawn whole
static inline unsigned op1f_frame_picture(const Op1fFrame* now) { return now->frame & 1u; }
