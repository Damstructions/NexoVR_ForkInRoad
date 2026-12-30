/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * O que muda de um Quest para outro: so contas, para poder conferir no PC (testes/teste_aparelho.c).
 *
 * Quest 1 ("Quest", Snapdragon 835, 1440x1600 por olho, 72 Hz): o ponto de partida vem de conta: o
 * Quest 2 segura 2304x2534, e a GPU do Quest 1 tem menos da metade da forca; 1728x1901 a 72 Hz sao ~40% dos pontos por
 * segundo de 2304x2534 a 90. Dali o app desce ou sobe sozinho pela medida, como nos outros.
 *
 * Steam Frame (Snapdragon 8 Gen 3, 2160x2160 per eye): Android apps run inside Lepton, Valve's container, and OpenXR is SteamVR's.
 * GLES goes through Zink there, so it starts at the Quest 2's size and climbs by measurement; the largest is only by hand.
 * AP_FRAME_SW is the same headset with no hardware video decoder offered to Android apps. */
#ifndef APARELHO_H
#define APARELHO_H
#include <string.h>
enum { AP_FRACO = 1, AP_COMUM = 0, AP_FORTE = 2, AP_FRAME = 3, AP_FRAME_SW = 4 };   /* Quest 1; Quest 2 e Pro; Quest 3 e 3S; Steam Frame */
static const int OLHO[][2] = {{2880, 3168}, {2592, 2848}, {2304, 2534}, {2016, 2218}, {1728, 1901}, {1440, 1584}};

static inline int ap_tipo(const char *modelo, const char *aparelho)
{
    if (strstr(modelo, "Quest 3")) return AP_FORTE;
    if (!strcmp(modelo, "Quest") || !strcmp(modelo, "Oculus Quest") || !strcmp(aparelho, "monterey")) return AP_FRACO;
    return AP_COMUM;
}
static inline int ap_frame(int tipo) { return tipo == AP_FRAME || tipo == AP_FRAME_SW; }
/* Lepton points the OpenXR loader at SteamVR in this file; no Quest has it (they use the runtime broker) */
#define AP_FRAME_RUNTIME "/vendor/etc/openxr/1/active_runtime.json"
static inline int ap_runtime_frame(const char *json) { return strstr(json, "steamvr") != NULL; }
/* Android's own decoders run on the CPU; every other name is a chip */
static inline int ap_por_programa(const char *codec)
{
    return !strncmp(codec, "c2.android.", 11) || !strncmp(codec, "OMX.google.", 11);
}
static inline int ap_grande(int tipo) { return tipo == AP_FORTE || ap_frame(tipo); }                /* 2880x3168 can be chosen */
static inline int ap_melhor(int tipo) { return tipo == AP_FORTE ? 0 : tipo == AP_FRACO ? 3 : 1; }   /* o maior tamanho da automatica */
static inline int ap_pior(int tipo) { return tipo == AP_FRACO ? 5 : 3; }                            /* e o menor */
/* de onde comecar: a escolha da pessoa, ou o que ja se achou neste aparelho, ou o de partida do modelo */
static inline int ap_degrau(int tipo, int res, int nivel)
{
    if (tipo == AP_FRACO) {
        if (res == 5) return 5;
        if (res == 6) return 4;
        if (nivel >= 4 && nivel <= 6) return nivel - 1;
        return 4;
    }
    if (res == 4 && ap_grande(tipo)) return 0;
    if (res >= 1 && res <= 3) return 4 - res;
    if (nivel >= 1 && nivel <= 4) return nivel - 1 < ap_melhor(tipo) ? ap_melhor(tipo) : nivel - 1;
    return tipo == AP_FORTE ? 0 : 2;
}
/* a escolha guardada, acertada para este aparelho (2592, a 3, saiu do menu) */
static inline int ap_res(int tipo, int res)
{
    if (tipo == AP_FRACO) return res == 5 || res == 6 ? res : 0;
    if (res < 0 || res > (ap_grande(tipo) ? 4 : 3)) return 0;
    return res == 3 ? 2 : res;
}
/* a taxa da tela para um jogo de tantos quadros; 0 = deixa como esta */
static inline float ap_hz(int tipo, double qps, int tem60)
{
    if (tipo == AP_FRACO) return qps > 66 ? 72.0f : qps > 30 ? tem60 ? 60.0f : 72.0f : 0.0f;
    return qps > 78 ? 90.0f : (qps > 30 && qps < 66) ? 120.0f : 0.0f;
}
/* o teto da qualidade automatica (kbps); o que a pessoa escolhe no menu vale inteiro */
static inline int ap_kbps(int tipo, int cabo, int kbps)
{
    const int teto = tipo == AP_FRAME_SW ? 30000 : cabo ? 70000 : 50000;
    return (tipo == AP_FRACO || tipo == AP_FRAME_SW) && kbps > teto ? teto : kbps;
}
#endif
