/*
** v_palette.cpp
**
** Automatic colormap generation for "colored lights", etc.
**
**---------------------------------------------------------------------------
**
** Copyright 1998-2016 Marisa Heit
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

#include "g_level.h"


#include "v_video.h"
#include "filesystem.h"
#include "i_video.h"
#include "c_dispatch.h"
#include "st_stuff.h"
#include "g_levellocals.h"
#include "m_png.h"
#include "v_colortables.h"
#include "gi.h"

using namespace FileSys;

/* Current color blending values */
int		BlendR, BlendG, BlendB, BlendA;


//==========================================================================
//
// [UCZDoom] DOOM 64 has no global palette: every graphic carries its own
// palette and is drawn in true color. The engine still needs a 256-color
// palette for its own work (translations, fonts, color matching, software
// renderer), so build a neutral one: black, a 6x6x6 color cube and a
// 40-step gray ramp. Same values as tools/doom64/gen_palette.py.
//
//==========================================================================

static void BuildDoom64Palette(uint8_t *pal)
{
	static const uint8_t levels[6] = { 0, 51, 102, 153, 204, 255 };
	int i = 0;

	for (int r = 0; r < 6; r++)
	{
		for (int g = 0; g < 6; g++)
		{
			for (int b = 0; b < 6; b++, i++)
			{
				pal[i * 3 + 0] = levels[r];
				pal[i * 3 + 1] = levels[g];
				pal[i * 3 + 2] = levels[b];
			}
		}
	}
	for (int step = 1; step <= 40; step++, i++)
	{
		// round(step * 255 / 41); never exactly halfway since 41 is odd.
		uint8_t gray = uint8_t((step * 255 * 2 + 41) / 82);
		pal[i * 3 + 0] = pal[i * 3 + 1] = pal[i * 3 + 2] = gray;
	}
	assert(i == 256);
}


void InitPalette ()
{
	uint8_t pal[768];

	if ((gameinfo.flags & GI_DOOM64) && fileSystem.CheckNumForName("PLAYPAL") < 0)
	{
		// A PLAYPAL supplied by a mod still takes precedence.
		BuildDoom64Palette(pal);
	}
	else
	{
		ReadPalette(fileSystem.GetNumForName("PLAYPAL"), pal);
	}

	GPalette.Init(NUM_TRANSLATION_TABLES, nullptr);
	GPalette.SetPalette (pal, -1);

	int lump = fileSystem.CheckNumForName("COLORMAP");
	if (lump == -1) lump = fileSystem.CheckNumForName("COLORMAP", ns_colormaps);
	if (lump != -1)
	{
		FileData cmap = fileSystem.ReadFile(lump);
		auto cmapdata = cmap.bytes();
		GPalette.GenerateGlobalBrightmapFromColormap(cmapdata, 32);
		MakeGoodRemap((uint32_t*)GPalette.BaseColors, GPalette.Remap, cmapdata + 7936);	// last entry in colormap
	}
	else
		MakeGoodRemap ((uint32_t*)GPalette.BaseColors, GPalette.Remap);

	ColorMatcher.SetPalette ((uint32_t *)GPalette.BaseColors);

	if (GPalette.Remap[0] == 0)
	{ // No duplicates, so settle for something close to color 0
		GPalette.Remap[0] = BestColor ((uint32_t *)GPalette.BaseColors,
			GPalette.BaseColors[0].r, GPalette.BaseColors[0].g, GPalette.BaseColors[0].b, 1, 255);
	}
	GPalette.BaseColors[0] = 0;

	// Colormaps have to be initialized before actors are loaded,
	// otherwise Powerup.Colormap will not work.
	R_InitColormaps ();
	BuildTransTable (GPalette.BaseColors);

}
