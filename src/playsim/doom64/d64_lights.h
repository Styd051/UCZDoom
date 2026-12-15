/*
** d64_lights.h
**
** [UZDoom-64] DOOM 64 sector lights: the light of each sector, the light
** specials of the sectors, line specials 17, 234 and 235.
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

#include "tarray.h"
#include "palentry.h"

struct FLevelLocals;
struct sector_t;
class FSerializer;

// The light of a DOOM 64 sector (0 to 255): the Kex engine adds light / 255
// to the texels of the sector's floor, ceiling, walls and things before their
// colour (texel + light, times colour), as UZDoom does with the additive
// colours of the sector, where it is kept as a grey.
int D64_GetSectorLight(const sector_t *sec);
void D64_SetSectorLight(sector_t *sec, int light);

// The DOOM 64 special of a sector (FLevelLocals::Doom64SectorSpecials; the
// UZDoom special of the sector stays 0).
int D64_GetSectorSpecial(const sector_t *sec);
void D64_SetSectorSpecial(sector_t *sec, int special);

// At the start of a map, once the things are spawned: the light special of
// each sector (Kex engine P_SpawnSpecials 14017e3c0).
void D64_SpawnSectorSpecials(FLevelLocals *Level);

// P_AddSectorSpecial (14017dfb0): the light thinker of the sector's special,
// or a copy of the first light of the same kind (SYNCSPECIALS).
void D64_AddSectorSpecial(sector_t *sec);

// True for the sector specials the Kex engine knows (P_AddSectorSpecial).
bool D64_IsKnownSectorSpecial(int special);

// Line specials (true when they did something): 17 (strobe the sectors of a
// tag), 234 (a light of the LIGHTS lump turns into another), 235 (the colours
// of the sectors of a tag turn into those of another sector).
bool D64_StartLightStrobing(FLevelLocals *Level, int tag);
bool D64_ChangeLightByTag(FLevelLocals *Level, int tag);
bool D64_DoSectorLightChange(FLevelLocals *Level, int tag);

// The colours shown by the light table while the morphs of 234 and 235 run
// (called by D64_UpdateColors with the table it has just computed).
void D64_ApplyLightMorphs(FLevelLocals *Level, TArray<PalEntry> &table);

// Saves the DOOM 64 map data the specials change (sector specials, sector and
// line flags, sector colours, light table), with the map.
void D64_SerializeLevel(FSerializer &arc, FLevelLocals *Level);
