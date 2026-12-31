/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * The controller's speaker goes to the main sound (src/pad_speaker.h), against a console that accepts or refuses. */
#include "../src/pad_speaker.h"
#include <stdio.h>

static int s_bad, s_calls, s_refuse;     /* refuse: 0 nothing, 1 a main port with no player, 2 every main port */
static struct ps_param s_got;
static uint64_t s_open[6];
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); s_bad++; } } while (0)

static int create(uint64_t c, uint64_t b, uint64_t port, uint64_t d, uint64_t e, uint64_t f)
{
    (void)c; (void)d; (void)e; (void)f;
    s_calls++;
    memcpy(&s_got, (const void *)b, sizeof s_got);
    if (s_got.type == PS_MAIN && (s_refuse == 2 || (s_refuse == 1 && !s_got.user)))
        return (int)0x80268001;
    *(uint64_t *)port = 0x2215;
    return 0;
}
static int open1(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    const uint64_t v[6] = {a, b, c, d, e, f};
    memcpy(s_open, v, sizeof v);
    return b == 0 && s_refuse ? (int)0x80260004 : 7;
}
static int run(unsigned type, int refuse, int *moved, int *why)
{
    struct ps_param p = {.type = (uint16_t)type, .format = 0x100, .rate = 48000, .user = 0x55};
    const struct ps_param before = p;
    uint64_t port = 0;
    s_calls = 0;
    s_refuse = refuse;
    const int rc = ps_create(create, 1, (uint64_t)&p, (uint64_t)&port, 0, 0, 0, moved, why);
    OK(!memcmp(&p, &before, sizeof p));  /* the game's own copy stays as it was */
    OK(port == 0x2215);
    OK(s_got.format == 0x100 && s_got.rate == 48000);
    return rc;
}

int main(void)
{
    int moved, why;
    OK(run(3, 0, &moved, &why) == 0 && moved == 1 && s_got.type == 0 && s_got.user == 0 && s_calls == 1);
    OK(run(3, 1, &moved, &why) == 0 && moved == 1 && s_got.type == 0 && s_got.user == 0x55 && s_calls == 2);
    OK(run(3, 2, &moved, &why) == 0 && moved == -1 && why == (int)0x80268001 && s_got.type == 3 && s_calls == 3);
    static const unsigned others[] = {0, 1, 2, 4, 5, 6, 0x100, 0x102, 0x104};
    for (unsigned i = 0; i < sizeof others / sizeof others[0]; i++)
        OK(run(others[i], 0, &moved, &why) == 0 && moved == 0 && s_got.type == others[i] && s_got.user == 0x55 && s_calls == 1);

    s_refuse = 0;
    OK(ps_open(open1, 0x10, 4, 0, 256, 48000, 3, &moved, &why) == 7 && moved == 1 && s_open[0] == 0xff && s_open[1] == 0 && s_open[5] == 3);
    OK(ps_open(open1, 0x10, 3, 0, 256, 48000, 3, &moved, &why) == 7 && moved == 0 && s_open[0] == 0x10 && s_open[1] == 3);
    s_refuse = 1;
    OK(ps_open(open1, 0x10, 4, 0, 256, 48000, 3, &moved, &why) == 7 && moved == -1 && s_open[0] == 0x10 && s_open[1] == 4);

    ps_moved m = {0};
    ps_note(&m, 0x2215, 1);
    ps_note(&m, 0x2215, 1);
    ps_note(&m, 0x2216, 1);
    OK(m.n == 2 && ps_is_moved(&m, 0x2215) && !ps_is_moved(&m, 0x2214));
    ps_note(&m, 0x2215, 0);              /* closed, and the number went to another port */
    OK(m.n == 1 && !ps_is_moved(&m, 0x2215) && ps_is_moved(&m, 0x2216));

    const struct ps_attr a[3] = {{.id = 1, .size = 32}, {.id = PS_MIX_TO_MAIN, .size = 4}, {.id = 0, .size = 8}};
    struct ps_attr o[PS_ATTR_MAX];
    OK(ps_filter(a, 3, o) == 2 && o[0].id == 1 && o[1].id == 0 && o[1].size == 8);

    printf(s_bad ? "pad speaker: %d FAILED\n" : "pad speaker: ok\n", s_bad);
    return s_bad != 0;
}
