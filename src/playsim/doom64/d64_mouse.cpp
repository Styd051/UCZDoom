/*
** d64_mouse.cpp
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
** Behaviour of the Kex engine (140180fb0; docs/doom64/kex/kex-notes.md, "Étape
** 6.6c"), written for UZDoom: no code is copied. Both are off by default, and
** nothing changes then.
**
** The Kex engine reads the mouse 60 times a second. For each of these steps, with
** the acceleration a (0 to 20) and the angle d in degrees, without the acceleration:
**   angle = (d / (1 - a / 21)) ^ (1 + a / 21)
** then, with a smoothness of n steps, this step counting twice:
**   angle = (twice this step + the n - 1 steps before) / n
** UZDoom turns the view as soon as the mouse moves, whatever the number of
** pictures: here, each movement gives its share of the angle of its step, and
** what the smoothness puts off comes with the next steps.
**
*/

#include <math.h>

#include "d64_mouse.h"

#include "c_cvars.h"
#include "d_event.h"
#include "doomstat.h"
#include "g_game.h"
#include "gi.h"
#include "i_interface.h"
#include "i_time.h"
#include "menu.h"

constexpr int STEP_RATE = 60;
constexpr double MAX_ACCEL = 20;
constexpr int MAX_SMOOTH = 4;
constexpr double UNITS_PER_DEGREE = 65536. / 360;

// Same ranges and defaults as cl_maccel and cl_mousesmooth of the Kex engine.
CUSTOM_CVAR(Float, d64_mouseaccel, 0.f, CVAR_ARCHIVE | CVAR_NOINITCALL)
{
	if (self < 0) self = 0;
	else if (self > MAX_ACCEL) self = float(MAX_ACCEL);
}

CUSTOM_CVAR(Int, d64_mousesmooth, 1, CVAR_ARCHIVE | CVAR_NOINITCALL)
{
	if (self < 1) self = 1;
	else if (self > MAX_SMOOTH) self = MAX_SMOOTH;
}

static uint64_t Step;
static double Moved;				// in this step, without the acceleration
static double Later[MAX_SMOOTH];	// put off until a step
static double Due;

static void NextSteps()
{
	const uint64_t now = I_msTime() * STEP_RATE / 1000;
	if (now == Step) return;

	Moved = 0;
	if (now < Step || now - Step >= MAX_SMOOTH)
	{
		// Everything was due since then.
		for (double &part : Later)
		{
			Due += part;
			part = 0;
		}
		Step = now;
	}
	while (Step < now)
	{
		double &part = Later[++Step % MAX_SMOOTH];
		Due += part;
		part = 0;
	}
}

static double Accelerate(double turn)
{
	const double accel = d64_mouseaccel / (MAX_ACCEL + 1);
	return copysign(pow(fabs(turn) / UNITS_PER_DEGREE / (1 - accel), 1 + accel) * UNITS_PER_DEGREE, turn);
}

double D64_MouseTurn(double turn)
{
	if (!(gameinfo.flags & GI_DOOM64) || (d64_mouseaccel == 0 && d64_mousesmooth == 1)) return turn;

	NextSteps();
	double part = Accelerate(Moved + turn) - Accelerate(Moved);
	Moved += turn;
	if (d64_mousesmooth > 1)
	{
		part /= d64_mousesmooth;
		for (int i = 1; i < d64_mousesmooth; i++) Later[(Step + i) % MAX_SMOOTH] += part;
		part *= 2;
	}
	return part;
}

void D64_FinishMouseTurn()
{
	NextSteps();
	const int turn = int(Due);
	Due -= turn;
	if (turn != 0 && gamestate == GS_LEVEL && menuactive == MENU_Off && !paused) G_AddViewAngle(turn, true);
}
