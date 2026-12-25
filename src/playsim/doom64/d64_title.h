/*
** d64_title.h
**
** [UCZDoom] The title screen of DOOM 64.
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

class FTextureID;

// Draws the title picture of the Kex engine, on a black screen. False if 'page' is another one.
bool D64_DrawTitle(FTextureID page);
