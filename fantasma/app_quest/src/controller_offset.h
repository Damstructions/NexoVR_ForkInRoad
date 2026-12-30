/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * The player's own correction of how a controller sits in the hand, put on each pose before it goes to the PS5.
 * Quaternions are x,y,z,w; forward is -z, up is +y. testes/teste_offset.c */
#pragma once
#include <math.h>
#include <string.h>

#define CO_DEGREES 45                /* the most each one goes, either way */
#define CO_CM 20
typedef struct { int tilt, turn, forward, up; } controller_offset_t;   /* degrees up, degrees inward; cm forward, cm up */

static inline void co_mul(const float a[4], const float b[4], float o[4])
{
    o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}
static inline void co_rotate(const float q[4], const float v[3], float o[3])
{
    const float t[3] = {2 * (q[1] * v[2] - q[2] * v[1]), 2 * (q[2] * v[0] - q[0] * v[2]), 2 * (q[0] * v[1] - q[1] * v[0])};
    o[0] = v[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]);
    o[1] = v[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]);
    o[2] = v[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0]);
}

/* hand: 0 left, 1 right (turning inward is mirrored). The hand itself is the pivot of the turn. The turning speed is told in
 * the room's axes, so a fixed turn does not change it; a point moved away from the hand swings with it. */
static inline void co_apply(const controller_offset_t *c, int hand, float p[3], float q[4], float lin[3], const float ang[3])
{
    if (!c->tilt && !c->turn && !c->forward && !c->up) return;
    const float half = 3.14159265f / 360.0f, a = (float)c->tilt * half, b = (float)(hand ? c->turn : -c->turn) * half;
    const float pitch[4] = {sinf(a), 0, 0, cosf(a)}, yaw[4] = {0, sinf(b), 0, cosf(b)};
    const float local[3] = {0, (float)c->up / 100.0f, (float)-c->forward / 100.0f};
    float both[4], turned[4], r[3];
    co_mul(yaw, pitch, both);
    co_mul(q, both, turned);
    memcpy(q, turned, sizeof turned);
    co_rotate(q, local, r);
    for (int i = 0; i < 3; i++) p[i] += r[i];
    lin[0] += ang[1] * r[2] - ang[2] * r[1];
    lin[1] += ang[2] * r[0] - ang[0] * r[2];
    lin[2] += ang[0] * r[1] - ang[1] * r[0];
}
