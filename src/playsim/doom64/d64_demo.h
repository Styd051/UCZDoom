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

// True while the player is moved by a demo.
bool D64_IsDemo();

// A tic of the game: gives the player the next buttons of the demo, if there is one. False if it is over.
bool D64_ReadDemo();

// After the player has moved: writes the trace of this tic (d64_trace.cpp).
void D64_TraceDemo(FLevelLocals *Level);

// With d64_demofast, plays the rest of the demo at once, without a picture.
void D64_HurryDemo();

// Goes back to the title: once the demo is over, with the melt, or with the fade after a key.
void D64_EndDemo(bool key = false);
bool D64_IsDemoLeft();	// by a key

// Once the map is left, whatever comes next.
void D64_LeaveDemo();

// The turn of a tic, walking or running, with the key held for that many tics more (g_game.cpp).
int G_D64TurnStep(bool run, int held);
