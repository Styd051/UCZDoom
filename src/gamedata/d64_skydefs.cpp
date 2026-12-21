/*
** d64_skydefs.cpp
**
** [UZDoom-64] DOOM 64 sky definitions (SKYDEFS lump).
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The SKYDEFS lump of DOOM64.WAD, or of a mod (the last one wins), gives
** the skies of the game:
**
**     sky "F_SKYA"
**     {
**         pic = "CLOUD"            backpic = "MOUNTB"
**         fogcolor = 0 0 0         basecolor = b0 80 ff    (hexadecimal)
**         highcolor = 0 0 0        lowcolor = 0 0 15
**         cloud  thunder  fire  fadeinbackground  void
**         fogfactor = 985
**     }
**
** Read as the Kex engine reads it (behaviour notes, docs/doom64/kex):
** colours are black and opaque by default, a missing fogfactor is 0, a
** "backpic" sets the background flag, unknown words are skipped, and a
** second definition of the same flat replaces the first. The flat must be
** in the DOOM 64 texture list; its entry is what the maps use as the sky.
** Written for UZDoom: no code is copied.
**
*/

#include "d64_skydefs.h"
#include "c_dispatch.h"
#include "d64_random.h"
#include "d64_sky.h"
#include "d64_textures.h"
#include "filesystem.h"
#include "g_levellocals.h"
#include "gi.h"
#include "printf.h"
#include "sc_man.h"
#include "texturemanager.h"

EXTERN_CVAR(Bool, d64_n64fog)

static TArray<FDoom64SkyDef> Doom64SkyDefs;

//==========================================================================
//
// D64_FindSkyDef
//
//==========================================================================

const FDoom64SkyDef *D64_FindSkyDef(int textureIndex)
{
	if (textureIndex < 0) return nullptr;
	for (const auto &def : Doom64SkyDefs)
	{
		if (def.TextureIndex == textureIndex) return &def;
	}
	return nullptr;
}

//==========================================================================
//
// The next word of a text, cut like the Kex engine does (140068a20, numbers
// 140068370): a word that starts with a letter takes letters and digits; one
// that starts with a digit is a number, which stops at the first character
// that does not belong to it. A first 0 stands alone, unless 'x', '.' or an
// exponent follows. "5a" is thus "5" then "a", and "0c" is "0" then "c".
//
//==========================================================================

static FString NextKexWord(const char *&p)
{
	auto isletter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
	auto isdigit = [](char c) { return c >= '0' && c <= '9'; };
	auto ishex = [=](char c) { return isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); };

	const char *const start = p;
	if (isletter(*p))
	{
		while (isletter(*p) || isdigit(*p)) p++;
	}
	else if (isdigit(*p))
	{
		const bool zero = *p++ == '0';
		if (zero && (*p == 'x' || *p == 'X'))
		{
			p++;
			while (ishex(*p)) p++;
		}
		else
		{
			if (!zero) while (isdigit(*p)) p++;
			if (*p == '.')
			{
				p++;
				while (isdigit(*p)) p++;
			}
			if (*p == 'e' || *p == 'E')
			{
				p++;
				if (*p == '+' || *p == '-' || isdigit(*p))
				{
					p++;
					while (isdigit(*p)) p++;
				}
			}
		}
	}
	else if (*p != 0)
	{
		p++;
	}
	return FString(start, size_t(p - start));
}

//==========================================================================
//
// Reads a colour after "=": the first three words as hexadecimal numbers,
// opaque. The Kex engine (140155910) then skips the words that are left,
// so "5a 2a 00" gives 05 0a 02.
//
//==========================================================================

static PalEntry ParseSkyColor(FScanner &sc)
{
	sc.MustGetStringName("=");
	int rgb[3], usual[3] = {};
	int count = 0, values = 0;
	FString text;
	while (count < 3)
	{
		sc.MustGetString();
		if (values < 3) usual[values] = int(strtol(sc.String, nullptr, 16)) & 255;
		values++;
		text.AppendFormat("%s%s", text.IsEmpty() ? "" : " ", sc.String);
		for (const char *p = sc.String; *p != 0 && count < 3; )
		{
			rgb[count++] = int(strtol(NextKexWord(p).GetChars(), nullptr, 16)) & 255;
		}
	}
	// What is left of the three values, on the same line.
	for (; values < 3 && sc.GetString(); values++)
	{
		if (sc.Crossed)
		{
			sc.UnGet();
			break;
		}
		usual[values] = int(strtol(sc.String, nullptr, 16)) & 255;
		text.AppendFormat(" %s", sc.String);
	}
	if (rgb[0] != usual[0] || rgb[1] != usual[1] || rgb[2] != usual[2])
	{
		DPrintf(DMSG_WARNING, "SKYDEFS: colour '%s' read as %02x %02x %02x, as the Kex engine does.\n",
			text.GetChars(), rgb[0], rgb[1], rgb[2]);
	}
	return PalEntry(255, rgb[0], rgb[1], rgb[2]);
}

static FTextureID SkyPicture(const FString &name)
{
	if (name.IsEmpty()) return FNullTextureID();
	FTextureID id = TexMan.CheckForTexture(name.GetChars(), ETextureType::MiscPatch);
	if (!id.isValid()) Printf("SKYDEFS: picture '%s' not found.\n", name.GetChars());
	return id.isValid() ? id : FNullTextureID();
}

//==========================================================================
//
// D64_ParseSkyDefs
//
// Called once the DOOM 64 texture list is known (d_main.cpp).
//
//==========================================================================

void D64_ParseSkyDefs()
{
	Doom64SkyDefs.Clear();
	if (!(gameinfo.flags & GI_DOOM64)) return;

	const int lump = fileSystem.CheckNumForName("SKYDEFS", FileSys::ns_global);
	if (lump < 0) return;

	FScanner sc(lump);
	while (sc.GetString())
	{
		if (!sc.Compare("sky"))
		{
			sc.ScriptError("SKYDEFS: 'sky' expected, got '%s'", sc.String);
		}

		FDoom64SkyDef def;
		sc.MustGetString();
		def.Name = sc.String;
		def.Name.ToUpper();
		sc.MustGetStringName("{");
		while (!sc.CheckString("}"))
		{
			sc.MustGetString();
			if (sc.Compare("pic") || sc.Compare("backpic"))
			{
				const bool back = sc.Compare("backpic");
				sc.MustGetStringName("=");
				sc.MustGetString();
				(back ? def.BackPic : def.Pic) = sc.String;
				if (back) def.Flags |= D64_SKY_BACKPIC;
			}
			else if (sc.Compare("fogcolor")) def.FogColor = ParseSkyColor(sc);
			else if (sc.Compare("basecolor")) def.BaseColor = ParseSkyColor(sc);
			else if (sc.Compare("highcolor")) def.HighColor = ParseSkyColor(sc);
			else if (sc.Compare("lowcolor")) def.LowColor = ParseSkyColor(sc);
			else if (sc.Compare("fogfactor"))
			{
				sc.MustGetStringName("=");
				sc.MustGetNumber();
				def.FogFactor = sc.Number;
			}
			else if (sc.Compare("cloud")) def.Flags |= D64_SKY_CLOUD;
			else if (sc.Compare("thunder")) def.Flags |= D64_SKY_THUNDER;
			else if (sc.Compare("fire")) def.Flags |= D64_SKY_FIRE;
			else if (sc.Compare("fadeinbackground")) def.Flags |= D64_SKY_FADEINBACKGROUND;
			else if (sc.Compare("void")) def.Flags |= D64_SKY_VOID;
			else
			{
				// The Kex engine skips the words it does not know.
				sc.ScriptMessage("SKYDEFS: unknown keyword '%s' ignored", sc.String);
			}
		}

		def.TextureIndex = Doom64Textures.FindName(def.Name.GetChars());
		if (def.TextureIndex < 0)
		{
			// The Kex engine stops with "W_GetNumForName: ... not found!"; here the sky is only left out.
			Printf("SKYDEFS: sky texture '%s' not found, ignored.\n", def.Name.GetChars());
			continue;
		}
		def.PicTexture = SkyPicture(def.Pic);
		def.BackPicTexture = SkyPicture(def.BackPic);

		bool replaced = false;
		for (auto &old : Doom64SkyDefs)
		{
			if (old.TextureIndex == def.TextureIndex)
			{
				old = def;
				replaced = true;
				break;
			}
		}
		if (!replaced) Doom64SkyDefs.Push(def);
	}
	Printf("DOOM 64 skies: %u.\n", Doom64SkyDefs.Size());
}

//==========================================================================
//
// d64_skydefs
//
// Lists the sky definitions and the sky of the current map.
//
//==========================================================================

CCMD(d64_skydefs)
{
	if (!(gameinfo.flags & GI_DOOM64))
	{
		Printf("d64_skydefs: only available when playing DOOM 64.\n");
		return;
	}

	static const char *const flagNames[] = { "cloud", "thunder", "fire", "backpic", "fadeinbackground", "void" };
	for (const auto &def : Doom64SkyDefs)
	{
		FString flags;
		for (int i = 0; i < 6; i++)
		{
			if (def.Flags & (1u << i)) flags.AppendFormat(" %s", flagNames[i]);
		}
		Printf("D64SKY %s entry %d pic '%s'%s backpic '%s'%s fog %06x base %06x high %06x low %06x fogfactor %d flags%s\n",
			def.Name.GetChars(), def.TextureIndex,
			def.Pic.GetChars(), def.Pic.IsNotEmpty() && !def.PicTexture.isValid() ? " (missing)" : "",
			def.BackPic.GetChars(), def.BackPic.IsNotEmpty() && !def.BackPicTexture.isValid() ? " (missing)" : "",
			def.FogColor.d & 0xffffff, def.BaseColor.d & 0xffffff, def.HighColor.d & 0xffffff, def.LowColor.d & 0xffffff,
			def.FogFactor, flags.IsEmpty() ? " none" : flags.GetChars());
	}
	Printf("D64SKY total %u\n", Doom64SkyDefs.Size());

	auto Level = primaryLevel;
	if (Level != nullptr && Level->maptype == MAPTYPE_DOOM64)
	{
		const auto *sky = D64_FindSkyDef(Level->Doom64SkyIndex);
		float offx, offy;
		D64_GetCloudOffsets(offx, offy);
		Printf("D64SKY map %s sky %s entry %d fade %d%s visible %d\n", Level->MapName.GetChars(),
			sky != nullptr ? sky->Name.GetChars() : "none", Level->Doom64SkyIndex,
			Level->Doom64SkyFade, Level->Doom64SkyFadeOn ? " (fading in)" : "", int(Level->Doom64SkyVisible));
		Printf("D64SKY clouds offset %d %d thunder tics %d flash %d high %06x low %06x mrandom %d\n",
			int(offx * 4096), int(offy * 4096), Level->Doom64ThunderTics, Level->Doom64ThunderFlash,
			Level->Doom64SkyHigh.d & 0xffffff, Level->Doom64SkyLow.d & 0xffffff, D64_MRandomIndex());
		Printf("D64SKY fog near %.6f (%.0f to %.0f units) colour %06x\n", Level->Doom64FogNear,
			Level->Doom64FogNear * 3808, min(Level->Doom64FogNear * 10.f, 1.f) * 3808, Level->Doom64FogColor.d & 0xffffff);
		// The curve of the N64: hardware fog from FogNear to 1000 of the depth that its projection
		// (near 8, far 3808) gives in 0..1000, that is from 60928 / (7616 - 7.6 FogNear) units.
		const float f = Level->Doom64FogFactor;
		Printf("D64SKY fog n64 factor %.0f (%.0f to 3808 units) d64_n64fog %d\n", f,
			f < 1000 ? 60928.f / (7616.f - 7.6f * f) : 3808.f, int(d64_n64fog));
	}
}
