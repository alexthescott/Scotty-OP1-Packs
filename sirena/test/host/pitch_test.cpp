// step_cents against double arithmetic: worst error in cents over the range, for a high and a very low note.
#include <stdio.h>
#include <math.h>
#include "build_r6e_card.h"
#include "sirena.h"
#define static_test
extern "C" const Op1fCard op1f_card_sirena = { 0 };
#include "../../sirena.cpp"
int main() {
    double worst = 0;
    unsigned steps[4] = { 2600000u, 21426141u, 101000000u, 330000u };
    for (int s = 0; s < 4; ++s)
        for (int c = -400; c <= 399; ++c) {
            double want = steps[s] * pow(2.0, c / 1200.0);
            double got = step_cents(steps[s], c);
            double err = 1200.0 * log2(got / want);
            if (fabs(err) > worst) worst = fabs(err);
        }
    printf("step_cents worst error %.4f cent\n", worst);
    return worst < 0.05 ? 0 : 1;
}
