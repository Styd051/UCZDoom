/*
** d64_story.h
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
