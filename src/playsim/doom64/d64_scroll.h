/*
** d64_scroll.h
**
** [UZDoom-64] DOOM 64 scrolling walls, floors and ceilings.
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

#include <stdint.h>

struct FLevelLocals;
class player_t;
struct line_t;
struct sector_t;

// Starts the scrolling of the walls, floors and ceilings that have the DOOM 64
// scroll flags. Called when a DOOM 64 map is loaded.
void D64_SpawnScrollers(FLevelLocals *Level);

// The scrolling of a line or of the floor and ceiling of a sector after its
// DOOM 64 flags changed (specials 218 and 220); oldflags: the sector's
// flags before the change.
void D64_UpdateLineScroller(FLevelLocals *Level, line_t *line);
void D64_UpdateSectorScrollers(FLevelLocals *Level, sector_t *sec, uint16_t oldflags);

// Pushes a player standing on a scrolling floor. Called each tic for every
// player; does nothing outside DOOM 64 maps.
void D64_PlayerInSpecialSector(player_t *player);

// Moves the two layers of the liquid floors (Level->Doom64LiquidScroll). Called
// each tic; does nothing outside DOOM 64 maps.
void D64_UpdateLiquids(FLevelLocals *Level);
