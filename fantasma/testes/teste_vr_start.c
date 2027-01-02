/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * modulo/vr_start.h against an imitation of Village's function and its lock: who is asking, and the wait. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "../src/game_fixes.h"
static uint64_t now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000; }
static int s_self, s_thread;
static void *self(void) { s_self++; return &s_thread; }
__attribute__((used, visibility("hidden"))) void *(*r_scePthreadSelf)(void) = self;
#define VRS_HOLD
#define VRS_NOW() now_us()
#define VRS_SLEEP(us) usleep(us)
#define VRS_SAY(...) (printf(__VA_ARGS__), putchar('\n'))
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
    if (s_what & 1) pictures(0x5d8);
    if (s_what & 2) pictures(0x780);
    if (s_what & 4) usleep(20000), eyes(0xf78), eyes(0x1070);
    return x;
}
/* the imitation, built like the game's: a function that keeps the lock's address at +0x40 of its frame and calls the lock, and
 * the lock, which asks which thread it is on. Gives back what scePthreadSelf said. */
void *game_picture(const uint8_t *ctx, uint64_t x);
void *game_other(const uint8_t *ctx, uint64_t x);
extern const char game_begin[], game_locking[];
#define PICTURE(name, label) ".globl " #name "\n" #name ":\n  push %rbp\n  mov %rsp, %rbp\n  push %r15\n  push %r14\n  and $-32, %rsp\n  sub $0xe0, %rsp\n" \
    "  mov %rdi, %r14\n  add $0x11a0, %rdi\n  mov %rdi, 0x40(%rsp)\n  call game_lock\n" #label ":\n  lea -16(%rbp), %rsp\n  pop %r14\n  pop %r15\n  pop %rbp\n  ret\n"
__asm__(".text\n" PICTURE(game_picture, game_begin) PICTURE(game_other, game_elsewhere)
        "game_lock:\n  push %rbp\n  mov %rsp, %rbp\n  push %r14\n  push %rbx\n  mov %rdi, %rbx\n  call h_scePthreadSelf\ngame_locking:\n  pop %rbx\n  pop %r14\n  pop %rbp\n  ret\n");
static uint32_t run(int what, int delay)
{
    pthread_t t;
    s_what = what, s_delay = delay;
    pthread_create(&t, NULL, fill, NULL);
    const uint64_t de = now_us();
    const int asked = s_self;
    OK(game_picture(s_ctx, 21) == &s_thread && s_self == asked + 1);
    const uint32_t ms = (uint32_t)((now_us() - de) / 1000);
    pthread_join(t, NULL);
    return ms;
}
/* the imitation of the function that turns VR on: it writes it, keeps the renderer at +0x40 of its frame and opens the screen */
extern const char game_opened[], game_opened_else[];
void game_vr_on(uint8_t *ctx);
void game_opens_else(uint8_t *ctx);
__attribute__((used, visibility("hidden"))) int screen_open(int u, int b, int i, const void *p)
{
    (void)u, (void)b, (void)i, (void)p;
    vrs_opened(__builtin_frame_address(0));
    return 7;
}
#define SWITCH(name, label) ".globl " #name "\n" #name ":\n  push %rbp\n  mov %rsp, %rbp\n  push %rbx\n  and $-32, %rsp\n  sub $0x80, %rsp\n" \
    "  movb $1, 0xaf8(%rdi)\n  movl $3, 0xafc(%rdi)\n  mov %rdi, 0x40(%rsp)\n  call screen_open\n" #label ":\n  mov -8(%rbp), %rbx\n  leave\n  ret\n"
__asm__(".text\n" SWITCH(game_vr_on, game_opened) SWITCH(game_opens_else, game_opened_else));

/* the drawing thread: picture after picture. Each has to be of one kind from its start to its end, and VR only with everything there. */
static volatile int s_stop, s_torn, s_early, s_vr_pictures, s_flat;
static void *draw(void *x)
{
    while (!s_stop) {
        game_picture(s_ctx, 21);
        const int vr = s_ctx[VRS_ON];
        s_early += vr && vrs_missing(s_ctx);
        for (int i = 0; i < 8; i++)
            usleep(1000), s_torn += s_ctx[VRS_ON] != vr;
        *(vr ? &s_vr_pictures : &s_flat) += 1;
    }
    return x;
}
static void turn_on(int after)
{
    pthread_t t;
    garbage(), s_ctx[VRS_ON] = 0;
    s_stop = s_torn = s_early = s_vr_pictures = s_flat = 0;
    vrs_start();
    pthread_create(&t, NULL, draw, NULL);
    usleep((unsigned)after);
    game_vr_on(s_ctx);
    s_what = 7, s_delay = 20000;
    fill(NULL);
    usleep(80000);
    s_stop = 1;
    pthread_join(t, NULL);
    /* seen for an instant while the game's own "on" stands before the call: the two instructions in between */
    OK(s_torn <= 1 && !s_early && s_vr_pictures > 2 && s_ctx[VRS_ON] == 1 && !vrs_armed && s_vrs_gate == VRS_NOBODY);
}
/* eboot+0x7352a1a, from the log of 2027-01-01 */
static const uint8_t k_switch[VRS_OPENED - VRS_SWITCH] = {
    0x40,0x88,0xb7,0xf8,0x0a,0,0,0xc7,0x87,0xfc,0x0a,0,0,3,0,0,0,0x48,0x89,0x7c,0x24,0x40,0x40,0x84,0xf6,0x0f,0x84,0xc4,0x11,0,0,0xbf,
    0xff,0,0,0,0xbe,0x20,0,0,0,0x48,0xbb,0x32,0,0,0,0x2e,0x0f,0,0,0x31,0xd2,0x31,0xc9,0xe8,0x5a,0x7f,0x7f,0x02};

int main(void)
{
    OK(vrs_same_switch(k_switch));
    for (size_t i = 0; i < 7; i++) {
        uint8_t c[sizeof k_switch];
        memcpy(c, k_switch, sizeof c), c[i] ^= 1;
        OK(!vrs_same_switch(c));
    }
    OK(vrs_same(k_game));
    for (size_t i = 0; i < 17; i++) {
        uint8_t c[0x80];
        memcpy(c, k_game, sizeof c), c[i] ^= 1;
        OK(!vrs_same(c));
    }
    garbage();
    vrs_start();
    OK(!vrs_armed && run(0, 0) < 20);                 /* not the version we know: never armed */
    vrs_back[0] = (uint64_t)(uintptr_t)game_locking, vrs_back[1] = (uint64_t)(uintptr_t)game_begin;
    OK(run(0, 0) < 20);                               /* before VR starts nothing is looked at */
    vrs_start();
    const uint64_t de = now_us();
    OK(vrs_armed && game_other(s_ctx, 21) == &s_thread && h_scePthreadSelf() == &s_thread && now_us() - de < 20000);   /* other callers don't wait */

    OK(vrs_missing(s_ctx) == 7);
    uint32_t ms = run(7, 50000);                      /* crash A and B: everything comes a little later */
    OK(ms >= 70 + 30 && ms < 400 && vrs_missing(s_ctx) == 0);
    garbage();
    OK(!vrs_armed && run(0, 0) < 20);                 /* only the first picture waits */
    vrs_start();
    s_ctx[VRS_ON] = 0;
    OK(run(0, 0) < 20);                               /* flat play: nothing waits */
    vrs_end();
    for (int i = 0; i < 12; i++)                      /* VR comes on at any point of a picture (the second run of 2027-01-01) */
        vrs_back[2] = (uint64_t)(uintptr_t)game_opened, turn_on(20000 + 700 * i);
    garbage(), s_ctx[VRS_ON] = 0;
    uint64_t t0 = now_us();                           /* nobody draws: a short wait, and it is on */
    game_vr_on(s_ctx);
    OK(now_us() - t0 >= VRS_MEET_US && now_us() - t0 < 2 * VRS_MEET_US && s_ctx[VRS_ON] == 1 && vrs_armed);
    vrs_end(), t0 = now_us();                         /* another caller, or another version: nothing */
    game_opens_else(s_ctx);
    OK(now_us() - t0 < 20000 && !vrs_armed && s_ctx[VRS_ON] == 1);
    vrs_start(), garbage();
    ms = run(3, 1000);                                /* no eye tables: a shorter wait */
    OK(ms >= 700 && ms < 1200);
    vrs_start(), garbage();
    ms = run(0, 0);                                   /* never comes: twice, then no more */
    OK(ms >= 2000 && ms < 2600);
    OK(run(0, 0) >= 2000 && run(0, 0) < 20);

    OK(game_fixes("PPSA01556") & FIX_VR_START);
    OK(!(game_fixes("PPSA07411") & FIX_VR_START) && !game_fixes("PPSA00000"));
    printf("vr_start: %s\n", s_bad ? "FAILED" : "ok");
    return s_bad != 0;
}
