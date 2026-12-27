/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * O log do app: vai para o logcat e guarda os ultimos 96 KB, para a pessoa gravar um arquivo e mandar para nos
 * quando algo der errado. O arquivo sai sem enderecos de rede. */
#include "comum.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CABE (96 * 1024)
static char s_anel[CABE];
static size_t s_ini, s_tem;
static pthread_mutex_t s_trava = PTHREAD_MUTEX_INITIALIZER;

void diario(int prio, const char *f, ...)
{
    char l[1200];
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    struct tm d;
    localtime_r(&t.tv_sec, &d);
    const int k = snprintf(l, 32, "%02d:%02d:%02d.%03d ", d.tm_hour, d.tm_min, d.tm_sec, (int)(t.tv_nsec / 1000000));
    va_list a;
    va_start(a, f);
    vsnprintf(l + k, sizeof l - (size_t)k - 1, f, a);
    va_end(a);
    __android_log_write(prio, "NexoVR", l + k);
    strcat(l, "\n");
    const size_t n = strlen(l);
    pthread_mutex_lock(&s_trava);
    for (size_t i = 0; i < n; i++) {
        s_anel[(s_ini + s_tem) % CABE] = l[i];
        if (s_tem < CABE) s_tem++;
        else s_ini = (s_ini + 1) % CABE;
    }
    pthread_mutex_unlock(&s_trava);
}

static int num(char c) { return c >= '0' && c <= '9'; }

int diario_gravar(const char *arquivo, const char *cabecalho)
{
    static char b[CABE + 1];
    pthread_mutex_lock(&s_trava);
    const size_t n = s_tem;
    for (size_t i = 0; i < n; i++) b[i] = s_anel[(s_ini + i) % CABE];
    pthread_mutex_unlock(&s_trava);
    b[n] = 0;
    FILE *f = fopen(arquivo, "w");
    if (!f) return -1;
    fputs(cabecalho, f);
    for (size_t i = 0; i < n;) {   /* quatro numeros com ponto no meio = um endereco: vira x.x.x.x */
        size_t j = i;
        int grupos = 0;
        while (num(b[j]) && grupos < 4) {
            size_t k = j;
            while (num(b[k]) && k - j < 3) k++;
            j = k;
            if (++grupos < 4) { if (b[j] != '.') break; j++; }
        }
        if (grupos == 4 && (i == 0 || !num(b[i - 1]))) { fputs("x.x.x.x", f); i = j; }
        else fputc(b[i++], f);
    }
    return fclose(f) == 0 ? 0 : -1;
}
