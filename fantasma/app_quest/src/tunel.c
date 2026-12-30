/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and contributors. Additional terms under GPL section 7: see NOTICE.md
 * The app's end of the way for headsets the PS5 cannot call. See ../../src/tunel.h. On the Steam Frame it always runs; on the others,
 * only if the PS5 is known and has not called for a while.
 * What it carries reaches the app's own ports from 127.0.0.2, so that it is not taken for the USB cable (127.0.0.1). */
#include "nexo.h"
#include "aparelho.h"
#include "atualizar.h"
#include "../../src/tunel.h"

#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>

#define VEM_DO_TUNEL 0x7f000002u
#define PARADAS 3                    /* head, video and library can start together */
#define OUTROS_MS 20000
#ifndef TUN_PORTA_DO_APP
#define TUN_PORTA_DO_APP(p) (p)      /* the PC test puts both ends on one machine */
#endif
static _Atomic uint32_t s_ip;
static _Atomic int s_paradas, s_prontas, s_erro = -1, s_levando;

uint32_t rede_origem(uint32_t ip) { return ip == htonl(VEM_DO_TUNEL) ? atomic_load(&s_ip) : ip; }

static int ligar(uint32_t ip, int porta, uint32_t de, int prazo)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    const struct sockaddr_in eu = {.sin_family = AF_INET, .sin_addr.s_addr = de};
    const struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)porta), .sin_addr.s_addr = ip};
    if ((de && bind(fd, (const struct sockaddr *)&eu, sizeof eu) != 0) || prazo_ligar(fd, (const struct sockaddr *)&a, sizeof a, prazo) != 0) {
        const int e = errno;
        close(fd);
        errno = e;
        return -1;
    }
    tun_ajustar(fd);
    return fd;
}

/* one waiting connection, until it is put to use or ends */
static void *esperar(void *x)
{
    (void)x;
    const uint32_t ip = atomic_load(&s_ip);
    const int fd = ligar(ip, TUN_PORTA, 0, 2000);
    const int erro = fd < 0 ? errno : 0;
    if (atomic_exchange(&s_erro, erro) != erro) {   /* once per change, not every try */
        if (erro) LOGW("tunel: the PS5 did not take the call on port %d: %s (%d)", TUN_PORTA, strerror(erro), erro);
        else LOGI("tunel: the PS5 took the call");
    }
    if (fd < 0) {
        sleep(2);
        atomic_fetch_sub(&s_paradas, 1);
        return NULL;
    }
    int porta = 0, pronta = 0;
    if (tun_dizer(fd, "NXTU", TUN_VERSAO) == 0) {
        uint64_t ouvi = tun_ms();
        while (!porta && tun_ms() - ouvi < TUN_CALOU_MS && ip == atomic_load(&s_ip)) {
            uint8_t m[8];
            const int v = tun_ouvir(fd, m, 500);
            if (v < 0) break;
            if (!v) continue;
            ouvi = tun_ms();
            uint32_t n;
            memcpy(&n, m + 4, 4);
            if (!memcmp(m, "NXTK", 4)) {
                if (!pronta++) atomic_fetch_add(&s_prontas, 1);
                if (tun_dizer(fd, "NXTK", 0) != 0) break;
            } else if (!memcmp(m, "NXTP", 4) && (n == PORTA_CONTROLE || n == PORTA_VIDEO || n == PORTA_BIBLIOTECA)) porta = (int)n;
            else break;
        }
    }
    if (pronta) atomic_fetch_sub(&s_prontas, 1);
    atomic_fetch_sub(&s_paradas, 1);      /* another one takes its place while this one works */
    if (!porta) {
        close(fd);
        usleep(500000);
        return NULL;
    }
    const int aqui = ligar(htonl(INADDR_LOOPBACK), TUN_PORTA_DO_APP(porta), htonl(VEM_DO_TUNEL), 1000);
    if (aqui < 0 || tun_dizer(fd, "NXTO", (uint32_t)porta) != 0) {
        LOGW("tunel: port %d of the app did not open (%d)", porta, errno);
        if (aqui >= 0) close(aqui);
        close(fd);
        return NULL;
    }
    LOGI("tunel: port %d in use", porta);
    atomic_fetch_add(&s_levando, 1);
    const uint64_t de = tun_ms();
    tun_passar(fd, aqui);
    atomic_fetch_sub(&s_levando, 1);
    LOGI("tunel: port %d ended after %d s", porta, (int)((tun_ms() - de) / 1000));
    return NULL;
}

static void *cuidar(void *x)
{
    (void)x;
    const int frame = ap_frame(g_modelo.tipo);
    uint64_t sem = tun_ms();
    int dito = 0;
    for (;; usleep(100000)) {
        const uint64_t agora = tun_ms();
        if (!frame) {                     /* the PS5 called by itself: nothing to do here */
            if (biblio_viva() && !atomic_load(&s_levando)) sem = agora;
            if (agora - sem < OUTROS_MS) { atomic_store(&s_ip, 0); continue; }
        }
        static uint64_t olhou;
        if (!olhou || agora - olhou > 1000) {
            olhou = agora;
            const uint32_t ip = atu_ps5_conhecido();
            if (ip && !atomic_load(&s_ip)) LOGI("tunel: calling the PS5 (this app opens the connections)");
            if (ip) atomic_store(&s_ip, ip);
            else if (!dito++) LOGI("tunel: no PS5 known yet");
        }
        if (!atomic_load(&s_ip)) continue;
        while (atomic_load(&s_paradas) < PARADAS) {
            pthread_t t;
            atomic_fetch_add(&s_paradas, 1);
            if (pthread_create(&t, NULL, esperar, NULL) != 0) { atomic_fetch_sub(&s_paradas, 1); break; }
            pthread_detach(t);
        }
    }
    return NULL;
}

void tunel_estado(char *o, size_t n)
{
    snprintf(o, n, "waiting %d, carrying %d, last error %d", atomic_load(&s_prontas), atomic_load(&s_levando), atomic_load(&s_erro));
}

void tunel_iniciar(void)
{
    pthread_t t;
    if (pthread_create(&t, NULL, cuidar, NULL) == 0) pthread_detach(t);
}
