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

#include "tarray.h"
#include "vectors.h"

class AActor;
class DThinker;
struct FLevelLocals;
struct line_t;
struct sector_t;

// True on a DOOM 64 map unless the setting d64_kexmoves asks for the moves of UZDoom; always in a demo.
bool D64_KexMoves(const FLevelLocals *Level);

// True for a thing with D64PHYSICS moved by these rules now: not a player who flies, swims or passes through everything, nor a
// thing of a mod that bounces, rips or hugs the floor.
bool D64_MovesExactly(const AActor *mo);

// True for a DOOM 64 player, who then thinks after everything else (D64_MovePlayers), not with the things.
bool D64_MovesLast(const DThinker *thinker);
void D64_MovePlayers(FLevelLocals *Level);

// The two halves of the move, called by P_XYMovement (returns the floor height before the move) and P_ZMovement.
double D64_XYMovement(AActor *mo);
void D64_ZMovement(AActor *mo);

// A move at once or not at all: a missile just fired, a skull just spat. What stops it is in BlockingMobj and BlockingLine.
bool D64_MoveTo(AActor *mo, const DVector2 &pos);

// Whether nothing solid stands where this missile starts; the heights do not count.
bool D64_HasRoom(AActor *mo);

// A step of a monster in one of the eight directions. True if it is done, or if it floats up or down instead. Else door is the
// closed line which stopped it, if there is one.
bool D64_Step(AActor *mo, int dir, line_t *&door);

// A floor or a ceiling moved. The things which are near enough to be looked at, in the order of the Kex engine; then for each of
// them D64_ClipHeight, false if there is not enough room any more.
void D64_FindNearSector(sector_t *sector, TArray<AActor *> &things);
bool D64_ClipHeight(AActor *mo, bool instant);

// Puts this thing on another place; a player kills what is there. False if there is no room.
bool D64_TeleportTo(AActor *mo, const DVector2 &pos);

// Side of the line on which the thing is, for a teleport.
int D64_CrossedSide(const AActor *mo, const line_t *line);

// Sector under a point, by the nodes of the map.
sector_t *D64_PointInSector(const FLevelLocals *Level, const DVector2 &pos);

// A vector and an angle with the sines and the angles of the Kex engine, or those of UZDoom when it moves the things.
DVector2 D64_Vector(const FLevelLocals *Level, DAngle angle, double length);
DAngle D64_Angle(const FLevelLocals *Level, const DVector2 &from, const DVector2 &to);

// Things are also kept in the blocks of the map, as in the Kex engine: under their centre only, the last one first.
void D64_LinkThing(AActor *mo);
void D64_UnlinkThing(AActor *mo);
