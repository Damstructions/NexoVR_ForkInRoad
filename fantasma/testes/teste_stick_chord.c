/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Both sticks pressed as Options, in Resident Evil Village: what the game sees, every 8 ms. */
#include "../app_quest/src/stick_chord.h"
#include <stdio.h>
static int bad;
#define OK(c) do { if (!(c)) printf("WRONG line %d: %s\n", __LINE__, #c), bad = 1; } while (0)
typedef struct { int options, centre, quiet, click[2]; } seen;
/* left down from l0 to l1, right from r0 to r1; counts the steps with each thing */
static seen play(int l0, int l1, int r0, int r1)
{
    stick_chord c = {0};
    seen s = {0};
    for (int t = 0; t < 4000; t += 8) {
        const int p[2] = {t >= l0 && t < l1, t >= r0 && t < r1};
        const stick_chord_out o = stick_chord_step(&c, 1000 + t, p);
        s.options += o.options, s.centre += o.centre, s.quiet += o.quiet, s.click[0] += o.click[0], s.click[1] += o.click[1];
        OK(o.quiet == (p[0] && p[1]) && !(o.quiet && (o.click[0] || o.click[1])));
    }
    return s;
}
int main(void)
{
    seen s = play(200, 2200, 260, 2100);
    OK(s.options == 230 && s.centre == 1 && !s.click[0] && !s.click[1]);    /* held: Options, one centre, no stick ever pressed */
    s = play(200, 600, 240, 800);
    OK(s.options > 40 && !s.centre && !s.click[0] && !s.click[1]);          /* short: the pause menu, no centre */
    s = play(200, 1200, -1, -1);
    OK(!s.options && s.click[0] > 110 && !s.click[1]);                      /* one alone: pressed, a little later */
    s = play(-1, -1, 200, 240);
    OK(!s.options && s.click[1] >= 7 && s.click[1] <= 8);                   /* a quick tap is not lost */
    s = play(200, 2000, 1000, 1400);
    OK(s.options == 50 && s.click[0] > 80 && s.click[0] < 90 && !s.click[1]);   /* the right one joins: the left is not pressed again after it */
    OK(stick_chord_game("PPSA01556") && !stick_chord_game("PPSA07411") && !stick_chord_game(""));
    printf("stick_chord: %s\n", bad ? "WRONG" : "ok");
    return bad;
}
