/*
** d64_textures.h
**
** [UZDoom-64] DOOM 64 texture table.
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

#include "tarray.h"
#include "zstring.h"
#include "textureid.h"

//==========================================================================
//
// DOOM 64 addresses its wall and flat textures by their position in a
// single list: the textures between T_START and T_END, in WAD order.
// Map texture hashes, switch pairs, liquid floors and animations all
// depend on that position. This table reproduces the Kex engine's list:
// the IWAD textures in order, then the textures of each later file; a
// texture with the name of an earlier one removes it and is added at the
// end, as the Kex engine's WAD merging does (see docs/doom64).
//
//==========================================================================

class FDoom64Textures
{
public:
	void Init();
	void Clear();

	unsigned Size() const { return Lumps.Size(); }
	int Lump(unsigned index) const { return index < Lumps.Size() ? Lumps[index] : -1; }
	FTextureID Texture(unsigned index) const { return index < Textures.Size() ? Textures[index] : FNullTextureID(); }
	int FirstSwitch() const { return firstSwitch; }	// first texture whose name starts with "SWX", -1 if none
	int FindName(const char *name) const;			// index of the texture with this name (the last one if several), -1 if none
	int IndexOf(FTextureID texture) const;			// index of this texture, -1 if it is not in the list
	void AddAlias(FTextureID texture, unsigned index);	// IndexOf gives index for this other texture (a palette of the entry)
	FString Name(unsigned index) const;				// short lump name of an entry, upper case, empty if none

	// The maps store textures as a 16-bit hash of their name.
	static unsigned NameHash(const char *name);
	unsigned FindHash(unsigned hash) const;			// index of the first texture with this hash, 0 ("?") if none
	bool HasHash(unsigned hash) const { return Hashes.CheckKey(hash & 0xffff) != nullptr; }

private:
	TArray<int> Lumps;
	TMap<unsigned, unsigned> Hashes;
	TMap<int, unsigned> Indices;	// texture manager index -> first entry with that texture (IndexOf)
	TArray<FTextureID> Textures;
	int firstSwitch = -1;
};

extern FDoom64Textures Doom64Textures;
