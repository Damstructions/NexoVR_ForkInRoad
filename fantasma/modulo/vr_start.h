/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Resident Evil Village (PPSA01556): the first VR picture waits for what it draws on.
 *
 * The game says "VR is on" in its renderer (+0xaf8) before its pictures and eye tables are written there. If the drawing
 * thread gets to a VR picture in between, it reads what was in that memory before and the game closes. Both places where
 * it closed (crash records of 2027-01-01) are that: eboot+0x734fddc read picture pointers never written (0x66), and
 * eboot+0x25a21a used an eye table that was filled in moments later, as the record itself shows.
 * So the drawing thread is held until they are there, at the moment it is about to take the renderer's lock for a picture: it
 * has to be before, as whoever fills them in needs the lock too. The game's code is only read, never written: a first try
 * that wrote a jump into it made the game close seconds after opening. The lock asks the system which thread it is on
 * (scePthreadSelf), and that call already comes through our table, like the others NexoVR answers. Between VR starting and
 * the first picture we look at who asks; at any other time the call goes straight on.
 * That alone is not enough (log of 2027-01-01, second run): "VR is on" can come while a picture is half drawn, and then the
 * rest of that same picture already goes the VR way. The game says it in one function, which right after opens the
 * headset's screen (sceVideoOutOpen, port 32), and that call is ours too. So from there vrs_opened() puts "VR is on" back to
 * 0, which is data, waits for the drawing thread to come to the start of a picture and stop there, and sets it again.
 * Nothing waits for ever: after VRS_MEET_US, and after two holds of VRS_LIMIT_US, the game goes on as it would without us.
 * testes/teste_vr_start.c */
#pragma once
#include <stdint.h>
#include <string.h>

#define VRS_FUNCTION 0x734fd40u              /* in the eboot */
#define VRS_BEGIN    (VRS_FUNCTION + 0x60u)  /* where it goes on after taking the lock */
#define VRS_LOCKING  0x6532d77u              /* in the lock, before it is taken: where scePthreadSelf goes back to */
#define VRS_LIMIT_US 2000000u
#define VRS_EYES_US  700000u                 /* the eye tables may be off: not worth the whole limit */
#define VRS_MEET_US  500000u                 /* for the drawing thread to come to its next picture */
#define VRS_SWITCH   0x7352a1au              /* in the eboot: "VR is on" is written */
#define VRS_OPENED   0x7352a56u              /* where sceVideoOutOpen goes back to, right after */
#define VRS_SETTLE_US 30000u                 /* what we don't know of and comes with them */

enum { VRS_ON = 0xaf8, VRS_STEP = 0xafc, VRS_SIZE = 0x1200 };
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
/* The same for the function that turns VR on: `c` holds the VRS_OPENED - VRS_SWITCH bytes from VRS_SWITCH. */
static inline int vrs_same_switch(const uint8_t *c)
{
    static const uint8_t on[] = {0x40, 0x88, 0xb7, 0xf8, 0x0a, 0, 0};                /* [rdi + 0xaf8] = sil */
    static const uint8_t keep[] = {0x48, 0x89, 0x7c, 0x24, 0x40};                    /* [rsp + 0x40] = rdi */
    return !memcmp(c, on, sizeof on) && !memcmp(c + 0x11, keep, sizeof keep) && c[VRS_OPENED - VRS_SWITCH - 5] == 0xe8;
}
#ifdef VRS_HOLD                              /* the side inside the game: needs VRS_NOW(), VRS_SLEEP(us), VRS_SAY(...) */
static const uint8_t *volatile s_vrs_done;   /* the renderer that already has everything */
static const uint8_t *volatile s_vrs_ctx;    /* the last one seen, for the crash record */
__attribute__((used, visibility("hidden"))) uint64_t vrs_back[3];   /* VRS_LOCKING, VRS_BEGIN and VRS_OPENED in this game, from the resident; 0 = not this version */
__attribute__((used, visibility("hidden"))) uint8_t vrs_armed;       /* VR started and the first picture hasn't come */
void *h_scePthreadSelf(void);

static void vrs_start(void)
{
    __atomic_store_n(&s_vrs_done, NULL, __ATOMIC_RELEASE);
    if (vrs_back[0] && !__atomic_exchange_n(&vrs_armed, 1, __ATOMIC_ACQ_REL))
        VRS_SAY("VR start: watching for the first picture");
}
static void vrs_end(void) { __atomic_store_n(&vrs_armed, 0, __ATOMIC_RELEASE); }

enum { VRS_NOBODY, VRS_ASKED, VRS_STOPPED };
static uint32_t s_vrs_gate;
static const uint8_t *volatile s_vrs_gate_ctx;
/* The drawing thread, at the start of a picture: whoever turns VR on may be waiting for it. */
static void vrs_meet(const uint8_t *ctx)
{
    uint32_t was = VRS_ASKED;
    if (ctx != s_vrs_gate_ctx || !__atomic_compare_exchange_n(&s_vrs_gate, &was, VRS_STOPPED, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return;
    const uint64_t from = VRS_NOW();
    while (__atomic_load_n(&s_vrs_gate, __ATOMIC_ACQUIRE) == VRS_STOPPED && VRS_NOW() - from < VRS_LIMIT_US)
        VRS_SLEEP(200);
}
/* The thread that turned VR on, inside sceVideoOutOpen. `frame` is that call's frame: {the frame before, where it goes back
 * to}, and then the game's own function, which keeps its renderer at +0x40. */
static void vrs_opened(const uint64_t *frame)
{
    if (!vrs_back[2])
        return;
    if (frame[1] != vrs_back[2]) {
        VRS_SAY("VR start: the headset's screen was opened from elsewhere, left alone");
        return;
    }
    uint8_t *const ctx = (uint8_t *)(uintptr_t)frame[2 + 0x40 / 8];
    if (ctx[VRS_ON] != 1 || vrs_u32(ctx + VRS_STEP) != 3) {
        VRS_SAY("VR start: the renderer is not as expected (%u, %u), left alone", ctx[VRS_ON], vrs_u32(ctx + VRS_STEP));
        return;
    }
    vrs_start();
    s_vrs_ctx = s_vrs_gate_ctx = ctx;
    __atomic_store_n(ctx + VRS_ON, 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&s_vrs_gate, VRS_ASKED, __ATOMIC_SEQ_CST);
    const uint64_t from = VRS_NOW();
    while (__atomic_load_n(&s_vrs_gate, __ATOMIC_ACQUIRE) != VRS_STOPPED && VRS_NOW() - from < VRS_MEET_US)
        VRS_SLEEP(200);
    __atomic_store_n(ctx + VRS_ON, 1, __ATOMIC_SEQ_CST);
    const int met = __atomic_exchange_n(&s_vrs_gate, VRS_NOBODY, __ATOMIC_ACQ_REL) == VRS_STOPPED;
    VRS_SAY("VR start: turned on %s, after %u ms", met ? "between two pictures" : "without the drawing thread having stopped",
            (unsigned)((VRS_NOW() - from) / 1000));
}

static void vrs_hold(const uint8_t *ctx)
{
    static unsigned given_up;
    if (__atomic_load_n(&s_vrs_done, __ATOMIC_ACQUIRE) == ctx)
        return;
    vrs_meet(ctx);
    if (!__atomic_load_n(ctx + VRS_ON, __ATOMIC_ACQUIRE))
        return;
    s_vrs_ctx = ctx;
    const uint64_t from = VRS_NOW();
    const unsigned first = vrs_missing(ctx);
    unsigned missing = first;
    uint64_t took = 0;
    while (missing && (took = VRS_NOW() - from) < (missing == VRS_NO_EYES ? VRS_EYES_US : VRS_LIMIT_US)) {
        VRS_SLEEP(500);
        vrs_meet(ctx);                       /* it got here between the game's "VR is on" and vrs_opened() */
        missing = vrs_missing(ctx);
    }
    if (first && !(missing & ~(unsigned)VRS_NO_EYES))
        VRS_SLEEP(VRS_SETTLE_US);
    VRS_SAY("VR start: the first picture waited %u ms for the game's own pictures (missing %u, then %u)", (unsigned)(took / 1000), first, missing);
    if (!(missing & ~(unsigned)VRS_NO_EYES) || __atomic_add_fetch(&given_up, 1, __ATOMIC_RELAXED) >= 2)
        __atomic_store_n(&s_vrs_done, ctx, __ATOMIC_RELEASE), vrs_end();
}

/* The lock asks which thread it is on. `bp` is the lock's frame: {the frame before, where it goes back to}, and above that the
 * frame of whoever called it. Village's function keeps the lock's address at +0x40 there. */
__attribute__((used, visibility("hidden"))) void vrs_asked(const uint64_t *bp, const uint64_t *sp)
{
    if (bp <= sp || bp - sp > 32 || ((uintptr_t)bp & 7) || bp[1] != vrs_back[1])
        return;
    vrs_hold((const uint8_t *)(uintptr_t)(bp[2 + 0x40 / 8] - 0x11a0));
}
__asm__(".text\n.hidden h_scePthreadSelf\n.globl h_scePthreadSelf\nh_scePthreadSelf:\n"
        "  cmpb $0, vrs_armed(%rip)\n  jne 2f\n"
        "1: jmp *r_scePthreadSelf(%rip)\n"
        "2: mov (%rsp), %rax\n  cmp %rax, vrs_back(%rip)\n  jne 1b\n"
        "  mov %rbp, %rdi\n  mov %rsp, %rsi\n  sub $8, %rsp\n  call vrs_asked\n  add $8, %rsp\n  jmp 1b\n");
#endif
