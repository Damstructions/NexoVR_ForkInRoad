/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and the authors credited below and in CREDITS.md. Additional terms: see NOTICE.md
 * Roda no PC, com relogio simulado: 10 minutos de sessao do jeito que o
 * app_vr.c do PS5VR usa o headset. */
#include "../src/fantasma.h"
#include "../src/full_stick.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint64_t now = 5000000;
static int logs, fails;
uint64_t fan_host_now_us(void) { return now; }
void fan_host_log(const char *f, ...) { logs++; (void)f; }
#define CHECK(c) do { if (!(c)) { fails++; printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

static float qlen(const float *q) { return sqrtf(q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3]); }

int main(void)
{
    uint8_t info[64 + 8], res[0x400], gp[0x20] = {0};
    memset(info, 0xAA, sizeof info);
    CHECK(fan_sceHmd2GetDeviceInformation(info) == 0);
    CHECK(info[20] == 1 && info[21] == 63 && info[28] == 0xAA);   /* nao passa dos 28 bytes */
    CHECK(*(float *)(info + 24) == 2.0f);   /* distancia da imagem: com 0 a area nitida do NMS vai para o canto */
    CHECK(!*(uint32_t *)info && *(uint32_t *)(info + 8) && *(uint32_t *)(info + 12));   /* o que o NMS exige */
    float fov[16] = {0};
    CHECK(fan_sceHmd2GetFieldOfViewWithoutHandle(fov) == 0 && fov[0] > 1 && fov[1] > 1 && fov[2] > 0 && fov[3] > 0);   /* o do Quest 2 com folga */
    const int hmd = fan_sceHmd2Open(1, 0, 0, NULL);
    CHECK(hmd > 0);
    CHECK(fan_sceVrTracker2RegisterDevice(0, hmd) == 0);
    CHECK(fan_sceVrTracker2RegisterDevice(1, 5) != 0);
    CHECK(fan_sceHmd2ReprojectionEnableVrMode(0x2000f) == 0);
    const int vh = fan_sceVideoOutOpen(0xff, 32, 0, NULL);
    CHECK(vh > 0 && fan_sceVideoOutOpen(0xff, 0, 0, NULL) < 0);
    void *bufs[12] = {0};
    CHECK(fan_sceVideoOutRegisterBuffers2(vh, 0, 0, bufs, 3, NULL, 0x10, NULL) == 0);
    CHECK(fan_sceHmd2ReprojectionSetRenderConfig(1, 0, 0) == 0);
    CHECK(fan_sceHmd2ReprojectionSetRenderConfig(0, 0, 0) != 0);
    {   /* a stick is stretched to the very end, each way; the middle stays and nothing goes back */
        CHECK(full_stick(128) == 128 && full_stick(1) == 0 && full_stick(0) == 0 && full_stick(20) == 0 && full_stick(255) == 255 && full_stick(236) == 255);
        for (int i = 1; i < 256; i++)
            CHECK(full_stick((uint8_t)i) >= full_stick((uint8_t)(i - 1)));
        CHECK((game_fixes("PPSA01556") & FIX_FULL_STICKS) && !(game_fixes("PPSA07411") & FIX_FULL_STICKS));
    }
    {   /* Resident Evil Village: answers filled to the end, nothing past them; every other game as before */
        uint32_t ask[18] = {0x48}, need[9];
        uint8_t g3[0x30] = {0x30}, r3[0x200];
        const uint64_t tag = 0x1122334455ull;
        memcpy(g3 + 0x20, &tag, 8);
        CHECK(!(game_fixes("PPSA07411") & (FIX_OWN_TV | FIX_FULL_ANSWERS)) && !game_fixes("PPSA00000"));
        for (int on = 1; on >= 0; on--) {
            fan_fixes = on ? game_fixes("PPSA01556") : 0;
            memset(need, 0xAA, sizeof need);
            CHECK(fan_sceVrTracker2QueryMemory(ask, need) == 0 && need[1] == (on ? 32u : 1u) << 20 && need[2] == 0x10000);
            CHECK(need[0] == (on ? 32 : 0xAAAAAAAA) && need[7] == (on ? 0 : 0xAAAAAAAA) && need[8] == 0xAAAAAAAA);
            memset(info, 0xAA, sizeof info);
            CHECK(fan_sceHmd2GetDeviceInformation(info) == 0 && *(int32_t *)(info + 4) == on && info[28] == 0xAA);
            CHECK(fan_sceHmd2GetFieldOfViewWithoutHandle(fov) == 0 && (fov[2] == fov[3]) == on && (fov[0] > 1.8f) == on && fov[1] > 1.18f && fov[1] < 1.85f);
            const int who[2] = {hmd, 0x0e030000};
            uint8_t pad[40], where[0x40];
            for (int i = 0; i < 2; i++) {        /* the controllers: which hand, the stick's dead zone, connected */
                memset(pad, 0xAA, sizeof pad);
                CHECK(fan_scePadVrControllerGetDeviceInformation(0x0e030000 + i, pad) == 0 && pad[0] == (on ? i + 1 : 0) && pad[32] == 0xAA);
                CHECK(pad[4] == (on ? 13 : 0) && pad[6] == (on ? pad[7] : 0) && pad[8] == (on ? 0 : 0xAA));
            }
            CHECK(fan_sceVrTracker2LocateCoordinateSystem(0, where) == 0 && *(uint32_t *)(where + 0x0c) == (on ? (uint32_t)fan_coordenadas : 0));
            for (int i = 0; i < 2; i++) {
                memcpy(g3 + 4, &who[i], 4);
                memset(r3, 0xAA, sizeof r3);
                CHECK(fan_sceVrTracker2GetResult(g3, r3) == 0 && r3[0x1a8] == 0xAA);
                CHECK(r3[0x1a7] == (on || !i ? 0 : 0xAA) && (*(uint64_t *)(r3 + 0x58) == tag) == on);
            }
        }
    }

    /* 10 minutos no ritmo do app (intervalos de 16667 us com tremida) */
    uint64_t last_t = 0, next = now;
    float ymin = 9, ymax = -9, prev_pos[3] = {0};
    int full = 0;
    for (uint64_t f = 1; f <= 36000; f++) {
        if (now < next) now = next;
        now += (f * 7919) % 3000;                   /* atraso do desenho */
        next = next + 16667 > now ? next + 16667 : now + 16667;
        int rc = fan_sceHmd2ReprojectionBeginFrame(f), tries = 0;
        while (rc == FAN_QUEUE_FULL && tries++ < 40) { now += 1000; full++; rc = fan_sceHmd2ReprojectionBeginFrame(f); }
        CHECK(rc == 0);
        uint64_t t = 0;
        CHECK(fan_sceHmd2ReprojectionGetPredictedDisplayTime(f, &t) == 0);
        CHECK(t > now && t > last_t && t - now < 60000);
        *(uint32_t *)gp = 0x20; *(int32_t *)(gp + 4) = hmd; *(uint64_t *)(gp + 0x10) = t;
        memset(res, 0xAA, sizeof res);
        CHECK(fan_sceVrTracker2GetResult(gp, res) == 0);
        const float *r = (const float *)res;
        CHECK(*(uint32_t *)(res + 4) == 1 && res[0x100] == 0xAA);
        {   /* pedido de 0x30 (Horizon): a resposta inteira, sem lixo no fim e sem passar de 0x1a8 */
            uint8_t g3[0x30] = {0}, r3[0x200];
            memcpy(g3, gp, 0x20);
            *(uint32_t *)g3 = 0x30;
            memset(r3, 0xAA, sizeof r3);
            CHECK(fan_sceVrTracker2GetResult(g3, r3) == 0);
            CHECK(!memcmp(r3 + 0x120, r3 + 0x60, 12) && !memcmp(r3 + 0x130, r3 + 0x70, 16));
            CHECK(!memcmp(r3 + 0x160, r3 + 0x60, 12) && !memcmp(r3 + 0x170, r3 + 0x70, 16));
            CHECK(r3[0x1a7] == 0 && r3[0x1a8] == 0xAA);
        }
        CHECK(*(int32_t *)res == hmd && *(uint32_t *)(res + 0x0c) == 1 && *(uint32_t *)(res + 0x18) == 1 && *(uint64_t *)(res + 0x10) == t);
        CHECK(fabsf(qlen(r + 0x70/4) - 1) < 1e-3f && fabsf(qlen(r + 0xb0/4) - 1) < 1e-3f && fabsf(qlen(r + 0xf0/4) - 1) < 1e-3f);
        const float dx = r[0xe0/4] - r[0xa0/4], dy = r[0xe4/4] - r[0xa4/4], dz = r[0xe8/4] - r[0xa8/4];
        CHECK(fabsf(sqrtf(dx*dx + dy*dy + dz*dz) - 0.063f) < 1e-4f && dx > 0);
        if (f > 1) {                                /* sem saltos, e a velocidade bate com o movimento */
            const float dt = (float)(t - last_t) / 1e6f;
            CHECK(fabsf((r[0x60/4] - prev_pos[0]) / dt - r[0x80/4]) < 0.005f);
        }
        memcpy(prev_pos, r + 0x60/4, 12);
        const float yaw = 2 * atan2f(r[0x74/4], r[0x7c/4]) * 57.29578f;
        if (yaw < ymin) ymin = yaw;
        if (yaw > ymax) ymax = yaw;
        last_t = t;
        uint8_t camada[0x148] = {0};
        struct { void *c; int32_t n, p; void *e; } param = {camada, 1, 0, NULL};
        const float tg = 4.5f;
        memcpy(camada + 0x64, &tg, 4);
        memcpy(camada + 0x68, res + 0x60, 12);
        memcpy(camada + 0x74, res + 0x70, 16);
        CHECK(fan_sceHmd2ReprojectionSetParam(f % 3, f, &param, NULL) == 0);
        CHECK(fan_sceVideoOutSubmitFlip(vh, f % 3, 2, (int64_t)f) == 0);
        fan_quadro q;
        fan_ultimo_quadro(&q);
        CHECK(q.quadro == f && q.imagem == (int)(f % 3) && !memcmp(q.quat, res + 0x70, 16) && !memcmp(q.pos, res + 0x60, 12) && q.tan[1][3] == 4.5f);
    }
    CHECK(ymin < -18 && ymin > -22 && ymax > 18 && ymax < 22);
    fan_stats st;
    fan_get_stats(&st);
    CHECK(st.submitted == 36000 && st.begun == 36000 && st.last_buffer == 0);

    /* sem esperar, a fila enche em 3 e esvazia com o tempo */
    now += 1000000;
    uint64_t f = 40000;
    int n = 0;
    while (fan_sceHmd2ReprojectionBeginFrame(f) == 0) { f++; n++; if (n > 10) break; }
    CHECK(n == 3);
    now += 17000;
    CHECK(fan_sceHmd2ReprojectionBeginFrame(f) == 0);
    /* erros: quadro desconhecido, imagem fora, parametro errado */
    uint64_t t;
    CHECK(fan_sceHmd2ReprojectionGetPredictedDisplayTime(99999, &t) != 0);
    CHECK(fan_sceVideoOutSubmitFlip(vh, 3, 2, 1) != 0);
    gp[0] = 0x18;
    CHECK(fan_sceVrTracker2GetResult(gp, res) != 0);
    CHECK(fan_sceHmd2ReprojectionDisableVrMode() == 0 && fan_sceVideoOutClose(vh) == 0);
    fan_get_stats(&st);
    CHECK(st.last_buffer == -1 && !st.vo_open);
    {   /* a janela "ligue o PS VR2": abre e ja termina com tudo certo */
        int32_t r = 9;
        CHECK(fan_sceVrSetupDialogOpen(&r) == (int)0x8A7C0001 && fan_sceVrSetupDialogGetStatus() == 0);
        CHECK(fan_sceVrSetupDialogTerminate() == (int)0x8A7C0001);
        CHECK(fan_sceVrSetupDialogInitialize() == 0 && fan_sceVrSetupDialogInitialize() == (int)0x8A7C0002);
        CHECK(fan_sceVrSetupDialogUpdateStatus() == 1 && fan_sceVrSetupDialogOpen(NULL) == (int)0x8A7C0003);
        CHECK(fan_sceVrSetupDialogGetResult(&r) == (int)0x8A7C0005 && r == 1);
        for (int k = 0; k < 2; k++) {
            CHECK(fan_sceVrSetupDialogOpen(&r) == 0 && fan_sceVrSetupDialogUpdateStatus() == 3);
            CHECK(fan_sceVrSetupDialogGetResult(&r) == 0 && r == 0);
        }
        CHECK(fan_sceVrSetupDialogClose() == 0 && fan_sceVrSetupDialogTerminate() == 0 && fan_sceVrSetupDialogGetStatus() == 0);
        uint8_t es[0x70];
        memset(es, 0xaa, sizeof es);
        CHECK(fan_sceHmd2ReprojectionGetStatus(es) == 0 && es[0] == 0 && es[0x67] == 0 && es[0x68] == 0xaa);
        CHECK(fan_sceHmd2ReprojectionGetStatus(NULL) != 0 && fan_sceHmd2ReprojectionQuerySeeThroughBufferSizeAlign().size == 0x1106000);
    }
    {   /* Resident Evil 4: SetParam e o flip levam o instante previsto, e nao o numero do quadro */
        static uint8_t cam[0x148];
        const struct { const void *c; int32_t n; } pr = {cam, 1};
        const uint64_t base = 898;
        CHECK(fan_sceVideoOutOpen(0, 32, 0, NULL) == vh);
        void *imgs[12] = {0};
        CHECK(fan_sceVideoOutRegisterBuffers2(vh, 0, 0, imgs, 3, NULL, 0, NULL) == 0);
        cam[0] = 0x10;
        for (uint64_t f = base; f < base + 40; f++) {
            uint64_t p = 0;
            fan_quadro u;
            now += FAN_FRAME_US;
            CHECK(fan_sceHmd2ReprojectionBeginFrame(f) == 0 && fan_sceHmd2ReprojectionGetPredictedDisplayTime(f, &p) == 0 && p);
            CHECK(fan_sceHmd2ReprojectionSetParam((uint32_t)(f % 3), p, &pr, NULL) == 0);
            CHECK(fan_sceVideoOutSubmitFlip(vh, (int)(f % 3), 1, (int64_t)p) == 0);
            fan_ultimo_quadro(&u);
            CHECK(u.quadro == f && u.arg == (int64_t)p && u.previsto == p && u.imagem == (int)(f % 3));
            if (f == base + 20) {    /* um numero qualquer: o instante na camada diz o quadro */
                memcpy(cam + 0x88, &p, 8);
                CHECK(fan_sceHmd2ReprojectionSetParam(0, 0xabcdef0123ull, &pr, NULL) == 0);
                CHECK(fan_sceVideoOutSubmitFlip(vh, 0, 1, 0xabcdef0123ll) == 0);
                fan_ultimo_quadro(&u);
                CHECK(u.quadro == f && u.previsto == p && u.arg == 0xabcdef0123ll);
            }
        }
        CHECK(fan_sceHmd2ReprojectionSetParam(0, base + 45, &pr, NULL) != 0);   /* quadro que o BeginFrame nao comecou */
    }
    {   /* cenas: tela plana registrada, so paineis, mundo preso ao rosto, e um conjunto solto com outro em uso */
        static uint8_t c[3][0x148];
        void *imgs[12] = {0};
        fan_quadro u;
        fan_pose cab;
        uint64_t f = 2000, p = 0;
        fan_fixes = game_fixes("PPSA07411");
#define QUADRO(n, im) do { const struct { const void *c; int32_t quantas; } pr = {c, n}; now += 2 * FAN_FRAME_US; f++;                  \
        CHECK(fan_sceHmd2ReprojectionBeginFrame(f) == 0 && fan_sceHmd2ReprojectionGetPredictedDisplayTime(f, &p) == 0);          \
        CHECK(fan_sceHmd2ReprojectionSetParam(im, p, &pr, NULL) == 0 && fan_sceVideoOutSubmitFlip(vh, im, 1, (int64_t)p) == 0);   \
        fan_ultimo_quadro(&u); fan_pose_at(p, &cab); CHECK(u.quadro == f && u.imagem == im); } while (0)
        CHECK(fan_sceVideoOutRegisterBuffers2(vh, 1, 3, imgs, 3, NULL, 0, NULL) == 0);
        const float g[4] = {0, 0, 0, 1}, tg = 1.25f;
        c[0][0] = 0x10;
        memcpy(c[0] + 0x74, g, 16);
        memcpy(c[0] + 0x48, &tg, 4);
        QUADRO(1, 0);
        CHECK(!u.plana && !u.sem_mundo && u.quat[3] == 1.0f && u.tan[0][0] == 1.25f);      /* o mundo comum segue igual */
        c[0][0x9c] = 1;
        QUADRO(1, 0);
        CHECK(!memcmp(u.quat, cab.quat, 16) && !memcmp(u.pos, cab.pos, 12) && u.tan[0][0] == 1.25f);
        memset(c, 0, sizeof c);
        const uint32_t tam[2] = {1920, 1080}, ficha[4] = {0x1000, 56u << 20, 0, 9u << 28 | 0xfac};
        c[0][0] = 0x12, c[0][4] = 2;
        const uint32_t re4[10] = {1, 1, 0x92, 0xfff000, 0x5500000, 0, 1, 1, 0, 0};   /* a camada que o Resident Evil 4 manda (medida) */
        memcpy(c[0] + 8, re4, sizeof re4);
        QUADRO(1, 3);
        CHECK(u.plana == 2 && u.num_mundo == 2 && !u.sem_mundo && u.tan[0][0] == 0.7f && u.recorte[1][2] == 1);
        const uint32_t meia[4] = {960, 1080, 480, 0};
        memcpy(c[0] + 8, tam, 8), memcpy(c[0] + 0x20, meia, 16);
        QUADRO(1, 3);
        CHECK(u.plana == 2 && u.recorte[1][0] == 0.25f && u.recorte[1][2] == 0.5f && u.recorte[1][3] == 1);
        memcpy(c[0] + 8, ficha, 16);
        QUADRO(1, 3);
        CHECK(u.plana == 1 && u.num_mundo == 0 && !memcmp(u.t_plana, ficha, 16));
        memset(c, 0, sizeof c);
        for (int i = 0; i < 2; i++) {
            const uint32_t rec[4] = {960, 540, 0, 0};
            const float lugar[9] = {i ? 1.0f : 3.2f, i ? 0.2f : 1.8f, 0, i ? -0.8f : 0, -2, 0, 0, 0, 1};
            c[i][0] = 0x11, c[i][4] = (uint8_t)i, c[i][0x30] = 2;
            memcpy(c[i] + 8, tam, 8), memcpy(c[i] + 0x20, rec, 16), memcpy(c[i] + 0x34, lugar, 36);
        }
        QUADRO(1, 4);                    /* so o filme */
        float k[4];
        fan_campo(k);
        CHECK(u.sem_mundo && !u.plana && u.num_mundo == 0xff && u.num_cima == 0 && u.painel == 3 && !u.aviso);
        CHECK(!memcmp(u.quat, cab.quat, 16) && !memcmp(u.tan[0], k, 16) && u.tan[1][0] == k[1] && u.recorte[0][2] == 1);
        CHECK(fabsf(u.tan2[0][0] + u.tan2[0][1] - 1.6f) < 1e-5f && fabsf(u.tan2[0][2] - 0.45f) < 1e-5f && u.recorte2[0][2] == 0.5f);
        QUADRO(2, 5);                    /* o filme e a legenda por cima */
        CHECK(u.sem_mundo && u.num_cima == 0 && u.painel == 3 && u.num_aviso == 1 && u.aviso == 3 && u.tan3[0][2] < 0);
        CHECK(fan_sceVideoOutUnregisterBuffers(vh, 0) == 0);
        CHECK(fan_sceVideoOutSubmitFlip(vh, 0, 1, 1) != 0);
        QUADRO(1, 3);                    /* o conjunto 1 continua valendo */
        c[0][0] = 0x10;                  /* de volta ao mundo: nada da cena sobra */
        memcpy(c[0] + 0x74, g, 16);
        QUADRO(1, 3);
        CHECK(!u.sem_mundo && !u.plana && !u.painel && !u.aviso);
        {   /* Resident Evil 4 in play: world, three panels, an eye pair on top */
            static uint8_t c5[5][0x148], kept[sizeof c];
            memcpy(kept, c, sizeof c);
            for (int i = 0; i < 5; i++) {
                const uint32_t rec[4] = {1920, 1080, 0, 0};
                const float lugar[9] = {8, 4.5f, 0, 0, -1.2f, 0, 0, 0, 1};
                c5[i][0] = i % 4 ? 0x11 : 0x10, c5[i][4] = (uint8_t)i;
                if (i % 4)
                    c5[i][0x30] = 1, memcpy(c5[i] + 8, tam, 8), memcpy(c5[i] + 0x20, rec, 16), memcpy(c5[i] + 0x34, lugar, 36);
                else
                    memcpy(c5[i] + 0x74, g, 16), memcpy(c5[i] + 0x48, &tg, 4);
            }
            memcpy(c, c5, sizeof c);
            QUADRO(3, 3);                /* no layer on top: every panel is under nothing */
            CHECK(u.npanels == 2 && u.panels[1].num == 2 && u.num_cima == 0xff && !u.painel && !u.aviso);
#define c c5
            QUADRO(5, 3);
            CHECK(u.num_mundo == 0 && u.num_cima == 4 && !u.painel && !u.aviso && u.npanels == 3 && u.tan2[0][0] == 1.25f);
            CHECK(u.panels[0].num == 1 && u.panels[2].num == 3 && u.panels[2].alpha == 1 && u.panels[2].crop[1][2] == 1);
            c5[1][0x30] = 2;             /* a panel of mode 2: opaque, except in Village, where it keeps its transparency */
            QUADRO(5, 3);
            CHECK(u.npanels == 3 && u.panels[0].alpha == 3 && !(fan_fixes & FIX_CLEAR_PANELS));
            fan_fixes |= game_fixes("PPSA01556") & FIX_CLEAR_PANELS;
            QUADRO(5, 3);
            CHECK(fan_fixes & FIX_CLEAR_PANELS && u.npanels == 3 && u.panels[0].alpha == 1 && u.panels[1].alpha == 1);
            fan_fixes &= ~FIX_CLEAR_PANELS, c5[1][0x30] = 1;
            memcpy(c5[1], c5[4], 0x148), memset(c5[4], 0, 0x148);      /* the eye pair before two panels: the last goes over it */
            QUADRO(5, 3);
            CHECK(u.num_cima == 4 && u.npanels == 0 && u.aviso == 1 && u.num_aviso == 3);
            fan_fixes &= ~FIX_ALL_LAYERS;
            QUADRO(5, 3);
            CHECK(u.npanels == 0 && u.aviso == 1);
            fan_fixes |= FIX_ALL_LAYERS;
#undef c
            c[0][0] = 0x12;              /* and a film after it takes nothing of them along */
            QUADRO(1, 3);
            CHECK(u.plana && !u.npanels && !u.aviso);
            memcpy(c, kept, sizeof c);
        }
        fan_fixes = 0;                   /* any other game: as before the fix */
        CHECK(fan_sceVideoOutRegisterBuffers2(vh, 0, 0, imgs, 3, NULL, 0, NULL) == 0);
        c[0][0x9c] = 1;
        QUADRO(1, 3);
        CHECK(u.quat[3] == 1.0f && !u.pos[0]);
        memset(c, 0, sizeof c);
        c[0][0] = 0x12, c[0][4] = 2;
        memcpy(c[0] + 8, re4, sizeof re4);
        QUADRO(1, 3);
        CHECK(u.plana == 1 && u.num_mundo == 0);
        c[0][0] = 0x11;
        QUADRO(1, 3);
        CHECK(!u.sem_mundo && !u.plana);
        CHECK(fan_sceVideoOutUnregisterBuffers(vh, 0) == 0 && fan_sceVideoOutSubmitFlip(vh, 3, 1, 1) != 0);
        CHECK(!game_fixes("PPSA05666") && !game_fixes("") && game_fixes("PPSA07412") == game_fixes("PPSA07411"));
    }
    printf("%s: 36000 quadros, giro %.1f a %.1f graus, esperas de fila %d, %d linhas de log\n",
           fails ? "FALHOU" : "OK", ymin, ymax, full, logs);
    return fails != 0;
}
