/*
** d64_menus.cpp
**
** [UCZDoom] Which menus DOOM 64 opens.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The menus are in filter/doom64: menudef.txt and zscript/ui/menu/doom64_menus.zs.
** Behaviour of the Kex engine (1401472c0, 14014acd0, 14014ad20, 14013f130;
** docs/doom64/kex/kex-notes.md, "Étape 6.6a"):
** - its main menu is that of the title, opened by "Start", which is always there (140148b90,
**   "Étape 6.8a"). In a game, another one has no new game, but goes back to the title or
**   restarts the level;
** - the campaign is only asked once the Lost Levels are unlocked, by the cast, or
**   the "Features" are;
** - a level restarts as after a death: from the start, with the first weapons
**   (docs/doom64/kex/kex-notes.md, "Après la mort du joueur").
**
*/

#include "d64_menus.h"
#include "d64_title.h"

#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d_event.h"
#include "d_main.h"
#include "doommenu.h"
#include "doomstat.h"
#include "g_game.h"
#include "g_level.h"
#include "g_levellocals.h"
#include "gi.h"
#include "gstrings.h"
#include "m_misc.h"
#include "menu.h"
#include "savegamemanager.h"
#include "c_buttons.h"
#include "vm.h"

// The menus of the Kex engine (false: those of UZDoom).
CVAR(Bool, d64_menus, true, CVAR_ARCHIVE)

// The Lost Levels can be chosen for a new game (g_unlocklostlevels of the Kex engine).
CVAR(Bool, d64_unlocklostlevels, false, CVAR_ARCHIVE)

EXTERN_CVAR(Bool, d64_unlockfeatures)
EXTERN_CVAR(Bool, quicksaverotation)

// Quick saves of the Kex engine (false: those of UZDoom, which asks where to save, then to confirm).
CVAR(Bool, d64_quicksave, true, CVAR_ARCHIVE)

// After the death of the player, the map starts again as in the Kex engine (false: from the last
// save, as UZDoom, most often the one that it makes by itself at the start of each map).
CVAR(Bool, d64_restartondeath, true, CVAR_ARCHIVE)

extern int LastSkill;
extern FButtonStatus MenuButtons[];

bool D64_KexMenus()
{
	return (gameinfo.flags & GI_DOOM64) && d64_menus;
}

// A mod may have its own main menu.
static bool HasEngineMainMenu()
{
	for (FName name : { FName(NAME_MainMenu), FName(NAME_MainMenuTextOnly) })
	{
		DMenuDescriptor **desc = MenuDescriptors.CheckKey(name);
		if (desc == nullptr || *desc == nullptr || !(*desc)->IsKindOf(RUNTIME_CLASS(DListMenuDescriptor))) return false;
		if (!static_cast<DListMenuDescriptor *>(*desc)->mFromEngine) return false;
	}
	return true;
}

//==========================================================================
//
// "Start", alone on the title screen.
//
//==========================================================================

bool D64_IsStartMenu()
{
	return CurrentMenu != nullptr && menuactive != MENU_Off && CurrentMenu->IsKindOf(FName("Doom64StartMenu"));
}

bool D64_OpenStartMenu()
{
	const bool closed = CurrentMenu == nullptr || menuactive == MENU_Off;
	if (!closed) return D64_IsStartMenu() && CurrentMenu->IntVar("mLeave") == 0;

	if (D64_KexMenus() && HasEngineMainMenu())
	{
		if (ConsoleState == c_up) M_StartControlPanel(false);	// closes the console
		else buttonMap.ResetButtonStates();
		M_SetMenu("Doom64StartMenu", -1);
	}
	return true;
}

static void EndGame()
{
	M_ClearMenus();
	if (netgame) return;
	if (demorecording) G_CheckDemoStatus();
	gameaction = ga_titleloop;
}

static void RestartLevel()
{
	M_ClearMenus();
	if (netgame || gamestate != GS_LEVEL) return;
	const FString map = primaryLevel->MapName;
	G_DeferedInitNew(map.GetChars());
}

bool D64_SpecialMenu(FName &menu)
{
	if (!(gameinfo.flags & GI_DOOM64)) return true;

	if (menu == FName("Doom64Quit"))
	{
		C_DoCommand("quickexit");
		return false;
	}
	if (menu == FName("Doom64EndGame"))
	{
		EndGame();
		return false;
	}
	if (menu == FName("Doom64Restart"))
	{
		RestartLevel();
		return false;
	}
	if (menu == FName("Doom64Credits"))
	{
		M_ClearMenus();
		D64_AskCredits();
		return false;
	}
	if (!d64_menus) return true;

	switch (menu.GetIndex())
	{
	case NAME_MainMenu:
		if (HasEngineMainMenu()) menu = usergame || gamestate == GS_CUTSCENE ? "Doom64PauseMenu" : "Doom64MainMenu";
		break;

	case NAME_QuitMenu:
		menu = "Doom64QuitMenu";
		break;

	case NAME_EndGameMenu:
		if (!netgame) menu = "Doom64EndGameMenu";
		break;

	case NAME_SkillMenu:
		LastSkill = -1;		// always starts on "Bring It On!"
		break;
	}
	return true;
}

void D64_LockEpisodes()
{
	if (!(gameinfo.flags & GI_DOOM64)) return;

	// Only the two campaigns of the game: the episodes of a mod are never locked.
	if (AllEpisodes.Size() != 2 || AllEpisodes[0].mEpisodeMap.CompareNoCase("MAP01") || AllEpisodes[1].mEpisodeMap.CompareNoCase("MAP34")) return;

	DMenuDescriptor **desc = MenuDescriptors.CheckKey(NAME_EpisodeMenu);
	if (desc == nullptr || *desc == nullptr || !(*desc)->IsKindOf(RUNTIME_CLASS(DListMenuDescriptor))) return;

	auto list = static_cast<DListMenuDescriptor *>(*desc);
	list->mAutoselect = -1;
	if (d64_unlocklostlevels || d64_unlockfeatures) return;
	for (unsigned i = 0; i < list->mItems.Size(); i++)
	{
		if (list->mItems[i]->mAction == NAME_SkillMenu)
		{
			list->mAutoselect = i;
			return;
		}
	}
}

void D64_UnlockLostLevels()
{
	if (d64_unlocklostlevels) return;
	d64_unlocklostlevels = true;
	M_SaveDefaults(nullptr);
}

//==========================================================================
//
// After the death of the player (Kex engine 140180510, 1401631e0, 140140990),
// the map starts again from the beginning, with the first weapons: nothing
// is loaded. The Kex engine has no automatic saves. Those of UZDoom stay in
// "Load Game", but they have no part in the game: only the console tells them.
//
//==========================================================================

bool D64_RestartsOnDeath()
{
	return (gameinfo.flags & GI_DOOM64) && d64_restartondeath;
}

//==========================================================================
//
// Quick saves (Kex engine 1401472c0, 140170500): one place of their own,
// without a question, still there the next time the game is started. Only
// the status bar tells that the game was saved. Loading does nothing when
// there is no quick save.
//
//==========================================================================

static bool HasQuickSave()
{
	return (gameinfo.flags & GI_DOOM64) && d64_quicksave && !quicksaverotation && !netgame;
}

static FString QuickSaveName()
{
	return G_BuildSaveName("quicksave");
}

bool D64_QuickSave()
{
	if (!HasQuickSave()) return false;
	if (usergame && gamestate == GS_LEVEL && (players[consoleplayer].health > 0 || multiplayer))
	{
		G_SaveGame(QuickSaveName().GetChars(), GStrings.GetString("M_QUICKSAVE"), true);
	}
	return true;
}

bool D64_QuickLoad()
{
	if (!HasQuickSave()) return false;
	const FString file = QuickSaveName();
	if (FileExists(file)) G_LoadGame(file.GetChars());
	return true;
}

bool D64_SayQuickSaved(const FString &file)
{
	if (!HasQuickSave() || file.Compare(QuickSaveName()) != 0) return false;
	Printf(PRINT_LOW, "%s\n", GStrings.GetString("P_QUICKSAVED"));
	return true;
}

//==========================================================================
//
// UZDoom tells a menu that a key is pressed, then repeats it after a while.
// The sliders of the Kex engine move on each tic.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(_Doom64Menus, IsKeyHeld)
{
	PARAM_PROLOGUE;
	PARAM_INT(mkey);
	ACTION_RETURN_BOOL(mkey >= 0 && mkey < NUM_MKEYS && MenuButtons[mkey].bDown);
}
