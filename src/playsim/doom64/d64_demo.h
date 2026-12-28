/*
** d64_demo.h
**
** [UCZDoom] The demos of DOOM 64, recorded on the Nintendo 64.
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

struct FLevelLocals;

// A demo of DOOM64.WAD, 1 to 4, or the lump 'name' on a map, asked for as a game action. False if it cannot be read.
bool D64_AskDemo(int number);
bool D64_AskDemo(const char *name, int map);
void D64_ShowDemo();	// game action ga_d64demo

// The demos of the title loop, one after the other, as a game action: the first one, or the one after the last one
// shown. With the melt, or with the fade. False if none is left: then comes the title.
bool D64_AskFirstDemo(bool melt);
bool D64_AskNextDemo(bool melt);

// True while a demo is played, also when its map runs alone after the death of the player.
bool D64_IsDemo();
bool D64_IsDemoShown();	// not alone

// A tic of the game: gives the player the next buttons of the demo, if there is one. False if it is over.
bool D64_ReadDemo();

// After the player has moved: writes the trace of this tic (d64_trace.cpp).
void D64_TraceDemo(FLevelLocals *Level);

// With d64_demofast, plays the rest of the demo at once, without a picture.
void D64_HurryDemo();

// Goes back to the title: once the player has left the map, with the melt, or with the fade after a key.
void D64_EndDemo(bool key = false);
bool D64_IsDemoLeft();	// by a key
bool D64_IsLastDemo();	// of the title loop, over

// The dead player would live again: starts the map again, without the buttons of the demo.
void D64_RestartDemoMap();

// Once the map is left, whatever comes next.
void D64_LeaveDemo();

// The turn of a tic, walking or running, with the key held for that many tics more (g_game.cpp).
int G_D64TurnStep(bool run, int held);
