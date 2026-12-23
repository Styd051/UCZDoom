/*
** d64_checkmaps.cpp
**
** [UZDoom-64] d64_checkmaps: reads every DOOM 64 map of the loaded files,
** without loading them, and lists what their data use that UZDoom-64 does
** not yet do as the Kex engine, what the Kex engine itself does not know,
** and where each map exits.
**
** The lists of what the Kex engine knows come from its code (see
** docs/doom64/kex/kex-notes.md, "Contrôle des cartes"): the special numbers
** of P_UseSpecialLine (14017a910, D64_IsKnownSpecial), the sector specials
** of P_AddSectorSpecial (14017dfb0, D64_IsKnownSectorSpecial) and the editor
** numbers of its thing table (1403e9540), whose unknown things
** P_SpawnMapThing (140163410) does not spawn. Written for UZDoom: no code
** is copied.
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

#include <algorithm>

#include "c_dispatch.h"
#include "cmdlib.h"
#include "filesystem.h"
#include "gi.h"
#include "printf.h"
#include "info.h"
#include "p_setup.h"
#include "g_mapinfo.h"
#include "d64_defs.h"
#include "d64_specials.h"
#include "d64_lights.h"
#include "d64_textures.h"

// The editor numbers of the Kex engine's thing table (131 types, 107 with a
// number), and 1, the player start, which P_SpawnMapThing takes first.
static const uint16_t D64KexThings[] =
{
	0, 1, 5, 6, 8, 9, 13, 14, 16, 17, 24, 34, 38, 39, 40, 58, 67, 68, 69, 71, 82, 83, 84, 89, 90,
	1001, 1003, 1005, 1006, 1007, 1008, 1009, 1010, 1011, 1012, 1013, 1014, 1015, 1016, 1017, 1018,
	1019, 1020, 1022, 1023, 1024, 1025, 1028, 1029, 1031, 1032, 1033, 1034, 1035, 1036, 1037, 1038,
	1039, 1042, 1043, 1044, 1045, 1046, 1047, 1048, 1049, 1050, 1051,
	2001, 2002, 2003, 2004, 2005, 2006, 2007, 2008, 2010, 2011, 2012, 2013, 2014, 2015, 2018, 2019,
	2022, 2023, 2024, 2025, 2026, 2045, 2046, 2047, 2048, 2049, 2050, 2051,
	3001, 3002, 3003, 3004, 3005, 3006, 3007, 3008, 3009, 3010, 3013, 3014,
};

static bool D64_IsKexThing(int type)
{
	for (const int known : D64KexThings)
	{
		if (known == type) return true;
	}
	return false;
}

// A DOOM 64 class for a number of the Kex engine: one of the Doom64 classes,
// or the markers 14 (teleport destination) and 90 (laser marker).
static bool D64_IsDoom64Class(const PClassActor *type)
{
	const char *name = type->TypeName.GetChars();
	return !strnicmp(name, "Doom64", 6) || !stricmp(name, "TeleportDest") || !stricmp(name, "MapSpot");
}

// Keys of the locks, in the order the Kex engine tests them (blue, yellow,
// red: only the first bit of the word counts): card and skull numbers.
struct FD64LockKey
{
	int bit;
	const char *color;
	int card, skull;
};

static const FD64LockKey D64LockKeys[] =
{
	{ D64_SPECIAL_BLUE,		"blue",		5,	40 },
	{ D64_SPECIAL_YELLOW,	"yellow",	6,	39 },
	{ D64_SPECIAL_RED,		"red",		13,	38 },
};

static int D64_ReadShort(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }
static unsigned D64_ReadWord(const uint8_t *p) { return p[0] | (p[1] << 8); }

//==========================================================================
//
// What is found, by kind
//
//==========================================================================

enum
{
	D64CHECK_TODO,		// the Kex engine does it, UZDoom-64 does not yet
	D64CHECK_KEX,		// the Kex engine does not know it either: done as there
	D64CHECK_NOTE,		// to know (exits, keys)
	D64CHECK_KINDS
};

static const char *const D64CheckNames[D64CHECK_KINDS] = { "to do", "unknown to the Kex engine", "note" };

struct FD64MapCheck
{
	FString name;
	int counts[D64CHECK_KINDS] = {};
	TArray<FString> details;

	void Add(int kind, const FString &text)
	{
		counts[kind]++;
		details.Push(FStringf("  %s: %s", D64CheckNames[kind], text.GetChars()));
	}
};

// One line per number found, with its count and the first record.
struct FD64Found
{
	int count = 0;
	int first = -1;
};

using FD64FoundMap = TMap<int, FD64Found>;

static void D64_Note(FD64FoundMap &found, int key, int index)
{
	FD64Found &f = found[key];
	if (f.count++ == 0) f.first = index;
}

static TArray<int> D64_SortedKeys(FD64FoundMap &found)
{
	TArray<int> keys;
	FD64FoundMap::Iterator it(found);
	FD64FoundMap::Pair *pair;
	while (it.NextPair(pair)) keys.Push(pair->Key);
	std::sort(keys.begin(), keys.end());
	return keys;
}

// Over all the maps: in how many maps each unknown number is found.
struct FD64CheckTotals
{
	FD64FoundMap lineSpecials, sectorSpecials, thingTypes;
	int textureMaps = 0;
};

//==========================================================================
//
// D64_CheckMap
//
//==========================================================================

static void D64_CheckMap(MapData *map, FD64MapCheck &check, FD64CheckTotals &totals)
{
	const auto things = map->Read(ML_THINGS);
	const auto lines = map->Read(ML_LINEDEFS);
	const auto sides = map->Read(ML_SIDEDEFS);
	const auto sectors = map->Read(ML_SECTORS);
	const auto macrolump = map->Read(ML_MACROS);
	const unsigned numthings = things.Size() / 14, numlines = lines.Size() / 16;
	const unsigned numsides = sides.Size() / 12, numsectors = sectors.Size() / 24;

	// Macros as the loader reads them: the records of each macro, without the last one (its end).
	struct FMacroRecord { int batch, tag, special; };
	TArray<TArray<FMacroRecord>> macros;
	if (macrolump.Size() >= 8)
	{
		const uint8_t *raw = macrolump.Data();
		const size_t size = macrolump.Size();
		auto word = [&](size_t pos) { return pos + 2 <= size ? D64_ReadShort(raw + pos) : 0; };
		const int nummacros = word(0);
		size_t pos = 4;
		for (int m = 0; m < nummacros; m++)
		{
			const int count = word(pos) > 0 ? word(pos) : 0;
			pos += 2;
			auto &records = macros[macros.Reserve(1)];
			for (int r = 0; r < count; r++, pos += 6) records.Push({ word(pos), word(pos + 2), word(pos + 4) });
			pos += 6;
		}
	}

	// Line specials, and the macros the lines start
	FD64FoundMap lineunknown, macrounknown, macromissing, macroinmacro;
	for (unsigned i = 0; i < numlines; i++)
	{
		const int number = D64_ReadWord(lines.Data() + i * 16 + 8) & D64_SPECIAL_NUMBER;
		if (number == 0) continue;
		if (number & D64_SPECIAL_MACRO)
		{
			if ((unsigned)(number - D64_SPECIAL_MACRO) >= macros.Size()) D64_Note(macromissing, number - D64_SPECIAL_MACRO, i);
		}
		else if (!D64_IsKnownSpecial(number)) D64_Note(lineunknown, number, i);
	}
	for (unsigned m = 0; m < macros.Size(); m++)
	{
		for (const auto &rec : macros[m])
		{
			const int number = rec.special & D64_SPECIAL_NUMBER;
			if (number == 0) continue;
			if (number & D64_SPECIAL_MACRO) D64_Note(macroinmacro, number - D64_SPECIAL_MACRO, m);
			else if (!D64_IsKnownSpecial(number)) D64_Note(macrounknown, number, m);
		}
	}
	for (const int number : D64_SortedKeys(lineunknown))
	{
		const FD64Found &f = lineunknown[number];
		check.Add(D64CHECK_KEX, FStringf("line special %d (line %d, %d line%s): nothing happens there", number, f.first, f.count, f.count > 1 ? "s" : ""));
		D64_Note(totals.lineSpecials, number, 0);
	}
	for (const int number : D64_SortedKeys(macrounknown))
	{
		const FD64Found &f = macrounknown[number];
		check.Add(D64CHECK_KEX, FStringf("special %d in macro %d (%d record%s): nothing happens there", number, f.first, f.count, f.count > 1 ? "s" : ""));
		D64_Note(totals.lineSpecials, number, 0);
	}
	for (const int macro : D64_SortedKeys(macromissing))
	{
		check.Add(D64CHECK_KEX, FStringf("macro %d started by line %d does not exist: nothing happens there", macro, macromissing[macro].first));
	}
	for (const int macro : D64_SortedKeys(macroinmacro))
	{
		check.Add(D64CHECK_KEX, FStringf("macro %d starts macro %d: nothing happens while a macro runs", macroinmacro[macro].first, macro));
	}

	// Sector specials
	FD64FoundMap sectorunknown;
	for (unsigned i = 0; i < numsectors; i++)
	{
		const int special = D64_ReadShort(sectors.Data() + i * 24 + 18);
		if (!D64_IsKnownSectorSpecial(special)) D64_Note(sectorunknown, special, i);
	}
	for (const int special : D64_SortedKeys(sectorunknown))
	{
		const FD64Found &f = sectorunknown[special];
		check.Add(D64CHECK_KEX, FStringf("sector special %d (sector %d, %d sector%s): no light, a message in the console", special, f.first, f.count, f.count > 1 ? "s" : ""));
		D64_Note(totals.sectorSpecials, special, 0);
	}

	// Things
	FD64FoundMap thingtypes;
	TMap<int, int> typecount;
	for (unsigned i = 0; i < numthings; i++)
	{
		const int type = D64_ReadShort(things.Data() + i * 14 + 8);
		typecount[type]++;
		D64_Note(thingtypes, type, i);
	}
	for (const int type : D64_SortedKeys(thingtypes))
	{
		const FD64Found &f = thingtypes[type];
		if (type == 0) continue;	// the camera, given its class by the loader
		const FDoomEdEntry *entry = DoomEdMap.CheckKey(type);
		const bool spawns = entry != nullptr && (entry->Type != nullptr || entry->Special > 0);
		if (D64_IsKexThing(type))
		{
			if (!spawns)
			{
				check.Add(D64CHECK_TODO, FStringf("thing type %d (thing %d, %d thing%s) has no class", type, f.first, f.count, f.count > 1 ? "s" : ""));
			}
			else if (entry->Type != nullptr && !D64_IsDoom64Class(entry->Type))
			{
				check.Add(D64CHECK_TODO, FStringf("thing type %d (thing %d, %d thing%s) is a %s, not a DOOM 64 class", type, f.first, f.count, f.count > 1 ? "s" : "",
					entry->Type->TypeName.GetChars()));
			}
		}
		else if (spawns)
		{
			// Numbers of UZDoom (other player starts, deathmatch starts...), unknown to the Kex engine.
			check.Add(D64CHECK_NOTE, FStringf("thing type %d (thing %d, %d thing%s) is not a thing of the Kex engine: UZDoom spawns %s", type, f.first, f.count, f.count > 1 ? "s" : "",
				entry->Type != nullptr ? entry->Type->TypeName.GetChars() : "its start spot"));
		}
		else
		{
			check.Add(D64CHECK_KEX, FStringf("thing type %d (thing %d, %d thing%s): nothing spawns", type, f.first, f.count, f.count > 1 ? "s" : ""));
			D64_Note(totals.thingTypes, type, 0);
		}
	}

	// Textures: an unknown hash shows the texture "?" (entry 0), as in the Kex engine.
	int unknowntextures = 0;
	FString firsttexture;
	auto checktexture = [&](unsigned hash, const char *where, unsigned index)
	{
		if (Doom64Textures.HasHash(hash)) return;
		if (unknowntextures++ == 0) firsttexture.Format("%s %u", where, index);
	};
	for (unsigned i = 0; i < numsides; i++)
	{
		const uint8_t *side = sides.Data() + i * 12;
		checktexture(D64_ReadWord(side + 4), "upper texture of side", i);
		checktexture(D64_ReadWord(side + 6), "lower texture of side", i);
		checktexture(D64_ReadWord(side + 8), "middle texture of side", i);
	}
	for (unsigned i = 0; i < numsectors; i++)
	{
		checktexture(D64_ReadWord(sectors.Data() + i * 24 + 4), "floor of sector", i);
		checktexture(D64_ReadWord(sectors.Data() + i * 24 + 6), "ceiling of sector", i);
	}
	if (unknowntextures > 0)
	{
		check.Add(D64CHECK_KEX, FStringf("%d unknown texture%s (first: %s): drawn with the texture \"?\"", unknowntextures, unknowntextures > 1 ? "s" : "", firsttexture.GetChars()));
		totals.textureMaps++;
	}

	// Locks without their key in the map (cards and skulls, held back or not)
	for (const auto &key : D64LockKeys)
	{
		int first = -1, count = 0;
		for (unsigned i = 0; i < numlines; i++)
		{
			const unsigned word = D64_ReadWord(lines.Data() + i * 16 + 8);
			const FD64LockKey *needed = nullptr;
			for (const auto &k : D64LockKeys)
			{
				if (word & k.bit) { needed = &k; break; }
			}
			if (needed != &key) continue;
			if (count++ == 0) first = i;
		}
		if (count > 0 && typecount.CheckKey(key.card) == nullptr && typecount.CheckKey(key.skull) == nullptr)
		{
			check.Add(D64CHECK_NOTE, FStringf("line %d (%d line%s) needs the %s key: none in the map", first, count, count > 1 ? "s" : "", key.color));
		}
	}

	// Exits: special 52 (next map) and 124 (map of the tag), on lines or in the macros they start.
	const level_info_t *info = FindLevelInfo(check.name.GetChars(), false);
	const int levelnum = info != nullptr ? info->levelnum : atoi(check.name.GetChars() + 3);
	TMap<int, int> exits;	// target map -> first line
	TArray<int> order;
	auto addexit = [&](int number, int tag, int line)
	{
		const int target = number == 52 ? levelnum + 1 : tag;
		if (exits.CheckKey(target) != nullptr) return;
		exits[target] = line;
		order.Push(target);
	};
	// A macro can copy the special of the line whose tag is the macro integer (204) onto other lines,
	// which keep their own tag (230). The exit of MAP30 is made that way: its line of tag 70 is a model.
	TMap<int, int> copies;	// tag of a model -> tag of the lines that get its special
	for (const auto &macro : macros)
	{
		int integer = 0;
		for (const auto &rec : macro)
		{
			const int recnumber = rec.special & D64_SPECIAL_NUMBER;
			if (recnumber == 204) integer = rec.tag;
			else if (recnumber == 230 && integer != rec.tag) copies[integer] = rec.tag;
		}
	}
	for (unsigned i = 0; i < numlines; i++)
	{
		const uint8_t *line = lines.Data() + i * 16;
		const int number = D64_ReadWord(line + 8) & D64_SPECIAL_NUMBER;
		if (number == 52 || number == 124)
		{
			const int tag = D64_ReadShort(line + 10);
			const int *copy = copies.CheckKey(tag);
			addexit(number, copy != nullptr ? *copy : tag, i);
		}
		else if ((number & D64_SPECIAL_MACRO) && (unsigned)(number - D64_SPECIAL_MACRO) < macros.Size())
		{
			for (const auto &rec : macros[number - D64_SPECIAL_MACRO])
			{
				const int recnumber = rec.special & D64_SPECIAL_NUMBER;
				if (recnumber == 52 || recnumber == 124) addexit(recnumber, rec.tag, i);
			}
		}
	}
	FString exitlist;
	for (const int target : order)
	{
		const bool exists = FindLevelByNum(target) != nullptr;
		exitlist.AppendFormat("%sMAP%02d (line %d)%s", exitlist.IsEmpty() ? "" : ", ", target, exits[target], exists ? "" : " missing");
		if (!exists)
		{
			check.Add(D64CHECK_NOTE, FStringf("line %d exits to map %d, which does not exist: end of the game", exits[target], target));
		}
	}
	if (order.Size() == 0) check.Add(D64CHECK_NOTE, "no exit");
	check.details.Insert(0, FStringf("%s: exits %s", check.name.GetChars(), exitlist.IsEmpty() ? "none" : exitlist.GetChars()));
}

//==========================================================================
//
// d64_checkmaps [map]
//
//==========================================================================

CCMD(d64_checkmaps)
{
	if (!(gameinfo.flags & GI_DOOM64))
	{
		Printf("d64_checkmaps: only available when playing DOOM 64.\n");
		return;
	}

	int maps = 0;
	int counts[D64CHECK_KINDS] = {};
	FD64CheckTotals totals;
	for (int n = 1; n <= 99; n++)
	{
		FString name;
		name.Format("MAP%02d", n);
		if (argv.argc() > 1 && name.CompareNoCase(argv[1]) != 0) continue;
		if (fileSystem.CheckNumForName(name.GetChars()) < 0) continue;

		MapData *map = P_OpenMapData(name.GetChars(), true);
		if (map == nullptr) continue;
		if (map->isDoom64)
		{
			FD64MapCheck check;
			check.name = name;
			D64_CheckMap(map, check, totals);
			maps++;
			for (int k = 0; k < D64CHECK_KINDS; k++) counts[k] += check.counts[k];
			for (const auto &text : check.details) Printf("%s\n", text.GetChars());
		}
		delete map;
	}

	FString kex;
	auto list = [&](FD64FoundMap &found, const char *kind)
	{
		for (const int key : D64_SortedKeys(found))
		{
			const int n = found[key].count;
			kex.AppendFormat("%s%s %d in %d map%s", kex.IsEmpty() ? "" : ", ", kind, key, n, n > 1 ? "s" : "");
		}
	};
	list(totals.lineSpecials, "special");
	list(totals.sectorSpecials, "sector special");
	list(totals.thingTypes, "thing type");
	if (totals.textureMaps > 0) kex.AppendFormat("%sunknown textures in %d map%s", kex.IsEmpty() ? "" : ", ", totals.textureMaps, totals.textureMaps > 1 ? "s" : "");
	Printf("d64_checkmaps: %d DOOM 64 map%s; to do: %d; unknown to the Kex engine: %d%s%s%s; notes: %d\n", maps, maps != 1 ? "s" : "",
		counts[D64CHECK_TODO], counts[D64CHECK_KEX], kex.IsEmpty() ? "" : " (", kex.GetChars(), kex.IsEmpty() ? "" : ")", counts[D64CHECK_NOTE]);
}
