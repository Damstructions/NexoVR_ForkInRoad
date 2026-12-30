/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * The controller offset: which way each number goes, on each hand, and the speed of a moved point. */
#include "../app_quest/src/game_offsets.h"
#include <stdio.h>
static int bad;
static void see(int ok, const char *o) { printf("%s: %s\n", ok ? "ok" : "WRONG", o); bad |= !ok; }
static int near3(const float a[3], float x, float y, float z) { return fabsf(a[0] - x) < 1e-3f && fabsf(a[1] - y) < 1e-3f && fabsf(a[2] - z) < 1e-3f; }
static const float FRONT[3] = {0, 0, -1};
static void where(controller_offset_t c, int hand, const float q0[4], float p[3], float f[3])
{
    float q[4], lin[3] = {0};
    const float ang[3] = {0};
    memcpy(q, q0, sizeof q);
    memset(p, 0, 12);
    co_apply(&c, hand, p, q, lin, ang);
    co_rotate(q, FRONT, f);
}
int main(void)
{
    const float level[4] = {0, 0, 0, 1}, left90[4] = {0, 0.70710678f, 0, 0.70710678f};   /* left90 looks at -x */
    const float s = sinf(0.17453293f), k = cosf(0.17453293f);                            /* 10 degrees */
    float p[3], f[3];
    for (int h = 0; h < 2; h++) {
        where((controller_offset_t){.tilt = 10}, h, level, p, f);
        see(near3(f, 0, s, -k) && near3(p, 0, 0, 0), "tilt up points higher, the hand stays");
        where((controller_offset_t){.tilt = -10}, h, left90, p, f);
        see(near3(f, -k, -s, 0), "tilt down points lower, wherever the hand is turned to");
        where((controller_offset_t){.turn = 10}, h, level, p, f);
        see(near3(f, h ? -s : s, 0, -k), h ? "right hand turns inward, to the left" : "left hand turns inward, to the right");
        where((controller_offset_t){.forward = 5, .up = 2}, h, left90, p, f);
        see(near3(p, -0.05f, 0.02f, 0) && near3(f, -1, 0, 0), "forward and up follow the controller");
    }
    /* the speed told must be the one the moved point really has: compare with two poses 1 ms apart */
    const controller_offset_t c = {-12, 7, 10, -4};
    const float w[3] = {1.5f, -2.0f, 0.7f}, v[3] = {0.3f, 0.1f, -0.2f}, dt = 0.001f, n = sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
    const float d[4] = {w[0] / n * sinf(n * dt / 2), w[1] / n * sinf(n * dt / 2), w[2] / n * sinf(n * dt / 2), cosf(n * dt / 2)};
    float p0[3] = {0}, p1[3], q0[4], q1[4], l0[3], l1[3];
    memcpy(q0, left90, sizeof q0);
    co_mul(d, q0, q1);
    for (int i = 0; i < 3; i++) p1[i] = v[i] * dt;
    memcpy(l0, v, sizeof l0);
    memcpy(l1, v, sizeof l1);
    co_apply(&c, 1, p0, q0, l0, w);
    co_apply(&c, 1, p1, q1, l1, w);
    int same = 1;
    for (int i = 0; i < 3; i++) same &= fabsf((p1[i] - p0[i]) / dt - l0[i]) < 0.005f;
    see(same, "the speed matches the way the moved point goes");
    float q[4] = {0.1f, 0.2f, 0.3f, 0.9f}, pz[3] = {1, 2, 3}, lz[3] = {4, 5, 6};
    const float q_before[4] = {0.1f, 0.2f, 0.3f, 0.9f};
    co_apply(&(controller_offset_t){0}, 0, pz, q, lz, w);
    see(!memcmp(q, q_before, sizeof q) && pz[0] == 1 && lz[2] == 6, "all at zero changes nothing");
    const char *file = "../build/testes/offsets.txt";
    go_set("PPSA07411", (controller_offset_t){30, 0, 0, 0});
    go_set("PPSA15035", (controller_offset_t){-99, 2, 3, -99});
    go_set("", (controller_offset_t){1, 0, 0, 0});
    go_set("PPSA15035", (controller_offset_t){0});
    go_write(file);
    go_set("PPSA07411", (controller_offset_t){0});
    go_read(file);
    see(s_ngo == 3 && go_get("PPSA07411").tilt == 30, "each game keeps its own offset");
    see(go_find("PPSA15035") >= 0 && !go_get("PPSA15035").tilt && !go_get("PPSA15035").up, "back to zero is remembered too");
    see(go_find("PPSA02110") < 0 && !go_get("PPSA02110").tilt && go_get("").tilt == 1, "a game never adjusted has none");
    go_set("PPSA02110", (controller_offset_t){-99, 99, 99, -99});
    see(go_get("PPSA02110").tilt == -CO_DEGREES && go_get("PPSA02110").forward == CO_CM, "kept within the limits");
    return bad;
}
