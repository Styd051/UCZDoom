/*
** d64_specials.h
**
** [UZDoom-64] DOOM 64 line specials.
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

#include <stdint.h>

class AActor;
struct FLevelLocals;
struct line_t;

// Gives a line the DOOM 64 special word 'word' (number, key, activation)
// and tag, as the UZDoom special Doom64_Special with the matching
// activation flags. 'd64flags' are the DOOM 64 flags of the line.
void D64_SetLineSpecial(line_t *line, int word, int tag, uint32_t d64flags);

// True for the special numbers (1-255) the Kex engine knows (the cases of
// P_UseSpecialLine, 14017a910); the others do nothing there.
bool D64_IsKnownSpecial(int number);

// Runs a DOOM 64 special (action of Doom64_Special). Returns true when it
// did something, like P_UseSpecialLine in the DOOM 64 engines.
bool D64_ExecuteLineSpecial(FLevelLocals *Level, line_t *line, AActor *activator, int word, int tag);

// Runs a line whatever its activation, as the Kex engine's P_UseSpecialLine
// (14017a910): its special, then its switch if it is a use or shoot line;
// its special is cleared unless it repeats. True when the special did
// something.
bool D64_UseSpecialLine(FLevelLocals *Level, line_t *line, AActor *activator);

// Kex engine P_ActivateLineByTag (14017a8c0): D64_UseSpecialLine on the first
// line whose tag is 'tag'. True when no line has this tag.
bool D64_ActivateLineByTag(FLevelLocals *Level, int tag, AActor *activator);

// Triggers on touch and on death: the line whose tag is the thing id; when
// it does nothing, the trigger waits in the queue of the macros.
void D64_RunTrigger(FLevelLocals *Level, int tid, AActor *activator);
