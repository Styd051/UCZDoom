/*
** d64_things.h
**
** [UCZDoom] DOOM 64 line specials acting on things.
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

#include "tarray.h"

class AActor;
struct FLevelLocals;
struct FPlayerStart;

// Fade of the Kex engine (P_FadeMobj 140164140): a Doom64MobjFade (ZScript)
// changes the opacity of the thing by amount (out of 255) each tic up to
// alpha; a fade in then gives back the flags MF_SHOOTABLE / MF_SPECIAL of
// 'restore'; a thing faded out to 0 is removed. Macros wait for it.
void D64_StartFade(AActor *mo, int amount, int alpha, int restore);

// The things of this thing id, the oldest first, as in the list of the Kex engine.
TArray<AActor *> D64_FindThings(FLevelLocals *Level, int tid);
AActor *D64_FindTeleportDest(FLevelLocals *Level, int tid);

// Specials (Kex engine 14017a910; true when they did something):
bool D64_SpawnHeldThings(FLevelLocals *Level, int tid);		// 224
bool D64_FadeOutThings(FLevelLocals *Level, int tid);		// 242
bool D64_AllowInfighting(FLevelLocals *Level, int tid);		// 93
bool D64_AlertThings(FLevelLocals *Level, int tid, AActor *activator);	// 94
bool D64_FreezeActivator(AActor *activator, int tics);		// 233
bool D64_SilentTeleport(FLevelLocals *Level, int tid, AActor *activator);	// 249

// A player who comes from another map: as new, with the thing id of the start.
void D64_PlayerArrives(AActor *mo, const FPlayerStart *start);

// 202 (darts) and 231 (tracers) from the dart launchers of thing id tid
// (in d64_enemy.cpp, with the missiles of the monsters).
bool D64_SpawnTrapMissile(FLevelLocals *Level, int tid, bool tracer, AActor *activator);
