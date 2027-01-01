/*
** d64_view.h
**
** [UCZDoom] DOOM 64 effects on the view: the quake of line special 225, the
** cameras of specials 200, 201 and 243, and the field of view.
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

#include "vectors.h"

struct FLevelLocals;
class player_t;
class AActor;

// Specials 200 and 201: the view of the activator's player comes from the
// first thing whose thing id is 'tag' (true when there is one); with 200
// ('aim'), that camera turns towards the player.
bool D64_SetAimCamera(FLevelLocals *Level, AActor *activator, int tag, bool aim);

// Special 243: the view flies from where it is to the cameras of thing id
// tag + 1, tag + 2... looking at the camera of thing id 'tag' (always true).
bool D64_SetMovingCamera(FLevelLocals *Level, AActor *activator, int tag);

// True while the view of the player comes from another thing (no screen
// flash then, as in the Kex engine).
bool D64_ViewFromCamera(const player_t *player);

// Special 225: the view shakes for 'tics' tics (true: it always succeeds).
bool D64_StartQuake(FLevelLocals *Level, int tics);

// The angle of the picture for the 'fov' of the player or of the camera that
// the view comes from, in the unit of UZDoom (the width of a 4:3 screen).
// In DOOM 64, 90 is exactly the 74 degrees up and down of the Kex engine, and a
// camera takes the angle of the player.
double D64_FieldOfView(player_t *player, double fov);

// How far to each side of the view, in degrees, the Kex engine walks through
// the map to draw it: more than what is seen, which decides what the automap
// shows. 'fov' is the angle of the picture (D64_FieldOfView).
double D64_ViewAngle(double fov, double aspect);

// How far to each side of the view, in degrees, the picture goes.
double D64_PictureAngle(double fov, double aspect, double pitch);

// Sets the field of view that a player wants. UZDoom then moves the view to it, unless the game is
// paused; the Kex engine changes it at once, and shows it behind the menu that has its slider.
void D64_SetFOV(player_t *player, float fov);

// What the quake adds to the view now: an angle and a height (both 0 when
// no quake runs). Used by R_SetupFrame.
void D64_GetQuakeViewOffsets(DAngle &yaw, double &z);

// What the quake adds to the position of the weapon of a player standing on
// the floor, in the weapon's 320 x 240 frame. Used by the weapon renderer.
FVector2 D64_GetQuakeWeaponOffset(const player_t *player);

// What the quake adds to the place of the player on the automap.
DVector2 D64_GetQuakeMapOffset();
