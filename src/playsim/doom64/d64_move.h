/*
** d64_move.h
**
** [UCZDoom] The moves of the player as the DOOM 64 Kex engine computes them:
** whole numbers of 1/65536 of a unit, the map's own nodes and blocks, and a
** tic where the player moves last.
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

#include "vectors.h"

class AActor;
class DThinker;
struct FLevelLocals;
struct line_t;
struct sector_t;

// True on a DOOM 64 map unless the setting d64_kexmoves asks for the moves of UZDoom; always in a demo.
bool D64_KexMoves(const FLevelLocals *Level);

// True for a DOOM 64 player moved by these rules now: not one who flies, swims, or passes through everything.
bool D64_MovesExactly(const AActor *mo);

// True for a DOOM 64 player, who then thinks after everything else (D64_MovePlayers), not with the things.
bool D64_MovesLast(const DThinker *thinker);
void D64_MovePlayers(FLevelLocals *Level);

// The two halves of the move, called by P_XYMovement (returns the floor height before the move) and P_ZMovement.
double D64_XYMovement(AActor *mo);
void D64_ZMovement(AActor *mo);

// A floor or a ceiling near this player moved. D64_ClipHeight: false if there is not enough room any more.
bool D64_IsNearSector(const AActor *mo, const sector_t *sector);
bool D64_ClipHeight(AActor *mo, bool instant);

// Puts this player on another place, killing what is there. False if there is no room.
bool D64_TeleportPlayer(AActor *mo, const DVector2 &pos);

// Side of the line on which the player is, for a teleport.
int D64_CrossedSide(const AActor *mo, const line_t *line);

// Sector under a point, by the nodes of the map.
sector_t *D64_PointInSector(const FLevelLocals *Level, const DVector2 &pos);

// Things are also kept in the blocks of the map, as in the Kex engine: under their centre only, the last one first.
void D64_LinkThing(AActor *mo);
void D64_UnlinkThing(AActor *mo);
