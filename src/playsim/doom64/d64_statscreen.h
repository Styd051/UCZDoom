/*
** d64_statscreen.h
**
** [UZDoom-64] The statistics screen of DOOM 64.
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

#include "name.h"

// The class of the statistics screen: that of UZDoom instead of that of the Kex
// engine without d64_statscreen. The screen of a mod stays.
FName D64_StatusScreenClass(FName screenclass);

// True while a DOOM 64 screen that opens no menu is shown.
bool D64_ScreenBlocksMenu();
