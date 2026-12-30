/*
** d64_copies.cpp
**
** [UCZDoom] DOOM 64 line specials that copy the data of a sector or a
** line to others (220 to 223, 218, 219, 230) or set a colour of sectors
** (205 to 209). The macros use them to change a room at once: its colours,
** textures, flags, light special, or a line that becomes a switch, a passage
** or a trigger.
**
** The DOOM 64 textures of the sides and flags of the lines are kept as the
** Kex engine keeps them, and the UZDoom ones are made from them here, at load
** and after each copy.
**
** Behaviour of the Kex engine (140162740 and 1401625a0 for the copies,
** 1401628f0 for the colours; see docs/doom64/kex/kex-notes.md, "Copies"),
** compared with DOOM64-RE (P_ModifySector, P_ModifySectorColor,
** P_ModifyLineFlags, P_ModifyLineTexture, P_ModifyLineData) and Doom64EX.
** Written for UZDoom: no code is copied.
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

#include "doomdef.h"
#include "doomdata.h"
#include "p_lnspec.h"
#include "g_levellocals.h"
#include "texturemanager.h"
#include "d64_textures.h"

#include "d64_defs.h"
#include "d64_lights.h"
#include "d64_macros.h"
#include "d64_scroll.h"
#include "d64_specials.h"
#include "d64_copies.h"

// Line flags with the same meaning as in Doom; the others are translated one
// by one (D64_TranslateLineFlags) or read from FLevelLocals::Doom64LineFlags.
static constexpr uint32_t D64_ML_DOOMFLAGS = ML_BLOCKING | ML_BLOCKMONSTERS | ML_TWOSIDED | ML_DONTPEGTOP |
	ML_DONTPEGBOTTOM | ML_SECRET | ML_SOUNDBLOCK | ML_DONTDRAW | ML_MAPPED;

// Number of a side or a line in its level (side_t::Index and line_t::Index
// are only set once the map is loaded).
static unsigned D64_SideNum(const side_t *side)
{
	return unsigned(side - side->sector->Level->sides.Data());
}

static unsigned D64_LineNum(FLevelLocals *Level, const line_t *line)
{
	return unsigned(line - Level->lines.Data());
}

//==========================================================================
//
// Textures of the sides
//
//==========================================================================

FTextureID D64_TextureOfIndex(unsigned index)
{
	return Doom64Textures.Texture(index);
}

unsigned D64_GetSideTexture(const side_t *side, int part)
{
	const auto &textures = side->sector->Level->Doom64SideTextures;
	const unsigned slot = D64_SideNum(side) * 3 + part;
	return slot < textures.Size() ? textures[slot] : 0;
}

void D64_SetSideTexture(side_t *side, int part, unsigned index)
{
	FLevelLocals *Level = side->sector->Level;
	const unsigned slot = D64_SideNum(side) * 3 + part;
	if (slot >= Level->Doom64SideTextures.Size()) return;
	Level->Doom64SideTextures[slot] = (uint16_t)index;
	D64_ApplySideTextures(Level, side);
}

//==========================================================================
//
// D64_ApplySideTextures
//
// BLANK (fully transparent) is not drawn by the Kex engine, which shows what
// lies behind: the world, or the sky drawn behind the whole view
// (hw_d64sky.cpp). The section gets no texture, and the line flag
// ML2_NOMISSINGTEXFILL keeps the renderer from filling it; this holds for
// the middle of a one-sided line too, as on the edge of the title map. The
// middle texture of a two-sided line is only drawn with DRAWMASKED. Before
// the side knows its line (at load), it is taken as one-sided.
//
// The Kex engine also leaves no bullet puff on a side that has BLANK in any
// of its three textures (PTR_ShootTraverse 140179640), and a missile
// vanishes against a one-sided line with a BLANK middle (P_XYMovement
// 1401538f0): FLevelLocals::Doom64BlankSides keeps it.
//
//==========================================================================

void D64_ApplySideTextures(FLevelLocals *Level, side_t *side)
{
	const unsigned sidenum = D64_SideNum(side);
	if (sidenum * 3 + 2 >= Level->Doom64SideTextures.Size()) return;
	const unsigned top = Level->Doom64SideTextures[sidenum * 3 + side_t::top];
	const unsigned mid = Level->Doom64SideTextures[sidenum * 3 + side_t::mid];
	const unsigned bottom = Level->Doom64SideTextures[sidenum * 3 + side_t::bottom];

	side->SetTexture(side_t::top, top == D64_TEX_BLANK ? FNullTextureID() : D64_TextureOfIndex(top));
	side->SetTexture(side_t::bottom, bottom == D64_TEX_BLANK ? FNullTextureID() : D64_TextureOfIndex(bottom));

	FTextureID midtexture = mid == D64_TEX_BLANK ? FNullTextureID() : D64_TextureOfIndex(mid);
	const line_t *line = side->linedef;
	if (line != nullptr && line->sidedef[1] != nullptr)
	{
		const unsigned linenum = D64_LineNum(Level, line);
		const bool masked = linenum < Level->Doom64LineFlags.Size() && (Level->Doom64LineFlags[linenum] & D64_ML_DRAWMASKED);
		if (!masked) midtexture = FNullTextureID();
	}
	side->SetTexture(side_t::mid, midtexture);

	if (sidenum < Level->Doom64BlankSides.Size())
	{
		Level->Doom64BlankSides[sidenum] = uint8_t((top == D64_TEX_BLANK ? 1 : 0) | (bottom == D64_TEX_BLANK ? 2 : 0) |
			(mid == D64_TEX_BLANK ? 4 : 0));
	}
}

//==========================================================================
//
// D64_MiddleRange
//
// The Kex engine (1401854a0) starts from the floor and the ceiling of the
// front sector. The lower section, drawn when the back floor is higher,
// raises the bottom of the middle to that floor; the upper section, drawn
// when the back ceiling is lower and one of the ceilings is not the sky,
// brings its top down to that ceiling. A BLANK section is not drawn and cuts
// nothing (DOOM64-RE and Doom64EX cut there too). The texture is aligned to
// the same heights.
//
// UZDoom draws the middle up to a higher back ceiling, and down to a lower
// back floor, and leaves it to the planes of the front sector to hide what
// sticks out. Behind a pane, nothing hides it: the panes of DOOM64RR are the
// upper sections of thin sectors one unit high, whose far side has a wall
// texture in its middle.
//
//==========================================================================

void D64_MiddleRange(const side_t *side, bool skies, double frontceiling, double frontfloor,
	double backceiling, double backfloor, double &top, double &bottom)
{
	top = frontceiling;
	bottom = frontfloor;
	if (backceiling < frontceiling && !skies && D64_GetSideTexture(side, side_t::top) != D64_TEX_BLANK) top = backceiling;
	if (backfloor > frontfloor && D64_GetSideTexture(side, side_t::bottom) != D64_TEX_BLANK) bottom = backfloor;
}

//==========================================================================
//
// D64_TranslateLineFlags
//
// The wall rules follow the Kex engine (docs/doom64/specs.md, section 12):
// a masked middle texture repeats over the whole opening, and DONTPEGTOP
// without DONTPEGBOTTOM aligns the middle texture to height 0 instead of the
// ceiling. The upper and lower sections are drawn at their full height
// (1401854a0): from the back floor to the front floor, and from the front
// ceiling to the back ceiling, even past the other plane of the front
// sector, which UZDoom would cut (seen above a sky ceiling). The UZDoom flags
// that do not come from the DOOM 64 ones are kept.
//
//==========================================================================

void D64_TranslateLineFlags(FLevelLocals *Level, line_t *line)
{
	const unsigned linenum = D64_LineNum(Level, line);
	if (linenum >= Level->Doom64LineFlags.Size()) return;
	const uint32_t d64flags = Level->Doom64LineFlags[linenum];

	uint32_t flags = line->flags & ~(D64_ML_DOOMFLAGS | ML_BLOCKEVERYTHING | ML_WRAP_MIDTEX);
	flags |= (d64flags & D64_ML_DOOMFLAGS) | ML_DRAWFULLHEIGHT;
	if (d64flags & D64_ML_BLOCKALL) flags |= ML_BLOCKEVERYTHING;
	if ((d64flags & D64_ML_DRAWMASKED) || (Level->flags2 & LEVEL2_WRAPMIDTEX)) flags |= ML_WRAP_MIDTEX;
	line->flags = flags;

	line->flags2 = (line->flags2 & ~ML2_MIDTEX_WORLDALIGN) | ML2_NOMISSINGTEXFILL;
	if ((d64flags & (ML_DONTPEGTOP | ML_DONTPEGBOTTOM)) == ML_DONTPEGTOP) line->flags2 |= ML2_MIDTEX_WORLDALIGN;
}

//==========================================================================
//
// D64_ModifyLine
//
// The source is the first line (lowest number) whose tag is the macro
// integer; the copies go to every line whose tag is the special's, in the
// order of their numbers, as in the Kex engine:
// - 218: the flags of the source, with the TWOSIDED flag of the line kept.
//   Like the Kex engine, whose line flags also say which lines the automap
//   has seen, the line takes the seen state of the source. Then the UZDoom
//   flags, the activation of its special, the textures of its sides (a
//   middle shows or hides with DRAWMASKED), its scrolling and colours are
//   made again;
// - 219: the three textures of the front side, and those of the back side
//   when the line is two-sided or has a back side (Kex engine and Doom64EX;
//   DOOM64-RE copies the front side only). No map copies to a back side from
//   a source without one; nothing is copied then. Unlike Doom64EX, the switch
//   flags of the line are kept;
// - 230: the special word of the source (number, activation, keys, repeat);
//   the line keeps its tag.
//
//==========================================================================

static line_t *D64_FindLineFromTag(FLevelLocals *Level, int tag)
{
	for (auto &line : Level->lines)
	{
		if (Level->GetFirstLineId(&line) == tag) return &line;
	}
	return nullptr;
}

// The special word of a line now: 0 once a special that does not repeat has run.
static int D64_LineSpecialWord(const line_t *line)
{
	return line->special == Doom64_Special ? line->args[0] : 0;
}

bool D64_ModifyLine(FLevelLocals *Level, int tag, ED64ModifyLine type)
{
	line_t *src = D64_FindLineFromTag(Level, D64_MacroInteger());
	if (src == nullptr) return false;

	auto &d64flags = Level->Doom64LineFlags;
	const unsigned srcnum = D64_LineNum(Level, src);
	uint32_t srcflags = srcnum < d64flags.Size() ? d64flags[srcnum] : 0;
	srcflags = (srcflags & ~ML_MAPPED) | (src->flags & ML_MAPPED);
	const int srcword = D64_LineSpecialWord(src);
	const unsigned srcside[2] = { src->sidedef[0] != nullptr ? D64_SideNum(src->sidedef[0]) : ~0u,
		src->sidedef[1] != nullptr ? D64_SideNum(src->sidedef[1]) : ~0u };

	for (auto &line : Level->lines)
	{
		if (Level->GetFirstLineId(&line) != tag) continue;
		const unsigned linenum = D64_LineNum(Level, &line);
		if (linenum >= d64flags.Size()) continue;

		switch (type)
		{
		case D64_MODL_FLAGS:
			d64flags[linenum] = (d64flags[linenum] & ML_TWOSIDED) ? (srcflags | ML_TWOSIDED) : (srcflags & ~ML_TWOSIDED);
			D64_TranslateLineFlags(Level, &line);
			D64_SetLineSpecial(&line, D64_LineSpecialWord(&line), tag, d64flags[linenum]);
			for (auto side : line.sidedef)
			{
				if (side != nullptr) D64_ApplySideTextures(Level, side);
			}
			D64_UpdateLineScroller(Level, &line);
			Level->Doom64ColorsDirty = true;
			break;

		case D64_MODL_TEXTURES:
		{
			auto &textures = Level->Doom64SideTextures;
			auto copySide = [&](side_t *dest, unsigned from)
			{
				if (dest == nullptr || from == ~0u) return;
				const unsigned to = D64_SideNum(dest);
				if (to * 3 + 2 >= textures.Size() || from * 3 + 2 >= textures.Size()) return;
				for (int part = 0; part < 3; part++) textures[to * 3 + part] = textures[from * 3 + part];
				D64_ApplySideTextures(Level, dest);
			};
			copySide(line.sidedef[0], srcside[0]);
			if ((d64flags[linenum] & ML_TWOSIDED) || line.sidedef[1] != nullptr) copySide(line.sidedef[1], srcside[1]);
			break;
		}

		case D64_MODL_SPECIAL:
			D64_SetLineSpecial(&line, srcword, tag, d64flags[linenum]);
			break;
		}
	}
	return true;
}

// A DOOM 64 sector has a single tag, compared as it is: tag 0 included.
static int D64_SectorTag(const sector_t *sec)
{
	return sec->Level->GetFirstSectorTag(sec);
}

//==========================================================================
//
// D64_ModifySector
//
// The source is the first sector (lowest number) whose tag is the macro
// integer; the copies go to every sector whose tag is the line's, in the
// order of their numbers, as in the Kex engine. Special 221 always starts
// the light thinker of the special copied, even when the sector had the
// same special (Kex engine and Doom64EX; DOOM64-RE only when it changes).
// The colours of 222 are computed again at the end of the tic
// (D64_RefreshColors), so they show at once, without a fade.
//
//==========================================================================

bool D64_ModifySector(FLevelLocals *Level, int tag, ED64ModifySector type)
{
	const int value = D64_MacroInteger();
	sector_t *src = nullptr;
	for (auto &sec : Level->sectors)
	{
		if (D64_SectorTag(&sec) == value)
		{
			src = &sec;
			break;
		}
	}
	if (src == nullptr) return false;

	const unsigned srcnum = src->Index();
	bool done = false;
	for (auto &sec : Level->sectors)
	{
		if (D64_SectorTag(&sec) != tag) continue;
		done = true;
		const unsigned secnum = sec.Index();

		switch (type)
		{
		case D64_MODS_LIGHTS:
		{
			auto &colors = Level->Doom64SectorLights;
			for (int k = 0; k < D64_NUMSECTORLIGHTS; k++)
			{
				const unsigned dslot = secnum * D64_NUMSECTORLIGHTS + k, sslot = srcnum * D64_NUMSECTORLIGHTS + k;
				if (dslot < colors.Size() && sslot < colors.Size()) colors[dslot] = colors[sslot];
			}
			Level->Doom64ColorsDirty = true;
			break;
		}

		case D64_MODS_FLATS:
			sec.SetTexture(sector_t::ceiling, src->GetTexture(sector_t::ceiling));
			sec.SetTexture(sector_t::floor, src->GetTexture(sector_t::floor));
			break;

		case D64_MODS_SPECIAL:
			D64_SetSectorSpecial(&sec, D64_GetSectorSpecial(src));
			D64_AddSectorSpecial(&sec);
			break;

		case D64_MODS_FLAGS:
			if (secnum < Level->Doom64SectorFlags.Size() && srcnum < Level->Doom64SectorFlags.Size())
			{
				const uint16_t oldflags = Level->Doom64SectorFlags[secnum];
				Level->Doom64SectorFlags[secnum] = Level->Doom64SectorFlags[srcnum];
				D64_UpdateSectorScrollers(Level, &sec, oldflags);
			}
			break;
		}
	}
	return done;
}

//==========================================================================
//
// D64_ModifySectorColor
//
// Kex engine: colour 'which' of the sectors of the tag = macro integer, for
// 205 (floor), 206 (ceiling), 207 (things), 208 (upper walls) and 209
// (lower walls). DOOM64-RE passes the arguments the other way round (the
// macro integer picks the colour and gets a constant); Doom64EX does as the
// Kex engine. No map uses them.
//
//==========================================================================

bool D64_ModifySectorColor(FLevelLocals *Level, int tag, int which)
{
	const uint16_t value = (uint16_t)D64_MacroInteger();
	auto &colors = Level->Doom64SectorLights;
	bool done = false;
	for (auto &sec : Level->sectors)
	{
		if (D64_SectorTag(&sec) != tag) continue;
		done = true;
		const unsigned slot = sec.Index() * D64_NUMSECTORLIGHTS + which;
		if (slot < colors.Size()) colors[slot] = value;
		Level->Doom64ColorsDirty = true;
	}
	return done;
}
