/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * O registro do PS5 que vai junto no "Relatar um problema" do app: o comeco e o fim de cada arquivo. */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const char *arquivo; uint32_t comeco, fim; } rel_parte;
static const rel_parte k_rel[] = {
    {"residente.log", 48u << 10, 160u << 10}, {"residente_anterior.log", 32u << 10, 96u << 10},
    {"captura.log", 8u << 10, 24u << 10},     {"vr1/agent.log", 8u << 10, 24u << 10},
};
#define REL_N (sizeof k_rel / sizeof k_rel[0])

/* Tudo num pedaco so de memoria (quem chama solta). NULL = sem memoria. */
static char *rel_juntar(const char *pasta, uint32_t *quanto)
{
    size_t cabe = 1;
    for (size_t i = 0; i < REL_N; i++) cabe += k_rel[i].comeco + k_rel[i].fim + 160;
    char *b = malloc(cabe);
    if (!b) return NULL;
    size_t n = 0;
    for (size_t i = 0; i < REL_N; i++) {
        char c[256];
        snprintf(c, sizeof c, "%s/%s", pasta, k_rel[i].arquivo);
        FILE *f = fopen(c, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        const long t = ftell(f);
        rewind(f);
        n += (size_t)snprintf(b + n, 80, "\n===== PS5 %s (%ld bytes) =====\n", k_rel[i].arquivo, t);
        const long inteiro = (long)(k_rel[i].comeco + k_rel[i].fim);
        if (t > 0 && t <= inteiro)
            n += fread(b + n, 1, (size_t)t, f);
        else if (t > 0) {
            n += fread(b + n, 1, k_rel[i].comeco, f);
            n += (size_t)snprintf(b + n, 40, "\n[...]\n");
            if (fseek(f, t - (long)k_rel[i].fim, SEEK_SET) == 0)   /* o arquivo pode crescer enquanto lemos: so ate o limite */
                n += fread(b + n, 1, k_rel[i].fim, f);
        }
        fclose(f);
    }
    *quanto = (uint32_t)n;
    return b;
}
