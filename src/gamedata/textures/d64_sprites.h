/*
** d64_sprites.h
**
** [UZDoom-64] DOOM 64 recoloured sprites.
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

class FImageSource;

// Creates, in DOOM 64 mode, the sprites recoloured by the PAL<sprite><n>
// lumps (POS1 for PALPOSS1...). Called once the textures are loaded and
// before the sprite definitions are built.
void D64_AddRecoloredSprites();

// The sprite of a drop of blood, once it is green: GBLD instead of BLUD, both in DOOM64.WAD. Any
// other sprite stays the same.
int D64_GreenBlood(int spritenum);

// The paletted PNG of a lump drawn with palette palnum (1 or more), as the Kex
// engine decodes it; nullptr if that palette leaves the image unchanged or the
// lump is not a paletted PNG of 4 or 8 bits. Used by the "cyclepalettes"
// animations (animations.cpp).
FImageSource *D64_PaletteImage(int lumpnum, int palnum);
