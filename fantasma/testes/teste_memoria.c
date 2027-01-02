/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * espelho.c no PC, com um sistema de mentira: o jogo que toma a memoria toda (Resident Evil), entrega a do espelho da TV
 * e depois a solta. Depois de solta ela fica proibida: encostar nela derruba o teste. */
#define FAN_MEDIR_CODIFICADOR
#include "../modulo/espelho.c"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#define X(lib, ret, nome, args) ret (*r_##nome) args;
REAIS(X)
#undef X
mod_cabecalho fan_cabecalho;
mod_conversa g_conversa;
static int falhas;
#define CHECK(c) do { if (!(c)) { falhas++; printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)
uint64_t fan_host_now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000; }
void fan_host_log(const char *f, ...) { if (!getenv("VER")) return; va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }

static size_t s_livre;
static int s_nivel = -1, s_esqueceu, s_comprimidos, s_registros, s_soltas, s_vazia;
static uint8_t *s_jogo;
static int Livre(int64_t a, int64_t b, size_t c, int64_t *o, size_t *n) { (void)a; (void)b; (void)c; *o = 0; *n = s_livre; return 0; }
static int Aloca(int64_t a, int64_t b, size_t n, size_t al, int t, int64_t *o) { (void)a; (void)b; (void)al; (void)t; if (n > s_livre) return (int)0x80020023; s_livre -= n; *o = 0; return 0; }
static int Mapa(void **v, size_t n, int p, int f, int64_t o, size_t al) { (void)p; (void)f; (void)o; (void)al; *v = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return 0; }
static int Solta(int64_t o, size_t n) { (void)o; s_livre += n; return 0; }
static int Dorme(unsigned us) { usleep(us); return 0; }
static int Envia(void *x) { (void)x; *(volatile uint32_t *)(e.mem + O_MARCAS + 4) = s_enviada + 1; return 0; }
static int Registra(int h, int c, int i, void *b, int n, void *a, int k, void *o) { (void)h; (void)c; (void)i; (void)b; (void)n; (void)a; (void)k; (void)o; s_registros++; return 0; }
static int Desregistra(int h, int c) { (void)h; (void)c; if (!s_vazia) return (int)0x80290009; s_soltas++; return 0; }
static int Troca(int h, int i, int m, int64_t a) { (void)h; (void)m; (void)a; s_vazia = i < 0; return 0; }
static void Atributo(void *a, uint64_t f, uint32_t t, uint32_t w, uint32_t h, uint64_t o, uint32_t r, uint64_t q) { (void)a; (void)f; (void)t; (void)w; (void)h; (void)o; (void)r; (void)q; }
int chip_permitido(void) { return 1; }
int chip_memoria_serve(uint64_t i, uint64_t f, int aperto) { (void)aperto; return f > i ? 0 : -1; }
void chip_cabe(int n) { s_nivel = n; }
int chip_tamanho(unsigned *w, unsigned *h) { if (s_nivel < 2) return 0; *w = STREAM4K_LARG; *h = STREAM4K_ALT; return 1; }
void cod_esquecer(void) { s_esqueceu++; }
int g_cod_pequeno;
void cod_medir(const uint8_t *p, unsigned w, unsigned h, uint64_t t)
{   /* o codificador le a imagem inteira */
    (void)t;
    static volatile uint8_t x;
    x = p[0]; x = p[(size_t)w * h * 3 / 2 - 1];
    s_comprimidos++;
}
void cab_quadro(const fan_quadro *q) { (void)q; }
void cab_centrar(void) {}
int cab_pose(uint64_t t, fan_pose *p) { (void)t; (void)p; return 0; }
int cab_controle_at(int l, uint64_t t, fan_controle *c) { (void)l; (void)t; (void)c; return 0; }
int cab_rede_iniciar_ip(uint32_t ip) { (void)ip; return 0; }
void ritmo_quadro(int64_t a) { (void)a; }
static cab_visao s_visao;
void cab_ver_visao(cab_visao *v) { *v = s_visao; }

static int dentro(const void *p, size_t n) { return (uint8_t *)p >= s_jogo && (uint8_t *)p + n <= s_jogo + OF_ESPELHO; }
static uint64_t s_f = 1;
static void quadros(int n)
{
    static uint32_t cam[0x148 / 4] = {0x10};
    const struct { const void *c; int32_t n; } pr = {cam, 1};
    for (int i = 0; i < n; i++, s_f++) {
        fan_sceHmd2ReprojectionBeginFrame(s_f);
        fan_sceHmd2ReprojectionSetParam((uint32_t)(s_f % 3), s_f, &pr, NULL);
        fan_sceVideoOutSubmitFlip(FAN_VO_HANDLE, (int)(s_f % 3), 1, (int64_t)s_f);
        esp_quadro((int)(s_f % 3), (int64_t)s_f);
    }
}
static void ligar_vr(void)
{
    static uint32_t camadas[0x130 / 4] = {0x10, 0, 0x1000, 0xc3200000};
    static struct { const uint32_t *c; uint32_t n; } d = {camadas, 1};
    static void *im[12];
    im[0] = im[4] = im[8] = &d;
    fan_sceHmd2ReprojectionEnableVrMode(0x2000f);
    fan_sceVideoOutOpen(0, 32, 0, NULL);
    fan_sceVideoOutRegisterBuffers2(FAN_VO_HANDLE, 0, 0, im, 3, NULL, 0, NULL);
    esp_registrar(0, im, 3);
}
int main(int argc, char **argv)
{
    (void)argv;
    r_sceKernelAvailableDirectMemorySize = Livre; r_sceKernelAllocateDirectMemory = Aloca; r_sceKernelMapDirectMemory = Mapa;
    r_sceKernelReleaseDirectMemory = Solta; r_sceKernelUsleep = (void *)Dorme; r_sceAgcDriverSubmitDcb = (void *)Envia;
    r_sceVideoOutRegisterBuffers2 = (void *)Registra; r_sceVideoOutUnregisterBuffers = Desregistra; r_sceVideoOutSubmitFlip = (void *)Troca;
    r_sceVideoOutSetBufferAttribute2 = (void *)Atributo; r_sceVideoOutOpen = (void *)Dorme;
    if (argc > 1) {                  /* o sistema tem folga: tudo como antes, a do jogo nao e tocada */
        s_livre = 2048ull << 20;
        CHECK(!esp_apertado(512));
        esp_abriu_tv(5); esp_ligar(); ligar_vr();
        esp_oferecer(OF_DO_ESPELHO, (void *)0x10000, OF_ESPELHO);
        quadros(30);
        CHECK(!e.do_jogo && e.img1080[0] && s_nivel == 2 && s_comprimidos > 5);
        esp_devolver_memoria(OF_DO_ESPELHO);
        CHECK(e.img1080[0] && s_soltas == 0);
        printf("%s: memoria com folga\n", falhas ? "FALHOU" : "OK");
        return falhas != 0;
    }
    s_livre = 40ull << 20;
    s_jogo = mmap(NULL, OF_ESPELHO + 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    s_jogo = (uint8_t *)(((uintptr_t)s_jogo + 0xffff) & ~0xffffull);
    CHECK(esp_apertado(512));
    esp_aguardar_oferta();
    esp_abriu_tv(5); esp_ligar(); ligar_vr();
    usleep(300000);
    CHECK(!e.img1080[0] && s_livre == 40ull << 20);                 /* espera a do jogo, sem gastar a do sistema */
    for (int vez = 0; vez < 3; vez++) {
        esp_oferecer(OF_DO_ESPELHO, s_jogo, OF_ESPELHO);
        usleep(150000);
        CHECK(e.do_jogo == 1 && s_nivel == 2 && e.mem && !dentro(e.mem, 1));
        for (int i = 0; i < NTV; i++) CHECK(dentro(e.imagem[i], OF_TV) && !((uintptr_t)e.imagem[i] & 0xffff));
        for (int i = 0; i < NSTREAM; i++) CHECK(dentro(e.imagem[NTV + i], STREAM4K_LARG * STREAM4K_ALT * 3 / 2));
        for (int i = 0; i < NTV + NSTREAM; i++)
            for (int j = 0; j < i; j++)
                CHECK((size_t)llabs((uint8_t *)e.imagem[i] - (uint8_t *)e.imagem[j]) >= OF_TV);
        const int antes = s_comprimidos;
        quadros(30);
        CHECK(s_comprimidos - antes > 5);
#ifdef FAN_READER
        usleep(100000);                                             /* our images never touch what is watched; the game's writes show */
        CHECK(s_guard[0].n && s_guard[1].n && s_guard[1].p + s_guard[1].n == (void *)(s_jogo + OF_ESPELHO));
        for (int i = 0; i < NTV + NSTREAM; i++)
            memset(e.imagem[i], 0xff, i < NTV ? OF_TV : STREAM4K_LARG * STREAM4K_ALT * 3 / 2);
        CHECK(guard_look() == 0);
        memset(s_jogo + 0x5000, 0, 2048);
        memset(s_jogo + OF_ESPELHO - 1024, 0, 1024);
        CHECK(guard_look() == 3);
#endif
        /* o jogo sai do VR no meio dos quadros e apaga a memoria no mesmo instante */
        fan_sceHmd2ReprojectionDisableVrMode();
        esp_devolver_memoria(OF_DO_ESPELHO);
        CHECK(!e.do_jogo && !e.img1080[0] && s_soltas == vez + 1 && s_esqueceu == vez + 1 && e.pronta == -1);
        mprotect(s_jogo, OF_ESPELHO, PROT_NONE);
        quadros(10);
        usleep(200000);
        mprotect(s_jogo, OF_ESPELHO, PROT_READ | PROT_WRITE);
        ligar_vr();
    }
    CHECK(s_livre == (40ull << 20) - TAM_CONTROLE);                 /* o controle e um so, para sempre */
    esp_oferecer(OF_DA_TELA, s_jogo, OF_TELA);                      /* o jogo sem espelho: a parte a mais da tela */
    usleep(150000);
    CHECK(e.do_jogo == 2 && s_nivel == 2);
    esp_devolver_memoria(OF_DO_ESPELHO);
    CHECK(e.do_jogo == 2);
    esp_devolver_memoria(OF_DA_TELA);
    CHECK(!e.do_jogo);
    printf("%s: memoria do jogo (entregar, usar, devolver)\n", falhas ? "FALHOU" : "OK");
    return falhas != 0;
}
