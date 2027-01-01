/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * modulo/vr_start.h against an imitation of Village's function: the jump, the registers it must keep, and the wait. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "../src/game_fixes.h"
static uint64_t now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000; }
static int s_vr = 1;
#define VRS_HOLD
#define VRS_NOW() now_us()
#define VRS_SLEEP(us) usleep(us)
#define VRS_SAY(...) (printf(__VA_ARGS__), putchar('\n'))
#define VRS_VR() s_vr
#include "../modulo/vr_start.h"

static int s_bad;
#define OK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); s_bad++; } } while (0)

/* the first 0x80 bytes of eboot+0x734fd40, from the crash record of 2027-01-01 */
static const uint8_t k_game[0x80] = {
    0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xe4,0xe0,0x48,0x81,0xec,0xe0,0,0,0,0x48,0x8b,0x05,0x39,
    0x2f,0xd7,0x03,0x49,0x89,0xfe,0x48,0x81,0xc7,0xa0,0x11,0,0,0x49,0x89,0xf4,0x48,0x8b,0,0x48,0x89,0x84,0x24,0xc0,0,0,0,0x48,0x89,0x7c,0x24,0x40,
    0x48,0x8b,0x06,0x8b,0x4e,0x08,0x48,0x89,0x44,0x24,0x38,0x48,0x8b,0x46,0x10,0x89,0x4c,0x24,0x18,0x48,0x89,0x44,0x24,0x28,0x8b,0x46,0x18,
    0x89,0x44,0x24,0x1c,0xe8,0xb0,0x2f,0x1e,0xff,0x41,0x80,0xbe,0xf8,0x0a,0,0,0,0x0f,0x84,0xc8,0x02,0,0,0x41,0x8b,0x86,0,0x0b,0,0,
    0x49,0x8b,0x96,0x70,0x07,0,0,0x48,0x89,0xc1,0x48};

static _Alignas(16) uint8_t s_ctx[VRS_SIZE];
static void put32(size_t o, uint32_t v) { memcpy(s_ctx + o, &v, 4); }
static void put64(size_t o, uint64_t v) { memcpy(s_ctx + o, &v, 8); }
static void garbage(void)
{
    for (size_t i = 0; i < sizeof s_ctx; i++)
        s_ctx[i] = (uint8_t)(i * 37 >> 3);
    put64(0x770, 0x66);
    put32(VRS_LOCK, 0);
    s_ctx[VRS_ON] = 1;
}
static void pictures(size_t o)
{
    for (int i = 0; i < 3; i++)
        put32(o + (size_t)i * 0x88 + 0x74, 1999u << 14 | 2039u);
    put64(o + 0x198, 0x261000000);
}
static void eyes(size_t o)
{
    for (size_t i = 0; i < 6; i++) {
        put64(o + i * 0x28, 0x0004002142746100), put32(o + i * 0x28 + 8, 2000);
        put64(o + i * 0x28 + 16, 0x0004002142748100), put32(o + i * 0x28 + 24, 2040);
    }
    put64(o + 0xf0, (uint64_t)(uintptr_t)(s_ctx + o));
}
static int s_what, s_delay;
static void *fill(void *x)
{
    usleep((unsigned)s_delay);
    if (s_what & 8) s_ctx[VRS_ON] = 1, usleep(20000);
    if (s_what & 1) pictures(0x5d8);
    if (s_what & 2) pictures(0x780);
    if (s_what & 4) usleep(20000), eyes(0xf78), eyes(0x1070);
    put32(VRS_LOCK, 0);
    return x;
}
/* the imitation: the same 17 bytes, then: rax = rdi + rsi * 2; give everything back */
static uint64_t (*s_game)(const uint8_t *, uint64_t);
static uint8_t *s_code;
static uint32_t run(int what, int delay)
{
    pthread_t t;
    s_what = what, s_delay = delay;
    pthread_create(&t, NULL, fill, NULL);
    const uint64_t de = now_us();
    OK(s_game(s_ctx, 21) == (uint64_t)(uintptr_t)s_ctx + 42);
    const uint32_t ms = (uint32_t)((now_us() - de) / 1000);
    pthread_join(t, NULL);
    return ms;
}
int main(void)
{
    OK(vrs_same(k_game));
    for (size_t i = 0; i < 17; i++) {
        uint8_t c[0x80];
        memcpy(c, k_game, sizeof c), c[i] ^= 1;
        OK(!vrs_same(c));
    }
    s_code = mmap(NULL, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    OK(s_code != MAP_FAILED);
    static const uint8_t end[] = {0x48, 0x8d, 0x04, 0x77, 0x48, 0x8d, 0x65, 0xd8, 0x5b, 0x41, 0x5c, 0x41, 0x5d, 0x41, 0x5e, 0x41, 0x5f, 0x5d, 0xc3};
    memcpy(s_code, k_game, VRS_COPIED), memcpy(s_code + VRS_COPIED, end, sizeof end);
    s_game = (uint64_t (*)(const uint8_t *, uint64_t))(uintptr_t)s_code;
    garbage();
    OK(s_game(s_ctx, 21) == (uint64_t)(uintptr_t)s_ctx + 42);
    vrs_rest = (uint64_t)(uintptr_t)s_code + VRS_COPIED;
    vrs_jump(s_code, (uint64_t)(uintptr_t)vrs_entry);

    OK(vrs_missing(s_ctx) == 7);
    uint32_t ms = run(7, 50000);                      /* crash A and B: everything comes a little later */
    OK(ms >= 70 + 30 && ms < 400 && vrs_missing(s_ctx) == 0);
    garbage();
    OK(run(0, 0) < 20);                               /* only the first picture waits */
    vrs_again();
    s_ctx[VRS_ON] = 0;
    OK(run(0, 0) < 20);                               /* flat play: nothing waits */
    garbage(), s_ctx[VRS_ON] = 0, put32(VRS_LOCK, 1);
    ms = run(8 | 7, 50000);                           /* VR comes on while another thread has the renderer */
    OK(ms >= 90 + 30 && vrs_missing(s_ctx) == 0);
    vrs_again(), garbage();
    ms = run(3, 1000);                                /* no eye tables: a shorter wait */
    OK(ms >= 700 && ms < 1200);
    vrs_again(), garbage();
    ms = run(0, 0);                                   /* never comes: twice, then no more */
    OK(ms >= 2000 && ms < 2600);
    OK(run(0, 0) >= 2000 && run(0, 0) < 20);

    OK(game_fixes("PPSA01556") & FIX_VR_START);
    OK(!(game_fixes("PPSA07411") & FIX_VR_START) && !game_fixes("PPSA00000"));
    OK(game_fixes_trial(game_fixes("PPSA01556"), 1) & FIX_VR_START && !(game_fixes_trial(game_fixes("PPSA01556"), 1) & FIX_OWN_TV));
    OK(game_fixes_trial(game_fixes("PPSA07411"), 1) == game_fixes("PPSA07411"));
    printf("vr_start: %s\n", s_bad ? "FAILED" : "ok");
    return s_bad != 0;
}
