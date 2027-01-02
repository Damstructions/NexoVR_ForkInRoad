/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Cabeca, controles e vibracao: os mesmos pacotes de 80 bytes da pagina
 * (enviar, enviarMaos, enviarVisao em quest/index.html; formato em src/cabeca.h). */
#include "comum.h"
#include "nexo.h"
#include "haptics.h"
#include "stick_chord.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <openxr/openxr.h>

static XrActionSet s_conj;
static XrAction a_pega, a_mira, a_gatilho, a_aperto, a_gat_toque, a_baixo, a_baixo_toque, a_cima, a_cima_toque,
    a_stick, a_stick_clique, a_stick_toque, a_menu, a_vibrar;
static XrPath s_mao[2];
static XrSpace s_pega[2], s_mira[2];
static uint32_t s_seq;
static uint16_t s_centrar;
static double s_juntos, s_options, s_pedido_centro, s_tremendo[2];   /* s_pedido_centro: segura o Options pelo jogo ate aqui */
static hap_hand s_hap[2];
static stick_chord s_chord;
static uint32_t s_fanq_visto;
static int s_presente[2];
static struct { float p[3], q[4]; double quando; int tem; } s_ultima[2];
static _Atomic int s_cont_maos[2];
/* para o menu: a mira de cada mao, o gatilho e o botao de menu (borda) */
static struct { float p[3], q[4], gat; int ok; } s_mira_menu[2];
static int s_menu_borda;
static double s_menu_desde;       /* quando o botao de menu desceu; -1 = ja recentralizou neste aperto */
static float s_segura;            /* o circulo de recentralizar: 0..1 */
static struct { int mao; float forca; } s_toque_menu = {-1, 0};
float entrada_segura(void) { return s_segura; }
static int s_recentrou;
int entrada_recentrou(void) { const int r = s_recentrou; s_recentrou = 0; return r; }   /* segurou o botao ate o fim */
void entrada_toque(int m, float forca) { s_toque_menu.mao = m; s_toque_menu.forca = forca; }   /* o menu: uma batidinha */

static float s_eixo_menu[2][2];   /* o analogico de cada mao, para o menu (afastar ou aproximar o painel) */
void entrada_analogico(int m, float xy[2]) { xy[0] = s_eixo_menu[m & 1][0]; xy[1] = s_eixo_menu[m & 1][1]; }

int entrada_mira(int m, float p[3], float q[4], float *gat)
{
    memcpy(p, s_mira_menu[m].p, 12);
    memcpy(q, s_mira_menu[m].q, 16);
    *gat = s_mira_menu[m].gat;
    return s_mira_menu[m].ok;
}
int entrada_botao_menu(void) { const int b = s_menu_borda; s_menu_borda = 0; return b; }

/* -- matematica: x,y,z,w -------------------------------------------------------------- */
static void mul(const float a[4], const float b[4], float o[4])
{
    o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

/* pela diferenca entre quadros, no espaco do chao; quem: 0 esquerda, 1 direita, 2 cabeca */
typedef struct { float p[3], q[4], lin[3], ang[3]; double t; int tem; } antes_t;
static antes_t s_antes[3];
static void velocidades(int quem, const float p[3], const float q[4], double t, float lin[3], float ang[3])
{
    memset(lin, 0, 12);
    memset(ang, 0, 12);
    const antes_t *a = &s_antes[quem];
    if (a->tem && t > a->t && t - a->t < 100) {
        const float dt = (float)((t - a->t) / 1000.0);
        for (int i = 0; i < 3; i++) lin[i] = (p[i] - a->p[i]) / dt;
        const float inv[4] = {-a->q[0], -a->q[1], -a->q[2], a->q[3]};
        float d[4];
        mul(q, inv, d);
        if (d[3] < 0)
            for (int i = 0; i < 4; i++) d[i] = -d[i];
        const float s = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (s > 1e-7f) {
            const float k = 2.0f * atan2f(s, d[3]) / s / dt;
            for (int i = 0; i < 3; i++) ang[i] = d[i] * k;
        }
        for (int i = 0; i < 3; i++) {   /* tira um pouco da tremida */
            lin[i] = 0.5f * (lin[i] + a->lin[i]);
            ang[i] = 0.5f * (ang[i] + a->ang[i]);
        }
    }
    if (!a->tem || t != a->t) {
        memcpy(s_antes[quem].p, p, 12);
        memcpy(s_antes[quem].q, q, 16);
        memcpy(s_antes[quem].lin, lin, 12);
        memcpy(s_antes[quem].ang, ang, 12);
        s_antes[quem].t = t;
        s_antes[quem].tem = 1;
    }
}

/* The headset's own speeds, from its motion sensors, over the ones worked out from two poses: the PS5 carries a controller
 * on by them for ~50 to 100 ms, so the tracking's small noise, turned into speed, shook a long saber. What the runtime
 * leaves out stays as worked out. */
static void runtime_speed(const XrSpaceVelocity *grip, const XrSpaceVelocity *aim, float lin[3], float ang[3])
{
    if (grip->velocityFlags & XR_SPACE_VELOCITY_LINEAR_VALID_BIT)
        lin[0] = grip->linearVelocity.x, lin[1] = grip->linearVelocity.y, lin[2] = grip->linearVelocity.z;
    if (aim->velocityFlags & XR_SPACE_VELOCITY_ANGULAR_VALID_BIT)
        ang[0] = aim->angularVelocity.x, ang[1] = aim->angularVelocity.y, ang[2] = aim->angularVelocity.z;
}

/* A hand that is nearly still is not carried on: 50 ms of its tremor's speed moved a menu's pointer more than the hand did.
 * From `from` to `full` the speed comes in smoothly; swings keep all of it. */
static void calm(float v[3], float from, float full)
{
    float k = (sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) - from) / (full - from);
    k = k < 0 ? 0 : k > 1 ? 1 : k * k * (3 - 2 * k);
    for (int i = 0; i < 3; i++) v[i] *= k;
}

static void por32(uint8_t *d, int i, uint32_t v) { memcpy(d + i, &v, 4); }
static void por16(uint8_t *d, int i, uint16_t v) { memcpy(d + i, &v, 2); }
static void por64(uint8_t *d, int i, uint64_t v) { memcpy(d + i, &v, 8); }
static void porf(uint8_t *d, int i, const float *v, int n) { memcpy(d + i, v, 4 * (size_t)n); }
static uint8_t byte(float v)
{
    v = roundf(v);
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}
static uint8_t eixo(float v) { return byte(128.0f + 127.0f * v); }

/* -- acoes do OpenXR ---------------------------------------------------------------- */
static XrAction acao(XrActionType tipo, const char *nome, const char *texto)
{
    XrActionCreateInfo ci = {.type = XR_TYPE_ACTION_CREATE_INFO, .actionType = tipo, .countSubactionPaths = 2,
                             .subactionPaths = s_mao};
    snprintf(ci.actionName, sizeof ci.actionName, "%s", nome);
    snprintf(ci.localizedActionName, sizeof ci.localizedActionName, "%s", texto);
    XrAction a = XR_NULL_HANDLE;
    if (xrCreateAction(s_conj, &ci, &a) != XR_SUCCESS) LOGW("controles: acao %s nao criou", nome);
    return a;
}

static XrPath caminho(XrInstance in, const char *s)
{
    XrPath p = XR_NULL_PATH;
    xrStringToPath(in, s, &p);
    return p;
}

/* -- bare hands: where each palm is, for the PS5 to place a DualSense held between them ("FANP", src/cabeca.h) -- */
static XrHandTrackerEXT s_hand[2];
static PFN_xrLocateHandJointsEXT s_locate_hand;
static int s_hand_source;         /* the runtime says whether a hand is really seen or made up from a controller */
static int s_bare[2];             /* this hand is bare and seen in this frame */

void entrada_hands_start(XrInstance in, XrSystemId sis, XrSession se, int has_source)
{
    XrSystemHandTrackingPropertiesEXT hp = {.type = XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT};
    XrSystemProperties sp = {.type = XR_TYPE_SYSTEM_PROPERTIES, .next = &hp};
    PFN_xrCreateHandTrackerEXT create = NULL;
    PFN_xrLocateHandJointsEXT locate = NULL;
    xrGetInstanceProcAddr(in, "xrCreateHandTrackerEXT", (PFN_xrVoidFunction *)&create);
    xrGetInstanceProcAddr(in, "xrLocateHandJointsEXT", (PFN_xrVoidFunction *)&locate);
    if (xrGetSystemProperties(in, sis, &sp) != XR_SUCCESS || !hp.supportsHandTracking || !create || !locate) {
        LOGI("hands: hand tracking is off on this headset");
        return;
    }
    for (int m = 0; m < 2; m++) {
        XrHandTrackingDataSourceEXT seen = XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT;
        const XrHandTrackingDataSourceInfoEXT si = {.type = XR_TYPE_HAND_TRACKING_DATA_SOURCE_INFO_EXT,
                                                    .requestedDataSourceCount = 1, .requestedDataSources = &seen};
        const XrHandTrackerCreateInfoEXT ci = {.type = XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT, .next = has_source ? &si : NULL,
                                               .hand = m ? XR_HAND_RIGHT_EXT : XR_HAND_LEFT_EXT,
                                               .handJointSet = XR_HAND_JOINT_SET_DEFAULT_EXT};
        const XrResult r = create(se, &ci, &s_hand[m]);
        if (r != XR_SUCCESS) {
            LOGW("hands: the %s tracker did not open (%d)", m ? "right" : "left", r);
            s_hand[m] = XR_NULL_HANDLE;
            return;
        }
    }
    s_hand_source = has_source;
    s_locate_hand = locate;
    LOGI("hands: ready (data source %s)", has_source ? "known" : "not told");
}

static void send_palms(XrSpace chao, XrTime xt, double agora, int foco)
{
    uint8_t d[80] = {0};
    uint16_t bits = 0;
    s_bare[0] = s_bare[1] = 0;
    if (!s_locate_hand || !foco) return;
    for (int m = 0; m < 2; m++) {
        XrHandJointLocationEXT j[XR_HAND_JOINT_COUNT_EXT];
        memset(j, 0, sizeof j);
        XrHandTrackingDataSourceStateEXT src = {.type = XR_TYPE_HAND_TRACKING_DATA_SOURCE_STATE_EXT};
        XrHandJointLocationsEXT jl = {.type = XR_TYPE_HAND_JOINT_LOCATIONS_EXT, .next = s_hand_source ? &src : NULL,
                                      .jointCount = XR_HAND_JOINT_COUNT_EXT, .jointLocations = j};
        const XrHandJointsLocateInfoEXT li = {.type = XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT, .baseSpace = chao, .time = xt};
        if (s_locate_hand(s_hand[m], &li, &jl) != XR_SUCCESS || !jl.isActive) continue;
        if (s_hand_source && (!src.isActive || src.dataSource != XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT)) continue;
        const XrHandJointLocationEXT *palm = &j[XR_HAND_JOINT_PALM_EXT];
        if (!(palm->locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)) continue;
        const float p[3] = {palm->pose.position.x, palm->pose.position.y, palm->pose.position.z};
        porf(d, 24 + 12 * m, p, 3);
        bits |= (uint16_t)(1 << m);
        s_bare[m] = 1;
    }
    static int before = -1;
    static unsigned said;
    if (bits != before && said < 40) {
        said++;
        LOGI("hands: %s", bits == 3 ? "both seen" : bits ? "one seen" : "not seen");
    }
    before = bits;
    if (!bits) return;
    memcpy(d, "FANP", 4);
    por32(d, 4, s_seq);
    por32(d, 8, atomic_load(&g_sessao));
    por16(d, 12, bits);
    por64(d, 16, (uint64_t)llround(agora * 1000.0));
    rede_para_ps5(d);
}

/* -- eye tracking: where the player looks, in the head's space ("FANG", src/cabeca.h) -- */
static XrAction a_gaze;
static XrSpace s_gaze;            /* null = this headset does not follow the eyes, or refused */
int entrada_has_gaze(void) { return s_gaze != XR_NULL_HANDLE; }

/* Whether the headset follows the eyes is what the runtime says, not the model. Before the action set is attached. */
static int gaze_supported(XrInstance in, XrSystemId sis)
{
    XrSystemEyeGazeInteractionPropertiesEXT gp = {.type = XR_TYPE_SYSTEM_EYE_GAZE_INTERACTION_PROPERTIES_EXT};
    XrSystemProperties sp = {.type = XR_TYPE_SYSTEM_PROPERTIES, .next = &gp};
    const XrResult r = xrGetSystemProperties(in, sis, &sp);
    if (r != XR_SUCCESS || !gp.supportsEyeGazeInteraction) {
        LOGI("gaze: the runtime has the extension, but no eye tracking on this headset (%d)", r);
        return 0;
    }
    return 1;
}

static void send_gaze(XrSession se, XrSpace head, XrTime xt, double agora)
{
    static int before = -1;
    static unsigned said, frames, seen;
    static double since;
    int ok = 0;
    if (!s_gaze || !g_aj.gaze) return;
    XrActionStateGetInfo gi = {.type = XR_TYPE_ACTION_STATE_GET_INFO, .action = a_gaze};
    XrActionStatePose st = {.type = XR_TYPE_ACTION_STATE_POSE};
    XrSpaceLocation l = {.type = XR_TYPE_SPACE_LOCATION};
    /* valid but not tracked is the runtime's guess (eyes shut): not sent, and the PS5 holds the last one over a blink */
    const XrSpaceLocationFlags need = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    if (xrGetActionStatePose(se, &gi, &st) == XR_SUCCESS && st.isActive && xrLocateSpace(s_gaze, head, xt, &l) == XR_SUCCESS &&
        (l.locationFlags & need) == need) {
        const XrQuaternionf q = l.pose.orientation;   /* -z of the gaze's space, turned by q */
        const float d[3] = {-2 * (q.x * q.z + q.w * q.y), -2 * (q.y * q.z - q.w * q.x), -(1 - 2 * (q.x * q.x + q.y * q.y))};
        uint8_t m[80] = {0};
        memcpy(m, "FANG", 4);
        por32(m, 4, s_seq);
        por32(m, 8, atomic_load(&g_sessao));
        por64(m, 16, (uint64_t)llround(agora * 1000.0));
        porf(m, 24, d, 3);
        rede_para_ps5(m);
        ok = 1;
    }
    frames++;
    seen += (unsigned)ok;
    if (ok != before && said < 10) {
        said++;
        LOGI("gaze: the eyes are %s", ok ? "followed" : st.isActive ? "not seen" : "not given to the app");
    }
    before = ok;
    if (agora - since > 60000) {
        if (since > 0) LOGI("gaze: eyes followed in %u of %u frames", seen, frames);
        since = agora;
        frames = seen = 0;
    }
}

/* what a controller has, for one interaction profile. Refused = that controller only; the others go on */
typedef struct { XrAction *a; const char *c; } ligacao;
static void sugerir(XrInstance in, const char *perfil, const ligacao *l, uint32_t n)
{
    XrActionSuggestedBinding sb[40];
    if (n > sizeof sb / sizeof sb[0]) return;
    for (uint32_t i = 0; i < n; i++) sb[i] = (XrActionSuggestedBinding){*l[i].a, caminho(in, l[i].c)};
    const XrInteractionProfileSuggestedBinding pb = {.type = XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING,
                                                     .interactionProfile = caminho(in, perfil), .countSuggestedBindings = n,
                                                     .suggestedBindings = sb};
    const XrResult r = xrSuggestInteractionProfileBindings(in, &pb);
    if (r != XR_SUCCESS) LOGW("controles: ligacoes recusadas em %s (%d)", perfil, r);
}

int entrada_criar(XrInstance in, XrSystemId sis, XrSession se, int frame_controls, int has_gaze)
{
    XrActionSetCreateInfo ci = {.type = XR_TYPE_ACTION_SET_CREATE_INFO, .priority = 0};
    snprintf(ci.actionSetName, sizeof ci.actionSetName, "jogo");
    snprintf(ci.localizedActionSetName, sizeof ci.localizedActionSetName, "Game");
    if (xrCreateActionSet(in, &ci, &s_conj) != XR_SUCCESS) return -1;
    s_mao[0] = caminho(in, "/user/hand/left");
    s_mao[1] = caminho(in, "/user/hand/right");
    a_pega = acao(XR_ACTION_TYPE_POSE_INPUT, "pega", "Grip");
    a_mira = acao(XR_ACTION_TYPE_POSE_INPUT, "mira", "Aim");
    a_gatilho = acao(XR_ACTION_TYPE_FLOAT_INPUT, "gatilho", "Trigger");
    a_aperto = acao(XR_ACTION_TYPE_FLOAT_INPUT, "aperto", "Squeeze");
    a_gat_toque = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "gatilho_toque", "Trigger touch");
    a_baixo = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "botao_baixo", "A or X");
    a_baixo_toque = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "botao_baixo_toque", "A or X touch");
    a_cima = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "botao_cima", "B or Y");
    a_cima_toque = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "botao_cima_toque", "B or Y touch");
    a_stick = acao(XR_ACTION_TYPE_VECTOR2F_INPUT, "analogico", "Thumbstick");
    a_stick_clique = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "analogico_clique", "Thumbstick click");
    a_stick_toque = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "analogico_toque", "Thumbstick touch");
    a_menu = acao(XR_ACTION_TYPE_BOOLEAN_INPUT, "menu", "Menu");
    a_vibrar = acao(XR_ACTION_TYPE_VIBRATION_OUTPUT, "vibrar", "Haptics");

    static const ligacao L[] = {
        {&a_pega, "/user/hand/left/input/grip/pose"},         {&a_pega, "/user/hand/right/input/grip/pose"},
        {&a_mira, "/user/hand/left/input/aim/pose"},          {&a_mira, "/user/hand/right/input/aim/pose"},
        {&a_gatilho, "/user/hand/left/input/trigger/value"},  {&a_gatilho, "/user/hand/right/input/trigger/value"},
        {&a_aperto, "/user/hand/left/input/squeeze/value"},   {&a_aperto, "/user/hand/right/input/squeeze/value"},
        {&a_gat_toque, "/user/hand/left/input/trigger/touch"}, {&a_gat_toque, "/user/hand/right/input/trigger/touch"},
        {&a_baixo, "/user/hand/left/input/x/click"},          {&a_baixo, "/user/hand/right/input/a/click"},
        {&a_baixo_toque, "/user/hand/left/input/x/touch"},    {&a_baixo_toque, "/user/hand/right/input/a/touch"},
        {&a_cima, "/user/hand/left/input/y/click"},           {&a_cima, "/user/hand/right/input/b/click"},
        {&a_cima_toque, "/user/hand/left/input/y/touch"},     {&a_cima_toque, "/user/hand/right/input/b/touch"},
        {&a_stick, "/user/hand/left/input/thumbstick"},       {&a_stick, "/user/hand/right/input/thumbstick"},
        {&a_stick_clique, "/user/hand/left/input/thumbstick/click"},
        {&a_stick_clique, "/user/hand/right/input/thumbstick/click"},
        {&a_stick_toque, "/user/hand/left/input/thumbstick/touch"},
        {&a_stick_toque, "/user/hand/right/input/thumbstick/touch"},
        {&a_menu, "/user/hand/left/input/menu/click"},
        {&a_vibrar, "/user/hand/left/output/haptic"},         {&a_vibrar, "/user/hand/right/output/haptic"},
    };
    sugerir(in, "/interaction_profiles/oculus/touch_controller", L, sizeof L / sizeof L[0]);
    /* Steam Frame: the left hand has a D-pad and View where a Touch has X, Y and Menu; the right hand has A, B, X, Y. As in Valve's own
     * translation of a Touch, the lowest button is A/X and the other three are B/Y.
     * https://partner.steamgames.com/doc/steamhardware/steamframe/input */
    static const ligacao F[] = {
        {&a_pega, "/user/hand/left/input/grip/pose"},         {&a_pega, "/user/hand/right/input/grip/pose"},
        {&a_mira, "/user/hand/left/input/aim/pose"},          {&a_mira, "/user/hand/right/input/aim/pose"},
        {&a_gatilho, "/user/hand/left/input/trigger/value"},  {&a_gatilho, "/user/hand/right/input/trigger/value"},
        {&a_aperto, "/user/hand/left/input/squeeze/value"},   {&a_aperto, "/user/hand/right/input/squeeze/value"},
        {&a_gat_toque, "/user/hand/left/input/trigger/touch"}, {&a_gat_toque, "/user/hand/right/input/trigger/touch"},
        {&a_baixo, "/user/hand/left/input/dpad_down/click"},  {&a_baixo, "/user/hand/right/input/a/click"},
        {&a_baixo_toque, "/user/hand/left/input/dpad_down/touch"}, {&a_baixo_toque, "/user/hand/right/input/a/touch"},
        {&a_cima, "/user/hand/left/input/dpad_up/click"},     {&a_cima, "/user/hand/right/input/b/click"},
        {&a_cima, "/user/hand/left/input/dpad_left/click"},   {&a_cima, "/user/hand/right/input/x/click"},
        {&a_cima, "/user/hand/left/input/dpad_right/click"},  {&a_cima, "/user/hand/right/input/y/click"},
        {&a_cima_toque, "/user/hand/left/input/dpad_up/touch"},    {&a_cima_toque, "/user/hand/right/input/b/touch"},
        {&a_cima_toque, "/user/hand/left/input/dpad_left/touch"},  {&a_cima_toque, "/user/hand/right/input/x/touch"},
        {&a_cima_toque, "/user/hand/left/input/dpad_right/touch"}, {&a_cima_toque, "/user/hand/right/input/y/touch"},
        {&a_stick, "/user/hand/left/input/thumbstick"},       {&a_stick, "/user/hand/right/input/thumbstick"},
        {&a_stick_clique, "/user/hand/left/input/thumbstick/click"},
        {&a_stick_clique, "/user/hand/right/input/thumbstick/click"},
        {&a_stick_toque, "/user/hand/left/input/thumbstick/touch"},
        {&a_stick_toque, "/user/hand/right/input/thumbstick/touch"},
        {&a_menu, "/user/hand/left/input/view/click"},
        {&a_vibrar, "/user/hand/left/output/haptic"},         {&a_vibrar, "/user/hand/right/output/haptic"},
    };
    if (frame_controls) sugerir(in, "/interaction_profiles/valve/frame_controller_valve", F, sizeof F / sizeof F[0]);
    if (has_gaze && gaze_supported(in, sis)) {
        XrActionCreateInfo gc = {.type = XR_TYPE_ACTION_CREATE_INFO, .actionType = XR_ACTION_TYPE_POSE_INPUT};
        snprintf(gc.actionName, sizeof gc.actionName, "gaze");
        snprintf(gc.localizedActionName, sizeof gc.localizedActionName, "Eye gaze");
        XrResult gr = xrCreateAction(s_conj, &gc, &a_gaze);
        if (gr == XR_SUCCESS) {
            const ligacao g[] = {{&a_gaze, "/user/eyes_ext/input/gaze_ext/pose"}};
            sugerir(in, "/interaction_profiles/ext/eye_gaze_interaction", g, 1);
            const XrActionSpaceCreateInfo gs = {.type = XR_TYPE_ACTION_SPACE_CREATE_INFO, .action = a_gaze,
                                                .poseInActionSpace = {.orientation.w = 1}};
            gr = xrCreateActionSpace(se, &gs, &s_gaze);
        }
        if (gr != XR_SUCCESS) s_gaze = XR_NULL_HANDLE;
        LOGI("gaze: this headset follows the eyes; %s (%d)", s_gaze ? "ready" : "the runtime refused it to the app", gr);
    }
    for (int m = 0; m < 2; m++) {
        XrActionSpaceCreateInfo sc = {.type = XR_TYPE_ACTION_SPACE_CREATE_INFO, .subactionPath = s_mao[m],
                                      .poseInActionSpace = {.orientation.w = 1}};
        sc.action = a_pega;
        xrCreateActionSpace(se, &sc, &s_pega[m]);
        sc.action = a_mira;
        xrCreateActionSpace(se, &sc, &s_mira[m]);
    }
    XrSessionActionSetsAttachInfo ai = {.type = XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO, .countActionSets = 1, .actionSets = &s_conj};
    const XrResult r = xrAttachSessionActionSets(se, &ai);
    if (r != XR_SUCCESS) LOGW("controles: conjunto nao ligou (%d)", r);
    return 0;
}

void entrada_nova_sessao(void)
{
    uint32_t s = 0;
    while (!s) s = arc4random();
    atomic_store(&g_sessao, s);
    s_seq = 0;
    memset(s_antes, 0, sizeof s_antes);
    memset(s_ultima, 0, sizeof s_ultima);
    s_juntos = s_options = s_pedido_centro = s_menu_desde = 0;
    s_segura = 0;
    s_tremendo[0] = s_tremendo[1] = 0;
    memset(s_hap, 0, sizeof s_hap);
    memset(&s_chord, 0, sizeof s_chord);
    pthread_mutex_lock(&g_ps5.trava);
    memset(g_ps5.envios, 0, sizeof g_ps5.envios);
    memset(g_ps5.desenhos, 0, sizeof g_ps5.desenhos);
    memset(g_ps5.giros, 0, sizeof g_ps5.giros);
    g_ps5.n_rtts = g_ps5.i_rtts = 0;
    g_ps5.eco_ms = 0;
    pthread_mutex_unlock(&g_ps5.trava);
}

/* O Horizon Call of the Mountain para e pede "segure Options" para calibrar a posicao: recentralizar no Quest segura o
 * Options por ele. So nos jogos conhecidos: nos outros o Options abre a pausa. */
#define CENTRO_OPTIONS_MS 2500
static int jogo_centraliza_com_options(void)
{
    if (!g_bib.aberto[0]) return 0;
    for (int i = 0; i < g_bib.n; i++)
        if (!strcmp(g_bib.jogos[i].id, g_bib.aberto)) return strstr(g_bib.jogos[i].nome, "Call of the Mountain") != NULL;
    return 0;
}

/* o Quest recentrou (botao Meta segurado): como o "reset" do espaco na pagina */
void entrada_recentrar(void)
{
    memset(s_antes, 0, sizeof s_antes);
    s_centrar++;
    if (jogo_centraliza_com_options()) s_pedido_centro = agora_ms() + CENTRO_OPTIONS_MS;
}

int entrada_maos_contagem(int m) { return atomic_exchange(&s_cont_maos[m], 0); }

static int booleano(XrSession se, XrAction a, int m)
{
    XrActionStateGetInfo gi = {.type = XR_TYPE_ACTION_STATE_GET_INFO, .action = a, .subactionPath = s_mao[m]};
    XrActionStateBoolean st = {.type = XR_TYPE_ACTION_STATE_BOOLEAN};
    return xrGetActionStateBoolean(se, &gi, &st) == XR_SUCCESS && st.isActive && st.currentState;
}
static float real(XrSession se, XrAction a, int m)
{
    XrActionStateGetInfo gi = {.type = XR_TYPE_ACTION_STATE_GET_INFO, .action = a, .subactionPath = s_mao[m]};
    XrActionStateFloat st = {.type = XR_TYPE_ACTION_STATE_FLOAT};
    return xrGetActionStateFloat(se, &gi, &st) == XR_SUCCESS && st.isActive ? st.currentState : 0;
}

/* a cabeca ("FAN1"), uma vez por quadro do Quest */
static void enviar_cabeca(const XrPosef *pose, int posicao, float olhos, double t, double agora)
{
    const float p[3] = {pose->position.x, pose->position.y, pose->position.z};
    const float q[4] = {pose->orientation.x, pose->orientation.y, pose->orientation.z, pose->orientation.w};
    float lin[3], ang[3];
    velocidades(2, p, q, t, lin, ang);
    uint8_t d[80] = {0};
    memcpy(d, "FAN1", 4);
    por32(d, 4, ++s_seq);
    por32(d, 8, atomic_load(&g_sessao));
    por16(d, 12, posicao ? 3 : 1);   /* 1 = giro, 2 = posicao */
    por16(d, 14, s_centrar);         /* muda quando e para centralizar */
    por64(d, 16, (uint64_t)llround(agora * 1000.0));
    porf(d, 24, p, 3);
    porf(d, 36, q, 4);
    porf(d, 52, lin, 3);
    porf(d, 64, ang, 3);
    porf(d, 76, &olhos, 1);
    pthread_mutex_lock(&g_ps5.trava);
    g_ps5.envios[s_seq & 255] = (envio_t){.seq = s_seq, .t = agora, .ecoado = 0};
    pthread_mutex_unlock(&g_ps5.trava);
    rede_para_ps5(d);
    atomic_fetch_add(&g_med.cabeca, 1);
}

/* os controles ("FANC"): um pacote por mao, sempre os dois */
static void enviar_maos(XrSession se, XrSpace chao, XrTime xt, double t, double agora, int foco)
{
    if (foco) {
        const XrActiveActionSet as = {s_conj, XR_NULL_PATH};
        XrActionsSyncInfo si = {.type = XR_TYPE_ACTIONS_SYNC_INFO, .countActiveActionSets = 1, .activeActionSets = &as};
        foco = xrSyncActions(se, &si) == XR_SUCCESS;
    }
    for (int m = 0; m < 2; m++) {
        XrActionStateGetInfo gi = {.type = XR_TYPE_ACTION_STATE_GET_INFO, .action = a_pega, .subactionPath = s_mao[m]};
        XrActionStatePose st = {.type = XR_TYPE_ACTION_STATE_POSE};
        s_presente[m] = foco && xrGetActionStatePose(se, &gi, &st) == XR_SUCCESS && st.isActive;
        XrSpaceLocation mr = {.type = XR_TYPE_SPACE_LOCATION};
        s_mira_menu[m].ok = s_presente[m] && xrLocateSpace(s_mira[m], chao, xt, &mr) == XR_SUCCESS &&
                            (mr.locationFlags & (XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT)) ==
                                (XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT);
        if (s_mira_menu[m].ok) {
            memcpy(s_mira_menu[m].p, &mr.pose.position, 12);
            memcpy(s_mira_menu[m].q, &mr.pose.orientation, 16);
        }
        s_mira_menu[m].gat = s_presente[m] ? real(se, a_gatilho, m) : 0;
    }
    {   /* o botao de menu (esquerdo): um toque abre e fecha o menu do NexoVR; segurar 1 s recentraliza */
        const int b = s_presente[0] && booleano(se, a_menu, 0);
        if (b && s_menu_desde == 0) s_menu_desde = agora;
        if (!b) {
            if (s_menu_desde > 0 && agora - s_menu_desde < 350) s_menu_borda = 1;
            s_menu_desde = 0;
        }
        const double k = b && s_menu_desde > 0 ? (agora - s_menu_desde - 250) / 850.0 : 0;
        s_segura = k < 0 ? 0 : k > 1 ? 1 : (float)k;
        if (k >= 1) {
            LOGI("controles: recentralizar (botao de menu segurado)");
            entrada_recentrar();
            entrada_toque(0, 0.5f);
            s_recentrou = 1;
            s_menu_desde = -1;
            s_segura = 0;
        }
    }
    /* A bare hand is no controller: were the runtime to pass its pinch off as a Touch, the game would see a controller that is
     * not there, with a trigger pulled by the grip on the DualSense. The menu above still takes it. */
    for (int m = 0; m < 2; m++)
        if (s_bare[m]) {
            s_presente[m] = 0;
            s_ultima[m].tem = 0;
        }
    const int menu = atomic_load(&g_menu_aberto);
    /* Os dois analogicos apertados juntos sao o Options, pelo tempo que ficarem apertados: os jogos pedem "segure Options"
     * (o Horizon Call of the Mountain, para calibrar a posicao). Antes era so um toque de 120 ms e segurar centralizava
     * (o NexoVR): nao dava para segurar. Centralizar fica no menu do NexoVR. */
    const int dois = s_presente[0] && s_presente[1] && booleano(se, a_stick_clique, 0) && booleano(se, a_stick_clique, 1);
    s_juntos = dois ? agora : 0;
    s_options = dois || agora < s_pedido_centro ? agora + 1 : 0;
    const int chord = stick_chord_game(g_bib.aberto);
    stick_chord_out ch = {0};
    if (chord) {
        const int down[2] = {s_presente[0] && booleano(se, a_stick_clique, 0), s_presente[1] && booleano(se, a_stick_clique, 1)};
        ch = stick_chord_step(&s_chord, agora, down);
        if (ch.centre && !menu) {
            LOGI("controles: recentralizar (os dois analogicos segurados)");
            entrada_recentrar();
        }
    } else
        memset(&s_chord, 0, sizeof s_chord);
    for (int m = 0; m < 2; m++) {
        uint8_t d[80] = {0};
        memcpy(d, "FANC", 4);
        por32(d, 4, s_seq);
        por32(d, 8, atomic_load(&g_sessao));
        por64(d, 16, (uint64_t)llround(agora * 1000.0));
        d[78] = d[79] = 128;
        uint16_t bits = m ? 4 : 0;
        int tem_pose = 0;
        if (s_presente[m]) {
            bits |= 2;
            const float gat = real(se, a_gatilho, m), apt = real(se, a_aperto, m);
            uint8_t bt = 0, tq = 0;
            if (gat > 0.5f) bt |= 1;
            if (apt > 0.5f) bt |= 2;
            if (booleano(se, a_baixo, m)) bt |= 4;
            if (booleano(se, a_cima, m)) bt |= 8;
            if (chord ? ch.click[m] : booleano(se, a_stick_clique, m) && !s_juntos) bt |= 16;
            if (booleano(se, a_gat_toque, m)) tq |= 1;
            if (apt > 0.05f) tq |= 2;   /* o Touch nao tem toque no aperto: vale encostar */
            if (booleano(se, a_baixo_toque, m)) tq |= 4;
            if (booleano(se, a_cima_toque, m)) tq |= 8;
            if (booleano(se, a_stick_toque, m) && !ch.quiet) tq |= 16;
            /* Options: os dois analogicos apertados (o botao de menu abre o menu do NexoVR) */
            if (m && agora < s_options) bt |= 32;
            if (!menu) {   /* com o menu aberto, nada de botao vai para o jogo */
                d[14] = bt;
                d[15] = tq;
                d[76] = byte(gat * 255.0f);
                d[77] = byte(apt * 255.0f);
            }
            XrActionStateGetInfo gi = {.type = XR_TYPE_ACTION_STATE_GET_INFO, .action = a_stick, .subactionPath = s_mao[m]};
            XrActionStateVector2f sv = {.type = XR_TYPE_ACTION_STATE_VECTOR2F};
            const int tem_eixo = xrGetActionStateVector2f(se, &gi, &sv) == XR_SUCCESS && sv.isActive;
            s_eixo_menu[m][0] = tem_eixo ? sv.currentState.x : 0.0f;
            s_eixo_menu[m][1] = tem_eixo ? sv.currentState.y : 0.0f;
            if (!menu && tem_eixo && !ch.quiet) {
                d[78] = eixo(sv.currentState.x);
                d[79] = eixo(-sv.currentState.y);   /* como no navegador: para baixo cresce */
            }
            XrSpaceVelocity vg = {.type = XR_TYPE_SPACE_VELOCITY}, vm = {.type = XR_TYPE_SPACE_VELOCITY};
            XrSpaceLocation pg = {.type = XR_TYPE_SPACE_LOCATION, .next = &vg}, mr = {.type = XR_TYPE_SPACE_LOCATION, .next = &vm};
            const XrSpaceLocationFlags ok = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
            if (xrLocateSpace(s_pega[m], chao, xt, &pg) == XR_SUCCESS && xrLocateSpace(s_mira[m], chao, xt, &mr) == XR_SUCCESS &&
                (pg.locationFlags & ok) == ok && (mr.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {
                bits |= 1;
                float p[3] = {pg.pose.position.x, pg.pose.position.y, pg.pose.position.z};
                float q[4] = {mr.pose.orientation.x, mr.pose.orientation.y, mr.pose.orientation.z, mr.pose.orientation.w};
                float lin[3], ang[3];
                velocidades(m, p, q, t, lin, ang);
                runtime_speed(&vg, &vm, lin, ang);
                co_apply(&g_aj.ctl, m, p, q, lin, ang);
                calm(lin, 0.05f, 0.35f);   /* m/s */
                calm(ang, 0.15f, 1.0f);    /* rad/s */
                porf(d, 24, p, 3);
                porf(d, 36, q, 4);
                porf(d, 52, lin, 3);
                porf(d, 64, ang, 3);
                memcpy(s_ultima[m].p, p, 12);
                memcpy(s_ultima[m].q, q, 16);
                s_ultima[m].quando = agora;
                s_ultima[m].tem = 1;
                tem_pose = 1;
            }
        }
        /* Carencia: o rastreio pisca. Se o controle "some" (rastreado 0), o jogo o esquece; entao seguramos a
           ultima pose boa (velocidade 0) enquanto o controle existe, ou por 2 s se ele sumiu. */
        if (!tem_pose && s_ultima[m].tem && (s_presente[m] || agora - s_ultima[m].quando < 2000)) {
            porf(d, 24, s_ultima[m].p, 3);
            porf(d, 36, s_ultima[m].q, 4);
            bits |= 2 | 1;
            tem_pose = 1;
        }
        if (!tem_pose) s_antes[m].tem = 0;
        if (menu && tem_pose && !atomic_load(&g_ctl_live)) {   /* our menu is open: the game's own pointer goes under the floor, or two lines show. Still
                                     tracked, so that no game stops to ask for its controllers */
            float p[3];
            const float down[4] = {-0.70710678f, 0, 0, 0.70710678f}, still[6] = {0};
            memcpy(p, d + 24, sizeof p);
            p[1] -= 3.0f;
            porf(d, 24, p, 3);
            porf(d, 36, down, 4);
            porf(d, 52, still, 6);
        }
        por16(d, 12, bits);
        atomic_fetch_add(&s_cont_maos[m], bits & 1);
        rede_para_ps5(d);
    }
}

void entrada_quadro(XrSession se, XrSpace chao, XrSpace head, XrTime xt, const XrPosef *cabeca, int posicao, float olhos, int foco)
{
    const double t = (double)xt / 1e6, agora = agora_ms();
    enviar_cabeca(cabeca, posicao, olhos, t, agora);
    send_palms(chao, xt, agora, foco);
    enviar_maos(se, chao, xt, t, agora, foco);
    if (foco) send_gaze(se, head, xt, agora);   /* after the actions were synced */
}

/* o campo de visao ("FANV"), de vez em quando: o PS5 so desenha o que aparece, com folga para virar */
void entrada_visao(const XrFovf fov[2])
{
    float lados[4] = {0};
    for (int i = 0; i < 2; i++) {
        const float e = tanf(-fov[i].angleLeft), d = tanf(fov[i].angleRight);
        const float x[4] = {i ? d : e, i ? e : d, tanf(fov[i].angleUp), tanf(-fov[i].angleDown)};
        for (int k = 0; k < 4; k++) if (x[k] > lados[k]) lados[k] = x[k];
    }
    /* Quanto a imagem passa da vista de cada lado, em graus. Ela chega ~60 ms depois da cabeca: a
     * maior virada de cada 5 s de jogo passava 7,5 graus na metade das vezes (com 5 a beira aparecia). Mais que isso custa
     * nitidez no jogo inteiro, e o que passar apaga devagar (desenho.c). O jogo desenha ate fan_campo (src/fantasma.c);
     * o que passar dele o PS5 corta. */
    static const float folga[4] = {8, 8, 5, 5};
    uint8_t m[80] = {0};
    memcpy(m, "FANV", 4);
    for (int k = 0; k < 4; k++) {
        float a = atanf(lados[k]) + folga[k] * 3.14159265f / 180.0f;
        if (a > 1.3f) a = 1.3f;
        const float v = tanf(a);
        porf(m, 24 + 4 * k, &v, 1);
    }
    const float centro = CENTRO_PADRAO, curva = 0;   /* curva 0 = a do jogo (a ponte le build/curva.txt; padrao 0) */
    porf(m, 40, &centro, 1);
    porf(m, 44, &curva, 1);
    rede_para_ps5(m);
}

/* a forca de agora vem em cada FANQ: um pulso curto, renovado enquanto durar */
static void pulso_hz(XrSession se, int m, float forca, float hz, int64_t ns)
{
    XrHapticVibration hv = {.type = XR_TYPE_HAPTIC_VIBRATION, .duration = ns, .frequency = hz > 0 ? hz : XR_FREQUENCY_UNSPECIFIED, .amplitude = forca};
    XrHapticActionInfo hi = {.type = XR_TYPE_HAPTIC_ACTION_INFO, .action = a_vibrar, .subactionPath = s_mao[m]};
    xrApplyHapticFeedback(se, &hi, (const XrHapticBaseHeader *)&hv);
}

static void pulso(XrSession se, int m, float forca, int64_t ns) { pulso_hz(se, m, forca, 0, ns); }
static void parar(XrSession se, int m)
{
    XrHapticActionInfo hi = {.type = XR_TYPE_HAPTIC_ACTION_INFO, .action = a_vibrar, .subactionPath = s_mao[m]};
    xrStopHapticFeedback(se, &hi);
}

void entrada_vibrar(XrSession se)
{
    if (s_toque_menu.mao >= 0) {
        if (s_presente[s_toque_menu.mao & 1]) pulso(se, s_toque_menu.mao & 1, s_toque_menu.forca, 14000000);
        s_toque_menu.mao = -1;
    }
    pthread_mutex_lock(&g_ps5.trava);
    const uint32_t n = g_ps5.fanq_n;
    const uint8_t v[2] = {g_ps5.vibra[0], g_ps5.vibra[1]}, hz4[2] = {g_ps5.vibra_hz4[0], g_ps5.vibra_hz4[1]};
    const int detail = g_ps5.vibra_detail;
    pthread_mutex_unlock(&g_ps5.trava);
    if (n == s_fanq_visto || !g_aj.vibrar) return;
    s_fanq_visto = n;
    const double agora = agora_ms();
    for (int m = 0; m < 2; m++) {
        if (!s_presente[m]) { s_hap[m] = (hap_hand){0}; continue; }
        if (detail) {
            const int faz = hap_step(&s_hap[m], agora, v[m], hz4[m]);
            if (faz == HAP_STOP) parar(se, m);
            if (faz != HAP_PLAY) continue;
            atomic_fetch_add(&g_med.vibrou, 1);
            pulso_hz(se, m, (float)v[m] / 255.0f, hap_hz(hz4[m]), HAP_PULSE_NS);
            continue;
        }
        if (!v[m]) { s_tremendo[m] = 0; continue; }
        if (agora - s_tremendo[m] <= 40) continue;
        s_tremendo[m] = agora;
        atomic_fetch_add(&g_med.vibrou, 1);
        pulso(se, m, (float)v[m] / 255.0f, 80000000);
    }
}
