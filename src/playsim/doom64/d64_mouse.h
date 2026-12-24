/*
** d64_mouse.h
**
** [UZDoom-64] Acceleration and smoothness of the mouse in DOOM 64.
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

// How much the view turns for a movement of the mouse, in the units of G_AddViewAngle (65536 for a
// whole turn). The same number unless DOOM 64 changes it.
double D64_MouseTurn(double turn);

// Before each picture: turns the view by what the smoothness had put off.
void D64_FinishMouseTurn();
