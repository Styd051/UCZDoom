/*
** d64_fonts.cpp
**
** [UZDoom-64] DOOM 64 fonts.
**
** Behaviour of the Kex engine (big font 140195a40, small font 140196980,
** docs/doom64/kex/kex-notes.md, "Polices"), which is that of Doom64EX
** (Draw_BigText, Draw_Text) and DOOM64-RE (ST_DrawString, ST_Message) with
** accented letters. Written for UZDoom: no code is copied; the positions
** below are those of the characters in the images.
**
** DOOM 64 keeps its characters in two images of the WAD:
** - SYMBOLS, the big font: letters of any width, one after the other. The
**   bottom of a letter is 14 pixels under the top of the line, a line is 16
**   pixels high. A space, or a character the font does not have, is a blank
**   of 6 pixels;
** - SFONT, the small font: cells of 8x8 pixels, small letters drawn as
**   capitals, lines of 8 pixels.
**
** The Kex engine draws the capitals A, E, I, O, U and Y of the big font
** without their grave, acute and circumflex accents.
**
** The letters are grey: the engine multiplies them by the colour of the text.
** The fonts cover luminosity 0 to 255, so that a text colour going from black
** to a colour (textcolors.txt) gives the same result.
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

#include "d64_fonts.h"
#include "bitmap.h"
#include "c_dispatch.h"
#include "filesystem.h"
#include "gametexture.h"
#include "gi.h"
#include "image.h"
#include "printf.h"
#include "tarray.h"
#include "texturemanager.h"
#include "textures.h"
#include "utf8.h"
#include "v_font.h"

enum
{
	SHEET_BIG,
	SHEET_SMALL,
	NUM_SHEETS,

	BIGFONT_BOTTOM = 14,	// from the top of the line to the bottom of the letters
	BIGFONT_LINE = 16,
	BIGFONT_SPACE = 6,

	SMALLFONT_CELL = 8,
};

// The two images. Like the engine's font sheets, they stay in memory: the characters are read from
// them each time the renderer needs their texture.
static FBitmap FontSheets[NUM_SHEETS];

//==========================================================================
//
// One character of a sheet
//
//==========================================================================

class FDoom64FontImage : public FImageSource
{
	int Sheet, X, Y;

public:
	FDoom64FontImage(int sheet, int x, int y, int width, int height) : Sheet(sheet), X(x), Y(y)
	{
		Width = width;
		Height = height;
	}

	int CopyPixels(FBitmap *bmp, int conversion, int frame = 0) override
	{
		const FBitmap &sheet = FontSheets[Sheet];
		bmp->CopyPixelDataRGB(0, 0, sheet.GetPixels() + 4 * X + sheet.GetPitch() * Y, Width, Height, 4, sheet.GetPitch(),
			FBitmap::Transform::NONE, CF_BGRA);
		return 0;
	}
};

//==========================================================================
//
// FDoom64Font
//
//==========================================================================

class FDoom64Font : public FFont
{
public:
	FDoom64Font(const char *name, int lump, int spacewidth, int lineheight, int lastchar);

	// Cuts a character out of a sheet and draws it top pixels under the top of the line.
	void AddFromSheet(int code, int sheet, int x, int y, int width, int height, int top);
	void AddTexture(int code, FGameTexture *texture, int width);
	void AddAlias(int code, int original);
	bool Has(int code) const { return code >= FirstChar && code <= LastChar && Chars[code - FirstChar].OriginalPic != nullptr; }
	void Finish() { FixXMoves(); }
};

FDoom64Font::FDoom64Font(const char *name, int lump, int spacewidth, int lineheight, int lastchar) : FFont(lump, name)
{
	Type = Custom;
	FirstChar = '!';
	LastChar = lastchar;
	SpaceWidth = spacewidth;
	FontHeight = lineheight;
	GlobalKerning = 0;
	MinLum = 0;
	MaxLum = 255;
	Chars.Resize(LastChar - FirstChar + 1);
}

void FDoom64Font::AddFromSheet(int code, int sheet, int x, int y, int width, int height, int top)
{
	// A mod may have a smaller image.
	if (x + width > FontSheets[sheet].GetWidth() || y + height > FontSheets[sheet].GetHeight())
	{
		return;
	}
	auto image = new FDoom64FontImage(sheet, x, y, width, height);
	auto texture = MakeGameTexture(new FImageTexture(image), nullptr, ETextureType::FontChar);
	texture->SetWorldPanning(true);
	texture->SetOffsets(0, -top);
	TexMan.AddGameTexture(texture);
	AddTexture(code, texture, width);
}

void FDoom64Font::AddTexture(int code, FGameTexture *texture, int width)
{
	Chars[code - FirstChar].OriginalPic = texture;
	Chars[code - FirstChar].XMove = width;
}

void FDoom64Font::AddAlias(int code, int original)
{
	Chars[code - FirstChar] = Chars[original - FirstChar];
}

//==========================================================================
//
// LoadSheet
//
// Reads the last loaded image of this name. Returns its lump (0 if a mod
// makes it from several images), -1 if there is none.
//
//==========================================================================

static int LoadSheet(int sheet, const char *name)
{
	const FTextureID id = TexMan.CheckForTexture(name, ETextureType::MiscPatch);
	auto texture = id.isValid() ? TexMan.GetGameTexture(id) : nullptr;
	auto image = texture && texture->GetTexture() ? texture->GetTexture()->GetImage() : nullptr;
	if (image == nullptr)
	{
		return -1;
	}
	FontSheets[sheet].Destroy();
	FontSheets[sheet].Create(image->GetWidth(), image->GetHeight());
	image->CopyPixels(&FontSheets[sheet], FImageSource::normal);
	return max(image->LumpNum(), 0);
}

//==========================================================================
//
// D64_CreateBigFont
//
//==========================================================================

// The characters of SYMBOLS. The cedillas go one pixel under the other letters. The arrows, which
// the texts write /r /u /l /d (d64_strings.cpp), have their Unicode code.
static const struct { uint16_t code; uint8_t x, y, width, height, under; } BigChars[] =
{
	{ '!', 28, 28, 7, 14 }, { '%', 36, 28, 15, 14 }, { '\'', 235, 137, 5, 14 },
	{ '-', 67, 28, 14, 13 }, { '.', 14, 29, 6, 13 }, { '0', 120, 14, 13, 13 },
	{ '1', 134, 14, 9, 13 }, { '2', 144, 14, 14, 13 }, { '3', 159, 14, 14, 13 },
	{ '4', 174, 14, 16, 13 }, { '5', 191, 14, 13, 13 }, { '6', 205, 14, 13, 13 },
	{ '7', 219, 14, 14, 13 }, { '8', 234, 14, 14, 13 }, { '9', 0, 29, 13, 13 },
	{ ':', 21, 29, 6, 13 }, { '?', 52, 28, 13, 13 }, { 'A', 0, 0, 13, 13 }, { 'B', 14, 0, 13, 13 },
	{ 'C', 28, 0, 13, 13 }, { 'D', 42, 0, 14, 13 }, { 'E', 57, 0, 14, 13 }, { 'F', 72, 0, 10, 13 },
	{ 'G', 87, 0, 15, 13 }, { 'H', 103, 0, 15, 13 }, { 'I', 119, 0, 6, 13 },
	{ 'J', 126, 0, 13, 13 }, { 'K', 140, 0, 14, 13 }, { 'L', 155, 0, 11, 13 },
	{ 'M', 167, 0, 15, 13 }, { 'N', 183, 0, 16, 13 }, { 'O', 200, 0, 15, 13 },
	{ 'P', 216, 0, 13, 13 }, { 'Q', 230, 0, 15, 13 }, { 'R', 246, 0, 13, 13 },
	{ 'S', 0, 14, 14, 13 }, { 'T', 15, 14, 14, 13 }, { 'U', 30, 14, 13, 13 },
	{ 'V', 44, 14, 15, 13 }, { 'W', 60, 14, 15, 13 }, { 'X', 76, 14, 15, 13 },
	{ 'Y', 92, 14, 13, 13 }, { 'Z', 106, 14, 13, 13 }, { '_', 114, 43, 11, 11 },
	{ 'a', 83, 31, 10, 11 }, { 'b', 93, 31, 10, 11 }, { 'c', 103, 31, 11, 11 },
	{ 'd', 114, 31, 11, 11 }, { 'e', 125, 31, 11, 11 }, { 'f', 136, 31, 11, 11 },
	{ 'g', 147, 31, 12, 11 }, { 'h', 159, 31, 12, 11 }, { 'i', 171, 31, 4, 11 },
	{ 'j', 175, 31, 10, 11 }, { 'k', 185, 31, 11, 11 }, { 'l', 196, 31, 9, 11 },
	{ 'm', 205, 31, 12, 11 }, { 'n', 217, 31, 13, 11 }, { 'o', 230, 31, 12, 11 },
	{ 'p', 242, 31, 11, 11 }, { 'q', 0, 43, 12, 11 }, { 'r', 12, 43, 11, 11 },
	{ 's', 23, 43, 11, 11 }, { 't', 34, 43, 10, 11 }, { 'u', 44, 43, 11, 11 },
	{ 'v', 55, 43, 12, 11 }, { 'w', 67, 43, 13, 11 }, { 'x', 80, 43, 13, 11 },
	{ 'y', 93, 43, 10, 11 }, { 'z', 103, 43, 11, 11 }, { 0xa1, 229, 137, 5, 14 },
	{ 0xae, 249, 115, 11, 16 }, { 0xbf, 215, 137, 13, 14 }, { 0xc4, 0, 115, 13, 16 },
	{ 0xc6, 192, 138, 22, 13 }, { 0xc7, 14, 118, 13, 14, 1 }, { 0xcb, 28, 115, 14, 16 },
	{ 0xcf, 42, 115, 7, 16 }, { 0xd1, 241, 136, 16, 15 }, { 0xd6, 50, 115, 15, 16 },
	{ 0xdc, 66, 115, 13, 16 }, { 0xdf, 81, 118, 10, 13 }, { 0xe0, 92, 117, 10, 14 },
	{ 0xe1, 103, 117, 10, 14 }, { 0xe2, 114, 117, 10, 14 }, { 0xe4, 125, 117, 10, 14 },
	{ 0xe6, 136, 120, 10, 11 }, { 0xe7, 153, 120, 11, 12, 1 }, { 0xe8, 165, 117, 11, 14 },
	{ 0xe9, 177, 117, 11, 14 }, { 0xea, 189, 117, 11, 14 }, { 0xeb, 201, 117, 11, 14 },
	{ 0xec, 213, 117, 4, 14 }, { 0xed, 218, 117, 4, 14 }, { 0xee, 222, 117, 5, 14 },
	{ 0xef, 228, 117, 7, 14 }, { 0xf1, 235, 117, 13, 14 }, { 0xf2, 0, 137, 12, 14 },
	{ 0xf3, 13, 137, 12, 14 }, { 0xf4, 26, 137, 12, 14 }, { 0xf6, 39, 137, 12, 14 },
	{ 0xf9, 52, 137, 11, 14 }, { 0xfa, 64, 137, 11, 14 }, { 0xfb, 76, 137, 11, 14 },
	{ 0xfc, 88, 137, 11, 14 }, { 0xfd, 181, 137, 10, 14 }, { 0xff, 100, 137, 10, 14 },
	{ 0x152, 111, 138, 22, 13 }, { 0x153, 148, 140, 21, 11 }, { 0x178, 134, 136, 13, 15 },
	{ 0x1ef3, 170, 137, 10, 14 }, { 0x2190, 169, 96, 7, 13 }, { 0x2191, 143, 96, 13, 13 },
	{ 0x2192, 134, 97, 7, 11 }, { 0x2193, 156, 96, 13, 13 },
};

// Capitals drawn without their accent.
static const struct { uint16_t code; char letter; } PlainCapitals[] =
{
	{ 0xc0, 'A' }, { 0xc1, 'A' }, { 0xc2, 'A' }, { 0xc8, 'E' }, { 0xc9, 'E' }, { 0xca, 'E' },
	{ 0xcc, 'I' }, { 0xcd, 'I' }, { 0xce, 'I' }, { 0xd2, 'O' }, { 0xd3, 'O' }, { 0xd4, 'O' },
	{ 0xd9, 'U' }, { 0xda, 'U' }, { 0xdb, 'U' }, { 0xdd, 'Y' }, { 0x1ef2, 'Y' },
};

FFont *D64_CreateBigFont(const char *name)
{
	const int lump = LoadSheet(SHEET_BIG, "SYMBOLS");
	if (lump < 0)
	{
		return nullptr;
	}

	auto font = new FDoom64Font(name, lump, BIGFONT_SPACE, BIGFONT_LINE, 0x2193);
	for (const auto &c : BigChars)
	{
		font->AddFromSheet(c.code, SHEET_BIG, c.x, c.y, c.width, c.height, BIGFONT_BOTTOM + c.under - c.height);
	}
	for (const auto &c : PlainCapitals)
	{
		font->AddAlias(c.code, c.letter);
	}
	font->Finish();
	return font;
}

//==========================================================================
//
// D64_CreateSmallFont
//
//==========================================================================

// The fourth line of SFONT, cell by cell. Its second line has the letters A to Z, its third is not used.
static const uint16_t SmallAccents[] =
{
	0xc4, 0xc7, 0xcb, 0xcf, 0xd6, 0xdc, 0xdf, 0xc0, 0xc1, 0xc2, 0xc6, 0xc8, 0xc9, 0xca, 0xcc,
	0xcd, 0xce, 0xd1, 0xd2, 0xd3, 0xd4, 0xd9, 0xda, 0xdb, 0x178, 0x1ef2, 0xdd, 0x152, 0xa1, 0xbf,
};

FFont *D64_CreateSmallFont(const char *name, const FFont *fallback)
{
	const int lump = LoadSheet(SHEET_SMALL, "SFONT");
	if (lump < 0)
	{
		return nullptr;
	}

	auto font = new FDoom64Font(name, lump, SMALLFONT_CELL, SMALLFONT_CELL, 0x2122);
	auto addCell = [&](int code, int column, int row)
	{
		font->AddFromSheet(code, SHEET_SMALL, column * SMALLFONT_CELL, row * SMALLFONT_CELL, SMALLFONT_CELL, SMALLFONT_CELL, 0);
	};

	for (int code = '!'; code <= '`'; code++)
	{
		addCell(code, (code - '!') % 32, (code - '!') / 32);
	}
	int column = 0;
	for (int code : SmallAccents)
	{
		addCell(code, column++, 3);
	}

	// The other characters, for the languages the Kex engine does not have. 0x80 to 0x9f are control codes.
	if (fallback != nullptr)
	{
		for (int code = '{'; code <= 0x2122; code++)
		{
			if (!font->Has(code) && !myislower(code) && (code < 0x80 || code > 0x9f) && fallback->GetCharCode(code, true) == code)
			{
				int width;
				auto texture = fallback->GetChar(code, CR_UNTRANSLATED, &width);
				font->AddTexture(code, texture, width);
			}
		}
	}

	// Small letters are drawn as capitals.
	for (int code = 'a'; code <= 0x2122; code++)
	{
		if (!font->Has(code) && myislower(code))
		{
			const int upper = upperforlower[code];
			if (upper != code && font->Has(upper))
			{
				font->AddAlias(code, upper);
			}
			else if (fallback != nullptr && fallback->GetCharCode(code, true) == code)
			{
				int width;
				auto texture = fallback->GetChar(code, CR_UNTRANSLATED, &width);
				font->AddTexture(code, texture, width);
			}
		}
	}
	font->Finish();
	return font;
}

//==========================================================================
//
// d64_fonts [text]
//
// Shows the fonts in use and the characters of the text they do not have.
//
//==========================================================================

CCMD(d64_fonts)
{
	const struct { const char *use; FFont *font; } fonts[] = { { "big", BigFont }, { "small", SmallFont } };
	for (const auto &f : fonts)
	{
		if (f.font == nullptr) continue;

		int count = 0;
		for (int code = '!'; code <= 0x2193; code++)
		{
			if (f.font->GetCharCode(code, true) == code) count++;
		}
		const int lump = f.font->GetLump();
		Printf("%s font: %s, %d characters, lines of %d, space of %d, %s\n", f.use, f.font->GetName().GetChars(), count,
			f.font->GetHeight(), f.font->GetSpaceWidth(), lump >= 0 ? fileSystem.GetFileFullPath(lump).c_str() : "no lump");

		if (argv.argc() > 1)
		{
			const uint8_t *text = (const uint8_t *)argv[1];
			FString missing;
			while (*text)
			{
				const int code = GetCharFromString(text);
				if (code > ' ' && f.font->GetCharCode(code, true) < 0) missing << MakeUTF8(code);
			}
			Printf("  width %d, missing: %s\n", f.font->StringWidth(argv[1]), missing.IsEmpty() ? "none" : missing.GetChars());
		}
	}
}
