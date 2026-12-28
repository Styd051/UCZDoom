/*
** d64_shoot.h
**
** [UCZDoom] Sight, aim, shots, noise and the use key of DOOM 64.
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

#include <cfloat>

#include "vectors.h"

class AActor;
class PClassActor;

// Whether a thing sees another one: no direction, no light, only the lines and the heights between them.
bool D64_CheckSight(AActor *looker, AActor *target);

static constexpr double D64_NOSLOPE = DBL_MAX;

// The slope to the first shootable thing in front of the shooter, 0 without one: from 12 units above its middle, or zheight above
// its feet. blockfrac gets the part of the range where a wall stopped it, else -1.
double D64_AimLineAttack(AActor *shooter, DAngle angle, double range, AActor **linetarget = nullptr, double zheight = 0, double *blockfrac = nullptr);

// A shot, with its puff or its blood and its damage; returns the thing hit. laserend makes it that of the Unmaker, without marks,
// and gets where it stopped.
AActor *D64_LineAttack(AActor *shooter, DAngle angle, double range, int damage, PClassActor *pufftype, double slope = D64_NOSLOPE, DVector3 *laserend = nullptr);

// Whether there is a wall between two things, whatever the heights are.
bool D64_WallBetween(AActor *from, AActor *to);

// The use key of a DOOM 64 player. False if it must do as in UZDoom.
bool D64_UseLines(AActor *mo);
