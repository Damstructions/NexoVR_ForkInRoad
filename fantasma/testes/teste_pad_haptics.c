/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * The vibration a game plays as a sound, from the block to what each hand is told (src/pad_haptics.h, app_quest/src/haptics.h).
 * Ports, formats and contexts as in Resident Evil 4's log. Blocks are exactly as long as the console's: the sanitizer sees a read past. */
#include "../src/pad_haptics.h"
#include "../src/pad_speaker.h"
#include "../app_quest/src/haptics.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int s_bad;
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); s_bad++; } } while (0)
#define NEAR(a, b, e) (fabs((double)(a) - (double)(b)) <= (e))
#define N 1024

static float *s_b;
static double s_phase;
static void sine(int hand, double amp, double hz, int from, int to)
{
    for (int i = 0; i < N; i++, s_phase += 2 * M_PI * hz / 48000)
        s_b[2 * i + hand] = i >= from && i < to ? (float)(amp * sin(s_phase)) : 0;
}

int main(void)
{
    ph_state s = {0};
    ph_level o[2];
    s_b = calloc(2 * N, sizeof *s_b);
    const uint32_t ctx[5] = {8, 0, 0, 4, N}, other[5] = {8, 0, 0, 4, 512}, odd[5] = {8, 0, 0, 4, 1u << 20};
    const uint32_t pads[4] = {6, 0x200, 48000, 0}, sense[4] = {6, 0x200, 48000, 0x100}, sound[4] = {0, 0x880, 48000, 0}, speaker[4] = {3, 0x100, 48000, 0};
    OK(ph_context(&s, 0, other) == 512 && ph_context(&s, 0x10001, ctx) == N && ph_block(&s, 0x10001) == N && ph_block(&s, 0) == 512);
    OK(ph_context(&s, 0x30003, odd) == PH_BLOCK_UNKNOWN && ph_block(&s, 0x999) == PH_BLOCK_UNKNOWN);
    OK(ph_open(&s, 0x10001, 0x10000120b, pads) && ph_open(&s, 0x10001, 0x10000120c, sense));
    OK(!ph_open(&s, 0x20002, 0x200002214, sound) && !ph_open(&s, 0x20002, 0x200002215, speaker) && s.n == 2);
    ph_port *const idle = ph_find(&s, 0x10000120b), *const p = ph_find(&s, 0x10000120c);
    OK(idle && p && !ph_find(&s, 0x200002215));

    float *zero = calloc(2 * N, sizeof *zero);
    uint64_t t = 1000000;
    for (int hz = 40; hz <= 640; hz *= 2)                 /* the right hand only; the other port, always silent, does not undo it */
        for (int k = 0; k < 8; k++, t += 21333) {
            sine(1, 0.296, hz, 0, N);
            ph_play(&s, p, s_b, t, o);
            ph_play(&s, idle, zero, t, o);
            OK(o[0].amp == 0 && (k < 2 || (NEAR(o[1].amp, 0.296, 0.03) && NEAR(o[1].hz, hz, 1 + hz * 0.04))));
        }
    sine(1, 0, 0, 0, 0);
    sine(0, 0.8, 200, 500, 740);                          /* a 5 ms tap deep in the block, past what used to be read */
    ph_play(&s, p, s_b, t, o);
    OK(o[0].amp > 0.5f && o[0].amp <= 0.8f && o[1].amp == 0);
    sine(0, 4.0, 160, 0, N);                              /* the game goes over the top: full strength, not more */
    ph_play(&s, p, s_b, t, o);
    OK(o[0].amp == 1.0f);
    for (int i = 0; i < 2 * N; i++) s_b[i] = 0.7f;        /* a level that stays still is no vibration */
    ph_play(&s, p, s_b, t, o);
    OK(o[0].amp == 0 && o[1].amp == 0);
    for (int i = 0; i < 2 * N; i++) s_b[i] = i & 2 ? NAN : INFINITY;
    ph_play(&s, p, s_b, t, o);
    OK(o[0].amp == 0 && o[1].amp == 0);
    sine(0, 0.5, 160, 0, N);
    sine(1, 0.5, 160, 0, N);
    ph_play(&s, p, s_b, t, o);
    ph_play(&s, idle, zero, t + PH_LIVE_US, o);           /* a port the game stopped feeding is forgotten */
    OK(o[0].amp == 0 && o[1].amp == 0);

    int16_t *w = malloc(N * sizeof *w);                   /* one channel of whole numbers: both hands */
    const uint32_t mono[4] = {6, 0x101, 48000, 0};
    for (int i = 0; i < N; i++) w[i] = (int16_t)(16384 * sin(2 * M_PI * 160 * i / 48000));
    OK(ph_open(&s, 0x10001, 0x77, mono));
    ph_play(&s, ph_find(&s, 0x77), w, t + 1000000, o);
    OK(NEAR(o[0].amp, 0.5, 0.02) && NEAR(o[0].hz, 160, 8) && o[1].amp == o[0].amp);
    OK(!ph_open(&s, 0x20002, 0x77, speaker) && !ph_find(&s, 0x77) && s.n == 2);    /* the number now belongs to another kind of port */
    for (uint64_t i = 0; i < 20; i++) OK(ph_open(&s, 0x10001, 0x500 + i, sense) && s.n <= PH_PORTS);

    /* with the controller's speaker in the headset (pad_speaker.h), the vibration ports open as the game asked */
    OK(PH_VIBRATION != PS_PAD2 && PH_VIBRATION != PS_MAIN);

    hap_hand h = {0};
    OK(hap_step(&h, 0, 0, 0) == HAP_NOTHING && hap_step(&h, 10, 75, 40) == HAP_PLAY);
    OK(hap_step(&h, 24, 77, 41) == HAP_NOTHING && hap_step(&h, 38, 200, 41) == HAP_PLAY && hap_step(&h, 50, 200, 60) == HAP_PLAY);
    OK(hap_step(&h, 91, 200, 60) == HAP_PLAY && hap_step(&h, 100, 0, 0) == HAP_STOP && hap_step(&h, 110, 0, 0) == HAP_NOTHING);
    OK(hap_hz(0) == 0 && hap_hz(1) == HAP_HZ_MIN && hap_hz(40) == 160 && hap_hz(255) == HAP_HZ_MAX);
    free(w); free(zero); free(s_b);
    printf(s_bad ? "%d FAILED\n" : "pad haptics: all right\n", s_bad);
    return s_bad != 0;
}
