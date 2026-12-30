/*
** d64_copies.h
**
** [UCZDoom] DOOM 64 line specials that copy the data of a sector to
** others (220 to 223) or set a colour of sectors (205 to 209).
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

#include "textureid.h"

struct FLevelLocals;
struct line_t;
struct side_t;

// What D64_ModifyLine copies, in the order of the Kex engine (1401625a0).
enum ED64ModifyLine
{
	D64_MODL_FLAGS,		// 218: DOOM 64 flags (TWOSIDED of the line kept)
	D64_MODL_TEXTURES,	// 219: the three textures of the front side, and of the back side
	D64_MODL_SPECIAL,	// 230: special word (activation, keys, repeat), the tag kept
};

// Copies from the first line whose tag is the macro integer (special 204) to
// every line of the tag. True when that first line exists, even without any
// line to copy to.
bool D64_ModifyLine(FLevelLocals *Level, int tag, ED64ModifyLine type);

// Texture list entry 1 (BLANK) marks a wall section that is not drawn.
static constexpr unsigned D64_TEX_BLANK = 1;

// Texture of an entry of the DOOM 64 texture list on a wall (walls are never
// the sky; floors and ceilings: D64_PlaneTexture, d64_sky.h).
FTextureID D64_TextureOfIndex(unsigned index);

// The DOOM 64 textures of the sides: entries of the texture list, kept in
// FLevelLocals::Doom64SideTextures (side_t::top, mid, bottom), as the Kex
// engine keeps them. The textures UZDoom draws come from them and from the
// line (D64_ApplySideTextures): BLANK upper and lower sections are not drawn,
// and the middle of a two-sided line only with DRAWMASKED.
unsigned D64_GetSideTexture(const side_t *side, int part);
void D64_SetSideTexture(side_t *side, int part, unsigned index);
void D64_ApplySideTextures(FLevelLocals *Level, side_t *side);

// How high the middle of a two-sided line is drawn on this side, from the
// heights of the two sectors: the opening of the front sector, less what the
// upper and lower sections cover, as in the Kex engine. 'skies': both ceilings
// are the sky. Nothing is drawn when top is not above bottom.
void D64_MiddleRange(const side_t *side, bool skies, double frontceiling, double frontfloor,
	double backceiling, double backfloor, double &top, double &bottom);

// The UZDoom flags of a line from its DOOM 64 flags (FLevelLocals::
// Doom64LineFlags), at load and when special 218 changes them. The special
// of the line is not set here (D64_SetLineSpecial).
void D64_TranslateLineFlags(FLevelLocals *Level, line_t *line);

// What D64_ModifySector copies, in the order of the Kex engine (140162740).
enum ED64ModifySector
{
	D64_MODS_LIGHTS,	// 222: the five colours
	D64_MODS_FLATS,		// 223: floor and ceiling textures
	D64_MODS_SPECIAL,	// 221: special, then its light thinker
	D64_MODS_FLAGS,		// 220: DOOM 64 flags
};

// Copies from the first sector whose tag is the macro integer (special 204)
// to every sector of the tag. True when there was at least one sector to
// copy to.
bool D64_ModifySector(FLevelLocals *Level, int tag, ED64ModifySector type);

// Specials 205 to 209: colour 'which' (D64_LIGHT_FLOOR...) of every sector
// of the tag becomes the light table entry given by the macro integer. True
// when the tag has a sector.
bool D64_ModifySectorColor(FLevelLocals *Level, int tag, int which);
