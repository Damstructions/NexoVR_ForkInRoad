/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Resident Evil Village (PPSA01556): the first VR picture waits for what it draws on.
 *
 * The game says "VR is on" in its renderer (+0xaf8) before its pictures and eye tables are written there. If the drawing
 * thread gets to a VR picture in between, it reads what was in that memory before and the game closes. Both places where
 * it closed (crash records of 2027-01-01) are that: eboot+0x734fddc read picture pointers never written (0x66), and
 * eboot+0x25a21a used an eye table that was filled in moments later, as the record itself shows.
 * So the function that starts each picture (eboot+0x734fd40) passes through here first, and holds the drawing thread until
 * they are there. It has to be before that function takes the renderer's lock: whoever fills them in needs the lock too.
 * Nothing waits for ever: after two holds of VRS_LIMIT_US the game goes on as it would without us.
 * testes/teste_vr_start.c */
#pragma once
#include <stdint.h>
#include <string.h>

#define VRS_FUNCTION 0x734fd40u              /* in the eboot */
#define VRS_COPIED   17u                     /* whole instructions of it that our jump (14 bytes) covers; vrs_entry runs them */
#define VRS_LIMIT_US 2000000u
#define VRS_EYES_US  700000u                 /* the eye tables may be off: not worth the whole limit */
#define VRS_LOCK_US  200000u
#define VRS_SETTLE_US 30000u                 /* what we don't know of and comes with them */

enum { VRS_ON = 0xaf8, VRS_LOCK = 0x11a4, VRS_SIZE = 0x1200 };
enum { VRS_NO_PICTURES = 1, VRS_NO_SECOND = 2, VRS_NO_EYES = 4 };

static inline uint32_t vrs_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint64_t vrs_u64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }

/* Three picture targets of 0x88 bytes (+0x74: height and width, less one) and the pointer that comes after them. */
static inline int vrs_pictures(const uint8_t *p)
{
    const uint32_t size = vrs_u32(p + 0x74);
    const uint64_t to = vrs_u64(p + 0x198);
    return (size & 0x3fff) >= 255 && (size >> 14 & 0x3fff) >= 255 && vrs_u32(p + 0x88 + 0x74) == size &&
           vrs_u32(p + 0x110 + 0x74) == size && to >= 0x100000 && to < 1ull << 47 && !(to & 7);
}
/* Six pairs {address, length}, 2000 across and 2040 down, and the pointer to the ones in use. */
static inline int vrs_eyes(const uint8_t *p)
{
    for (int i = 0; i < 6; i++, p += 0x28)
        if (!vrs_u64(p) || vrs_u32(p + 8) != 2000 || !vrs_u64(p + 0x10) || vrs_u32(p + 0x18) != 2040)
            return 0;
    return vrs_u64(p) != 0;
}
static inline unsigned vrs_missing(const uint8_t *ctx)
{
    return (vrs_pictures(ctx + 0x5d8) ? 0u : VRS_NO_PICTURES) | (vrs_pictures(ctx + 0x780) ? 0u : VRS_NO_SECOND) |
           (vrs_eyes(ctx + 0xf78) && vrs_eyes(ctx + 0x1070) ? 0u : VRS_NO_EYES);
}

/* Is it the function we know? `c` holds its first 0x80 bytes. Another version of the game is left alone. */
static inline int vrs_same(const uint8_t *c)
{
    static const uint8_t start[] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xe4, 0xe0,
                                    0x48, 0x81, 0xec, 0xe0, 0, 0, 0};
    static const uint8_t lock[] = {0x49, 0x89, 0xfe, 0x48, 0x81, 0xc7, 0xa0, 0x11, 0, 0};
    static const uint8_t on[] = {0x41, 0x80, 0xbe, 0xf8, 0x0a, 0, 0, 0, 0x0f, 0x84};
    static const uint8_t pictures[] = {0x49, 0x8b, 0x96, 0x70, 0x07, 0, 0};
    return !memcmp(c, start, sizeof start) && !memcmp(c + 0x1f, lock, sizeof lock) && !memcmp(c + 0x60, on, sizeof on) &&
           !memcmp(c + 0x75, pictures, sizeof pictures);
}
static inline void vrs_jump(uint8_t o[14], uint64_t to)   /* jmp [rip+0]; address */
{
    static const uint8_t j[6] = {0xff, 0x25, 0, 0, 0, 0};
    memcpy(o, j, 6);
    memcpy(o + 6, &to, 8);
}

#ifdef VRS_HOLD                              /* the side inside the game: needs VRS_NOW(), VRS_SLEEP(us), VRS_SAY(...), VRS_VR() */
static const uint8_t *volatile s_vrs_done;   /* the renderer that already has everything */
static const uint8_t *volatile s_vrs_ctx;    /* the last one seen, for the crash record */
__attribute__((used, visibility("hidden"))) uint64_t vrs_rest;   /* the game's function after VRS_COPIED, from the resident */
void vrs_entry(void);

static void vrs_again(void) { __atomic_store_n(&s_vrs_done, NULL, __ATOMIC_RELEASE); }

__attribute__((used, visibility("hidden"))) void vrs_hold(const uint8_t *ctx)
{
    static unsigned given_up, lock_us;
    if (__atomic_load_n(&s_vrs_done, __ATOMIC_ACQUIRE) == ctx)
        return;
    s_vrs_ctx = ctx;
    const volatile uint8_t *const on = ctx + VRS_ON;
    const volatile uint32_t *const lock = (const volatile uint32_t *)(const void *)(ctx + VRS_LOCK);
    const uint64_t from = VRS_NOW();
    if (!*on) {                              /* someone in the renderer while VR starts: it may come on while we wait for the lock */
        if (!VRS_VR() || lock_us >= 5 * VRS_LOCK_US)
            return;
        while (!*on && *lock && VRS_NOW() - from < VRS_LOCK_US)
            VRS_SLEEP(200);
        __atomic_add_fetch(&lock_us, (unsigned)(VRS_NOW() - from), __ATOMIC_RELAXED);
        if (!*on)
            return;
    }
    const unsigned first = vrs_missing(ctx);
    unsigned missing = first;
    uint64_t took = 0;
    while (missing && (took = VRS_NOW() - from) < (missing == VRS_NO_EYES ? VRS_EYES_US : VRS_LIMIT_US)) {
        VRS_SLEEP(500);
        __atomic_signal_fence(__ATOMIC_SEQ_CST);
        missing = vrs_missing(ctx);
    }
    if (first && !(missing & ~(unsigned)VRS_NO_EYES))
        VRS_SLEEP(VRS_SETTLE_US);
    VRS_SAY("VR start: the first picture waited %u ms for the game's own pictures (missing %u, then %u)", (unsigned)(took / 1000), first, missing);
    if (!(missing & ~(unsigned)VRS_NO_EYES) || __atomic_add_fetch(&given_up, 1, __ATOMIC_RELAXED) >= 2)
        __atomic_store_n(&s_vrs_done, ctx, __ATOMIC_RELEASE);
}

/* In place of the first VRS_COPIED bytes of the game's function: our hold, those same instructions, and the rest of it. */
__asm__(".text\n.hidden vrs_entry\n.globl vrs_entry\nvrs_entry:\n"
        "  push %rdi\n  push %rsi\n  push %rdx\n  push %rcx\n  push %r8\n  push %r9\n  sub $8, %rsp\n"
        "  call vrs_hold\n"
        "  add $8, %rsp\n  pop %r9\n  pop %r8\n  pop %rcx\n  pop %rdx\n  pop %rsi\n  pop %rdi\n"
        "  push %rbp\n  mov %rsp, %rbp\n  push %r15\n  push %r14\n  push %r13\n  push %r12\n  push %rbx\n  and $-32, %rsp\n"
        "  jmp *vrs_rest(%rip)\n");
#endif
