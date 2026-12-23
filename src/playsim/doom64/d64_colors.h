/*
** d64_colors.h
**
** [UZDoom-64] DOOM 64 sector and wall colours.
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

#include "palentry.h"

struct FLevelLocals;
class player_t;
class F2DDrawer;

// Computes the colours of the sectors and walls of a DOOM 64 map from its
// light table (FLevelLocals::Doom64Lights) and a light factor in percent
// (the Kex engine's: brightness setting + 100; by default, the setting's).
void D64_UpdateColors(FLevelLocals *Level, float factor = -1.f);

// The colour of an entry of the light table with the light factor last used
// (without the colour morphs), and, once the thinkers of a tic are done, the
// colours computed again if the light table changed (Doom64ColorsDirty).
PalEntry D64_LightTableColor(FLevelLocals *Level, unsigned index);
void D64_RefreshColors(FLevelLocals *Level);

// Colours of a game just loaded (the light table is saved with the map).
void D64_RestoreColors(FLevelLocals *Level);

// Starts the fade-in of the light at the beginning of a DOOM 64 map.
void D64_StartFadeIn(FLevelLocals *Level);

// The Kex engine's flash colour (pickups, damage, power-ups) of a player with
// D64PHYSICS, 0 for none. The hardware renderer adds it to the scene in the
// shader, before the fog (hw_setcolor.cpp, D64SceneFlash).
PalEntry D64_FlashColor(player_t *player);

// Adds that flash colour to the 3D view drawn by the software renderer, which
// has no such shader. Called once the view is drawn, before the display
// brightness.
void D64_DrawFlash(F2DDrawer *drawer, player_t *player);

// Brightens the 3D view like the Kex engine's display brightness setting.
// Called once the view is drawn, before the status bar, automap and menus, and
// once the automap of DOOM 64 is drawn over it.
// Left out while the console player's invulnerability flash is shown, as in Kex.
void D64_DrawDisplayBrightness(F2DDrawer *drawer, player_t *player);
