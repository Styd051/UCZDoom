/*
** d64_wipe.h
**
** [UCZDoom] The screen transitions of DOOM 64: the red melt and the fade.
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

// To call when the current screen (map, statistics, title...) is about to be
// left, before anything of it is freed: shows it melting ('melt') or only
// fading, and leaves a black screen. Does nothing for the other games, in a
// net game, or without d64_wipe: UZDoom then shows its own transition (false).
// 'dropkeys': the keys pressed meanwhile are forgotten, so that they do not
// skip the next screen.
bool D64_LeaveScreen(bool melt, bool dropkeys = false);

// Once the screen is black: keeps it so for the time of a fade, as before each demo of the title loop.
void D64_KeepBlack();

// True while the last picture of a screen is drawn again for a transition:
// without the console nor the menus, which are drawn over the transition.
bool D64_DrawingLastPicture();

// Called before each picture is drawn: shows the fade from one scene to the next
// (statistics to text).
void D64_NextPicture();
