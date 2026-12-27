/*
** d64_statscreen.cpp
**
** [UCZDoom] The statistics screen of DOOM 64: what its script needs.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The screen is Doom64KexStatusScreen (filter/doom64/zscript/ui/statscreen/
** doom64_statscreen.zs). Behaviour of the Kex engine: start 1401415a0, tic
** 1401418b0, drawing 140141d20, picture 140140690 and 1400a6730; see
** docs/doom64/kex/kex-notes.md, "Étape 6.4b".
**
*/

#include "d64_statscreen.h"

#include "c_console.h"
#include "c_cvars.h"
#include "dobject.h"
#include "doomstat.h"
#include "gametexture.h"
#include "menustate.h"
#include "screenjob.h"
#include "texturemanager.h"
#include "v_2ddrawer.h"
#include "v_draw.h"
#include "vm.h"

// The statistics screen of the Kex engine (false: that of UZDoom).
CVAR(Bool, d64_statscreen, true, CVAR_ARCHIVE)

FName D64_StatusScreenClass(FName screenclass)
{
	return !d64_statscreen && screenclass == FName("Doom64KexStatusScreen") ? FName(NAME_DoomStatusScreen) : screenclass;
}

//==========================================================================
//
// The Kex engine opens no menu over its statistics (1401415a0 clears the
// flag 1404af83d that allows them). The console can always be used.
//
//==========================================================================

bool D64_ScreenBlocksMenu()
{
	if (gamestate != GS_CUTSCENE || cutscene.runner == nullptr || menuactive != MENU_Off || ConsoleState != c_up) return false;

	IFVIRTUALPTRNAME(cutscene.runner, NAME_ScreenJobRunner, D64BlocksMenu)
	{
		int result = 0;
		VMValue param[] = { cutscene.runner };
		VMReturn ret(&result);
		VMCall(func, param, 1, &ret, 1);
		return !!result;
	}
	return false;
}

//==========================================================================
//
// Screen.D64DrawBackground
//
// A picture as high as the screen, in its own proportions, centered, and
// smoothed whatever the options. Its colors are multiplied by 'light' / 255.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(_Screen, D64DrawBackground)
{
	PARAM_PROLOGUE;
	PARAM_INT(id);
	PARAM_INT(light);
	PARAM_FLOAT(alpha);

	if (!twod->HasBegun2D()) ThrowAbortException(X_OTHER, "Attempt to draw to screen outside a draw function");

	auto tex = TexMan.GetGameTexture(FSetTextureID(id));
	if (tex == nullptr || !tex->isValid()) return 0;

	const double width = tex->GetDisplayWidth(), height = tex->GetDisplayHeight();
	const double scale = min(twod->GetWidth() / width, twod->GetHeight() / height);
	const unsigned count = twod->mData.Size();
	DrawTexture(twod, tex, (twod->GetWidth() - width * scale) / 2, (twod->GetHeight() - height * scale) / 2, DTA_TopLeft, true,
		DTA_DestWidthF, width * scale, DTA_DestHeightF, height * scale, DTA_Color, MAKEARGB(255, light, light, light), DTA_Alpha, alpha, TAG_DONE);
	if (twod->mData.Size() > count) twod->mData.Last().mFlags |= F2DDrawer::DTF_Linear;
	return 0;
}
