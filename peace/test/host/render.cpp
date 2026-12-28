// One line a sound and note: a hash of 3 s of samples, and the peak. Knobs as the sound ships, LFO off.
#include "play.h"
int main() {
    static const int NOTES[3] = { 36, 60, 84 };
    for (int voice = 0; voice < 8; ++voice)
        for (int n = 0; n < 3; ++n) {
            Player p(voice);
            unsigned long long h = 14695981039346656037ull; int most = 0;
            p.begin(NOTES[n], 100, 0);
            for (int k = 0; k < 2067; ++k) {
                for (int i = 0; i < FRAMES * 2; ++i) { h ^= (unsigned)p.out[i]; h *= 1099511628211ull; }
                if (p.peak() > most) most = p.peak();
                p.block();
            }
            printf("%-6s note %d  %016llx  peak %5d\n", PEACE_PRESET_CAPS[voice], NOTES[n], h, most);
        }
    return 0;
}
