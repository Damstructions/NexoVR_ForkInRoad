/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and contributors. Additional terms under GPL section 7: see NOTICE.md
 * Both ends of the tunnel for headsets the PS5 cannot call (residente/tunel.c and app_quest/src/tunel.c), on one machine.
 * The app's ports are 1000 higher here, since the PS5's own 127.0.0.1 ports are the same numbers. */
#include "../app_quest/src/nexo.h"
#include "../src/tunel.h"
#include <arpa/inet.h>
#include <stdarg.h>
#include <stdio.h>
int g_pt;
modelo_t g_modelo = {.nome = "Steam Frame", .tipo = 3, .forte = 1};
static _Atomic uint32_t s_ps5, s_quest;
static _Atomic int s_origem_ruim;
static int s_erros;
static void v(const char *f, va_list a) { printf("   "); vprintf(f, a); puts(""); fflush(stdout); }
void diga(const char *f, ...) { va_list a; va_start(a, f); v(f, a); va_end(a); }
void aviso(const char *f, ...) { va_list a; va_start(a, f); v(f, a); va_end(a); }
void diario(int p, const char *f, ...) { (void)p; va_list a; va_start(a, f); v(f, a); va_end(a); }
void residente_quest_em(uint32_t ip) { atomic_store(&s_quest, ip); }
int biblioteca_ligada(void) { return 0; }
int biblio_viva(void) { return 0; }
uint32_t atu_ps5_conhecido(void) { return atomic_load(&s_ps5); }
void ps5_tunel_iniciar(void);
static void ver(int ok, const char *o) { printf("%s: %s\n", ok ? "certo" : "ERRADO", o); fflush(stdout); s_erros += !ok; }
static struct sockaddr_in em(int porta) { return (struct sockaddr_in){.sin_family = AF_INET, .sin_port = htons((uint16_t)porta), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)}; }
static void *eco(void *x)
{
    const int fd = (int)(intptr_t)x;
    static __thread uint8_t b[65536];
    for (ssize_t n; (n = recv(fd, b, sizeof b, 0)) > 0;)
        if (prazo_mandar(fd, b, (size_t)n, 5000)) break;
    close(fd);
    return NULL;
}
static void *app(void *x)      /* a port of the app: sends back what it gets */
{
    const int s = socket(AF_INET, SOCK_STREAM, 0), sim = 1;
    struct sockaddr_in a = em((int)(intptr_t)x + 1000);
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &sim, sizeof sim);
    if (bind(s, (void *)&a, sizeof a) || listen(s, 4)) exit(2);
    for (;;) {
        struct sockaddr_in de;
        socklen_t k = sizeof de;
        const int fd = accept(s, (void *)&de, &k);
        if (de.sin_addr.s_addr == htonl(INADDR_LOOPBACK) || rede_origem(de.sin_addr.s_addr) != atomic_load(&s_ps5)) s_origem_ruim = 1;
        pthread_t t;
        pthread_create(&t, NULL, eco, (void *)(intptr_t)fd);
        pthread_detach(t);
    }
    return NULL;
}
static int jogo(int porta)     /* the game, on the PS5: as it does for the cable */
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0), sim = 1;
    struct sockaddr_in a = em(porta);
    if (prazo_ligar(fd, (void *)&a, sizeof a, 1500)) { close(fd); return -1; }
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &sim, sizeof sim);
    return fd;
}
static int espera_porta(int porta, int aberta, int ms)
{
    for (const uint64_t ate = tun_ms() + (uint64_t)ms; tun_ms() < ate; usleep(50000)) {
        const int fd = jogo(porta);
        if (fd >= 0) close(fd);
        if ((fd >= 0) == aberta) return 1;
    }
    return 0;
}
#define VIDEO (150u << 20)
static uint8_t conta(size_t i) { return (uint8_t)(i * 31 + (i >> 13)); }
static void *manda_video(void *x)
{
    static uint8_t b[65536];
    for (size_t i = 0; i < VIDEO; i += sizeof b) {
        for (size_t k = 0; k < sizeof b; k++) b[k] = conta(i + k);
        if (prazo_mandar((int)(intptr_t)x, b, sizeof b, 5000)) return (void *)1;
    }
    return NULL;
}
static _Atomic int s_acabou;
static double s_pior;
static void *cabeca(void *x)   /* 80 bytes there and back while the picture goes */
{
    const int fd = (int)(intptr_t)x;
    uint8_t b[80] = "FAN1", r[80];
    while (!s_acabou) {
        const double t = agora_ms();
        if (send(fd, b, 80, MSG_NOSIGNAL) != 80 || recv(fd, r, 80, MSG_WAITALL) != 80) return (void *)1;
        const double d = agora_ms() - t;
        if (d > s_pior) s_pior = d;
        usleep(5000);
    }
    return NULL;
}
uint64_t agora_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }
int main(void)
{
    pthread_t t;
    for (int p = 47360; p < 47363; p++) pthread_create(&t, NULL, app, (void *)(intptr_t)p);
    ps5_tunel_iniciar();
    tunel_iniciar();
    usleep(400000);
    ver(jogo(47360) < 0, "no app calling: the PS5's port refuses at once, as without a cable");
    s_ps5 = htonl(INADDR_LOOPBACK);
    ver(espera_porta(47362, 1, 5000), "the app calls and the port opens");
    ver(s_quest == htonl(INADDR_LOOPBACK), "the PS5 knows where the headset is (for the sound)");
    usleep(700000);
    const int c = jogo(47360), vd = jogo(47361), b = jogo(47362);
    ver(c >= 0 && vd >= 0 && b >= 0, "head, video and library together");
    pthread_t tv, tc;
    pthread_create(&tc, NULL, cabeca, (void *)(intptr_t)c);
    const double de = agora_ms();
    pthread_create(&tv, NULL, manda_video, (void *)(intptr_t)vd);
    static uint8_t r[65536];
    size_t i = 0;
    int igual = 1;
    for (ssize_t n; i < VIDEO && (n = recv(vd, r, sizeof r, 0)) > 0; i += (size_t)n)
        for (ssize_t k = 0; k < n; k++) igual &= r[k] == conta(i + (size_t)k);
    const double ms = agora_ms() - de;
    void *rv, *rc;
    pthread_join(tv, &rv);
    s_acabou = 1;
    pthread_join(tc, &rc);
    printf("   %.0f Mbps there and back; head: worst %.1f ms\n", VIDEO * 8.0 / 1000 / ms, s_pior);
    ver(!rv && i == VIDEO && igual, "150 MB of video, every byte the same");
    ver(!rc && s_pior < 100, "the head goes on while the video goes");
    ver(!s_origem_ruim, "the app sees the PS5's address, not the cable's");
    close(vd);
    usleep(1500000);
    int volta = 0;
    for (int k = 0; k < 10; k++) {
        const int fd = jogo(47361);
        char x[4] = {0};
        volta += fd >= 0 && send(fd, "oi!", 4, MSG_NOSIGNAL) == 4 && recv(fd, x, 4, MSG_WAITALL) == 4 && !strcmp(x, "oi!");
        if (fd >= 0) close(fd);
        usleep(800000);
    }
    ver(volta == 10, "ten games one after the other");
    /* a stranger on the port says nothing useful */
    const int e = jogo(TUN_PORTA);
    send(e, "GET / HT", 8, MSG_NOSIGNAL);
    struct timeval tm = {2, 0};
    setsockopt(e, SOL_SOCKET, SO_RCVTIMEO, &tm, sizeof tm);
    char x;
    ver(recv(e, &x, 1, 0) == 0, "a stranger is sent away");
    return s_erros != 0;
}
