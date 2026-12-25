/*
** d64_features.h
**
** [UZDoom-64] The cheats of DOOM 64: the menus "Features" and "Development".
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#pragma once

class FSerializer;
class player_t;
struct FLevelLocals;

// What counts as a kill does not move ("Lock Monsters").
extern bool D64_MonstersLocked;
void D64_SerializeFeatures(FSerializer &arc);

// True, once, if the new game was asked by "Change Map": the screen fades out instead of melting.
bool D64_TakeWarpFade();

// Runs one of the cheats CHT_D64* (d_protocol.h).
void D64_DoFeature(player_t *player, int cheat);

// MAPINFO: "forcegodmode" and "clearcheats", when a level starts and when it ends.
void D64_StartMapCheats(FLevelLocals *Level);
void D64_EndMapCheats(FLevelLocals *Level);
