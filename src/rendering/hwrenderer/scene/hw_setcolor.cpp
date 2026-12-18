/*
** hw_setcolor.cpp
**
** hardware independent part of render state.
**
**---------------------------------------------------------------------------
**
** Copyright 2000-2018 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#include "colorspace.h"
#include "g_levellocals.h"
#include "hw_cvars.h"
#include "hw_drawstructs.h"
#include "hw_lighting.h"
#include "hw_portal.h"
#include "hw_renderstate.h"

EXTERN_CVAR(Int, r_distance_cull_type)

// [UZDoom-64] DOOM 64 maps: the fog with the curve of the N64 (DOOM64-RE) instead of the Kex engine's.
CVAR(Bool, d64_n64fog, false, CVAR_ARCHIVE)

// [UZDoom-64] DOOM 64 maps: the 3-point filter of the N64 on the world, as the Kex engine draws it
// (r_filtering, on by default, 140187f30); off, UZDoom's own texture filter (gl_texture_filter).
CVAR(Bool, d64_filtering, true, CVAR_ARCHIVE)

PalEntry D64SceneFlash;	// [UZDoom-64] see hw_drawinfo.h

//==========================================================================
//
// set current light color
//
//==========================================================================
void SetColor(FRenderState &state, FLevelLocals* Level, ELightMode lightmode, int sectorlightlevel, int rellight, bool fullbright, const FColormap &cm, float alpha, bool weapon)
{
	if (fullbright)
	{
		state.SetColorAlpha(Color::str("#fff"), alpha, 0);
		if (isSoftwareLighting(lightmode)) state.SetSoftLightLevel(255);
		else state.SetNoSoftLightLevel();
	}
	else
	{
		int hwlightlevel = CalcLightLevel(lightmode, sectorlightlevel, rellight, weapon, cm.BlendFactor);
		PalEntry pe = CalcLightColor(lightmode, hwlightlevel, cm.LightColor, cm.BlendFactor);
		state.SetColorAlpha(pe, alpha, cm.Desaturation);
		if (isSoftwareLighting(lightmode)) state.SetSoftLightLevel(hw_ClampLight(sectorlightlevel + rellight), cm.BlendFactor);
		else state.SetNoSoftLightLevel();
	}
}

//==========================================================================
//
// Lighting stuff
//
//==========================================================================

EXTERN_CVAR(Float, r_visibility)

void SetShaderLight(FRenderState &state, FLevelLocals* Level, float level, float olight)
{
	const float MAXDIST = (256.f) * (r_visibility / 8.0f);
	const float THRESHOLD = 96.f;
	const float FACTOR = 0.75f;

	if (level > 0)
	{
		float lightdist, lightfactor;

		if (olight < THRESHOLD)
		{
			lightdist = (MAXDIST / 2) + (olight * MAXDIST / THRESHOLD / 2);
			olight = THRESHOLD;
		}
		else lightdist = MAXDIST;

		lightfactor = 1.f + ((olight / level) - 1.f) * FACTOR;
		if (lightfactor == 1.f) lightdist = 0.f;	// save some code in the shader
		state.SetLightParms(lightfactor, lightdist);
	}
	else
	{
		state.SetLightParms(1.f, 0.f);
	}
}


//==========================================================================
//
// Sets the fog for the current polygon
//
//==========================================================================

void SetFog(FRenderState &state, FLevelLocals* Level, ELightMode lightmode, int lightlevel, int rellight, bool fullbright, const FColormap *cmap, bool isadditive)
{
	PalEntry fogcolor;
	float fogdensity;

	if (r_distance_cull_type > 1) // even if fullbright is true
	{
		fogdensity = clamp<int> ((int)(19200.0 / Level->culldist), 1, 255); // Let minimum be 1 to set the correct flags
		if (cmap != nullptr && cmap->FadeColor != 0)
		{
			fogcolor = cmap->FadeColor;
			fogcolor.a = 0;
		}
		else
		{
			fogcolor = Level->cullcolor;
		}
	}
	else if (Level->flags&LEVEL_HASFADETABLE)
	{
		fogdensity = 70;
		fogcolor = Color::str("#808080");
	}
	else if (cmap != nullptr && !fullbright)
	{
		fogcolor = cmap->FadeColor;
		fogdensity = GetFogDensity(Level, lightmode, lightlevel, fogcolor, cmap->FogDensity, cmap->BlendFactor);
		fogcolor.a = 0;
	}
	else
	{
		fogcolor = 0;
		fogdensity = 0;
	}

	// Make fog a little denser when inside a skybox
	if (portalState.inskybox) fogdensity += fogdensity / 2;


	// no fog in enhanced vision modes!
	if ((fogdensity == 0 || gl_fogmode == 0) && r_distance_cull_type < 2)
	{
		state.EnableFog(false);
		state.SetFog(0, 0);
	}
	else
	{
		if ((lightmode == ELightMode::Doom || (isSoftwareLighting(lightmode) && cmap && cmap->BlendFactor > 0)) && fogcolor == 0)
		{
			float light = (float)CalcLightLevel(lightmode, lightlevel, rellight, false, cmap->BlendFactor);
			SetShaderLight(state, Level, light, lightlevel);
		}
		else if (lightmode == ELightMode::Build)
		{
			state.SetLightParms(0.2f * fogdensity, 1.f / 31.f);
		}
		else
		{
			state.SetLightParms(1.f, 0.f);
		}

		// For additive rendering using the regular fog color here would mean applying it twice
		// so always use black
		if (isadditive)
		{
			fogcolor = 0;
		}

		state.EnableFog(true);
		state.SetFog(fogcolor, fogdensity);

		// Korshun: fullbright fog like in software renderer.
		if (isSoftwareLighting(lightmode) && cmap && cmap->BlendFactor == 0 && Level->brightfog && fogdensity != 0 && fogcolor != 0)
		{
			state.SetSoftLightLevel(255);
		}
	}

	// [UZDoom-64] DOOM 64 maps: the fog of the Kex engine, from the map's sky (d64_sky.cpp), on
	// everything the scene draws, fullbright or not, or with the curve of the N64 (d64_n64fog);
	// black for additive rendering, as above. Before it, the shader adds the screen flash of the
	// view, as in the Kex engine; not to additive rendering either, which would add it twice.
	// The textures of the scene get the 3-point filter of the Kex engine (d64_filtering), which
	// draws the world with it, its weapon without it (140189cc0, 140191d20).
	if (Level->maptype == MAPTYPE_DOOM64)
	{
		if (r_distance_cull_type < 2)
		{
			const PalEntry color = isadditive ? PalEntry(255, 0, 0, 0) : Level->Doom64FogColor;
			if (d64_n64fog) state.SetD64Fog(color, Level->Doom64FogFactor, true);
			else state.SetD64Fog(color, Level->Doom64FogNear);
		}
		state.SetD64Flash(isadditive ? PalEntry(0) : D64SceneFlash);
		state.SetD64Filter(d64_filtering);
	}
	else
	{
		state.SetD64Flash(0);
		state.SetD64Filter(false);
	}
}
