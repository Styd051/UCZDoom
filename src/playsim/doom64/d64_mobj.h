/*
** d64_mobj.h
**
** [UCZDoom] DOOM 64 things: state timing ("latecall", flag D64LATECALL) and
** stuck map things.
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

class AActor;
struct line_t;
struct FLevelLocals;
struct FMapThing;
struct sector_t;

// Called by AActor::Tick when the state of a D64LATECALL thing runs out: sets
// the next state without playing its action, which waits for the end of the
// tic. Returns false if the thing has no next state: it will be removed at the
// end of the tic.
bool D64_AdvanceState(AActor *mo);

// Plays the actions and removals waiting for the end of the tic, after all the
// thinkers have run. Called each tic by P_Ticker.
void D64_RunLateCalls(FLevelLocals *Level);

// Makes the removal of a thing wait for the end of the tic.
void D64_DeferRemoval(AActor *mo);

// Called where a missile hits something while it moves: for a D64LATECALL
// missile, keeps the thing hit and makes the impact (damage, then explosion)
// wait for the end of the tic, and returns true; otherwise returns false.
bool D64_DeferMissileImpact(AActor *mo, AActor *hit);

// Kex engine (P_XYMovement 1401538f0, 140162df0): a charging skull (SKULLFLY)
// blocked while it moves bashes at the end of the tic: damage (1 to 8) x its
// damage to the thing hit, if any, then it stops and goes back to its spawn
// state. Returns false if mo has no D64LATECALL.
bool D64_DeferSkullBash(AActor *mo, AActor *hit);

// Kex engine (P_ZMovement 140153bb0): a FLOAT thing rises or sinks by its float
// speed towards its target, also while charging, when the target is within 3
// times the height between them (its own half height above the target's feet,
// approximate distance).
void D64_FloatTowardsTarget(AActor *mo);

// The explosion of a DOOM 64 missile: P_ExplodeMissile, then its first image
// shortened by 0 or 1 tic, as in the Kex engine.
void D64_ExplodeMissile(AActor *mo, line_t *line, AActor *hit);

// Vision pass of the Kex engine, before the things move: each living monster
// with D64LATECALL on the last tic of its state checks whether it sees its
// target (d64_enemy.cpp). Called each tic by P_Ticker.
void D64_UpdateSight(FLevelLocals *Level);

// Removes a solid map thing that has no room where it was spawned, as the Kex
// engine does, and returns null; otherwise returns the thing. atload: the map
// is being loaded (the players are not spawned yet in the Kex engine).
AActor *D64_RemoveIfStuck(AActor *mo, const FMapThing *mt, bool atload);

// Crushing in DOOM 64 maps (Kex engine PIT_ChangeSector 1401555f0), for a
// shootable thing that has no room while the floor or ceiling of 'sector'
// moves: in a sector of special 666, it dies at once (P_ChangeSector
// 1401557f0), whether the floor or ceiling crushes or not; otherwise a
// crushing one takes 'crush' health every 4 tics and sprays blood. Called by
// P_DoCrunch.
void D64_Crunch(AActor *thing, sector_t *sector, int crush);
