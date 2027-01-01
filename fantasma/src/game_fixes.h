/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Fixes that only some games get. A game that is not in the table runs exactly as before any of them.
 * The resident looks the title up when the game opens and tells the module inside it (mod_cabecalho.fixes -> fan_fixes).
 * To try a fix in another game, add its line; for a new fix, add a bit and test it where the behaviour changes.
 * testes/teste_game_fixes.c */
#pragma once
#include <stdint.h>
#include <string.h>

#define FIX_FLAT_SCENES  1u          /* pictures without a world layer (films, panels alone) are drawn, not dropped */
#define FIX_EVERY_CENTRE 2u          /* every centre request of the game counts, and the head leaves the old centre at once */
#define FIX_ALL_LAYERS   8u          /* every layer of the picture is drawn: up to 8 registered, all the flat panels, in the game's order */
#define FIX_PAD_HAPTICS  16u         /* the controllers' detailed vibration, which the game plays as a sound: strength and frequency (pad_haptics.h) */
#define FIX_OWN_TV       32u         /* the system's TV picture of VR is refused, as it does not run here: the game keeps drawing the TV itself */
#define FIX_FULL_ANSWERS 64u         /* the headset and tracker answers filled to the end, as a PS VR2 gives them, with nothing left from before */
#define FIX_PSVR2_VIEW   128u        /* the game is told the view of a PS VR2, never more, and the same up and down: it may count on both */
#define FIX_NO_LOAN      256u        /* only for trials (TRIAL=1): the memory the game reserves for the headset is left alone, so there may be no picture */
#define FIX_HAND_MOTION  4u          /* the hands' speed and acceleration where the game reads them (pump, stab, throw) */

typedef struct { char title[10]; uint32_t fixes; } game_fixes_t;
static const game_fixes_t k_game_fixes[] = {
    {"PPSA07411", FIX_FLAT_SCENES | FIX_EVERY_CENTRE | FIX_HAND_MOTION | FIX_ALL_LAYERS | FIX_PAD_HAPTICS},   /* Resident Evil 4, Americas: the one tested */
    {"PPSA07412", FIX_FLAT_SCENES | FIX_EVERY_CENTRE | FIX_HAND_MOTION | FIX_ALL_LAYERS | FIX_PAD_HAPTICS},   /* Resident Evil 4, Europe: the same game */
    /* Resident Evil Village, Americas. It closed when VR started, writing to a picture target that did not exist (log of 2027-01-01).
     * OWN_TV, FULL_ANSWERS and PSVR2_VIEW are what Othervisor (bps2414), where this game plays, answers differently from us. With the
     * first two it still closed, in the code that prepares each eye's 2000x2040 picture. FLAT_SCENES and ALL_LAYERS: its pictures have the layers of Resident Evil 4 (5 layers; films as one flat 0x12). Still to be confirmed on a console. */
    {"PPSA01556", FIX_OWN_TV | FIX_FULL_ANSWERS | FIX_PSVR2_VIEW | FIX_FLAT_SCENES | FIX_ALL_LAYERS},
};

/* Trial builds (TRIAL=1): every time the game crashes, the next start of it tries something else. */
static inline uint32_t game_fixes_trial(uint32_t fixes, unsigned crashes)
{
    if (!(fixes & FIX_PSVR2_VIEW))
        return fixes;
    return crashes % 3 == 1 ? fixes | FIX_NO_LOAN : crashes % 3 == 2 ? fixes & ~FIX_OWN_TV : fixes;
}

static inline uint32_t game_fixes(const char *title)
{
    for (unsigned i = 0; i < sizeof k_game_fixes / sizeof k_game_fixes[0]; i++)
        if (!strcmp(k_game_fixes[i].title, title))
            return k_game_fixes[i].fixes;
    return 0;
}
