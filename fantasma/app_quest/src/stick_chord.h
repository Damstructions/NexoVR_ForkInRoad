/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Both thumbsticks pressed together are the Options button. In Resident Evil Village the game must not see the sticks themselves
 * meanwhile (William's idea): its tutorial asks to hold Options, and two pressed sticks also run, crouch, walk and turn.
 * - While both are down, the game gets Options and two sticks at rest: not pressed, not touched, not tilted.
 * - When one is let go, Options ends and both sticks tilt again. The one still down only counts as pressed after it is let go too.
 * - One stick alone is held back for CHORD_WAIT_MS, as two thumbs never land together. A shorter press still goes through.
 * - Held for CHORD_CENTRE_MS, it centres, once: on a PS5 the system does that while Options is held, and tells the game.
 * testes/teste_stick_chord.c */
#pragma once
#include <string.h>

#define CHORD_WAIT_MS   100.0
#define CHORD_TAP_MS    60.0         /* how long a short press lasts for the game: over two of its pictures */
#define CHORD_CENTRE_MS 1000.0

typedef struct {
    int both, centred, was[2], spent[2];
    double since, down[2], tap[2];
} stick_chord;
typedef struct { int options, centre, quiet, click[2]; } stick_chord_out;

static inline int stick_chord_game(const char *id) { return !strcmp(id, "PPSA01556"); }

static inline stick_chord_out stick_chord_step(stick_chord *c, double now, const int pressed[2])
{
    stick_chord_out o = {0};
    const int both = pressed[0] && pressed[1];
    for (int m = 0; m < 2; m++) {
        if (pressed[m] && !c->was[m]) c->down[m] = now;
        if (!pressed[m]) {
            if (c->was[m] && !c->spent[m] && now - c->down[m] < CHORD_WAIT_MS) c->tap[m] = now + CHORD_TAP_MS;
            c->spent[m] = 0;
        }
        c->was[m] = pressed[m];
    }
    if (both && !c->both) c->since = now, c->centred = 0;
    c->both = both;
    if (both) {
        c->spent[0] = c->spent[1] = 1;
        c->tap[0] = c->tap[1] = 0;
        o.options = o.quiet = 1;
        if (!c->centred && now - c->since >= CHORD_CENTRE_MS) o.centre = c->centred = 1;
        return o;
    }
    for (int m = 0; m < 2; m++)
        o.click[m] = (pressed[m] && !c->spent[m] && now - c->down[m] >= CHORD_WAIT_MS) || now < c->tap[m];
    return o;
}
