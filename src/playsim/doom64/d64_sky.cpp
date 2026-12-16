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
** + 8 a tic up to 255. Clouds scroll with the view: X - (cos >> 14) and
** Y + (sin >> 13) a tic, in 1/4096 of the picture, never reset. Lightning
** (14018b9e0): a countdown from 180, - 2 a tic; then sound 81 or 82
** (M_Random), and 6 flashes that add 8 to the red and green of the
** gradient colours, then take it back, each (M_Random & 7) + 1 tics apart;
** then ((M_Random & 7) + 1) x 60 before the next. Written for UZDoom: no
** code is copied.
**
*/

#include "d64_sky.h"
#include "d64_copies.h"
#include "d64_skydefs.h"
#include "d64_random.h"
#include "d64_textures.h"
#include "d_player.h"
#include "g_levellocals.h"
#include "r_sky.h"
#include "s_sound.h"

#include <math.h>

// Offsets of the clouds, in 1/4096 of the picture (14 bits). The Kex engine never resets them.
static int CloudOffsetX, CloudOffsetY;

void D64_GetCloudOffsets(float &x, float &y)
{
	x = CloudOffsetX / 4096.f;
	y = CloudOffsetY / 4096.f;
}

// Sine of Doom's fine angles (8192 a turn) in 16.16, as the table of the Kex engine (filled when it
// starts, not stored in the executable); vanilla Doom's formula.
static int D64_FineSine(unsigned index)
{
	return int(sin((double(index & 8191) + 0.5) * 2 * M_PI / 8192) * 65536.);
}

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
	Level->Doom64ThunderTics = 180;
	Level->Doom64ThunderFlash = 0;
	const FDoom64SkyDef *sky = D64_FindSkyDef(Level->Doom64SkyIndex);
	Level->Doom64SkyHigh = sky != nullptr ? sky->HighColor : PalEntry(0);
	Level->Doom64SkyLow = sky != nullptr ? sky->LowColor : PalEntry(0);
}

//==========================================================================
//
// Lightning (14018b9e0): red and green of both gradient colours + 8 or
// - 8, kept between 0 and 255; blue and alpha unchanged.
//
//==========================================================================

static void D64_FlashColor(PalEntry &color, int step)
{
	color.r = uint8_t(clamp(int(color.r) + step, 0, 255));
	color.g = uint8_t(clamp(int(color.g) + step, 0, 255));
}

static void D64_ThunderTicker(FLevelLocals *Level)
{
	static const char *const thunder[2] = { "doom64/sky/thunder1", "doom64/sky/thunder2" };

	Level->Doom64ThunderTics -= 2;
	if (Level->Doom64ThunderTics > 0) return;

	if (Level->Doom64ThunderFlash == 0)
	{
		// The first flash: a thunderclap from no place; the Kex engine then skips one draw.
		S_Sound(CHAN_AUTO, CHANF_NONE, thunder[D64_MRandom() & 1], 1, ATTN_NONE);
		D64_MRandom();
	}
	else if (Level->Doom64ThunderFlash > 5)
	{
		Level->Doom64ThunderTics = ((D64_MRandom() & 7) + 1) * 60;
		Level->Doom64ThunderFlash = 0;
		return;
	}

	const int step = (Level->Doom64ThunderFlash & 1) ? -8 : 8;
	D64_FlashColor(Level->Doom64SkyHigh, step);
	D64_FlashColor(Level->Doom64SkyLow, step);
	Level->Doom64ThunderFlash++;
	Level->Doom64ThunderTics = (D64_MRandom() & 7) + 1;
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

	if (sky->Flags & D64_SKY_CLOUD)
	{
		// The clouds drift with the view of the last frame (viewcos and viewsin of the Kex engine).
		AActor *camera = players[consoleplayer].camera;
		const unsigned angle = camera != nullptr ? unsigned(camera->Angles.Yaw.BAMs()) >> 19 : 0;
		CloudOffsetX = (CloudOffsetX - (D64_FineSine(angle + 2048) >> 14)) & 0x3fff;
		CloudOffsetY = ((D64_FineSine(angle) >> 13) + CloudOffsetY) & 0x3fff;
		if (sky->Flags & D64_SKY_THUNDER) D64_ThunderTicker(Level);
	}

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
