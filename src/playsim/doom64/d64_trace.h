/*
** d64_trace.h
**
** [UCZDoom] Trace of a DOOM 64 demo, to compare it with the original game.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#pragma once

#include <stdint.h>

struct FLevelLocals;

// Opens the file named by d64_demotrace, if there is one, and closes it.
void D64_StartTrace();
void D64_EndTrace();

// Writes the state of the game, once the player has used the word number 'word' of the demo.
void D64_TraceTic(FLevelLocals *Level, uint32_t word);
