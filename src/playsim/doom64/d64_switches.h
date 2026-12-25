/*
** d64_switches.h
**
** [UCZDoom] DOOM 64 switches.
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

class AActor;
struct line_t;
struct side_t;

// True for a line of a DOOM 64 map.
bool D64_IsDoom64Line(const line_t *line);

// Switch change after a successful use or shot of a DOOM 64 line (called
// by P_ChangeSwitchTexture). The flags of the line choose the texture.
bool D64_ChangeSwitchTexture(side_t *side, int useAgain);

// A line with a switch plate can only be used by a player who can reach
// the plate (called by P_CheckSwitchRange).
bool D64_CheckUseHeight(AActor *user, line_t *line);
