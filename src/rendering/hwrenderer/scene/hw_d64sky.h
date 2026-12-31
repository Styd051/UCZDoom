/*
** hw_d64sky.h
**
** [UCZDoom] The sky of a DOOM 64 map, drawn as the Kex engine does.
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

struct HWDrawInfo;
struct FLevelLocals;
class FRenderState;

// Draws the sky of a DOOM 64 map (true when it did; false for other maps,
// which keep UZDoom's skies). The Kex engine draws it over the whole screen
// before the world, when a subsector with a sky floor or ceiling was reached
// in the last frame (HWDrawInfo::DoSubsector). A DOOM 64 map has no sky
// surfaces (HWWall::SkyPlane): the sky is only this background.
bool D64_DrawSky(HWDrawInfo *di, FRenderState &state);

// The depth where the view of a DOOM 64 map ends: the sky is seen beyond it.
// 0, no limit, for other maps.
float D64_FarClip(const FLevelLocals *Level);

// At the start of a frame: the textures of the sky that changed (the fire)
// are sent again to the GPU.
void D64_RefreshSkyTextures();
