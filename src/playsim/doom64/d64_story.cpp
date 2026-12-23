/*
** d64_story.cpp
**
** [UZDoom-64] The story texts and the end of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The screen is Doom64StoryScreen (filter/doom64/zscript/ui/intermission/
** doom64_story.zs). What the Kex engine shows after the statistics (1401418b0,
** 14013e5c0, 140140d70; docs/doom64/kex/kex-notes.md, "Étape 6.5a"):
** - the text to enter the cluster of the next map, or else the text to leave the
**   cluster of the map just finished;
** - the game ends when the next map does not exist: MAP28 and MAP39 have a text to
**   leave their cluster, MAP40 has none and goes back to the title.
** Which text is shown follows the rule of UZDoom, the same for the maps of the
** game: the Kex engine only looks at the cluster of the next map if it has one.
**
*/

#include "d64_story.h"

#include "c_cvars.h"
#include "dobject.h"
#include "doomstat.h"
#include "filesystem.h"
#include "g_levellocals.h"
#include "g_mapinfo.h"
#include "gi.h"
#include "gstrings.h"
#include "screenjob.h"
#include "vm.h"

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
	StoryCluster = nullptr;
}
