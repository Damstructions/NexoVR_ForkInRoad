/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * When a controller is told to shake, for a game whose vibration comes in detail (FANQ, ../../src/cabeca.h): at once when the
 * strength or the frequency changes, again before a pulse that goes on runs out, and a stop as soon as the game is silent,
 * so a tap stays a tap. testes/teste_pad_haptics.c */
#pragma once
#include <stdint.h>

#define HAP_PULSE_NS 80000000        /* if the PS5 goes quiet, the hand stops by itself after this */
#define HAP_RENEW_MS 40.0
#define HAP_HZ_MIN 50.0f             /* outside this a small motor barely moves */
#define HAP_HZ_MAX 400.0f

enum { HAP_NOTHING, HAP_PLAY, HAP_STOP };
typedef struct { double since; uint8_t force, hz4; } hap_hand;            /* force 0 = still */

static inline float hap_hz(uint8_t hz4)                                   /* 0 = the controller's own choice */
{
    const float hz = 4.0f * (float)hz4;
    return !hz4 ? 0 : hz < HAP_HZ_MIN ? HAP_HZ_MIN : hz > HAP_HZ_MAX ? HAP_HZ_MAX : hz;
}
static inline int hap_step(hap_hand *h, double now_ms, uint8_t force, uint8_t hz4)
{
    if (!force) {
        const int was = h->force != 0;
        *h = (hap_hand){0};
        return was ? HAP_STOP : HAP_NOTHING;
    }
    const int df = force > h->force ? force - h->force : h->force - force;
    const float a = hap_hz(hz4), b = hap_hz(h->hz4), dz = a > b ? a - b : b - a;
    if (h->force && df < 6 && dz <= 0.1f * b && now_ms - h->since < HAP_RENEW_MS)
        return HAP_NOTHING;
    *h = (hap_hand){now_ms, force, hz4};
    return HAP_PLAY;
}
