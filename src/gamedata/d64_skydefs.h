/*
** d64_skydefs.h
**
** [UZDoom-64] DOOM 64 sky definitions (SKYDEFS lump).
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
#include "tarray.h"
#include "textureid.h"
#include "zstring.h"

// Flags of a sky definition, with the Kex engine's values.
enum
{
	D64_SKY_CLOUD = 0x1,				// clouds over a colour gradient
	D64_SKY_THUNDER = 0x2,				// lightning flashes of the clouds
	D64_SKY_FIRE = 0x4,					// burning sky
	D64_SKY_BACKPIC = 0x8,				// a background picture (set by "backpic")
	D64_SKY_FADEINBACKGROUND = 0x10,	// the background picture fades in, started by special 254
	D64_SKY_VOID = 0x20,				// plain colour (basecolor)
};

struct FDoom64SkyDef
{
	FString Name;					// the flat that marks the sky
	int TextureIndex = -1;			// entry of that flat in the DOOM 64 texture list
	FString Pic, BackPic;
	FTextureID PicTexture, BackPicTexture;
	PalEntry FogColor = 0xff000000u;	// black, opaque
	PalEntry BaseColor = 0xff000000u;	// black, opaque
	PalEntry HighColor = 0xff000000u;	// black, opaque
	PalEntry LowColor = 0xff000000u;	// black, opaque
	int FogFactor = 0;
	uint32_t Flags = 0;
};

void D64_ParseSkyDefs();
const FDoom64SkyDef *D64_FindSkyDef(int textureIndex);	// nullptr if this texture list entry is no sky
