/*
** hw_d64sky.h
**
** [UZDoom-64] The sky of a DOOM 64 map, drawn as the Kex engine does.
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

struct HWDrawInfo;
class FRenderState;

// Draws the sky of a DOOM 64 map (true when it did; false for other maps,
// which keep UZDoom's skies). The Kex engine draws it over the whole screen
// before the world when a sky surface was seen in the last frame
// ('background', before the scene), so that the void shows it too; the sky
// portal draws it again where the sky surfaces are, and marks it as seen.
bool D64_DrawSky(HWDrawInfo *di, FRenderState &state, bool background);

// At the start of a frame: the textures of the sky that changed (the fire)
// are sent again to the GPU.
void D64_RefreshSkyTextures();
