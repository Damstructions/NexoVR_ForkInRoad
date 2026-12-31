/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * The controller's speaker stays quiet in every game: what the game sends to it plays in the main sound, which is the one
 * the headset gets (the capture takes only the main mix). The DualSense is on the table while the player is in VR.
 * The game's port is opened as a main port of the same format, so its samples need no mixing here.
 * If the console refuses, the port opens as the game asked: sound on the controller is better than lost speech.
 * Port types and layouts: SharpProspero and AnyPS5 (both read from the console's library). testes/teste_pad_speaker.c */
#pragma once
#include <stdint.h>
#include <string.h>

#define PS_MAIN 0u
#define PS_PAD2 3u                   /* sceAudioOut2: the controller's speaker (4 is the player's own output there) */
#define PS_PAD1 4                    /* sceAudioOutOpen: the controller's speaker */
#define PS_USER_SYSTEM 0xffu         /* sceAudioOutOpen: a main port belongs to the system, not to a player */
#define PS_MIX_TO_MAIN 10u           /* attribute that only a port outside the main sound has */
#define PS_MOVED_MAX 8
#define PS_ATTR_MAX 16

struct ps_param { uint16_t type, pad; uint32_t format, rate, flags; uint64_t user; uint32_t reserved[10]; };
struct ps_attr { uint32_t id; int32_t reserved; const void *value; uint64_t size; };
_Static_assert(sizeof(struct ps_param) == 64, "port param");

/* the open ports that were moved. The caller holds a lock. */
typedef struct { uint64_t port[PS_MOVED_MAX]; int n; } ps_moved;

static inline int ps_is_moved(const ps_moved *m, uint64_t port)
{
    for (int i = 0; i < m->n; i++)
        if (m->port[i] == port)
            return 1;
    return 0;
}
/* The console gives a closed port's number to the next one: every port that opens says what it is. */
static inline void ps_note(ps_moved *m, uint64_t port, int moved)
{
    for (int i = 0; i < m->n; i++)
        if (m->port[i] == port) {
            if (!moved)
                m->port[i] = m->port[--m->n];
            return;
        }
    if (moved && m->n < PS_MOVED_MAX)
        m->port[m->n++] = port;
}
/* The attributes a main port takes. Returns how many are in out. */
static inline uint32_t ps_filter(const struct ps_attr *a, uint32_t n, struct ps_attr out[PS_ATTR_MAX])
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n && k < PS_ATTR_MAX; i++)
        if (a[i].id != PS_MIX_TO_MAIN)
            out[k++] = a[i];
    return k;
}

typedef int (*ps_create_fn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
/* *moved: 1 the sound went to the main port, 0 it was not for the controller, -1 the console refused (*why = its answer) */
static inline int ps_create(ps_create_fn real, uint64_t ctx, uint64_t param, uint64_t port, uint64_t d, uint64_t e, uint64_t f,
                            int *moved, int *why)
{
    *moved = *why = 0;
    if (param > 0x10000 && param < 0x800000000000ull && port && *(const uint16_t *)param == PS_PAD2) {
        struct ps_param p;
        memcpy(&p, (const void *)param, sizeof p);
        p.type = PS_MAIN;
        const uint64_t player = p.user;
        p.user = 0;                  /* the game's own output, not one player's */
        int rc = real(ctx, (uint64_t)&p, port, d, e, f);
        if (rc < 0 && player) {
            p.user = player;
            rc = real(ctx, (uint64_t)&p, port, d, e, f);
        }
        if (rc >= 0) {
            *moved = 1;
            return rc;
        }
        *moved = -1;
        *why = rc;
    }
    return real(ctx, param, port, d, e, f);
}
static inline int ps_open(ps_create_fn real, uint64_t user, uint64_t type, uint64_t index, uint64_t len, uint64_t rate, uint64_t format,
                          int *moved, int *why)
{
    *moved = *why = 0;
    if ((int)type == PS_PAD1) {
        const int rc = real(PS_USER_SYSTEM, PS_MAIN, 0, len, rate, format);
        if (rc >= 0) {
            *moved = 1;
            return rc;
        }
        *moved = -1;
        *why = rc;
    }
    return real(user, type, index, len, rate, format);
}
