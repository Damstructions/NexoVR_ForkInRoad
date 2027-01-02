/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * FIX_FULL_STICKS. The app sends a stick as 1..255 around 128, so all the way left is 1 and never 0, and a round stick pushed a little
 * off to one side stops short of the end. A game that waits for the very end then misses it. Each way is stretched on its own: from
 * FULL_STICK_AT of 127 on, it is at the end. The middle stays where it is. testes/teste_fantasma.c */
#pragma once
#include <stdint.h>

#define FULL_STICK_AT 108            /* 85% */
static inline uint8_t full_stick(uint8_t v)
{
    const int d = v - 128, end = d < 0 ? 128 : 127;
    const int s = (d < 0 ? -d : d) * end / FULL_STICK_AT, o = s > end ? end : s;
    return (uint8_t)(d < 0 ? 128 - o : 128 + o);
}
