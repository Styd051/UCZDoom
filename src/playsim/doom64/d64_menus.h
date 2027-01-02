/*
** d64_menus.h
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
*/

#pragma once

class FName;
class FString;

// True if DOOM 64 shows the menus of the Kex engine, not those of UZDoom.
bool D64_KexMenus();

// On the title screen: opens "Start" if there is no menu. False if another menu is open.
bool D64_OpenStartMenu();
bool D64_IsStartMenu();

// Before a menu is opened: may put that of DOOM 64 in its place. False if there is
// nothing to open: the name was an order of the menus (quit, restart...), now done.
bool D64_SpecialMenu(FName &menu);

// After the episode menu is made: without the Lost Levels, there is no campaign to choose.
void D64_LockEpisodes();

// At the end of the game.
void D64_UnlockLostLevels();

// True if the map starts again from the beginning after the death of the player, whatever was saved.
bool D64_RestartsOnDeath();

// F6 and F9. False if DOOM 64 does as UZDoom.
bool D64_QuickSave();
bool D64_QuickLoad();

// Once a game is saved. True if it was a quick save of DOOM 64, which has its own message.
bool D64_SayQuickSaved(const FString &file);
