/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * The detailed vibration of the controllers (FIX_PAD_HAPTICS). The game plays it as a sound on a port of type 6: 48000
 * samples a second, left hand and right hand in turns. An OpenXR controller takes a strength and a frequency instead, so
 * every block the game hands over becomes one of each per hand.
 * The port's number does not say its type in Resident Evil 4 (0x10000120c), so the type is taken when the port opens. The
 * context's own parameter says how many samples a block has: the console reads that many, so reading them is safe.
 * Layouts: AnyPS5's notes on the console's library. The caller holds a lock. testes/teste_pad_haptics.c */
#pragma once
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>

#define PH_VIBRATION 6u
#define PH_RATE 48000u
#define PH_BLOCK_UNKNOWN 64u         /* the context was not seen opening: as little as NexoVR has always read */
#define PH_SLICE 256u                /* a tap shorter than the block keeps its strength */
#define PH_PORTS 8
#define PH_CONTEXTS 8
#define PH_LIVE_US 100000u           /* a port that stopped playing stops shaking */
#define PH_SILENT 0.004f             /* below one step of the 255 */

typedef struct { float amp; uint32_t hz; } ph_level;                      /* 0..1; hz 0 = not known */
typedef struct { int sign; uint32_t hz; } ph_wave;                        /* what one hand's wave carries to the next block */
typedef struct {
    uint64_t port, context, seen_us;
    uint32_t channels, int16, flags;
    ph_wave wave[2];
    ph_level now[2], top[2];                                              /* top: the strongest since the last line of the log */
} ph_port;
typedef struct {
    ph_port p[PH_PORTS];
    struct { uint64_t context; uint32_t block; } c[PH_CONTEXTS];
    int n, nc, next, nextc;
} ph_state;

/* sceAudioOut2ContextCreate: the fifth word of the parameter is the samples per block. A context's number can be 0. */
static inline uint32_t ph_context(ph_state *s, uint64_t context, const uint32_t param[5])
{
    const uint32_t b = param[4] >= PH_BLOCK_UNKNOWN && param[4] <= 2048 ? param[4] : PH_BLOCK_UNKNOWN;
    int i = 0;
    while (i < s->nc && s->c[i].context != context) i++;
    if (i == s->nc) {
        if (s->nc < PH_CONTEXTS) s->nc++;
        else i = s->nextc++ % PH_CONTEXTS;
    }
    s->c[i].context = context;
    s->c[i].block = b;
    return b;
}
static inline uint32_t ph_block(const ph_state *s, uint64_t context)
{
    for (int i = 0; i < s->nc; i++)
        if (s->c[i].context == context)
            return s->c[i].block;
    return PH_BLOCK_UNKNOWN;
}
static inline ph_port *ph_find(ph_state *s, uint64_t port)
{
    for (int i = 0; i < s->n; i++)
        if (s->p[i].port == port)
            return &s->p[i];
    return NULL;
}
/* Every port that opens says what it is: the console gives a closed port's number to the next one. param: type, format,
 * rate, flags. 1 = a vibration port we can read. */
static inline int ph_open(ph_state *s, uint64_t context, uint64_t port, const uint32_t param[4])
{
    ph_port *p = ph_find(s, port);
    const uint32_t channels = param[1] >> 8 & 15, kind = param[1] & 0x7f;
    if ((param[0] & 0xffff) != PH_VIBRATION || channels < 1 || channels > 2 || kind > 1 || param[2] != PH_RATE) {
        if (p)
            *p = s->p[--s->n];
        return 0;
    }
    if (!p)
        p = s->n < PH_PORTS ? &s->p[s->n++] : &s->p[s->next++ % PH_PORTS];
    *p = (ph_port){.port = port, .context = context, .channels = channels, .int16 = kind, .flags = param[3]};
    return 1;
}

static inline float ph_sample(const void *buf, uint32_t i, int int16)
{
    if (int16)
        return (float)((const int16_t *)buf)[i] / 32768.0f;
    const float v = ((const float *)buf)[i];
    return v > -64.0f && v < 64.0f ? v : 0.0f;                            /* also what is not a number */
}
/* One hand's block. Strength: the loudest slice, as the sine that would feel the same; a level that stays still shakes nothing.
 * Frequency: from the first to the last time the wave crosses zero. A slow wave may not cross in a block: it keeps the last one. */
static inline ph_level ph_measure(ph_wave *w, const void *buf, uint32_t frames, uint32_t step, uint32_t first, int int16)
{
    float lo = 0, hi = 0, power = 0;
    uint32_t cross = 0, from = 0, to = 0;
    for (uint32_t a = 0; a < frames; a += PH_SLICE) {
        const uint32_t n = frames - a < PH_SLICE ? frames - a : PH_SLICE;
        float sum = 0;
        for (uint32_t i = a; i < a + n; i++) {
            const float v = ph_sample(buf, i * step + first, int16);
            if (!i || v < lo) lo = v;
            if (!i || v > hi) hi = v;
            sum += v * v;
            const int sign = v > PH_SILENT ? 1 : v < -PH_SILENT ? -1 : 0;
            if (sign && w->sign && sign != w->sign) {
                if (!cross++) from = i;
                to = i;
            }
            if (sign) w->sign = sign;
        }
        if (sum / (float)n > power) power = sum / (float)n;
    }
    const float peak = hi > -lo ? hi : -lo;
    float amp = _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(2.0f * power)));
    if (amp > peak) amp = peak;
    if (amp > hi - lo) amp = hi - lo;
    if (amp < PH_SILENT) {
        *w = (ph_wave){0};
        return (ph_level){0};
    }
    if (cross > 1 && to > from)
        w->hz = (cross - 1) * PH_RATE / (2 * (to - from));
    return (ph_level){amp > 1 ? 1 : amp, w->hz};
}
/* The game hands a block to a vibration port; out is what each hand feels now, the strongest of all the live ports. */
static inline void ph_play(ph_state *s, ph_port *p, const void *buf, uint64_t now_us, ph_level out[2])
{
    const uint32_t frames = ph_block(s, p->context);
    p->seen_us = now_us;
    for (int h = 0; h < 2; h++) {
        p->now[h] = p->channels == 1 && h ? p->now[0] : ph_measure(&p->wave[h], buf, frames, p->channels, (uint32_t)h, (int)p->int16);
        if (p->now[h].amp > p->top[h].amp) p->top[h] = p->now[h];
        out[h] = (ph_level){0};
        for (int i = 0; i < s->n; i++)
            if (now_us - s->p[i].seen_us < PH_LIVE_US && s->p[i].now[h].amp > out[h].amp)
                out[h] = s->p[i].now[h];
    }
}
