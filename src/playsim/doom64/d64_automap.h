/*
** d64_automap.h
**
** [UZDoom-64] The automap of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The rules of the Kex engine's automap. It is drawn by the automap of UZDoom
** (am_map.cpp), whose map coordinates and options it shares.
**
*/

#ifndef __D64_AUTOMAP_H__
#define __D64_AUTOMAP_H__

#include "palentry.h"
#include "vectors.h"

struct FDoom64Subsector;
struct FLevelLocals;
struct line_t;
class AActor;
class player_t;

// The map is seen from this height above the floor (the zoom), with a field
// of view of 45 degrees up and down.
static constexpr double D64_AM_HEIGHT = 850;	// at the start of a map
static constexpr double D64_AM_MINHEIGHT = 200;
static constexpr double D64_AM_MAXHEIGHT = 3000;
static constexpr double D64_AM_ZOOM = 32;		// a tic
static constexpr double D64_AM_HALFVIEW = 0.41421356237309503;	// tangent of 22.5 degrees

// Does this map have the automap of the Kex engine (a DOOM 64 map, with
// d64_automap)? Else it has UZDoom's.
bool D64_KexAutomap(FLevelLocals *Level);

// The start of a map, the opening of the automap, and the next view of the
// automap key: floors, then lines, then false to close it.
void D64_ResetAutomap();
void D64_OpenAutomap();
bool D64_NextAutomapView();
bool D64_AutomapShowsLines();
void D64_TickAutomap(FLevelLocals *Level);

// The player whose map it is: the console player, or the one it watches.
player_t *D64_AutomapPlayer();

// The point of the map at the middle of the screen: the player, unless the
// view is moved by looking around with 'use' held.
DVector2 D64_AutomapCenter(FLevelLocals *Level, DAngle yaw, double height);

// A turn (positive to the right) or a look (positive up), in BAMs, moves the
// view of the map instead of the player's while 'use' is held: true then.
bool D64_AutomapLook(int turn, int look);

// What the map shows, and in which colour, before the display brightness.
// 'cheat' is the cheat that shows the whole map, 'allmap' the computer map.
bool D64_AutomapShowsFloor(FLevelLocals *Level, const FDoom64Subsector &sub, bool cheat);
bool D64_AutomapLineColor(FLevelLocals *Level, const line_t &line, bool cheat, bool allmap, bool showall, PalEntry &color);
bool D64_AutomapThingColor(const AActor *thing, PalEntry &color);
PalEntry D64_AutomapPlayerColor(const player_t *player);

// A colour as the display brightness makes it, for the lines drawn over the
// 3D view (the whole automap is brightened at once: D64_DrawDisplayBrightness).
PalEntry D64_AutomapBrightColor(PalEntry color);

#endif
