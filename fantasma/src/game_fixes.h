/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Fixes that only some games get. A game that is not in the table runs exactly as before any of them.
 * The resident looks the title up when the game opens and tells the module inside it (mod_cabecalho.fixes -> fan_fixes).
 * To try a fix in another game, add its line; for a new fix, add a bit and test it where the behaviour changes.
 * ALL_GAMES=1 construir_residente.sh builds a trial version that gives every fix to every PS VR2 game, to find out which others
 * gain from them. A release is built without it.
 * testes/teste_fantasma.c */
#pragma once
#include <stdint.h>
#include <string.h>

#define FIX_FLAT_SCENES  1u          /* pictures without a world layer (films, panels alone) are drawn, not dropped */
#define FIX_EVERY_CENTRE 2u          /* every centre request of the game counts, and the head leaves the old centre at once */
#define FIX_ALL_LAYERS   8u          /* every layer of the picture is drawn: up to 8 registered, all the flat panels, in the game's order */
#define FIX_PAD_HAPTICS  16u         /* the controllers' detailed vibration, which the game plays as a sound: strength and frequency (pad_haptics.h) */
#define FIX_HAND_MOTION  4u          /* the hands' speed and acceleration where the game reads them (pump, stab, throw) */

#define FIX_ALL (FIX_FLAT_SCENES | FIX_EVERY_CENTRE | FIX_HAND_MOTION | FIX_ALL_LAYERS | FIX_PAD_HAPTICS)

typedef struct { char title[10]; uint32_t fixes; } game_fixes_t;
static const game_fixes_t k_game_fixes[] = {
    {"PPSA07411", FIX_FLAT_SCENES | FIX_EVERY_CENTRE | FIX_HAND_MOTION | FIX_ALL_LAYERS | FIX_PAD_HAPTICS},   /* Resident Evil 4, Americas: the one tested */
    {"PPSA07412", FIX_FLAT_SCENES | FIX_EVERY_CENTRE | FIX_HAND_MOTION | FIX_ALL_LAYERS | FIX_PAD_HAPTICS},   /* Resident Evil 4, Europe: the same game */
};

static inline uint32_t game_fixes(const char *title)
{
#ifdef FAN_ALL_GAMES
    (void)title;
    (void)k_game_fixes;
    return FIX_ALL;
#endif
    for (unsigned i = 0; i < sizeof k_game_fixes / sizeof k_game_fixes[0]; i++)
        if (!strcmp(k_game_fixes[i].title, title))
            return k_game_fixes[i].fixes;
    return 0;
}
