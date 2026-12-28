/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * O som do jogo: ligamos na captura do PS5 (porta 9768) como a ponte faz e
 * tocamos o PCM (float estereo 48 kHz) com o AAudio, em modo de baixo atraso.
 * Ajuste enviado: o mesmo da ponte com a fonte "modulo" (sem video da TV, com som). */
#include "comum.h"
#include "nexo.h"

#include <aaudio/AAudio.h>
#include <android/log.h>
#include <sys/system_properties.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <math.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/* -- fila de amostras: a rede escreve, o AAudio le (um de cada lado, sem trava) -- */
#define CAP (48000 * 2)          /* 1 s de quadros estereo (em floats: 2x) */
static float s_fila[CAP * 2];
static _Atomic uint32_t s_esc, s_lei;   /* em quadros estereo, contam sem parar */
#define ALVO   (48000 * 50 / 1000)   /* folga de 50 ms antes de tocar */
#define TETO   (48000 * 200 / 1000)  /* passou de 200 ms guardados: joga fora o excesso */
static int s_tocando;
static _Atomic int s_reabrir, s_faltas;

static void por_na_fila(const float *f, uint32_t quadros)
{
    uint32_t e = atomic_load(&s_esc);
    const uint32_t l = atomic_load(&s_lei);
    if (e - l + quadros > CAP) quadros = CAP - (e - l);   /* cheia: o resto fica de fora */
    for (uint32_t i = 0; i < quadros; i++, e++) {
        s_fila[2 * (e % CAP)] = f[2 * i];
        s_fila[2 * (e % CAP) + 1] = f[2 * i + 1];
    }
    atomic_store(&s_esc, e);
}

/* os sons do menu: 1 passar por cima, 2 clicar, 3 pronto (dois tons). Feitos na conta, sem arquivo. */
static _Atomic int s_pedir_bip;
void som_bip(int qual) { if (g_aj.sons) atomic_store(&s_pedir_bip, qual); }
static void bip(float *o, int32_t n)
{
    static int qual;
    static uint32_t i;
    const int p = atomic_exchange(&s_pedir_bip, 0);
    if (p && (p >= qual || i > 1500)) { qual = p; i = 0; }
    if (!qual) return;
    const uint32_t fim = qual == 1 ? 1200u : qual == 2 ? 2900u : 9600u;
    for (int32_t k = 0; k < n && i < fim; k++, i++) {
        const float t = (float)i / 48000.0f, hz = qual == 1 ? 1500.0f : qual == 2 ? 880.0f : i < 4300u ? 660.0f : 990.0f;
        const float u = qual == 3 && i >= 4300u ? t - 4300.0f / 48000.0f : t;
        const float sobe = u < 0.002f ? u / 0.002f : 1.0f, v = (qual == 1 ? 0.025f : 0.06f) * sobe * expf(-u * (qual == 1 ? 180.0f : 60.0f)) * sinf(6.2831853f * hz * u);
        o[2 * k] += v;
        o[2 * k + 1] += v;
    }
    if (i >= fim) qual = 0;
}

static aaudio_data_callback_result_t tocar(AAudioStream *st, void *u, void *dados, int32_t n)
{
    (void)st;
    (void)u;
    float *o = dados;
    const uint32_t e = atomic_load(&s_esc);
    uint32_t l = atomic_load(&s_lei);
    uint32_t tem = e - l;
    if (tem > TETO) { l = e - ALVO; tem = ALVO; }   /* atrasou demais: volta para a folga */
    if (!s_tocando && tem >= ALVO) s_tocando = 1;
    int32_t i = 0;
    const float g = ajuste_volume();
    if (s_tocando)
        for (; i < n && tem; i++, l++, tem--) {
            o[2 * i] = s_fila[2 * (l % CAP)] * g;
            o[2 * i + 1] = s_fila[2 * (l % CAP) + 1] * g;
        }
    if (i < n) {   /* acabou: silencio e espera encher a folga de novo */
        if (s_tocando) atomic_fetch_add(&s_faltas, 1);
        s_tocando = 0;
        memset(o + 2 * i, 0, (size_t)(n - i) * 2 * sizeof(float));
    }
    atomic_store(&s_lei, l);
    bip(o, n);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static void erro_audio(AAudioStream *st, void *u, aaudio_result_t e)
{
    (void)st;
    (void)u;
    LOGW("audio: saida caiu (%s)", AAudio_convertResultToText(e));
    atomic_store(&s_reabrir, 1);   /* nao pode reabrir dentro do aviso */
}

static AAudioStream *abrir_saida(void)
{
    AAudioStreamBuilder *b = NULL;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return NULL;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, 48000);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_EXCLUSIVE);   /* sem exclusivo, o AAudio cai no compartilhado */
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_MUSIC);
    AAudioStreamBuilder_setDataCallback(b, tocar, NULL);
    AAudioStreamBuilder_setErrorCallback(b, erro_audio, NULL);
    AAudioStream *st = NULL;
    const aaudio_result_t e = AAudioStreamBuilder_openStream(b, &st);
    AAudioStreamBuilder_delete(b);
    if (e != AAUDIO_OK) {
        LOGW("audio: saida nao abriu (%s)", AAudio_convertResultToText(e));
        return NULL;
    }
    AAudioStream_setBufferSizeInFrames(st, AAudioStream_getFramesPerBurst(st) * 2);
    if (AAudioStream_requestStart(st) != AAUDIO_OK) {
        AAudioStream_close(st);
        return NULL;
    }
    LOGI("audio: saida aberta, %d Hz, rajada %d, %s", AAudioStream_getSampleRate(st), AAudioStream_getFramesPerBurst(st),
         AAudioStream_getSharingMode(st) == AAUDIO_SHARING_MODE_EXCLUSIVE ? "exclusiva" : "compartilhada");
    return st;
}

/* liga com prazo; -1 = nao deu */
static int ligar(uint32_t ip)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(PORTA_SOM), .sin_addr.s_addr = ip};
    const int fl = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    int ok = connect(fd, (struct sockaddr *)&a, sizeof a) == 0;
    if (!ok && errno == EINPROGRESS) {
        struct pollfd p = {.fd = fd, .events = POLLOUT};
        int e = 0;
        socklen_t k = sizeof e;
        ok = poll(&p, 1, 2000) == 1 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &k) == 0 && e == 0;
    }
    if (!ok) {
        close(fd);
        return -1;
    }
    fcntl(fd, F_SETFL, fl);
    const int sim = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &sim, sizeof sim);
    return fd;
}

static void *rede_som(void *x)
{
    (void)x;
    AAudioStream *st = abrir_saida();
    size_t cap = 1 << 16;
    uint8_t *b = malloc(cap);
    int avisou = 0, recusas = 0;      /* sem jogo aberto o PS5 recusa o som: diz uma vez e segue tentando */
    for (;;) {
        const uint32_t ip = rede_ip_ps5();
        if (!ip) { sleep(1); continue; }
        const int fd = ligar(ip);
        if (fd < 0) {
            if (!avisou++) LOGI("audio: sem gravacao no PS5 (porta %d); tento de novo a cada 2 s", PORTA_SOM);
            sleep(2);
            continue;
        }
        avisou = 0;
        /* com a Tela do PS5 aberta, pede tambem a imagem da TV: ate 4K, 60, HEVC, 40 Mbps */
        const int com_tv = atomic_load(&g_tv_quer);
        const uint32_t h[8] = {MAGIA_GVC1, 1, com_tv ? 6u : 0u, com_tv ? 120u : 60u, com_tv ? 1u : 0u, com_tv ? 40000u : KBPS_PADRAO, 1, 0};   /* pede 4K: a captura desce sozinha ate o que a saida tem */
        send(fd, h, sizeof h, MSG_NOSIGNAL);
        if (!recusas) LOGI("audio: ligado na captura do PS5%s", com_tv ? " (com a tela da TV)" : "");
        uint64_t ultimo = agora_us(), relato = agora_us();
        size_t tem = 0;
        int pacotes = 0;
        float pico = 0;
        for (;;) {
            if (atomic_load(&g_tv_quer) != com_tv) {   /* abriu ou fechou a Tela do PS5: liga de novo com o pedido certo */
                send(fd, "S", 1, MSG_NOSIGNAL);
                break;
            }
            if (atomic_exchange(&s_reabrir, 0)) {
                if (st) AAudioStream_close(st);
                st = abrir_saida();
            }
            if (rede_no_cabo() && ip != htonl(INADDR_LOOPBACK)) {   /* o cabo entrou no meio: o som vai junto */
                send(fd, "S", 1, MSG_NOSIGNAL);
                break;
            }
            struct pollfd p = {.fd = fd, .events = POLLIN};
            const int rc = poll(&p, 1, 500);
            const uint64_t agora = agora_us();
            if (agora - ultimo > 5000000) {
                LOGI("audio: sem amostras por 5 segundos; reabrindo captura");
                send(fd, "S", 1, MSG_NOSIGNAL);
                break;
            }
            if (agora - relato > 5000000) {
                const int f = atomic_exchange(&s_faltas, 0);
                if (f) LOGI("audio: %d faltas de amostra em 5 s", f);
                relato = agora;
            }
            if (rc <= 0) continue;
            const ssize_t n = recv(fd, b + tem, cap - tem, 0);
            if (n <= 0) break;
            tem += (size_t)n;
            size_t usado = 0;
            int ruim = 0;
            while (tem - usado >= 40) {
                const uint8_t *c = b + usado;
                uint32_t magia, bytes;
                memcpy(&magia, c, 4);
                memcpy(&bytes, c + 8, 4);
                if (magia != MAGIA_GVC1 || bytes > 16u << 20) { ruim = 1; break; }
                if (tem - usado < 40u + bytes) {
                    if (40u + bytes > cap) {
                        memmove(b, b + usado, tem - usado);
                        tem -= usado;
                        usado = 0;
                        size_t novo = cap;
                        while (novo < 40u + bytes) novo *= 2;
                        uint8_t *nb = realloc(b, novo);
                        if (!nb) { ruim = 1; break; }
                        b = nb;
                        cap = novo;
                    }
                    break;
                }
                const uint8_t *m = c + 40;
                if (c[4] == 4) {   /* PCM float estereo 48 kHz */
                    if (recusas) LOGI("audio: o PS5 aceitou o som depois de %d recusas", recusas);
                    recusas = 0;
                    ultimo = agora_us();
                    float f[256];
                    for (uint32_t j = 0; j + 8 <= bytes; j += sizeof f) {
                        const uint32_t k = bytes - j < sizeof f ? (bytes - j) & ~7u : (uint32_t)sizeof f;
                        memcpy(f, m + j, k);
                        for (uint32_t q = 0; q < k / 4; q++) {
                            const float v = f[q] < 0 ? -f[q] : f[q];
                            if (v > pico) pico = v;
                        }
                        por_na_fila(f, k / 8);
                    }
                    atomic_fetch_add(&g_med.pcm, 1);
                    if (++pacotes % 250 == 0) {
                        LOGI("audio: PCM chegando, pico %.4f", (double)pico);
                        pico = 0;
                    }
                } else if (c[4] == 1 || c[4] == 3) {   /* a tela da TV */
                    uint16_t w, hh;
                    memcpy(&w, c + 6, 2);
                    memcpy(&hh, c + 12, 2);
                    tv_receber(c[4], m, bytes, c[5] & 1, w, hh);
                } else if (c[4] == 2) {
                    if (!recusas++) LOGW("audio: ERRO %.*s; sigo tentando", (int)(bytes > 300 ? 300 : bytes), (const char *)m);
                } else if (c[4] == 5) {
                    LOGI("gravacao: %.*s", (int)(bytes > 900 ? 900 : bytes), (const char *)m);
                }
                usado += 40u + bytes;
            }
            if (ruim) {
                LOGW("audio: mensagem estranha");
                break;
            }
            tem -= usado;
            if (usado && tem) memmove(b, b + usado, tem);
        }
        close(fd);
        tv_fechou();
        const int troca = atomic_load(&g_tv_quer) != com_tv;
        if (!recusas) LOGI("audio: captura fechou; tento de novo em %s", troca ? "seguida" : "2 s");
        if (!troca) sleep(2);
        if (!st || atomic_exchange(&s_reabrir, 0)) {
            if (st) AAudioStream_close(st);
            st = abrir_saida();
        }
    }
    return NULL;
}

void som_iniciar(void)
{
    /* chave de teste: adb shell setprop debug.nexovr.semsom 1 -> o app nao pede o som ao PS5 */
    char v[PROP_VALUE_MAX] = {0};
    if (__system_property_get("debug.nexovr.semsom", v) > 0 && v[0] == '1') {
        LOGI("audio: desligado pela chave de teste");
        return;
    }
    pthread_t t;
    if (pthread_create(&t, NULL, rede_som, NULL) == 0) pthread_detach(t);
}
