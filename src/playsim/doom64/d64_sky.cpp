/*
** d64_sky.cpp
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
** Behaviour of the Kex engine (notes in docs/doom64/kex): when a map is
** loaded, the last sector whose ceiling flat has a SKYDEFS entry chooses
** the sky (P_LoadSectors). Only that texture list entry is the sky, on
** ceilings and floors; the other sky flats stay ordinary flats. The sky is
** drawn behind the world (hw_d64sky.cpp) and its effects tick only while
** it was seen. Special 254 starts the fade-in of the background picture,
** + 8 a tic up to 255. Written for UZDoom: no code is copied.
**
*/

#include "d64_sky.h"
#include "d64_copies.h"
#include "d64_skydefs.h"
#include "d64_textures.h"
#include "g_levellocals.h"
#include "r_sky.h"

//==========================================================================
//
// D64_PlaneTexture
//
//==========================================================================

FTextureID D64_PlaneTexture(FLevelLocals *Level, unsigned index)
{
	if (int(index) == Level->Doom64SkyIndex) return skyflatnum;
	// The Kex engine draws floors and ceilings with their transparency (140186e40): BLANK, fully
	// transparent, shows what lies behind, the sky drawn behind the view. Without a texture,
	// UZDoom does not draw the plane.
	if (index == D64_TEX_BLANK) return FNullTextureID();
	return Doom64Textures.Texture(index);
}

//==========================================================================
//
// D64_ResetSky
//
//==========================================================================

void D64_ResetSky(FLevelLocals *Level)
{
	Level->Doom64SkyFade = 0;
	Level->Doom64SkyFadeOn = false;
	Level->Doom64SkyVisible = false;
}

//==========================================================================
//
// D64_SkyTicker
//
//==========================================================================

void D64_SkyTicker(FLevelLocals *Level)
{
	if (Level->maptype != MAPTYPE_DOOM64 || !Level->Doom64SkyVisible) return;
	const FDoom64SkyDef *sky = D64_FindSkyDef(Level->Doom64SkyIndex);
	if (sky == nullptr) return;

	if ((sky->Flags & D64_SKY_FADEINBACKGROUND) && Level->Doom64SkyFadeOn)
	{
		Level->Doom64SkyFade += 8;
		if (Level->Doom64SkyFade > 255)
		{
			Level->Doom64SkyFade = 255;
			Level->Doom64SkyFadeOn = false;
		}
	}
}

//==========================================================================
//
// D64_StartSkyFade
//
//==========================================================================

bool D64_StartSkyFade(FLevelLocals *Level)
{
	Level->Doom64SkyFadeOn = true;
	return false;
}
