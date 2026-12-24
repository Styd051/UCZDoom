/*
** d64_keys.h
**
** [UZDoom-64] The keys of DOOM 64, for its menus.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
*/

#pragma once

#include "zstring.h"

class FBaseCVar;
struct event_t;

// As the Kex engine shows it, with the letters of the keyboard.
FString D64_KeyName(int key);

// "Autorun: On" and "Autorun: Off", in the language of the game.
void D64_NameAutorun(FBaseCVar &run);

// The key of the console, when a menu or the console itself gets the keys. True if there is nothing more to do
// with the event.
bool D64_ConsoleKey(const event_t *ev);
