/*
** d64_sprites.cpp
**
** [UZDoom-64] DOOM 64 recoloured sprites.
**
** Behaviour of the Kex engine (image decoding 1401825d0, sprite drawing
** 14018fe90, docs/doom64/kex/kex-notes.md, "Palettes des sprites"), which is
** that of Doom64EX (I_ReadImage) and DOOM64-RE (palette of the thing type).
** Written for UZDoom: no code is copied.
**
** Each DOOM 64 thing type has a palette number in the thing table. For
** palette p > 0, the Kex engine draws the thing's sprites with other colours:
** - 8-bit images: the 768 bytes of lump PAL<sprite><p> replace the colours of
**   the image's palette; its transparency is unchanged;
** - 4-bit images: colours p*16 to p*16+15 of the image's palette replace the
**   first 16 (no change if it has fewer).
** An 8-bit image without a PAL lump takes colours p*16 to p*16+15 too (p up to
** 15, colours it does not have are black). The same rule gives the palettes of
** the "cyclepalettes" texture animations (D64_PaletteImage, animations.cpp).
**
** UZDoom has no palette per thing, so the recoloured frames become sprites of
** their own, made at startup in DOOM 64 mode for each lump PAL<sprite><p>
** (p = 1 to 9) of the loaded files. The new sprite is named after the first
** 3 letters of the sprite and p: PALPOSS1 gives POS1 (the sergeant), PALBOSS1
** BOS1 (the Baron), PALTROO1 TRO1 (the Nightmare Imp), PALSARG1 SAR1 (the
** Spectre), PALPLAY1-3 PLA1-PLA3 (the bots). Each frame is made from the last
** loaded image of that frame, so a mod that replaces the frames or the PAL lump
** recolours them too. A name already used by a sprite is left alone.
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

#include <cctype>
#include <cstring>

#include "d64_sprites.h"
#include "basics.h"
#include "bitmap.h"
#include "c_dispatch.h"
#include "filesystem.h"
#include "fs_files.h"
#include "gametexture.h"
#include "gi.h"
#include "image.h"
#include "info.h"
#include "imagehelpers.h"
#include "m_png.h"
#include "palentry.h"
#include "palettecontainer.h"
#include "palutil.h"
#include "printf.h"
#include "tarray.h"
#include "texturemanager.h"
#include "textures.h"
#include "r_state.h"

//==========================================================================
//
// A paletted PNG read with other colours
//
//==========================================================================

class FDoom64RecoloredPNG : public FImageSource
{
public:
	// pallump: the 768 bytes of a PAL lump for an 8-bit image, or nullptr. With onlyIfChanged,
	// nullptr when palette palnum leaves the image as it is.
	static FDoom64RecoloredPNG *TryCreate(int lumpnum, const uint8_t *pallump, int palnum, bool onlyIfChanged = false);

	int CopyPixels(FBitmap *bmp, int conversion, int frame = 0) override;

protected:
	PalettedPixels CreatePalettedPixels(int conversion, int frame = 0) override;

private:
	FDoom64RecoloredPNG(int lumpnum) : FImageSource(lumpnum) {}
	bool ReadIndices(uint8_t *buffer);

	uint8_t BitDepth = 8;
	uint8_t Interlace = 0;
	bool Translucent = false;
	uint32_t StartOfIDAT = 0;
	PalEntry Palette[256];
};

//==========================================================================
//
// FDoom64RecoloredPNG :: TryCreate
//
// Only paletted PNGs of 4 or 8 bits, as the Kex engine's sprites.
//
//==========================================================================

FDoom64RecoloredPNG *FDoom64RecoloredPNG::TryCreate(int lumpnum, const uint8_t *pallump, int palnum, bool onlyIfChanged)
{
	auto data = fileSystem.ReadFile(lumpnum);
	const uint8_t *p = data.bytes();
	const size_t size = data.size();
	static const uint8_t signature[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
	if (size < 33 || memcmp(p, signature, 8) || memcmp(p + 12, "IHDR", 4))
	{
		return nullptr;
	}

	auto be32 = [&](size_t at) { return uint32_t(p[at] << 24 | p[at + 1] << 16 | p[at + 2] << 8 | p[at + 3]); };
	const int width = int(be32(16)), height = int(be32(20));
	const uint8_t bitdepth = p[24], colortype = p[25], interlace = p[28];
	if (colortype != 3 || (bitdepth != 4 && bitdepth != 8) || p[26] != 0 || p[27] != 0 || interlace > 1 ||
		width <= 0 || height <= 0)
	{
		return nullptr;
	}

	// The chunks before the image data: offsets, colours and transparency. Colours the image
	// does not have are black, as in libpng's palette of 256 zeroed entries.
	PalEntry palette[256];
	for (int i = 0; i < 256; i++)
	{
		palette[i] = PalEntry(255, 0, 0, 0);
	}
	int numcolors = 0, leftoffset = 0, topoffset = 0;
	uint32_t startofidat = 0;
	size_t pos = 8;
	while (pos + 8 <= size)
	{
		const uint32_t len = be32(pos);
		const uint8_t *id = p + pos + 4, *chunk = p + pos + 8;
		if (pos + 12 + len > size)
		{
			break;
		}
		if (!memcmp(id, "IDAT", 4))
		{
			startofidat = uint32_t(pos);
			break;
		}
		if (!memcmp(id, "PLTE", 4))
		{
			numcolors = min<int>(len / 3, 256);
			for (int i = 0; i < numcolors; i++)
			{
				palette[i] = PalEntry(palette[i].a, chunk[i * 3], chunk[i * 3 + 1], chunk[i * 3 + 2]);
			}
		}
		else if (!memcmp(id, "tRNS", 4))
		{
			for (uint32_t i = 0; i < len && i < 256; i++)
			{
				palette[i].a = chunk[i];
			}
		}
		else if (!memcmp(id, "grAb", 4) && len == 8)
		{
			leftoffset = int(be32(pos + 8));
			topoffset = int(be32(pos + 12));
		}
		pos += 12 + len;
	}
	if (startofidat == 0 || numcolors == 0)
	{
		return nullptr;
	}

	// The Kex engine's colours (1401825d0): the 256 colours of the PAL lump for an 8-bit image,
	// else colours palnum*16 to palnum*16+15 in place of the first 16. A 4-bit image keeps its
	// colours if it has no more than palnum*16, an 8-bit one if palnum is 16 or more.
	if (bitdepth == 8 && pallump != nullptr)
	{
		for (int i = 0; i < 256; i++)
		{
			palette[i] = PalEntry(palette[i].a, pallump[i * 3], pallump[i * 3 + 1], pallump[i * 3 + 2]);
		}
	}
	else if (palnum > 0 && (bitdepth == 8 ? palnum < 16 : numcolors > palnum * 16))
	{
		for (int i = 0; i < 16; i++)
		{
			const PalEntry c = palnum * 16 + i < 256 ? palette[palnum * 16 + i] : PalEntry(255, 0, 0, 0);
			palette[i] = PalEntry(palette[i].a, c.r, c.g, c.b);
		}
	}
	else if (onlyIfChanged)
	{
		return nullptr;	// drawn as the image itself
	}

	auto image = new FDoom64RecoloredPNG(lumpnum);
	image->Width = width;
	image->Height = height;
	image->BitDepth = bitdepth;
	image->Interlace = interlace;
	image->StartOfIDAT = startofidat;
	image->LeftOffset = leftoffset;
	image->TopOffset = topoffset;
	memcpy(image->Palette, palette, sizeof(palette));

	image->bMasked = false;
	for (int i = 0; i < 256; i++)
	{
		if (image->Palette[i].a == 0) image->bMasked = true;
		else if (image->Palette[i].a != 255) image->Translucent = true;
	}
	return image;
}

//==========================================================================
//
// FDoom64RecoloredPNG :: ReadIndices
//
// One byte per pixel, row by row.
//
//==========================================================================

bool FDoom64RecoloredPNG::ReadIndices(uint8_t *buffer)
{
	auto reader = fileSystem.OpenFileReader(SourceLump);
	reader.Seek(StartOfIDAT, FileSys::FileReader::SeekSet);
	const uint32_t len = reader.ReadUInt32BE();
	reader.Seek(4, FileSys::FileReader::SeekCur);
	return M_ReadIDAT(reader, buffer, Width, Height, Width, BitDepth, 3, Interlace, len);
}

//==========================================================================
//
// FDoom64RecoloredPNG :: CopyPixels
//
//==========================================================================

int FDoom64RecoloredPNG::CopyPixels(FBitmap *bmp, int conversion, int frame)
{
	TArray<uint8_t> pixels(Width * Height, true);
	if (!ReadIndices(pixels.Data()))
	{
		memset(pixels.Data(), 0, pixels.Size());
	}
	bmp->CopyPixelData(0, 0, pixels.Data(), Width, Height, 1, Width, FBitmap::Transform::NONE, Palette);
	return Translucent;
}

//==========================================================================
//
// FDoom64RecoloredPNG :: CreatePalettedPixels
//
// For the paletted uses of the image: the colours matched to the game
// palette, column by column.
//
//==========================================================================

PalettedPixels FDoom64RecoloredPNG::CreatePalettedPixels(int conversion, int frame)
{
	TArray<uint8_t> pixels(Width * Height, true);
	PalettedPixels result(Width * Height);
	if (!ReadIndices(pixels.Data()))
	{
		memset(result.Data(), 0, result.Size());
		return result;
	}

	uint8_t remap[256];
	if (conversion == luminance)
	{
		for (int i = 0; i < 256; i++)
		{
			remap[i] = Palette[i].a == 0 ? 0 : Luminance(Palette[i].r, Palette[i].g, Palette[i].b);
		}
	}
	else
	{
		uint32_t colors[256];
		uint8_t useful[256];
		for (int i = 0; i < 256; i++)
		{
			colors[i] = MAKERGB(Palette[i].r, Palette[i].g, Palette[i].b);
			useful[i] = Palette[i].a != 0;
		}
		MakeRemap((uint32_t *)GPalette.BaseColors, colors, remap, useful, 256);
		for (int i = 0; i < 256; i++)
		{
			if (Palette[i].a == 0) remap[i] = 0;
		}
	}
	ImageHelpers::FlipNonSquareBlockRemap(result.Data(), pixels.Data(), Width, Height, Width, remap);
	return result;
}

//==========================================================================
//
// D64_PaletteImage
//
// The Kex engine's palette rule for any image (1401825d0): for an 8-bit image,
// the lump named PAL, the first 4 letters of the image's lump and the palette
// number (a lump name longer than 8 characters is never found), else colours
// palnum*16 to palnum*16+15.
//
//==========================================================================

FImageSource *D64_PaletteImage(int lumpnum, int palnum)
{
	if (lumpnum < 0 || palnum <= 0)
	{
		return nullptr;
	}
	FString palname;
	palname.Format("PAL%.4s%d", fileSystem.GetFileShortName(lumpnum), palnum);
	palname.ToUpper();
	const int pallump = palname.Len() <= 8 ? fileSystem.CheckNumForName(palname.GetChars()) : -1;
	if (pallump >= 0)
	{
		auto pal = fileSystem.ReadFile(pallump);
		if (pal.size() >= 768)
		{
			return FDoom64RecoloredPNG::TryCreate(lumpnum, pal.bytes(), palnum, true);
		}
	}
	return FDoom64RecoloredPNG::TryCreate(lumpnum, nullptr, palnum, true);
}

//==========================================================================
//
// D64_AddRecoloredSprites
//
//==========================================================================

struct FDoom64SpriteVariant
{
	char Name[5];		// new sprite
	char Source[5];		// recoloured sprite
	int PalLump;
	int Frames;
};

static TArray<FDoom64SpriteVariant> SpriteVariants;

void D64_AddRecoloredSprites()
{
	SpriteVariants.Clear();
	if (!(gameinfo.flags & GI_DOOM64))
	{
		return;
	}

	// Sprite frames, the last loaded image of each name.
	TArray<int> frames;
	const int numlumps = fileSystem.GetNumEntries();
	for (int i = 0; i < numlumps; i++)
	{
		if (fileSystem.GetFileNamespace(i) != FileSys::ns_sprites || strlen(fileSystem.GetFileShortName(i)) < 6)
		{
			continue;
		}
		const char *name = fileSystem.GetFileShortName(i);
		bool replaced = false;
		for (auto &f : frames)
		{
			if (!stricmp(fileSystem.GetFileShortName(f), name))
			{
				f = i;
				replaced = true;
				break;
			}
		}
		if (!replaced) frames.Push(i);
	}

	auto spriteExists = [&](const char *name4)
	{
		for (int f : frames)
		{
			if (!strnicmp(fileSystem.GetFileShortName(f), name4, 4)) return true;
		}
		for (auto &v : SpriteVariants)
		{
			if (!strnicmp(v.Name, name4, 4)) return true;
		}
		return false;
	};

	for (int i = 0; i < numlumps; i++)
	{
		const char *palname = fileSystem.GetFileShortName(i);
		if (strlen(palname) != 8 || strnicmp(palname, "PAL", 3) || palname[7] < '1' || palname[7] > '9' ||
			fileSystem.GetFileNamespace(i) != FileSys::ns_global || fileSystem.CheckNumForName(palname) != i)
		{
			continue;	// not a sprite palette, or replaced by a later file
		}

		FDoom64SpriteVariant v;
		memcpy(v.Source, palname + 3, 4);
		v.Source[4] = 0;
		memcpy(v.Name, palname + 3, 3);
		v.Name[3] = palname[7];
		v.Name[4] = 0;
		for (char &c : v.Source) c = toupper(c);
		for (char &c : v.Name) c = toupper(c);
		v.PalLump = i;
		v.Frames = 0;

		if (spriteExists(v.Name))
		{
			DPrintf(DMSG_NOTIFY, "%s: sprite %s already exists, %s not recoloured\n", palname, v.Name, v.Source);
			continue;
		}
		auto pal = fileSystem.ReadFile(i);
		if (pal.size() < 768)
		{
			DPrintf(DMSG_NOTIFY, "%s: not a palette of 256 colours\n", palname);
			continue;
		}

		for (int f : frames)
		{
			FString name = fileSystem.GetFileShortName(f);
			if (strnicmp(name.GetChars(), v.Source, 4))
			{
				continue;
			}
			auto image = FDoom64RecoloredPNG::TryCreate(f, pal.bytes(), palname[7] - '0');
			if (image == nullptr)
			{
				DPrintf(DMSG_NOTIFY, "%s: %s is not a paletted PNG, not recoloured\n", palname, name.GetChars());
				continue;
			}
			FString texname = FString(v.Name) + name.Mid(4);
			texname.ToUpper();
			TexMan.AddGameTexture(MakeGameTexture(new FImageTexture(image), texname.GetChars(), ETextureType::Sprite));
			v.Frames++;
		}
		if (v.Frames > 0)
		{
			SpriteVariants.Push(v);
		}
	}
}

//==========================================================================
//
// d64_sprites: the recoloured sprites.
//
//==========================================================================

CCMD(d64_sprites)
{
	if (!(gameinfo.flags & GI_DOOM64))
	{
		Printf("d64_sprites: only available when playing DOOM 64.\n");
		return;
	}
	Printf("%u recoloured sprites:\n", SpriteVariants.Size());
	for (auto &v : SpriteVariants)
	{
		Printf("  %s = %s with %s (%s), %d frames\n", v.Name, v.Source, fileSystem.GetFileShortName(v.PalLump),
			fileSystem.GetResourceFileName(fileSystem.GetFileContainer(v.PalLump)), v.Frames);
	}
}

int D64_GreenBlood(int spritenum)
{
	if (sprites[spritenum].dwName != MAKE_ID('B', 'L', 'U', 'D')) return spritenum;
	const int green = GetSpriteIndex("GBLD", false);
	return green > 0 && sprites[green].numframes > 0 ? green : spritenum;
}
