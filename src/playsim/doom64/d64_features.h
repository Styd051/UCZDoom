/*
** d64_features.h
**
** [UZDoom-64] The cheats of DOOM 64: the menu "Features".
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

class player_t;
struct FLevelLocals;

// Runs one of the cheats CHT_D64* (d_protocol.h).
void D64_DoFeature(player_t *player, int cheat);

// MAPINFO: "forcegodmode" and "clearcheats", when a level starts and when it ends.
void D64_StartMapCheats(FLevelLocals *Level);
void D64_EndMapCheats(FLevelLocals *Level);
