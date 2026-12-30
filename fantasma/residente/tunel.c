/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and contributors. Additional terms under GPL section 7: see NOTICE.md
 * The PS5's end of the way for headsets it cannot call. See src/tunel.h.
 * The ports in 127.0.0.1 are the cable's own (cabo.c): they are open only while an app waits here, and if the cable has them, it keeps them. */
#include "cabo.h"
#include "../src/tunel.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>

void diga(const char *f, ...) __attribute__((format(printf, 1, 2)));
void aviso(const char *f, ...) __attribute__((format(printf, 1, 2)));
void residente_quest_em(uint32_t ip);    /* main.c */
int biblioteca_ligada(void);
void tunel_iniciar(void);

#define ESPERAS 8
static const int k_portas[3] = {47360, 47361, 47362};          /* head and hands, video, library */
typedef struct { int fd, pronta; uint64_t visto, perguntou; uint32_t ip; } espera;
typedef struct { int fora, aqui, porta; } par;

static int abrir(uint32_t ip, int porta)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0), sim = 1;
    const struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)porta), .sin_addr.s_addr = ip};
    if (fd < 0)
        return -1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &sim, sizeof sim);
    if (bind(fd, (const struct sockaddr *)&a, sizeof a) != 0 || listen(fd, 8) != 0 || prazo_sem_esperar(fd, 1) != 0) {
        const int e = errno;
        close(fd);
        errno = e;
        return -1;
    }
    return fd;
}
/* only the home network */
static int de_casa(uint32_t ip)
{
    const uint32_t h = ntohl(ip);
    return h >> 24 == 10 || h >> 20 == 0xac1 || h >> 16 == 0xc0a8 || h >> 22 == (100u << 2 | 1) || h >> 16 == 0xa9fe || h >> 24 == 127;
}

static void *levar(void *x)
{
    const par p = *(par *)x;
    free(x);
    uint8_t m[8];
    int rc = tun_dizer(p.fora, "NXTP", (uint32_t)p.porta);
    const uint64_t ate = tun_ms() + 1200;
    while (rc == 0 && tun_ms() < ate) {
        const int v = tun_ouvir(p.fora, m, 200);
        if (v < 0)
            rc = -1;
        else if (v && !memcmp(m, "NXTO", 4)) {
            rc = 1;
            break;
        }                                /* an answer to an older question: skip it */
    }
    if (rc != 1) {
        diga("tunel: the headset did not take port %d", p.porta);
        close(p.fora);
        close(p.aqui);
        return NULL;
    }
    const uint64_t de = tun_ms();
    diga("tunel: port %d in use", p.porta);
    tun_passar(p.fora, p.aqui);
    diga("tunel: port %d ended after %llu s", p.porta, (unsigned long long)((tun_ms() - de) / 1000));
    return NULL;
}

static void *cuidar(void *x)
{
    (void)x;
    static espera e[ESPERAS];
    int porta = -1, aqui[3] = {-1, -1, -1}, dito = 0, dita_local = 0;
    uint64_t tinha = 0, tentou = 0;
    for (int i = 0; i < ESPERAS; i++)
        e[i].fd = -1;
    for (;;) {
        if (porta < 0 && (porta = abrir(htonl(INADDR_ANY), TUN_PORTA)) < 0) {
            if (!dito++)
                diga("tunel: port %d did not open (%d)", TUN_PORTA, errno);
            sleep(5);
            continue;
        }
        const uint64_t agora = tun_ms();
        int prontas = 0;
        for (int i = 0; i < ESPERAS; i++) {
            if (e[i].fd < 0)
                continue;
            if (agora - e[i].visto > (e[i].pronta ? TUN_CALOU_MS : 3000)) {
                close(e[i].fd);
                e[i].fd = -1;
                continue;
            }
            if (e[i].pronta && agora - e[i].perguntou >= TUN_PERGUNTA_MS) {
                e[i].perguntou = agora;
                tun_dizer(e[i].fd, "NXTK", 0);
            }
            prontas += e[i].pronta;
        }
        if (prontas) {
            if (!tinha || agora - tinha > 15000) {
                diga("tunel: the headset called");
                aviso(FALA("NexoVR: headset connected", "NexoVR: óculos conectado"));
            }
            tinha = agora;
        }
        /* The ports close a little after the last app leaves: closed, the game knows at once that nobody is there */
        const int quer = tinha && agora - tinha < 3000;
        if (quer && agora - tentou > 2000) {
            for (int i = 0; i < 3; i++)
                if (aqui[i] < 0 && (tentou = agora, aqui[i] = abrir(htonl(INADDR_LOOPBACK), k_portas[i])) < 0 && !dita_local++)
                    diga("tunel: port %d here is taken (%d): the cable has it", k_portas[i], errno);
        }
        for (int i = 0; i < 3 && !quer; i++)
            if (aqui[i] >= 0) {
                close(aqui[i]);
                aqui[i] = -1;
            }

        struct pollfd p[1 + 3 + ESPERAS];
        p[0] = (struct pollfd){.fd = porta, .events = POLLIN};
        for (int i = 0; i < 3; i++)
            p[1 + i] = (struct pollfd){.fd = aqui[i], .events = POLLIN};
        for (int i = 0; i < ESPERAS; i++)
            p[4 + i] = (struct pollfd){.fd = e[i].fd, .events = POLLIN};
        if (poll(p, 1 + 3 + ESPERAS, 250) <= 0)
            continue;
        for (int i = 0; i < ESPERAS; i++) {
            uint8_t m[8];
            if (e[i].fd < 0 || !p[4 + i].revents)
                continue;
            const int v = tun_ouvir(e[i].fd, m, 0);
            if (v < 0 || (v && !e[i].pronta && memcmp(m, "NXTU", 4) != 0)) {
                close(e[i].fd);
                e[i].fd = -1;
            } else if (v) {
                if (!e[i].pronta && !biblioteca_ligada())
                    residente_quest_em(e[i].ip);   /* the sound (captura/) only answers the headset written down */
                e[i].pronta = 1;
                e[i].visto = tun_ms();
            }
        }
        if (p[0].revents & (POLLERR | POLLNVAL)) {
            close(porta);
            porta = -1;
            continue;
        }
        if (p[0].revents & POLLIN) {
            struct sockaddr_in de;
            socklen_t k = sizeof de;
            const int fd = accept(porta, (struct sockaddr *)&de, &k);
            int vaga = 0;
            for (int i = 0; i < ESPERAS; i++) {    /* a free place, or the quietest one's */
                if (e[i].fd < 0) { vaga = i; break; }
                if (e[i].visto < e[vaga].visto) vaga = i;
            }
            if (fd >= 0 && !de_casa(de.sin_addr.s_addr))
                close(fd);
            else if (fd >= 0) {
                if (e[vaga].fd >= 0)
                    close(e[vaga].fd);
                tun_ajustar(fd);
                /* PS5 sockets start with a 32 KB queue, less than one 4K frame (codificar.c); and Wi-Fi's video queue */
                const int cabem = 256 * 1024, fila = 5 << 5;
                setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &cabem, sizeof cabem);
                setsockopt(fd, IPPROTO_IP, IP_TOS, &fila, sizeof fila);
                e[vaga] = (espera){.fd = fd, .visto = tun_ms(), .ip = de.sin_addr.s_addr};
            }
        }
        for (int i = 0; i < 3; i++) {
            if (aqui[i] < 0 || !(p[1 + i].revents & POLLIN))
                continue;
            const int fd = accept(aqui[i], NULL, NULL);
            if (fd < 0)
                continue;
            tun_ajustar(fd);
            int boa = -1;
            for (int j = 0; j < ESPERAS; j++)
                if (e[j].fd >= 0 && e[j].pronta && (boa < 0 || e[j].visto > e[boa].visto))
                    boa = j;
            par *q = boa >= 0 ? malloc(sizeof *q) : NULL;
            pthread_t t;
            if (!q) {
                close(fd);
                continue;
            }
            *q = (par){e[boa].fd, fd, k_portas[i]};
            e[boa].fd = -1;
            if (pthread_create(&t, NULL, levar, q) == 0)
                pthread_detach(t);
            else {
                close(q->fora);
                close(fd);
                free(q);
            }
        }
    }
    return NULL;
}

void tunel_iniciar(void)
{
    pthread_t t;
    if (pthread_create(&t, NULL, cuidar, NULL) == 0)
        pthread_detach(t);
    else
        diga("tunel: did not start");
}
