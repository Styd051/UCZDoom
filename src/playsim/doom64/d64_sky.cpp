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
** then ((M_Random & 7) + 1) x 60 before the next. Fire (14018b360,
** 14018b5f0): the FIRE lump, each pixel shifted right by 4 (16 levels),
** spreads up on every odd tic of the map: one M_Random draw gives a place in
** the random table, then each lit pixel reads the table two by two and
** goes up one row, (1 - (r & 3)) columns aside, losing (r & 1). Written for
** UZDoom: no code is copied.
**
*/

#include "d64_sky.h"
#include "d64_copies.h"
#include "d64_skydefs.h"
#include "d64_random.h"
#include "d64_textures.h"
#include "d_player.h"
#include "filesystem.h"
#include "g_levellocals.h"
#include "m_png.h"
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

// The fire of the burning skies: 64 x 64 levels from 0 to 15, row 0 at the top. Like the Kex
// engine's, one for the whole game, set up again with each map.
static uint8_t Fire[64 * 64];
static bool FireChanged;

const uint8_t *D64_FirePixels()
{
	return Fire;
}

bool D64_TakeFireChanged()
{
	const bool changed = FireChanged;
	FireChanged = false;
	return changed;
}

// The palette indices of the FIRE lump (a paletted PNG of 64 x 64), shifted right by 4.
static void D64_StartFire()
{
	memset(Fire, 0, sizeof(Fire));
	FireChanged = true;
	const int lump = fileSystem.CheckNumForName("FIRE", FileSys::ns_global);
	if (lump < 0) return;

	auto data = fileSystem.ReadFile(lump);
	const uint8_t *p = data.bytes();
	const size_t size = data.size();
	static const uint8_t signature[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
	if (size < 33 || memcmp(p, signature, 8) || memcmp(p + 12, "IHDR", 4)) return;
	auto be32 = [&](size_t at) { return uint32_t(p[at] << 24 | p[at + 1] << 16 | p[at + 2] << 8 | p[at + 3]); };
	const uint8_t bitdepth = p[24], colortype = p[25], interlace = p[28];
	if (be32(16) != 64 || be32(20) != 64 || colortype != 3 || (bitdepth != 4 && bitdepth != 8) || interlace > 1) return;

	for (size_t pos = 8; pos + 8 <= size; pos += 12 + be32(pos))
	{
		if (memcmp(p + pos + 4, "IDAT", 4)) continue;
		auto reader = fileSystem.OpenFileReader(lump);
		reader.Seek(long(pos + 8), FileSys::FileReader::SeekSet);
		if (M_ReadIDAT(reader, Fire, 64, 64, 64, bitdepth, colortype, interlace, be32(pos)))
		{
			for (auto &pixel : Fire) pixel >>= 4;
		}
		else
		{
			memset(Fire, 0, sizeof(Fire));
		}
		return;
	}
}

static void D64_SpreadFire()
{
	int place = D64_MRandom();
	for (int x = 0; x < 64; x++)
	{
		for (int y = 1; y < 64; y++)
		{
			const uint8_t level = Fire[y * 64 + x];
			if (level == 0)
			{
				Fire[(y - 1) * 64 + x] = 0;
			}
			else
			{
				const int r = D64_RandomTableValue(place);
				place = (place + 2) & 0xff;
				Fire[(y - 1) * 64 + ((x - (r & 3) + 1) & 63)] = uint8_t(level - (r & 1));
			}
		}
	}
	FireChanged = true;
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
	if (sky != nullptr && (sky->Flags & D64_SKY_FIRE)) D64_StartFire();

	// The fog of the Kex engine (14018a830): the sky's fogfactor f (985 without a sky) and fog
	// colour (black without a sky); start 2f / ((1000 - f)(1000 + f)) of the depth / 3808, end
	// 10 times further, at most 1 (the shader takes min). A fogfactor of 1000 or more leaves no fog.
	const double f = sky != nullptr ? sky->FogFactor : 985;
	Level->Doom64FogNear = f < 1000 ? float(max(2 * f / ((1000 - f) * (1000 + f)), 1e-6)) : 2.f;
	Level->Doom64FogFactor = float(f);	// the N64 curve (d64_n64fog): hardware fog from f to 1000
	Level->Doom64FogColor = sky != nullptr ? PalEntry(255, sky->FogColor.r, sky->FogColor.g, sky->FogColor.b) : PalEntry(255, 0, 0, 0);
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

	// The fire spreads on the odd tics of the map (the Kex engine counts this tic already).
	if ((sky->Flags & D64_SKY_FIRE) && ((Level->maptime + 1) & 1)) D64_SpreadFire();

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
