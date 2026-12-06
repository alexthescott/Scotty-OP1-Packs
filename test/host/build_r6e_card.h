// Host stand-in for open-field's module/build_r6e_card.h: only what cz.cpp uses, so the
// render can be built and characterized on a desktop compiler. The real header's
// static_asserts assume 32-bit pointers, so it cannot be used here as it is.
#pragma once
#define OP1F_NAMED(name)
struct Op1fCard { unsigned magic; };
enum { OP1F_VOICE_BEGINS = 1, OP1F_VOICE_ENDS = 2, OP1F_VOICE_FRESH = 4 };
struct Op1fVoiceBlock { unsigned bytes, slot, voice, frames, rate; int* out; const int* values;
                        unsigned step; int velocity; unsigned events, period, playing; void* state; };
