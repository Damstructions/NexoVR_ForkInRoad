/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * O log do app: vai para o logcat e guarda os ultimos 96 KB, para a pessoa gravar um arquivo e mandar para nos
 * quando algo der errado. O arquivo sai sem enderecos de rede. */
#include "comum.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CABE (96 * 1024)
static char s_anel[CABE];
static size_t s_ini, s_tem;
static pthread_mutex_t s_trava = PTHREAD_MUTEX_INITIALIZER;

/* The live file: each line goes out at once, so that a crash loses nothing. Without network addresses, like the report. */
#define VIVO_CABE (4u << 20)
static FILE *s_vivo;
static size_t s_vivo_n;
static char s_pasta[400];
static void sem_enderecos(FILE *f, const char *b, size_t n);
static void vivo_abrir(void)
{
    char a[480], b[480];
    snprintf(a, sizeof a, "%s/NexoVR-log.txt", s_pasta);
    snprintf(b, sizeof b, "%s/NexoVR-log-previous.txt", s_pasta);
    rename(a, b);
    s_vivo = fopen(a, "w");
    s_vivo_n = 0;
    if (s_vivo) fputs("NexoVR " APP_VERSAO " log\n", s_vivo);
}
static void vivo_linha(const char *l, size_t n)   /* com a trava */
{
    if (!s_vivo) return;
    if ((s_vivo_n += n) > VIVO_CABE) {
        fclose(s_vivo);
        vivo_abrir();
        if (!s_vivo) return;
    }
    sem_enderecos(s_vivo, l, n);
    fflush(s_vivo);
}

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
    vivo_linha(l, n);
    for (size_t i = 0; i < n; i++) {
        s_anel[(s_ini + s_tem) % CABE] = l[i];
        if (s_tem < CABE) s_tem++;
        else s_ini = (s_ini + 1) % CABE;
    }
    pthread_mutex_unlock(&s_trava);
}

static int num(char c) { return c >= '0' && c <= '9'; }

/* b tem de acabar em zero */
static void sem_enderecos(FILE *f, const char *b, size_t n)
{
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
}

void diario_arquivo(const char *pasta)
{
    if (!pasta) { LOGW("log: no folder for the file"); return; }
    static char b[CABE + 1];
    pthread_mutex_lock(&s_trava);
    snprintf(s_pasta, sizeof s_pasta, "%s", pasta);
    vivo_abrir();
    for (size_t i = 0; i < s_tem; i++) b[i] = s_anel[(s_ini + i) % CABE];   /* o que ja se disse antes de ter a pasta */
    b[s_tem] = 0;
    vivo_linha(b, s_tem);
    const int ok = s_vivo != NULL;
    pthread_mutex_unlock(&s_trava);
    if (ok) LOGI("log: writing %s/NexoVR-log.txt", pasta);
    else LOGW("log: could not write in %s", pasta);
}
void diario_ps5(const uint8_t *d, uint32_t n)
{
    char a[480], *b = s_pasta[0] && n ? malloc((size_t)n + 1) : NULL;
    if (!b) return;
    memcpy(b, d, n);
    b[n] = 0;
    snprintf(a, sizeof a, "%s/NexoVR-log-PS5.txt", s_pasta);
    FILE *f = fopen(a, "w");
    if (f) {
        sem_enderecos(f, b, n);
        fclose(f);
    }
    free(b);
}

static char s_arquivo[480];
static _Atomic int s_falta;   /* o registro do PS5 ainda nao entrou no arquivo */
int diario_inteiro(void) { return !s_falta; }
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
    sem_enderecos(f, b, n);
    snprintf(s_arquivo, sizeof s_arquivo, "%s", arquivo);
    s_falta = 1;
    return fclose(f) == 0 ? 0 : -1;
}

void diario_anexar(const uint8_t *d, uint32_t n)
{
    if (!s_arquivo[0] || !n) return;
    char *b = malloc((size_t)n + 1);
    if (!b) return;
    memcpy(b, d, n);
    b[n] = 0;
    FILE *f = fopen(s_arquivo, "a");
    if (f) {
        sem_enderecos(f, b, n);
        fclose(f);
    }
    s_arquivo[0] = 0;   /* uma vez por relatorio */
    s_falta = 0;
    free(b);
}
