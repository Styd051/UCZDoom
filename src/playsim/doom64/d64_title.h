/*
** d64_title.h
**
** [UZDoom-64] The title screen of DOOM 64.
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

class FTextureID;

// Draws the title picture of the Kex engine, on a black screen. False if 'page' is another one.
bool D64_DrawTitle(FTextureID page);
