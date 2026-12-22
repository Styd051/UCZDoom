/*
** d64_fonts.h
**
** [UZDoom-64] DOOM 64 fonts.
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

class FFont;

// The two fonts of DOOM 64, cut at startup from the images SYMBOLS and SFONT of the loaded
// files. nullptr if the image is missing. The characters SFONT does not have (Cyrillic, Greek,
// Polish...) come from fallback, a font of 8x8 characters.
FFont *D64_CreateBigFont(const char *name);
FFont *D64_CreateSmallFont(const char *name, const FFont *fallback);
