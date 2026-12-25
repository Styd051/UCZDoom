/*
** d64_laser.h
**
** [UCZDoom] The laser of the DOOM 64 Unmaker (Kex engine).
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

class AActor;
class PClassActor;

// Starts a laser of the Unmaker from start to end (Kex engine A_FireLaser
// 140168b00): cut along the BSP of the map, a markertype at the middle of each
// piece (the renderer draws the piece for it, flag D64RENDERLASER), a pufftype
// at the end; the laser then shrinks from its start (the thinker DDoom64Laser).
// angle and slope give the way it shrinks.
void D64_SpawnLaser(AActor *shooter, const DVector3 &start, const DVector3 &end, DAngle angle, double slope,
	PClassActor *markertype, PClassActor *pufftype);

// For the renderer: the piece of laser drawn for a D64RENDERLASER marker, from
// its current start to its end. Returns false if the marker has none.
bool D64_GetLaserSegment(const AActor *marker, DVector3 &start, DVector3 &end);
