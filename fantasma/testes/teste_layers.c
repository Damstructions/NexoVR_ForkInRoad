/* SPDX-License-Identifier: GPL-3.0-or-later
 * The five layers Resident Evil 4 sends (FIX_ALL_LAYERS), from SetParam to the picture: espelho.c on the PC, with the real drawing
 * program (espelho.ll + paineis.ll) and made-up textures. The world is grey, panel 1 has a white subtitle, panel 2 a green
 * portrait, panel 3 is empty, and the eye pair on top is a black ring (the tunnel), clear in the middle.
 * A file name as argument saves the picture as PPM. testes/rodar_layers.sh */
#define main main_memoria
#include "teste_memoria.c"
#undef main
#include <immintrin.h>
__m128 cor(int x, int y, const uint32_t *t);
static const uint32_t *s_tab;
static __m128 texture(uint32_t id, float u, float v)
{
    if (id == 5)                     /* one eye in each half of the texture */
        u = u < 0.5f ? 2 * u : 2 * u - 1;
    const float r = (u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f);
    switch (id) {
    case 1: return _mm_setr_ps(0.2f, 0.2f, 0.2f, 1);
    case 2: return v > 0.8f && v < 0.9f && u > 0.2f && u < 0.8f ? _mm_set1_ps(1) : _mm_setzero_ps();
    case 3: return u < 0.3f && v < 0.4f ? _mm_setr_ps(0, 1, 0, 0.5f) : _mm_setzero_ps();     /* plain colour: multiplied here */
    case 4: return _mm_setzero_ps();
    case 5: return r > 0.12f ? _mm_setr_ps(0, 0, 0, 1) : _mm_setzero_ps();
    }
    CHECK(!"an unknown texture");
    return _mm_setzero_ps();
}
__m128 amostra(int q, float u, float v, const uint32_t *t) { return texture(t[q < 2 ? 8 * q : q < 4 ? 152 + 8 * (q - 2) : 208], u, v); }
__m128 amostra_painel(int i, float u, float v, const uint32_t *t) { return texture(t[256 + 32 * i], u, v); }
float curva(int a, int b, float u, const uint32_t *t) { (void)a; (void)b; (void)t; return u; }

static uint8_t s_pic[2 * 280][3 * 600];
static unsigned s_white, s_green, s_black, s_white_low, s_green_left;
static void draw(void)
{
    const int w = (int)s_tab[98], h = (int)s_tab[99], band = (int)s_tab[100];
    s_white = s_green = s_black = s_white_low = s_green_left = 0;
    for (int j = 0; j < 280; j++)
        for (int i = 0; i < 600; i++) {
            float c[4];
            _mm_storeu_ps(c, cor((i * w + w / 2) / 600, band + (j * (h - band)) / 280, s_tab));
            for (int k = 0; k < 3; k++)
                s_pic[j][3 * i + k] = (uint8_t)(fminf(fmaxf(c[k], 0), 1) * 255);
            const int white = c[0] > 0.9f && c[1] > 0.9f, green = c[1] > 0.55f && c[0] < 0.15f, black = c[1] < 0.02f;
            s_white += white, s_green += green, s_black += black;
            s_white_low += white && j > 140, s_green_left += green && j < 140 && i % 300 < 170;
        }
}
static int Envia2(void *x) { s_tab = (const uint32_t *)(e.mem + O_TABELA); return Envia(x); }

static uint8_t s_lp[5][0x148];
static void pictures(int n)
{
    const struct { const void *c; int32_t n; } pr = {s_lp, 5};
    for (int i = 0; i < n; i++, s_f++) {
        fan_sceHmd2ReprojectionBeginFrame(s_f);
        fan_sceHmd2ReprojectionSetParam((uint32_t)(s_f % 3), s_f, &pr, NULL);
        fan_sceVideoOutSubmitFlip(FAN_VO_HANDLE, (int)(s_f % 3), 1, (int64_t)s_f);
        esp_quadro((int)(s_f % 3), (int64_t)s_f);
        usleep(30000);
    }
}
static void register5(void)
{
    static uint32_t l[5][0x130 / 4];
    static struct { const uint32_t *c; uint32_t n; } d = {l[0], 5};
    void *im[12] = {0};
    im[0] = im[4] = im[8] = &d;
    for (int i = 0; i < 5; i++) {
        l[i][0] = i % 4 ? 0x11 : 0x10;
        const uint32_t t[4] = {(uint32_t)i + 1, 56u << 20, 0, 9u << 28 | 0xfac};
        memcpy(l[i] + 1, t, 16);
        if (!(i % 4)) memcpy(l[i] + 9, t, 16);
    }
    fan_sceVideoOutRegisterBuffers2(FAN_VO_HANDLE, 0, 0, im, 3, NULL, 0, NULL);
    esp_registrar(0, im, 3);
}
int main(int argc, char **argv)
{
    r_sceKernelAvailableDirectMemorySize = Livre; r_sceKernelAllocateDirectMemory = Aloca; r_sceKernelMapDirectMemory = Mapa;
    r_sceKernelReleaseDirectMemory = Solta; r_sceKernelUsleep = (void *)Dorme; r_sceAgcDriverSubmitDcb = (void *)Envia2;
    r_sceVideoOutRegisterBuffers2 = (void *)Registra; r_sceVideoOutUnregisterBuffers = Desregistra; r_sceVideoOutSubmitFlip = (void *)Troca;
    r_sceVideoOutSetBufferAttribute2 = (void *)Atributo; r_sceVideoOutOpen = (void *)Dorme;
    s_livre = 2048ull << 20;
    const float tan[8] = {1.25f, 1.642f, 1.421f, 2.158f, 1.642f, 1.25f, 1.421f, 2.158f};   /* as measured in the game */
    for (int i = 0; i < 5; i++) {
        uint32_t w[0x148 / 4] = {0};
        w[0] = i % 4 ? 0x11 : 0x10, w[1] = (uint32_t)i;
        if (i % 4) {
            const float place[9] = {i == 3 ? 8.0f : 2.4f, i == 3 ? 4.5f : 1.35f, 0, 0, -1.2f, 0, 0, 0, 1};
            w[2] = w[8] = 1920, w[3] = w[9] = 1080, w[12] = i == 2 ? 0 : 1;
            memcpy(w + 13, place, sizeof place);
        } else {
            w[2] = w[4] = 4000, w[3] = w[5] = 2040, w[10] = w[14] = 2000, w[11] = w[15] = 2040, w[16] = 2000;
            memcpy(w + 18, tan, sizeof tan);
            w[32] = 0x3f800000, w[0x98 / 4] = i ? 1 : 100, w[0x9c / 4] = i != 0;
        }
        memcpy(s_lp[i], w, sizeof w);
    }
    const float quest[4] = {2.381f, 1.642f, 1.421f, 2.158f};
    memcpy(s_visao.tan, quest, sizeof quest);
    s_visao.centro = 0.5f;
    fan_fixes = game_fixes("PPSA07411");
    esp_abriu_tv(5); esp_ligar();
    fan_sceHmd2ReprojectionEnableVrMode(0x2000f);
    fan_sceVideoOutOpen(0, 32, 0, NULL);
    usleep(300000);
    register5();
    pictures(12);
    usleep(200000);
    CHECK(s_tab && s_tab[128] == 1 && s_tab[152] == 5 && s_tab[233] == 3 && !s_tab[232]);
    CHECK(!memcmp(s_tab + TAB2 + 256, s_tab + 256, 512));      /* the TV gets the panels too */
    draw();
    printf("Resident Evil 4: white %u, green %u, black %u\n", s_white, s_green, s_black);
    CHECK(s_white > 500 && s_white_low == s_white && s_green > 500 && s_green_left == s_green && s_black > 5000);
    CHECK(s_pic[110][3 * 150] == 51 && s_pic[110][3 * 450] == 51);      /* the middle: the world alone */
    if (argc > 1) {
        FILE *o = fopen(argv[1], "wb");
        fprintf(o, "P6 600 280 255\n");
        fwrite(s_pic, 1, 280 * 1800, o);
        fclose(o);
    }
    fan_fixes = 0;                       /* any other game: what it got before (one panel, the last; nothing of the fifth layer) */
    register5();
    pictures(6);
    usleep(200000);
    CHECK(s_tab[128] == 0 && s_tab[232] == 1 && s_tab[208] == 4 && s_tab[233] == 0);
    draw();
    CHECK(!s_white && !s_green && !s_black);
    printf("%s: the five layers of Resident Evil 4\n", falhas ? "FALHOU" : "OK");
    return falhas != 0;
}
