/*
** d64_macros.h
**
** [UCZDoom] DOOM 64 macros: the scripts of the DOOM 64 maps.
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

#include <stdint.h>

class AActor;
class DThinker;
struct FLevelLocals;
struct line_t;

// Creates the macro engine of a DOOM 64 map, once its macros are loaded
// (FLevelLocals::Doom64MacroRecords and Doom64MacroStarts). When a saved
// game is loaded, the saved engine replaces it, as all thinkers.
void D64_InitMacros(FLevelLocals *Level);

// Starts macro 'index' (special 256 + index of a line), as the Kex engine's
// P_UseSpecialLine (14017a910). True when it starts; false when a macro is
// already running or when this one is disabled or used up.
bool D64_StartMacro(FLevelLocals *Level, line_t *line, AActor *activator, int index);

// Runs the running macro, once the thinkers and the late actions of the
// tic are done (Kex engine 14017f4c0).
void D64_RunMacros(FLevelLocals *Level);

// Macro specials: 203 (a thinker that lasts 'tag' tics), 204 (macrointeger
// = tag), 246 (restart), 248 (end of the running macro), 250 and 251
// (enable or disable a macro). Return what the Kex engine returns.
bool D64_Delay(FLevelLocals *Level, int tics);
bool D64_SetMacroInteger(int value);
int D64_MacroInteger();
bool D64_RestartMacro(FLevelLocals *Level, int tag);
bool D64_SuspendMacro(FLevelLocals *Level);
bool D64_ToggleMacro(FLevelLocals *Level, int tag, bool on);

// Runs one record of a macro with the line that started it, as the Kex
// engine runs its copy of that line (in d64_specials.cpp).
bool D64_RunMacroRecord(FLevelLocals *Level, line_t *line, uint32_t d64flags, AActor *activator, int word, int tag);

// Keeps a trigger whose line did nothing (Kex engine 14015a450): its line is
// run again by thing id when the running macro ends.
void D64_QueueTrigger(FLevelLocals *Level, AActor *activator, int tid);

// Every DOOM 64 thinker that the Kex engine keeps in its list of thinkers
// (doors, floors, ceilings, platforms, delays, lights...) calls this when it
// is created: a macro waits for the thinker made by the last special of a
// batch. Things are not counted, as in the Kex engine.
void D64_NoteThinker(FLevelLocals *Level, DThinker *thinker);

// Runs the first line whose tag is 999 at the beginning of a map, with the
// first player as activator (Kex engine 14017eb30); not when a saved game or
// a hub snapshot is loaded.
void D64_StartMap(FLevelLocals *Level);
