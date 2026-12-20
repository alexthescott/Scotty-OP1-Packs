// Host stand-in for open-field's module/build_r6e_card.h: only what cz.cpp uses, so the
// render can be built and characterized on a desktop compiler. The real header's
// static_asserts assume 32-bit pointers, so it cannot be used here as it is.
#pragma once
#define OP1F_NAMED(name)
struct Op1fCard { unsigned magic; };
enum { OP1F_VOICE_BEGINS = 1, OP1F_VOICE_ENDS = 2, OP1F_VOICE_FRESH = 4 };
struct Op1fVoiceBlock { unsigned bytes, slot, voice, frames, rate; int* out; const int* values;
                        unsigned step; int velocity; unsigned events, period, playing; void* state; };

// What the page needs too (test/host/page_png.cpp stands in for the base's drawing).
enum { OP1F_DOWN = 1, OP1F_DOWN_SHIFT = 2, OP1F_UP = 3, OP1F_TURN = 4 };
enum { OP1F_SHOWN_UP = 1, OP1F_SHOWN_OFF = 2, OP1F_SHOWN_COVERED = 4 };
enum { OP1F_KEY_THREAD = 1 };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };
struct Op1fInput { unsigned bytes, what, key; int turn; unsigned mode, screen, shift, mine; const unsigned* record; unsigned thread; };
#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...);
extern "C" unsigned op1f_mask();
extern "C" void op1f_unmask(unsigned was);
extern "C" unsigned op1f_riding(const Op1fCard* card, unsigned ask);
extern "C" int op1f_param_get(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
extern "C" int op1f_param_heard(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
extern "C" int op1f_page_stand_in(const Op1fCard* card, unsigned ask, void* document);
extern "C" void op1f_paint_box(void* canvas, int x, int y, int w, int h, unsigned colour);
extern "C" void op1f_paint_line(void* canvas, int x0, int y0, int x1, int y1, int width, unsigned colour);
extern "C" int op1f_paint_text(void* canvas, int x, int y, const char* text, unsigned colour, int scale);
