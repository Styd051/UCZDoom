/*
** d64_sky.h
**
** [UZDoom-64] The sky of a DOOM 64 map: which flat is the sky, the ticks of
** its effects and special 254.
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

#include "textureid.h"

struct FLevelLocals;

// Texture of a floor or ceiling from its DOOM 64 texture list entry: the
// map's sky entry is the sky (skyflatnum), BLANK no texture (the plane is
// not drawn), every other entry its own flat.
FTextureID D64_PlaneTexture(FLevelLocals *Level, unsigned index);

// The sky effects start again, at the start of a map and when a game is
// loaded, as in the Kex engine.
void D64_ResetSky(FLevelLocals *Level);

// Once a tic, while the sky is seen: the drift of the clouds, the
// lightning and the fade-in of the background.
void D64_SkyTicker(FLevelLocals *Level);

// Offsets of the clouds, in pictures (for the renderer).
void D64_GetCloudOffsets(float &x, float &y);

// Special 254: starts the fade-in of the sky's background picture (the
// logo of the title map); the special fails, as in the Kex engine.
bool D64_StartSkyFade(FLevelLocals *Level);
