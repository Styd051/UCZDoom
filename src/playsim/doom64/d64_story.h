/*
** d64_story.h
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
*/

#pragma once

class DObject;
struct FLevelLocals;

// When a map is finished: true if what follows its statistics is shown as the
// Kex engine does (a text, or nothing). The text screen of UZDoom must then not
// be made. 'nextlevel' is the map that follows, or an end sequence.
bool D64_FindStory(FLevelLocals *Level, const char *nextlevel);

// Adds the text found by D64_FindStory, if any, to the screens that will be shown.
void D64_AppendStory(DObject *runner, bool fromscreen);

// The cast without the end of the game, on the next tic: the transition cannot run from a menu or from the
// console. With 'fade', the screen fades out even in a level, instead of melting.
void D64_AskCast(bool fade);
void D64_ShowCast();	// game action ga_d64cast

// Leaves what is shown for the screens that 'function', in ZScript, makes. Then comes the title.
void D64_ShowScreens(const char *function, bool melt);
