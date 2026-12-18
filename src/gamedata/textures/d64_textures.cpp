/*
** d64_textures.cpp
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
** Behaviour reproduced from the DOOM 64 Kex engine (observed, see
** docs/doom64/kex/kex-notes.md): one list for walls and flats, the IWAD
** textures in WAD order, then mod textures (T_START or TT_START); a mod
** texture removes every earlier texture of the same name (8 characters,
** case-insensitive) and is added at the end. The first texture whose name
** starts with "SWX" is the base of the switch pairs.
**
*/

#include "d64_textures.h"
#include "bitmap.h"
#include "d64_sky.h"
#include "c_dispatch.h"
#include "filesystem.h"
#include "gi.h"
#include "printf.h"
#include "gametexture.h"
#include "image.h"
#include "texturemanager.h"
#include "textures.h"

FImageSource *PNGImage_TryCreate(FileReader &data, int lumpnum);

//==========================================================================
//
// D64FIRE: the fire of the burning skies (d64_sky.cpp), 64 x 64, in greys
// level x 16, opaque, as the Kex engine shows it. Read again each time the
// renderer drops its copy (hw_d64sky.cpp).
//
//==========================================================================

class FDoom64FireTexture : public FTexture
{
public:
	FDoom64FireTexture()
	{
		SetSize(64, 64);
	}

	FBitmap GetBgraBitmap(const PalEntry *remap, int *trans) override
	{
		const uint8_t *fire = D64_FirePixels();
		FBitmap bitmap;
		bitmap.Create(64, 64);
		uint32_t *pixels = (uint32_t *)bitmap.GetPixels();
		for (int i = 0; i < 64 * 64; i++)
		{
			const uint8_t grey = uint8_t(fire[i] << 4);
			pixels[i] = PalEntry(255, grey, grey, grey);
		}
		return bitmap;
	}
};

FDoom64Textures Doom64Textures;

//==========================================================================
//
// FDoom64Textures :: Clear
//
//==========================================================================

void FDoom64Textures::Clear()
{
	Lumps.Clear();
	Textures.Clear();
	Hashes.Clear();
	Indices.Clear();
	firstSwitch = -1;
}

//==========================================================================
//
// FDoom64Textures :: FindName
//
// The Kex engine finds a texture by name through its lump directory, where
// the last lump of a name wins.
//
//==========================================================================

int FDoom64Textures::FindName(const char *name) const
{
	for (int i = int(Lumps.Size()) - 1; i >= 0; i--)
	{
		if (!strnicmp(fileSystem.GetFileShortName(Lumps[i]), name, 8)) return i;
	}
	return -1;
}

//==========================================================================
//
// FDoom64Textures :: IndexOf
//
//==========================================================================

int FDoom64Textures::IndexOf(FTextureID texture) const
{
	if (!texture.isValid()) return -1;
	const unsigned *index = Indices.CheckKey(texture.GetIndex());
	return index != nullptr ? int(*index) : -1;
}

//==========================================================================
//
// FDoom64Textures :: AddAlias
//
// The palettes of a "cyclepalettes" animation are textures of their own in
// UZDoom, but the same entry for the Kex engine (the liquid floors use the
// entry after the one drawn).
//
//==========================================================================

void FDoom64Textures::AddAlias(FTextureID texture, unsigned index)
{
	if (texture.isValid() && index < Lumps.Size() && Indices.CheckKey(texture.GetIndex()) == nullptr)
	{
		Indices[texture.GetIndex()] = index;
	}
}

//==========================================================================
//
// FDoom64Textures :: Name
//
//==========================================================================

FString FDoom64Textures::Name(unsigned index) const
{
	if (index >= Lumps.Size()) return FString();
	FString name = fileSystem.GetFileShortName(Lumps[index]);
	name.ToUpper();
	return name;
}

//==========================================================================
//
// FDoom64Textures :: NameHash
//
// Hash of the first 8 characters of a texture name, without case, as used
// by Doom64EX's WAD generator and the Kex engine (see docs/doom64/specs.md).
//
//==========================================================================

unsigned FDoom64Textures::NameHash(const char *name)
{
	uint32_t hash = 1315423911u;
	for (int i = 0; i < 8 && name[i] != 0; i++)
	{
		hash ^= (hash << 5) + uint32_t(toupper((unsigned char)name[i])) + (hash >> 2);
	}
	return hash & 0xffff;
}

//==========================================================================
//
// FDoom64Textures :: FindHash
//
// The Kex engine searches its list in order, so the first texture with a
// hash wins; an unknown hash gives entry 0.
//
//==========================================================================

unsigned FDoom64Textures::FindHash(unsigned hash) const
{
	const unsigned *index = Hashes.CheckKey(hash & 0xffff);
	return index != nullptr ? *index : 0;
}

//==========================================================================
//
// FDoom64Textures :: Init
//
// Must run after the texture manager has created the textures.
//
//==========================================================================

void FDoom64Textures::Init()
{
	Clear();
	if (!(gameinfo.flags & GI_DOOM64)) return;

	// Files before the IWAD are engine resources; start with the IWAD itself.
	const int iwad = fileSystem.GetMaxIwadNum();
	TArray<int> fileLumps;

	for (int wad = iwad; wad < fileSystem.GetNumWads(); wad++)
	{
		fileLumps.Clear();
		const int last = fileSystem.GetLastEntry(wad);
		for (int lump = fileSystem.GetFirstEntry(wad); lump <= last; lump++)
		{
			if (fileSystem.GetFileNamespace(lump) == FileSys::ns_newtextures) fileLumps.Push(lump);
		}
		if (fileLumps.Size() == 0) continue;

		if (wad != iwad)
		{
			// A later file's textures replace the earlier ones of the same name.
			for (int i = int(Lumps.Size()) - 1; i >= 0; i--)
			{
				const char *name = fileSystem.GetFileShortName(Lumps[i]);
				for (int newlump : fileLumps)
				{
					if (!strnicmp(name, fileSystem.GetFileShortName(newlump), 8))
					{
						Lumps.Delete(i);
						break;
					}
				}
			}
		}
		Lumps.Append(fileLumps);
	}

	const BITFIELD flags = FTextureManager::TEXMAN_Overridable | FTextureManager::TEXMAN_TryAny;
	Textures.Resize(Lumps.Size());
	for (unsigned i = 0; i < Lumps.Size(); i++)
	{
		const char *name = fileSystem.GetFileShortName(Lumps[i]);
		Textures[i] = TexMan.CheckForTexture(name, ETextureType::Wall, flags);
		if (Textures[i].isValid() && Indices.CheckKey(Textures[i].GetIndex()) == nullptr) Indices[Textures[i].GetIndex()] = i;
		if (firstSwitch < 0 && !strnicmp(name, "SWX", 3)) firstSwitch = int(i);
		const unsigned hash = NameHash(name);
		if (Hashes.CheckKey(hash) == nullptr) Hashes[hash] = i;
	}
	Printf("DOOM 64 textures: %u, first switch at %d.\n", Lumps.Size(), firstSwitch);

	// The sky of a map is one entry of this list, chosen with SKYDEFS (d64_sky.cpp). It gets a
	// flat of its own, D64SKY (the "skyflatname" of mapinfo/doom64.txt), so that the other sky
	// flats stay ordinary flats. Its picture, never drawn, is a copy of F_SKYA (or of entry 0).
	int marker = FindName("F_SKYA");
	if (marker < 0) marker = 0;
	if (unsigned(marker) < Lumps.Size())
	{
		auto reader = fileSystem.OpenFileReader(Lumps[marker]);
		FImageSource *image = reader.isOpen() ? PNGImage_TryCreate(reader, Lumps[marker]) : nullptr;
		if (image != nullptr)
		{
			TexMan.AddGameTexture(MakeGameTexture(new FImageTexture(image), "D64SKY", ETextureType::Flat));
		}
	}
	TexMan.AddGameTexture(MakeGameTexture(new FDoom64FireTexture(), "D64FIRE", ETextureType::Override));
}

//==========================================================================
//
// d64_textures [list]
//
// Shows the DOOM 64 texture table: summary, or every entry with "list".
//
//==========================================================================

CCMD(d64_textures)
{
	if (!(gameinfo.flags & GI_DOOM64))
	{
		Printf("d64_textures: only available when playing DOOM 64.\n");
		return;
	}

	const auto &table = Doom64Textures;
	const bool list = argv.argc() > 1 && !stricmp(argv[1], "list");
	int missing = 0;

	for (unsigned i = 0; i < table.Size(); i++)
	{
		const int lump = table.Lump(i);
		const FTextureID id = table.Texture(i);
		FString name = fileSystem.GetFileShortName(lump);
		name.ToUpper();

		if (!id.isValid()) missing++;
		if (list || !id.isValid())
		{
			auto tex = id.isValid() ? TexMan.GetGameTexture(id) : nullptr;
			Printf("%4u %-8s %4dx%-4d %s%s\n", i, name.GetChars(),
				tex ? tex->GetTexelWidth() : 0, tex ? tex->GetTexelHeight() : 0,
				fileSystem.GetResourceFileName(fileSystem.GetFileContainer(lump)),
				id.isValid() ? "" : "  (no texture)");
		}
	}

	auto entryName = [&](unsigned i) -> FString
	{
		if (i >= table.Size()) return "-";
		FString name = fileSystem.GetFileShortName(table.Lump(i));
		name.ToUpper();
		return name;
	};
	Printf("DOOM 64 textures: %u entries, %d without texture.\n", table.Size(), missing);
	Printf("Index 0: %s, index 1: %s, first switch: %d (%s).\n", entryName(0).GetChars(), entryName(1).GetChars(),
		table.FirstSwitch(), table.FirstSwitch() >= 0 ? entryName(table.FirstSwitch()).GetChars() : "-");
}
