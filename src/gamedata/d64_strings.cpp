/*
** d64_strings.cpp
**
** [UZDoom-64] DOOM 64 localization strings.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Doom64.kpf keeps the game's texts (map names, cluster texts, menus...)
** in localization/loc_<language>.txt, UTF-8, one entry per line:
**
**     key = "value"      // comment
**
** with \n escapes and #ifdef KEX_PLATFORM_... blocks for console versions,
** none of which is defined here. The entries are converted to the
** LANGUAGE format and added to the string table.
**
** The Kex engine's big font draws an arrow for the codes /r (left), /l
** (right), /u (up) and /d (down), as Doom64EX's does: "/r Return". These
** codes become the arrows of Unicode, which our big font has.
**
*/

#include "d64_strings.h"
#include "c_dispatch.h"
#include "filesystem.h"
#include "gstrings.h"
#include "printf.h"
#include "stringtable.h"

//==========================================================================
//
// ConvertKexArrows
//
// Only the codes that stand alone: the texts also have web addresses.
//
//==========================================================================

static FString ConvertKexArrows(const FString &text)
{
	FString out;
	const char *chars = text.GetChars();
	const size_t len = text.Len();
	for (size_t i = 0; i < len; i++)
	{
		if (chars[i] == '/' && i + 1 < len && (i == 0 || chars[i - 1] == ' ') && (i + 2 == len || chars[i + 2] == ' '))
		{
			const char *arrow = nullptr;
			switch (chars[i + 1])
			{
			case 'r': arrow = "\u2190"; break;
			case 'u': arrow = "\u2191"; break;
			case 'l': arrow = "\u2192"; break;
			case 'd': arrow = "\u2193"; break;
			}
			if (arrow != nullptr)
			{
				out << arrow;
				i++;
				continue;
			}
		}
		out << chars[i];
	}
	return out;
}

//==========================================================================
//
// ConvertKexStrings
//
// Converts one loc file to LANGUAGE text for the given languages.
//
//==========================================================================

static FString ConvertKexStrings(const FString &source, const char *languages, int &count)
{
	FString out;
	out.Format("[%s]\n", languages);

	TArray<bool> outer;		// state outside each open #if block
	bool active = true;

	auto lines = source.Split("\n", FString::TOK_SKIPEMPTY);
	for (auto &line : lines)
	{
		line.StripLeftRight();
		if (line.IsEmpty() || line.IndexOf("//") == 0) continue;

		const char *chars = line.GetChars();
		if (chars[0] == '#')
		{
			if (line.IndexOf("#ifdef") == 0) { outer.Push(active); active = false; }
			else if (line.IndexOf("#ifndef") == 0) { outer.Push(active); }
			else if (line.IndexOf("#else") == 0) { if (outer.Size()) active = outer.Last() && !active; }
			else if (line.IndexOf("#endif") == 0) { if (outer.Size()) outer.Pop(active); }
			continue;
		}
		if (!active) continue;

		const auto equal = line.IndexOf('=');
		const auto open = equal >= 0 ? line.IndexOf('"', equal + 1) : -1;
		if (open < 0) continue;

		// Find the closing quote, skipping escaped characters.
		ptrdiff_t close = -1;
		for (ptrdiff_t i = open + 1; i < ptrdiff_t(line.Len()); i++)
		{
			if (chars[i] == '\\') i++;
			else if (chars[i] == '"') { close = i; break; }
		}
		if (close < 0) continue;

		FString key = line.Left(equal);
		key.StripLeftRight();
		if (key.IsEmpty()) continue;

		out << key << " = \"" << ConvertKexArrows(line.Mid(open + 1, close - open - 1)) << "\";\n";
		count++;
	}
	return out;
}

//==========================================================================
//
// d64_text <key>
//
// Shows a localized string, e.g. d64_text cluster_text_1.
//
//==========================================================================

CCMD(d64_text)
{
	if (argv.argc() < 2)
	{
		Printf("Usage: d64_text <key>\n");
		return;
	}
	const char *text = GStrings.CheckString(argv[1]);
	Printf("%s = %s\n", argv[1], text ? text : "(not found)");
}

//==========================================================================
//
// D64_LoadStrings
//
//==========================================================================

void D64_LoadStrings(FStringTable &strings, FileSys::FileSystem &files)
{
	static const struct { const char *file; const char *languages; } kexLanguages[] =
	{
		{ "english", "enu default" },	// first: it is the fallback for missing entries
		{ "french", "fr" },
		{ "german", "de" },
		{ "italian", "it" },
		{ "spanish", "es" },
	};

	for (const auto &lang : kexLanguages)
	{
		FStringf name("localization/loc_%s.txt", lang.file);
		const int lump = files.CheckNumForFullName(name.GetChars());
		if (lump < 0) continue;

		auto data = files.ReadFile(lump);
		FString source(data.string(), data.size());
		if (source.IndexOf("\xEF\xBB\xBF") == 0) source = source.Mid(3);	// UTF-8 byte order mark

		int count = 0;
		const FString text = ConvertKexStrings(source, lang.languages, count);
		strings.LoadLanguageText(files.GetFileContainer(lump), text);
		DPrintf(DMSG_NOTIFY, "%s: %d strings.\n", name.GetChars(), count);
	}
}
