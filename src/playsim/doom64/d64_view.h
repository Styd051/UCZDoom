/*
** d64_view.h
**
** [UZDoom-64] DOOM 64 effects on the view: the quake of line special 225.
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

#include "vectors.h"

struct FLevelLocals;
struct player_t;

// Special 225: the view shakes for 'tics' tics (true: it always succeeds).
bool D64_StartQuake(FLevelLocals *Level, int tics);

// What the quake adds to the view now: an angle and a height (both 0 when
// no quake runs). Used by R_SetupFrame.
void D64_GetQuakeViewOffsets(DAngle &yaw, double &z);

// What the quake adds to the position of the weapon of a player standing on
// the floor, in the weapon's 320 x 240 frame. Used by the weapon renderer.
FVector2 D64_GetQuakeWeaponOffset(const player_t *player);
