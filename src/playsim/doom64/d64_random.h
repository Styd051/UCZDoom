/*
** d64_random.h
**
** [UCZDoom] The random numbers of the DOOM 64 Kex engine.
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

#include "s_soundinternal.h"

class FSerializer;

// Kex engine P_Random: the play simulation (monsters, weapons, specials).
int D64_Random();

// Kex engine M_Random: the sky effects (fire, lightning).
int D64_MRandom();

// The sight and death sounds that come in pairs in the Kex engine (A_Look,
// A_Scream: P_Random & 1). A $random sound of SNDINFO is picked with a draw;
// any other sound is returned as it is, without one.
FSoundID D64_PickSound(FSoundID sound);

// Both back to 0: a map is set up (P_SetupLevel).
void D64_ClearRandom();

// Both kept by a saved game.
void D64_SerializeRandom(FSerializer &arc);

// For the console command d64_random.
int D64_RandomTableValue(int index);
int D64_RandomIndex();
int D64_MRandomIndex();
void D64_SetRandomIndex(int index);
