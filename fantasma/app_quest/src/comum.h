/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * App do Quest: o PS5 manda direto para ca.
 * Faz o papel da quest/ponte.js e da quest/index.html juntas, com os mesmos pacotes.
 * Codigo nosso; ver CREDITOS.md para as pecas de terceiros (Apache-2.0). */
#pragma once
#include <android/log.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <pthread.h>

/* vai para o log do Android e fica guardado para o "Relatar um problema" (diario.c) */
void diario(int prio, const char *f, ...) __attribute__((format(printf, 2, 3)));
void diario_arquivo(const char *pasta);   /* a partir daqui tudo vai tambem para NexoVR-log.txt nesta pasta, linha por linha */
void diario_ps5(const uint8_t *d, uint32_t n);   /* o registro do PS5 em NexoVR-log-PS5.txt, ao lado */
int diario_gravar(const char *arquivo, const char *cabecalho);   /* 0 = gravou; sem enderecos de rede */
int diario_inteiro(void);   /* o ultimo arquivo ja tem o registro do PS5 */
void diario_anexar(const uint8_t *d, uint32_t n);   /* o registro do PS5, no fim do ultimo arquivo gravado */
#define LOGI(...) diario(ANDROID_LOG_INFO, __VA_ARGS__)
#define LOGW(...) diario(ANDROID_LOG_WARN, __VA_ARGS__)

#define APP_CODIGO 103          /* o mesmo android:versionCode do manifesto */
#define APP_VERSAO "1.0.3"

/* portas, iguais as da ponte */
#define PORTA_CONTROLE 47360   /* UDP e TCP: o residente do PS5 liga (cabeca, maos, FANQ) */
#define PORTA_VIDEO    47361   /* TCP: o modulo do jogo liga (H.264) */
#define PORTA_SOM      9768    /* TCP: nos ligamos na captura do PS5 (som) */
#define PORTA_ACHAR    47363   /* UDP: nos anunciamos na rede; o PS5 aprende o nosso endereco */
#define MAGIA_GVC1     0x31435647u
#define KBPS_PADRAO    70000   /* "Alta" da pagina: 70 Mbps */
#define KBPS_CABO      150000  /* pelo cabo; o PS5 aceita ate 150 Mbps */
#define CENTRO_PADRAO  1.8f    /* a imagem ficou mais larga (folga do giro): mais densidade no meio para nao perder nitidez */
#define NIT_PADRAO     0.2f    /* realce "Leve" da pagina */

uint64_t agora_us(void);
static inline double agora_ms(void) { return (double)agora_us() / 1000.0; }

/* -- o que o PS5 contou de cada quadro (FANQ) e o eco das poses (FANR) ---------- */
typedef struct { int codigo; uint32_t seq; int tem; double chegou; } desenho_t;   /* chegou: ms, quando o PS5 avisou */
typedef struct { uint32_t seq; double t; int ecoado; } envio_t;
typedef struct {
    pthread_mutex_t trava;
    float giros[128];            /* x,y,z,w do giro de cada quadro, por quadro & 31 */
    desenho_t desenhos[32];
    envio_t envios[256];         /* pose mandada, por seq & 255 */
    float tans[4];
    int formato;
    uint8_t vibra[2], vibra_hz4[2], vibra_detail;   /* hz4: frequency / 4; detail: see FANQ in ../../src/cabeca.h */
    uint32_t fanq_n;             /* conta os FANQ, para a vibracao saber que chegou um novo */
    float rtts[90]; int n_rtts, i_rtts;
    double eco_ms;               /* ultimo eco valido do PS5 */
} ps5_t;
extern ps5_t g_ps5;
extern _Atomic uint32_t g_sessao;

/* -- medidas do trecho (5 s), como a pagina relata ----------------------------- */
#define MAX_AMOSTRAS 1024
typedef struct { float v[MAX_AMOSTRAS]; int n; } amostras_t;
void amostra(amostras_t *a, float v);
float meio(amostras_t *a);       /* mediana; apaga a ordem */
float pior(const amostras_t *a);
typedef struct {
    pthread_mutex_t trava;
    amostras_t dec, atraso, corr;
    _Atomic int bytes, recebidos, saidas, mostrados, pulados, sem_codigo, vibrou, cabeca, ecos, pcm;
    _Atomic uint32_t t_bytes, t_mostrados, t_atraso, t_natraso, t_perdidos;   /* so crescem: o grafico do menu tira um valor por segundo. t_atraso em decimos de ms */
} medidas_t;
extern medidas_t g_med;

/* -- rede.c --------------------------------------------------------------------- */
void rede_iniciar(const char *pasta_arquivos);
void rede_para_ps5(const uint8_t m[80]);          /* o paraPS5 da ponte */
uint32_t rede_ip_ps5(void);                        /* ordem da rede; 0 = ainda nao achou */
int rede_meus_ips(char *o, size_t n);              /* 0 = nenhuma rede */
uint32_t rede_origem(uint32_t ip);                 /* tunel.c: de quem e a ligacao; a que o tunel trouxe vale como do PS5 */
void tunel_iniciar(void);
void tunel_estado(char *o, size_t n);
void rede_anotar_ps5(uint32_t ip);                 /* quem ligou para ca */
int rede_aceito(uint32_t ip);                      /* com ps5.txt, so o IP dele */
int rede_ps5_ligado(void);
void rede_largar_wifi(void);                       /* fecha a ligacao de controle do Wi-Fi: o PS5 refaz pelo cabo */
void video_largar_wifi(void);                      /* idem, a do video */
int biblio_tentar_cabo(void);                      /* 1 = ja esta no cabo; 0 = refez a ligacao para o PS5 tentar o cabo */
int biblio_no_cabo(void);
int biblio_viva(void);
int rede_no_cabo(void);                            /* o PS5 fala pelo cabo USB */

/* -- video.c -------------------------------------------------------------------- */
void video_iniciar(void);
int video_sem_chip(void);                          /* 1 = so ha decodificador por programa neste aparelho */
void video_folga(double ms_abrir, double por_s);   /* no cabo: desce a taxa se o Quest nao da conta de abrir */
const char *video_erro(void);                      /* texto para a placa */
int video_largura(void), video_altura(void), video_e_hevc(void);
void video_mandar_kbps(int kbps), video_mandar_codec(int programa);
int video_kbps(void);                              /* a taxa pedida agora, com a folga do cabo */
/* chamadas pela thread de desenho (dona do AImageReader) */
void video_cuidar_leitor(void);
struct AImageReader *video_leitor(void);
uint32_t video_geracao_leitor(void);

/* -- som.c ---------------------------------------------------------------------- */
void som_iniciar(void);
struct AImage;
struct AImage *video_proxima_imagem(void);   /* a proxima imagem decodificada (o desenho e dono dela) */

/* -- letras.c: fonte de 5x7 pontos, so maiusculas, numeros e . : - / % --------- */
void letras_pintar(uint32_t *px, int w, int h, const char *const *linhas, int n);
