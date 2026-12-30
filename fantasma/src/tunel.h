/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and contributors. Additional terms under GPL section 7: see NOTICE.md
 * The way for headsets the PS5 cannot call (Steam Frame: Android apps sit behind the container's own network). The app calls the
 * PS5 instead and leaves a few connections waiting. When the game or the resident connects to 127.0.0.1 on the PS5, as they do for
 * the USB cable, one of the waiting connections carries it to the same port of the app.
 * Messages of 8 bytes, 4 letters and a number, until the connection is put to use:
 *   app -> PS5  NXTU version   I am here
 *   PS5 -> app  NXTK 0         still there? (the app sends it back)
 *   PS5 -> app  NXTP port      carry this port from now on
 *   app -> PS5  NXTO port      ready; after this only the carried bytes */
#ifndef TUNEL_H
#define TUNEL_H
#include "prazo.h"
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define TUN_PORTA 47365
#define TUN_VERSAO 1u
#define TUN_PERGUNTA_MS 2000          /* the PS5 asks this often... */
#define TUN_CALOU_MS 7000             /* ...and either side gives up after this long without a word */
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static inline uint64_t tun_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}
static inline int tun_dizer(int fd, const char *tag, uint32_t n)
{
    uint8_t m[8];
    memcpy(m, tag, 4);
    memcpy(m + 4, &n, 4);
    return send(fd, m, 8, MSG_NOSIGNAL | MSG_DONTWAIT) == 8 ? 0 : -1;
}
/* one whole message: 1 = came, 0 = nothing within ms, -1 = the connection ended */
static inline int tun_ouvir(int fd, uint8_t m[8], int ms)
{
    struct pollfd p = {.fd = fd, .events = POLLIN};
    if (poll(&p, 1, ms) <= 0)
        return 0;
    size_t tem = 0;
    for (const uint64_t ate = tun_ms() + 2000; tem < 8;) {
        const ssize_t n = recv(fd, m + tem, 8 - tem, MSG_DONTWAIT);
        if (n > 0) { tem += (size_t)n; continue; }
        if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) || tun_ms() > ate)
            return -1;
        poll(&p, 1, 100);
    }
    return 1;
}
static inline void tun_ajustar(int fd)
{
    const int sim = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &sim, sizeof sim);
    setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &sim, sizeof sim);
}

/* Carries bytes both ways until one side ends, then closes both. Each way has its own box: a slow picture never holds the head. */
#define TUN_CAIXA (64u * 1024u)
static inline void tun_passar(int a, int b)
{
    const int fd[2] = {a, b};
    uint8_t *cx[2] = {malloc(TUN_CAIXA), malloc(TUN_CAIXA)};   /* cx[i]: read from fd[i], to be written to the other */
    size_t ini[2] = {0, 0}, tem[2] = {0, 0};
    uint64_t fim = 0;                                          /* one side ended: what is left still has a moment to go out */
    int ruim = !cx[0] || !cx[1] || prazo_sem_esperar(a, 1) != 0 || prazo_sem_esperar(b, 1) != 0;
    while (!ruim) {
        if (fim && ((!tem[0] && !tem[1]) || tun_ms() > fim))
            break;
        struct pollfd p[2];
        for (int i = 0; i < 2; i++)
            p[i] = (struct pollfd){.fd = fd[i], .events = (short)((!fim && !tem[i] ? POLLIN : 0) | (tem[!i] ? POLLOUT : 0))};
        if (poll(p, 2, 250) < 0 && errno != EINTR)
            break;
        for (int i = 0; i < 2 && !ruim; i++) {
            if (!fim && !tem[i] && (p[i].revents & (POLLIN | POLLHUP | POLLERR))) {
                const ssize_t n = recv(fd[i], cx[i], TUN_CAIXA, MSG_DONTWAIT);
                if (n > 0) { ini[i] = 0; tem[i] = (size_t)n; }
                else if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) fim = tun_ms() + 1000;
            }
            if (tem[i]) {                                      /* try at once: no wait for the next round */
                const ssize_t n = send(fd[!i], cx[i] + ini[i], tem[i], MSG_NOSIGNAL | MSG_DONTWAIT);
                if (n > 0) { ini[i] += (size_t)n; tem[i] -= (size_t)n; }
                else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) ruim = 1;
            }
        }
        if (fim && ((p[0].revents | p[1].revents) & (POLLHUP | POLLERR)) && !ruim)
            usleep(2000);                                      /* a dead side answers poll at once */
    }
    free(cx[0]);
    free(cx[1]);
    close(a);
    close(b);
}
#endif
