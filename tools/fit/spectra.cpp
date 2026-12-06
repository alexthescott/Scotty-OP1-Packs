// The engine's steady-state harmonic spectra: every first waveform, every allowed second (or none),
// every bend in steps of 1/64. Two cycles are traced (the pair alternates), 512 points each, so
// even DFT bins are the note's harmonics and odd bins the octave below.
#include <stdio.h>
#include <math.h>
#include "cz.h"
int main() {
    static int y[1024];
    for (int w1 = 0; w1 < 8; ++w1) for (int w2 = -1; w2 < 8; ++w2) {
        if (w2 >= 5 && w1 >= 5) continue;
        for (int di = 0; di <= 64; ++di) {
            unsigned d = di == 64 ? 32767u : (unsigned)di * 512u;
            cz_display_trace(w1, d, 8388608u, y, 512);
            cz_display_trace(w2 < 0 ? w1 : w2, d, 8388608u, y + 512, 512);
            printf("%d %d %d", w1, w2, di);
            for (int k = 1; k <= 40; ++k) {
                double re = 0, im = 0;
                for (int i = 0; i < 1024; ++i) { double a = 2 * M_PI * k * i / 1024.0; re += y[i] * cos(a); im -= y[i] * sin(a); }
                printf(" %.1f", sqrt(re * re + im * im));
            }
            printf("\n");
        }
    }
}
