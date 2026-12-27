/*
** d64_story.cpp
**
** [UCZDoom] The story texts and the end of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The screens are Doom64StoryScreen and Doom64CastScreen (filter/doom64/zscript/
** ui/intermission/doom64_story.zs and doom64_cast.zs). What the Kex engine shows after the statistics (1401418b0,
** 14013e5c0, 140140d70; docs/doom64/kex/kex-notes.md, "Étape 6.5a"):
** - the text to enter the cluster of the next map, or else the text to leave the
**   cluster of the map just finished;
** - the game ends when the next map does not exist: MAP28 and MAP39 have a text to
**   leave their cluster, MAP40 has none and goes back to the title;
** - the cast follows a text to leave a cluster, if it goes up ('scrolltextend';
**   14013eb40), even if there is a next map: it never ends.
** Which text is shown follows the rule of UZDoom, the same for the maps of the
** game: the Kex engine only looks at the cluster of the next map if it has one.
**
*/

#include "d64_story.h"

#include "am_map.h"
#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d64_menus.h"
#include "d64_title.h"
#include "d64_wipe.h"
#include "d_event.h"
#include "d_main.h"
#include "dobject.h"
#include "doomstat.h"
#include "filesystem.h"
#include "g_levellocals.h"
#include "g_mapinfo.h"
#include "gametexture.h"
#include "gi.h"
#include "gstrings.h"
#include "s_sound.h"
#include "screenjob.h"
#include "texturemanager.h"
#include "v_2ddrawer.h"
#include "v_draw.h"
#include "vm.h"

EXTERN_CVAR(Bool, d64_filtering)

// The story texts of the Kex engine (false: the text screen of UZDoom).
CVAR(Bool, d64_storyscreen, true, CVAR_ARCHIVE)

static const cluster_info_t *StoryCluster;	// of the text to show
static bool StoryLeaves;					// its text to leave it, not to enter it

bool D64_FindStory(FLevelLocals *Level, const char *nextlevel)
{
	StoryCluster = nullptr;
	if (!(gameinfo.flags & GI_DOOM64) || !d64_storyscreen || deathmatch || (Level->flags & LEVEL_CHANGEMAPCHEAT)) return false;

	// What the MAPINFO of a mod asks for this map stays with UZDoom: its own texts and end sequences.
	const level_info_t *info = Level->info;
	const bool ending = strncmp(nextlevel, "enDSeQ", 6) == 0;
	if (ending && strtoll(nextlevel + 6, nullptr, 16) != gameinfo.DefaultEndSequence.GetIndex()) return false;
	if (info->ExitMapTexts.CheckKey(Level->flags3 & LEVEL3_EXITSECRETUSED ? NAME_Secret : NAME_Normal) != nullptr
		|| info->ExitMapTexts.CheckKey(nextlevel) != nullptr) return false;
	if (info->flags2 & LEVEL2_NOCLUSTERTEXT) return true;

	const cluster_info_t *left = FindClusterInfo(Level->cluster);
	if (!ending)
	{
		const cluster_info_t *entered = FindClusterInfo(FindLevelInfo(nextlevel)->cluster);
		if (entered == left) return true;
		if (entered->EnterText.IsNotEmpty())
		{
			StoryCluster = entered;
			StoryLeaves = false;
			return true;
		}
	}
	if (left->ExitText.IsNotEmpty())
	{
		StoryCluster = left;
		StoryLeaves = true;
	}
	return true;
}

static FString StoryText()
{
	const FString &text = StoryLeaves ? StoryCluster->ExitText : StoryCluster->EnterText;
	if (StoryCluster->flags & (StoryLeaves ? CLUSTER_LOOKUPEXITTEXT : CLUSTER_LOOKUPENTERTEXT)) return GStrings.GetString(text.GetChars());
	if (StoryCluster->flags & (StoryLeaves ? CLUSTER_EXITTEXTINLUMP : CLUSTER_ENTERTEXTINLUMP))
	{
		const int lump = fileSystem.CheckNumForFullName(text.GetChars(), true);
		return lump > 0 ? GetStringFromLump(lump) : FStringf("Unknown text lump '%s'", text.GetChars());
	}
	return text;
}

void D64_AppendStory(DObject *runner, bool fromscreen)
{
	if (StoryCluster == nullptr) return;

	const FString text = StoryText();
	VMFunction *func = LookupFunction("Doom64StoryScreen.Append", false);
	VMValue params[] = { runner, &text, &StoryCluster->FinaleFlat, &StoryCluster->MessageMusic, StoryCluster->musicorder, StoryCluster->d64.ScrollTextEnd, fromscreen };
	VMCall(func, params, countof(params), nullptr, 0);

	if (StoryLeaves && StoryCluster->d64.ScrollTextEnd)
	{
		func = LookupFunction("Doom64CastScreen.Append", false);
		VMCall(func, params, 1, nullptr, 0);
		D64_UnlockLostLevels();
	}
	StoryCluster = nullptr;
}

//==========================================================================
//
// Screen.D64DrawSprite
//
// A sprite on a screen of 320x240, as the Kex engine draws those of its cast
// (14013fbb0): the 3-point filter of the world, its colors multiplied by
// 'light' / 255.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(_Screen, D64DrawSprite)
{
	PARAM_PROLOGUE;
	PARAM_INT(id);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_BOOL(flip);
	PARAM_INT(light);
	PARAM_FLOAT(alpha);
	PARAM_FLOAT(scalex);
	PARAM_FLOAT(scaley);

	if (!twod->HasBegun2D()) ThrowAbortException(X_OTHER, "Attempt to draw to screen outside a draw function");

	auto tex = TexMan.GetGameTexture(FSetTextureID(id));
	if (tex == nullptr || !tex->isValid()) return 0;

	const unsigned count = twod->mData.Size();
	DrawTexture(twod, tex, x, y, DTA_VirtualWidth, 320, DTA_VirtualHeight, 240, DTA_FullscreenScale, FSMode_ScaleToFit43,
		DTA_DestWidthF, tex->GetDisplayWidth() * scalex, DTA_DestHeightF, tex->GetDisplayHeight() * scaley, DTA_FlipX, flip, DTA_FlipOffsets, true,
		DTA_Color, MAKEARGB(255, light, light, light), DTA_Alpha, alpha, TAG_DONE);
	if (d64_filtering && twod->mData.Size() > count) twod->mData.Last().mFlags |= F2DDrawer::DTF_D64Filter;
	return 0;
}

//==========================================================================
//
// d64_cast [fade]
//
// Shows the cast without finishing the game. With 'fade', as "Warp to finale"
// (Kex engine 14014e460), the screen fades out instead of melting.
//
//==========================================================================

static bool CastFades;

void D64_AskCast(bool fade)
{
	CastFades = fade;
	gameaction = ga_d64cast;
}

void D64_ShowScreens(const char *function, bool melt)
{
	C_HideConsole();
	D64_LeaveScreen(melt, true);
	if (automapactive) AM_Stop();
	S_StopAllChannels();
	D64_LeaveTitleMap();
	DeleteScreenJob();
	StartCutscene(function, 0, [](bool) { D_StartTitle(); });
}

void D64_ShowCast()
{
	D64_ShowScreens("Doom64CastScreen.Show", gamestate == GS_LEVEL && !CastFades);
}

CCMD(d64_cast)
{
	if (!(gameinfo.flags & GI_DOOM64) || netgame || gamestate == GS_STARTUP)
	{
		Printf("The cast of DOOM 64 cannot be shown now.\n");
		return;
	}
	D64_AskCast(argv.argc() > 1 && stricmp(argv[1], "fade") == 0);
}
