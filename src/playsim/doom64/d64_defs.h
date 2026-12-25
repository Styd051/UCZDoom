/*
** d64_defs.h
**
** [UCZDoom] Values of the DOOM 64 map format (see docs/doom64/specs.md).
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

#include <stdint.h>

// Line flags of the DOOM 64 map format (32 bits). Bits 0x1 to 0x100 have
// the same meaning as in Doom.
enum : uint32_t
{
	D64_ML_DRAWMASKED			= 0x00000200,	// draws the middle texture of a two-sided line
	D64_ML_DONTOCCLUDE			= 0x00000400,
	D64_ML_BLOCKALL				= 0x00000800,	// blocks all movement: players, monsters and missiles
	D64_ML_THINGTRIGGER			= 0x00001000,
	D64_ML_SWITCHX02			= 0x00002000,
	D64_ML_SWITCHX04			= 0x00004000,
	D64_ML_SWITCHX08			= 0x00008000,
	D64_ML_CHECKFLOORHEIGHT		= 0x00010000,
	D64_ML_SCROLLRIGHT			= 0x00020000,
	D64_ML_SCROLLLEFT			= 0x00040000,
	D64_ML_SCROLLUP				= 0x00080000,
	D64_ML_SCROLLDOWN			= 0x00100000,
	D64_ML_BLENDFULLTOP			= 0x00200000,	// colour gradient over the upper section only
	D64_ML_BLENDFULLBOTTOM		= 0x00400000,	// colour gradient over the lower section only
	D64_ML_BLENDING				= 0x00800000,	// walls use the upper and lower wall colours
	D64_ML_TRIGGERFRONT			= 0x01000000,
	D64_ML_HIDEAUTOMAPTRIGGER	= 0x02000000,
	D64_ML_INVERSEBLEND			= 0x04000000,	// with BLENDFULLTOP: inverted gradient on the upper section
	D64_ML_HMIRROR				= 0x40000000,
	D64_ML_VMIRROR				= 0x80000000,
};

// Special word of a DOOM 64 line (16 bits): the special number, the key it
// needs and how it is activated.
enum : uint16_t
{
	D64_SPECIAL_NUMBER			= 0x01FF,	// special number; 256 and up start a macro
	D64_SPECIAL_MACRO			= 0x0100,
	D64_SPECIAL_RED				= 0x0200,	// needs the red card or the red skull
	D64_SPECIAL_BLUE			= 0x0400,
	D64_SPECIAL_YELLOW			= 0x0800,
	D64_SPECIAL_KEYS			= 0x0E00,
	D64_SPECIAL_CROSS			= 0x1000,	// activated by crossing the line
	D64_SPECIAL_SHOOT			= 0x2000,	// activated by a hitscan attack
	D64_SPECIAL_USE				= 0x4000,	// activated by pressing use
	D64_SPECIAL_REPEAT			= 0x8000,	// can be activated again
};

// Sector flags of the DOOM 64 map format (16 bits).
enum : uint16_t
{
	D64_MS_REVERB				= 0x0001,
	D64_MS_REVERBHEAVY			= 0x0002,
	D64_MS_LIQUIDFLOOR			= 0x0004,
	D64_MS_SYNCSPECIALS			= 0x0008,
	D64_MS_SCROLLFAST			= 0x0010,	// floor or ceiling scrolls 3 times faster
	D64_MS_SECRET				= 0x0020,
	D64_MS_DAMAGEX5				= 0x0040,
	D64_MS_DAMAGEX10			= 0x0080,
	D64_MS_DAMAGEX20			= 0x0100,
	D64_MS_HIDESSECTOR			= 0x0200,
	D64_MS_SCROLLCEILING		= 0x0400,
	D64_MS_SCROLLFLOOR			= 0x0800,	// the floor scrolls and pushes the player
	D64_MS_SCROLLLEFT			= 0x1000,	// towards the west
	D64_MS_SCROLLRIGHT			= 0x2000,	// towards the east
	D64_MS_SCROLLUP				= 0x4000,	// towards the north
	D64_MS_SCROLLDOWN			= 0x8000,	// towards the south
};

// Sector colours: indices in the light table of the map.
enum
{
	D64_LIGHT_FLOOR,
	D64_LIGHT_CEILING,
	D64_LIGHT_THING,		// things, and the walls of lines without BLENDING
	D64_LIGHT_UPPERWALL,
	D64_LIGHT_LOWERWALL,
	D64_NUMSECTORLIGHTS
};
