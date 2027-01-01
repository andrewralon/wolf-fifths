/* SPDX-License-Identifier: MPL-2.0 */
/* The sounds: each in tune, about as loud as the others, still audible after a second, and silent once let go. */
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "fastmath.h"
#define PLAT_POOL
#define APP_BLOCK 256u
#include "../src/synth/synth.c"
#define SEC 172u                                     /* blocks */
#define FULL (4096.0 / 4096.0 * 8000000.0)
static double out[SEC * 4u * APP_BLOCK];
static int fails;
static void run(uint32_t blocks, double *to)
{
    int32_t lr[2 * APP_BLOCK];
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        synth_events();
        synth_render(lr, APP_BLOCK, 4096);
        for (i = 0; i < APP_BLOCK && to; i++)
            *to++ = lr[2 * i] / FULL;
    }
}
static double rms(const double *x, uint32_t n) { double s = 0; uint32_t i; for (i = 0; i < n; i++) s += x[i] * x[i]; return sqrt(s / n); }
static double at(const double *x, uint32_t n, double f)   /* the level of one frequency (a Hann window) */
{
    double a = 0, b = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double w = 1 - cos(2 * M_PI * i / n), p = 2 * M_PI * f * i / 44100;
        a += x[i] * w * cos(p), b += x[i] * w * sin(p);
    }
    return 2 * sqrt(a * a + b * b) / n;
}
static void need(int ok, const char *what) { if (!ok) fails++, printf("    FAIL %s\n", what); }
int main(void)
{
    static const int N[] = {41, 53, 60, 69, 79, 91};
    uint32_t s, k, i;
    synth_init();
    for (s = 0; s < NSOUND; s++) {
        printf("%-12s", SOUND_NAME[s]);
        synth_sound = (uint8_t)s;
        for (k = 0; k < sizeof N / sizeof N[0]; k++) {
            double f = 440 * pow(2, (N[k] - 69) / 12.0), best = 0, cents = 0, c, r, tail, peak = 0;
            run(SEC, 0);
            synth_on(N[k], 100);
            run(SEC * 2, out);
            r = rms(out, SEC * APP_BLOCK);
            tail = rms(out + SEC * APP_BLOCK, SEC / 4 * APP_BLOCK);
            for (i = 0; i < SEC * APP_BLOCK; i++) peak = fabs(out[i]) > peak ? fabs(out[i]) : peak;
            for (c = -30; c <= 30; c += 2) {
                double v = at(out, SEC * APP_BLOCK, f * pow(2, c / 1200));
                if (v > best) best = v, cents = c;
            }
            synth_off(N[k]);
            run(SEC * 2, out);
            printf(" %d: %.3f/%.3f pk %.2f %+.0fc", N[k], r, tail, peak, cents);
            need(fabs(cents) <= 6, "in tune");
            need(r > 0.035 && r < 0.16, "level");
            need(rms(out + SEC * APP_BLOCK, SEC * APP_BLOCK) < 1e-4, "silent after");
        }
        for (k = 0; k < 7; k++) synth_on(48 + (int)k * 4, 127);
        run(SEC, out);
        for (i = 0, k = 0; i < SEC * APP_BLOCK; i++) k += fabs(out[i]) > 0.98;
        printf(" | 7 notes rms %.2f, flat %.2f%%\n", rms(out, SEC * APP_BLOCK), 100.0 * k / (SEC * APP_BLOCK));
        synth_queue(0xFFFF);
        run(SEC * 3, 0);
    }
    {   /* the banjo, a struck string: low notes ring far longer and have more overtones; a hard stroke is brighter, not
         * only louder; it falls fast and then slowly. And nothing is left when it ends */
        static const int P[] = {36, 60, 84};
        double left[3], rich[3], soft = 0, hard = 0, drop1 = 0, drop2 = 0;
        synth_sound = S_BANJO;
        for (k = 0; k < 3; k++) {
            double f = 440 * pow(2, (P[k] - 69) / 12.0), up = 0;
            synth_on(P[k], 100);
            run(SEC * 3, out);
            left[k] = rms(out + 2 * SEC * APP_BLOCK, SEC / 2 * APP_BLOCK) / rms(out, SEC / 4 * APP_BLOCK);
            for (i = 4; i <= 10; i++) up += at(out, SEC / 4 * APP_BLOCK, f * i);
            rich[k] = up / at(out, SEC / 4 * APP_BLOCK, f);
            if (k == 1) drop1 = rms(out + SEC / 2 * APP_BLOCK, SEC / 8 * APP_BLOCK) / rms(out, SEC / 8 * APP_BLOCK),
                        drop2 = rms(out + SEC * APP_BLOCK, SEC / 8 * APP_BLOCK) / rms(out + SEC / 2 * APP_BLOCK, SEC / 8 * APP_BLOCK);
            synth_off(P[k]);
            run(SEC * 3, 0);
        }
        for (k = 0; k < 2; k++) {
            double r;
            synth_on(60, k ? 127 : 30);
            run(SEC, out);
            r = at(out, SEC / 8 * APP_BLOCK, 261.63 * 5) / at(out, SEC / 8 * APP_BLOCK, 261.63);
            if (k) hard = r; else soft = r;
            synth_off(60);
            run(SEC * 3, 0);
        }
        printf("banjo: after 2 s %.2f %.2f %.2f; overtones %.2f %.2f %.2f; soft %.3f hard %.3f; first half second x%.2f, next x%.2f\n",
               left[0], left[1], left[2], rich[0], rich[1], rich[2], soft, hard, drop1, drop2);
        need(left[0] > 1.3 * left[1] && left[1] > 1.5 * left[2], "low notes ring longer");
        need(rich[0] > 1.3 * rich[1] && rich[1] > rich[2], "low notes are richer");
        need(hard > 2 * soft, "a hard stroke is brighter");
        need(drop2 > drop1, "a fast fall, then a slow one");
        for (i = 0, k = 0; i < NVOICE; i++) k += voice[i].note >= 0;
        need(!k, "no voice is left over");
    }
    {   /* the order shown has every sound once, and stepping through it comes round */
        uint32_t all = 0, now = SOUND_ORDER[0];
        for (i = 0; i < NSOUND; i++) all |= 1u << now, now = sound_next(now, 1);
        need(all == (1u << NSOUND) - 1u && now == SOUND_ORDER[0] && sound_next(now, -1) == SOUND_ORDER[NSOUND - 1], "the order");
        need(SOUND_ORDER[0] == S_PIANO && S_PIANO == 7 && S_CLARINET == 10 && S_EPIANO == 0 && S_BANJO == 11 && SOUND_ORDER[NSOUND - 1] == S_BANJO, "the piano first, the banjo last; numbers as saved");
    }
    printf("sounds: %d failures\n", fails);
    return fails != 0;
}
