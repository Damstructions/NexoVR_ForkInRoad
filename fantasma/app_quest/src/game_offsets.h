/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * The controller offset of each game, by title id: one line each, "PPSA07411 30 0 0 0" (tilt turn forward up). A game that
 * was never adjusted has none. testes/teste_offset.c */
#pragma once
#include "controller_offset.h"
#include <stdio.h>

#define GO_MAX 256
static struct { char id[16]; controller_offset_t c; } s_go[GO_MAX];
static int s_ngo;

static inline int go_clamp(int v, int most) { return v < -most ? -most : v > most ? most : v; }
static inline int go_find(const char *id)
{
    if (!id[0]) id = "-";            /* the PS5 did not say which game it is */
    for (int i = 0; i < s_ngo; i++)
        if (!strcmp(s_go[i].id, id)) return i;
    return -1;
}
static inline controller_offset_t go_get(const char *id)
{
    const int i = go_find(id);
    return i < 0 ? (controller_offset_t){0} : s_go[i].c;
}
static inline void go_set(const char *id, controller_offset_t c)
{
    int i = go_find(id);
    if (i < 0) {
        if (s_ngo >= GO_MAX) return;
        i = s_ngo++;
        snprintf(s_go[i].id, sizeof s_go[i].id, "%s", id[0] ? id : "-");
    }
    s_go[i].c = (controller_offset_t){go_clamp(c.tilt, CO_DEGREES), go_clamp(c.turn, CO_DEGREES), go_clamp(c.forward, CO_CM), go_clamp(c.up, CO_CM)};
}
static inline void go_read(const char *path)
{
    s_ngo = 0;
    FILE *f = fopen(path, "r");
    if (!f) return;
    char l[96], id[16];
    controller_offset_t c;
    while (fgets(l, sizeof l, f))
        if (sscanf(l, "%15s %d %d %d %d", id, &c.tilt, &c.turn, &c.forward, &c.up) == 5) go_set(id, c);
    fclose(f);
}
static inline void go_write(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < s_ngo; i++)
        fprintf(f, "%s %d %d %d %d\n", s_go[i].id, s_go[i].c.tilt, s_go[i].c.turn, s_go[i].c.forward, s_go[i].c.up);
    fclose(f);
}
