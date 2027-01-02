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
#define FIX_FULL_ANSWERS 64u         /* the headset and tracker answers filled to the end, as a PS VR2 gives them, with nothing left from before */
#define FIX_PSVR2_VIEW   128u        /* the game is told the view of a PS VR2, the same up and down; toward the nose, as far as the headset shows */
#define FIX_VR_START     256u        /* the first VR picture waits for the targets the game draws it on (modulo/vr_start.h: one version of Village) */
#define FIX_CLEAR_PANELS 512u        /* flat panels of mode 2 (+0x30) keep their own transparency; otherwise they are drawn opaque */
#define FIX_FULL_STICKS  1024u       /* a stick pushed most of the way reads as all the way, down to 0 and up to 255 (full_stick.h) */
#define FIX_HAND_MOTION  4u          /* the hands' speed and acceleration where the game reads them (pump, stab, throw) */

typedef struct { char title[10]; uint32_t fixes; } game_fixes_t;
static const game_fixes_t k_game_fixes[] = {
    {"PPSA07411", FIX_FLAT_SCENES | FIX_EVERY_CENTRE | FIX_HAND_MOTION | FIX_ALL_LAYERS | FIX_PAD_HAPTICS},   /* Resident Evil 4, Americas: the one tested */
    {"PPSA07412", FIX_FLAT_SCENES | FIX_EVERY_CENTRE | FIX_HAND_MOTION | FIX_ALL_LAYERS | FIX_PAD_HAPTICS},   /* Resident Evil 4, Europe: the same game */
    /* Resident Evil Village, Americas. It closed when VR started, writing to a picture target that did not exist (log of 2027-01-01).
     * VR_START is for what the crash records show: it draws before those targets are written. FULL_ANSWERS and PSVR2_VIEW are
     * what Othervisor (bps2414), where this game plays, answers differently from us; with them alone it still closed. FLAT_SCENES and ALL_LAYERS: its pictures have the layers of Resident Evil 4 (5 layers; films as one flat 0x12). CLEAR_PANELS: its
     * first panel, 3.2 x 1.8 m at 2 m, stuck to the face, is of mode 2, and William saw a black box fixed in the middle of each eye.
     * EVERY_CENTRE: it asks for a second centre 48 ms after the first, and may wait for it. HAND_MOTION: the same engine as
     * Resident Evil 4. FULL_STICKS: it took turns to the right half of the time and to the left almost never, though the log shows
     * every push reaching it; the left one never read below 1 (Othervisor gives 0), and a third of the right ones stopped short of
     * 255. Known to help on a console: VR_START, CLEAR_PANELS, FULL_STICKS.
     * The system's TV picture of VR used to be refused here (bit 32, as Othervisor does), while NexoVR kept drawing in the 95 MB the
     * game gave for it. A game told no may use that memory again: the map was jumbled, and the settings, the Key Items and the health
     * bar were missing (William, 2027-01-02). Told yes, as every other game
     * is, all of them are back (the same day). */
    {"PPSA01556", FIX_VR_START | FIX_FULL_ANSWERS | FIX_PSVR2_VIEW | FIX_FLAT_SCENES | FIX_ALL_LAYERS |
                  FIX_CLEAR_PANELS | FIX_FULL_STICKS | FIX_EVERY_CENTRE | FIX_HAND_MOTION},
};

static inline uint32_t game_fixes(const char *title)
{
    for (unsigned i = 0; i < sizeof k_game_fixes / sizeof k_game_fixes[0]; i++)
        if (!strcmp(k_game_fixes[i].title, title))
            return k_game_fixes[i].fixes;
    return 0;
}
