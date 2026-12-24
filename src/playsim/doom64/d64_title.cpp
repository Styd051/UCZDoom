/*
** d64_title.cpp
**
** [UZDoom-64] The title screen of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (14013d3b0, 14013ced0; docs/doom64/kex/kex-notes.md,
** "Étape 6.6a"): its logo, gfx/Doom64_HiRes.png of Doom64.kpf, is drawn at (56, 57)
** on a screen of 320x240, 208x108 large, with an opacity of 80 out of 255. So its
** menus can be read over it. The rest of the title screen comes with step 6.8.
**
*/

#include "d64_title.h"

#include "gametexture.h"
#include "gi.h"
#include "texturemanager.h"
#include "v_draw.h"

bool D64_DrawTitle(FTextureID page)
{
	if (!(gameinfo.flags & GI_DOOM64) || page != TexMan.CheckForTexture("gfx/Doom64_HiRes.png", ETextureType::MiscPatch)) return false;

	DrawTexture(twod, TexMan.GetGameTexture(page), 56., 57., DTA_VirtualWidth, 320, DTA_VirtualHeight, 240, DTA_FullscreenScale, FSMode_ScaleToFit43,
		DTA_TopLeft, true, DTA_DestWidth, 208, DTA_DestHeight, 108, DTA_Alpha, 80 / 255., DTA_BilinearFilter, true, TAG_DONE);
	return true;
}
