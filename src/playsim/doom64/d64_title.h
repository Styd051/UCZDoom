/*
** d64_title.h
**
** [UCZDoom] What DOOM 64 shows before a game: its title map, its title screen and its credits.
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

class FTextureID;
struct event_t;

// True if the title screen is that of the Kex engine, not that of a mod.
bool D64_IsTitlePage();

// Reads its picture, before the clock of the screen starts.
void D64_PrepareTitle(FTextureID page);

// Draws the title picture of the Kex engine, on a black screen. False if 'page' is another one.
bool D64_DrawTitle(FTextureID page);

// A tic of the title screen, shown for 'tics' more. False if 'page' is not that of the Kex engine.
bool D64_TickTitle(FTextureID page, int &tics);

// Asks for the title map, as a game action. False if there is none.
bool D64_AskTitleMap();
void D64_ShowTitleMap();	// game action ga_d64titlemap

// Asks for the first of the original demos, with the melt or the fade, as a game action. False if there is none.
bool D64_AskTitleDemos(bool melt);

// Asks for the credits, as a game action.
void D64_AskCredits();
void D64_ShowCredits();	// game action ga_d64credits

// True if the level is the title map of the Kex engine, not the TITLEMAP of a mod.
bool D64_IsTitleMap();

// True on the title screen of the Kex engine too.
bool D64_IsTitleShown();

// Once it is left, or a demo: gives their settings back to the player.
void D64_LeaveTitleMap();

// The skill of a map that is not a game of the player, with the first values of the settings of the game, and
// theirs again.
void D64_BorrowSettings(int skill);
void D64_ReturnSettings();

// True if the key is for the title.
bool D64_TitleKey(const event_t *ev);
