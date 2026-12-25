/*
** p_openmap.cpp
**
** creates the data structures needed to load a map from the resource files.
**
**---------------------------------------------------------------------------
**
** Copyright 2005-2016 Marisa Heit
** Copyright 2005-2018 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

#include "p_setup.h"

#include "cmdlib.h"
#include "filesystem.h"
#include "md5.h"
#include "g_levellocals.h"
#include "cmdlib.h"
#include "gi.h"
#include "c_dispatch.h"
#include "printf.h"

#define IWAD_ID		MAKE_ID('I','W','A','D')
#define PWAD_ID		MAKE_ID('P','W','A','D')


inline bool P_IsBuildMap(MapData *map)
{
	return false;
}

//===========================================================================
//
// [UCZDoom] IsEmbeddedWad
//
// True if a lump holds a whole WAD file. In DOOM64.WAD every MAPxx lump is
// such a WAD containing the map's lumps; mods may also store their maps flat,
// the map's lumps following an empty MAPxx marker (see P_OpenMapData).
//
//===========================================================================

static bool IsEmbeddedWad(int lump)
{
	if (fileSystem.FileLength(lump) < 12) return false;
	auto reader = fileSystem.OpenFileReader(lump);
	uint32_t id = 0;
	if (reader.Read(&id, sizeof(id)) != sizeof(id)) return false;
	return id == IWAD_ID || id == PWAD_ID;
}

//===========================================================================
//
// [UCZDoom] GetDoom64MapIndex
//
// The lumps that follow BLOCKMAP in a DOOM 64 map.
//
//===========================================================================

static int GetDoom64MapIndex(const char *lumpname)
{
	if (!strnicmp(lumpname, "LEAFS", 8)) return ML_LEAFS;
	if (!strnicmp(lumpname, "LIGHTS", 8)) return ML_LIGHTS;
	if (!strnicmp(lumpname, "MACROS", 8)) return ML_MACROS;
	return -1;
}

//===========================================================================
//
// GetMapIndex
//
// Gets the type of map lump or -1 if invalid or -2 if required and not found.
//
//===========================================================================

struct checkstruct
{
	const char lumpname[9];
	bool  required;
};

static int GetMapIndex(const char *mapname, int lastindex, const char *lumpname, bool needrequired)
{
	static const checkstruct check[] =
	{
		{"",		 true},
		{"THINGS",	 true},
		{"LINEDEFS", true},
		{"SIDEDEFS", true},
		{"VERTEXES", true},
		{"SEGS",	 false},
		{"SSECTORS", false},
		{"NODES",	 false},
		{"SECTORS",	 true},
		{"REJECT",	 false},
		{"BLOCKMAP", false},
		{"BEHAVIOR", false},
		{"LIGHTMAP", false },
		//{"SCRIPTS",	 false},
	};

	if (lumpname==NULL) lumpname="";

	for(size_t i=lastindex+1;i<countof(check);i++)
	{
		if (!strnicmp(lumpname, check[i].lumpname, 8))
			return (int)i;

		if (check[i].required)
		{
			if (needrequired)
			{
				I_Error("'%s' not found in %s\n", check[i].lumpname, mapname);
			}
			return -2;
		}
	}

	return -1;	// End of map reached
}

//===========================================================================
//
// Opens a map for reading
//
//===========================================================================

MapData *P_OpenMapData(const char * mapname, bool justcheck)
{
	MapData * map = new MapData;
	FileReader * wadReader = nullptr;
	bool externalfile = !strnicmp(mapname, "file:", 5);

	if (externalfile)
	{
		mapname += 5;
		if (!FileExists(mapname))
		{
			delete map;
			return NULL;
		}
		map->resource = FResourceFile::OpenResourceFile(mapname);
		wadReader = map->resource->GetContainerReader();
	}
	else
	{
		FString fmt;
		int lump_wad;
		int lump_map;
		int lump_name = -1;

		// Check for both *.wad and *.map in order to load Build maps
		// as well. The higher one will take precedence.
		// Names with more than 8 characters will only be checked as .wad and .map.
		if (strlen(mapname) <= 8) lump_name = fileSystem.CheckNumForName(mapname);
		fmt.Format("maps/%s.wad", mapname);
		lump_wad = fileSystem.CheckNumForFullName(fmt.GetChars());
		fmt.Format("maps/%s.map", mapname);
		lump_map = fileSystem.CheckNumForFullName(fmt.GetChars());

		// [UCZDoom] A map lump holding a whole WAD (DOOM 64) is opened like maps/<name>.wad below.
		const bool embeddedwad = lump_name > lump_wad && lump_name > lump_map && lump_name != -1 && IsEmbeddedWad(lump_name);

		if (lump_name > lump_wad && lump_name > lump_map && lump_name != -1 && !embeddedwad)
		{
			int lumpfile = fileSystem.GetFileContainer(lump_name);
			int nextfile = fileSystem.GetFileContainer(lump_name+1);

			map->lumpnum = lump_name;

			if (lumpfile != nextfile)
			{
				// The following lump is from a different file so whatever this is,
				// it is not a multi-lump Doom level so let's assume it is a Build map.
				map->MapLumps[0].Reader = fileSystem.ReopenFileReader(lump_name);
				if (!P_IsBuildMap(map))
				{
					delete map;
					return NULL;
				}
				return map;
			}

			// This case can only happen if the lump is inside a real WAD file.
			// As such any special handling for other types of lumps is skipped.
			map->MapLumps[0].Reader = fileSystem.ReopenFileReader(lump_name);
			strncpy(map->MapLumps[0].Name, fileSystem.GetFileFullName(lump_name), 8);
			map->InWad = true;

			int index = 0;

			if (stricmp(fileSystem.GetFileFullName(lump_name + 1), "TEXTMAP") != 0)
			{
				for(int i = 1;; i++)
				{
					// Since levels must be stored in WADs they can't really have full
					// names and for any valid level lump this always returns the short name.
					const char * lumpname = fileSystem.GetFileFullName(lump_name + i);

					// [UCZDoom] A DOOM 64 map stored flat in a WAD, as Doom Builder 64 saves
					// them (the Kex engine reads a map this way when THINGS follows its marker):
					// LEAFS, LIGHTS and MACROS follow BLOCKMAP, then maybe SCRIPTS, the editor's
					// macro source, which the game does not use.
					if ((gameinfo.flags & GI_DOOM64) && lumpname != nullptr)
					{
						const int d64index = GetDoom64MapIndex(lumpname);
						if (d64index >= 0)
						{
							map->MapLumps[d64index].Reader = fileSystem.ReopenFileReader(lump_name + i);
							strncpy(map->MapLumps[d64index].Name, lumpname, 8);
							map->isDoom64 = true;
							continue;
						}
						if (map->isDoom64 && !strnicmp(lumpname, "SCRIPTS", 8))
						{
							continue;
						}
					}

					try
					{
						index = GetMapIndex(mapname, index, lumpname, !justcheck);
					}
					catch(...)
					{
						delete map;
						throw;
					}
					if (index == -2)
					{
						delete map;
						return NULL;
					}
					if (index == ML_BEHAVIOR) map->HasBehavior = true;

					// The next lump is not part of this map anymore
					if (index < 0) break;

					map->MapLumps[index].Reader = fileSystem.ReopenFileReader(lump_name + i);
					strncpy(map->MapLumps[index].Name, lumpname, 8);
				}
			}
			else
			{
				map->isText = true;
				map->MapLumps[1].Reader = fileSystem.ReopenFileReader(lump_name + 1);
				for(int i = 2;; i++)
				{
					const char * lumpname = fileSystem.GetFileFullName(lump_name + i);

					if (lumpname == NULL)
					{
						I_Error("Invalid map definition for %s", mapname);
					}
					else if (!stricmp(lumpname, "ZNODES"))
					{
						index = ML_GLZNODES;
					}
					else if (!stricmp(lumpname, "BLOCKMAP"))
					{
						// there is no real point in creating a blockmap but let's use it anyway
						index = ML_BLOCKMAP;
					}
					else if (!stricmp(lumpname, "REJECT"))
					{
						index = ML_REJECT;
					}
					else if (!stricmp(lumpname, "DIALOGUE"))
					{
						index = ML_CONVERSATION;
					}
					else if (!stricmp(lumpname, "BEHAVIOR"))
					{
						index = ML_BEHAVIOR;
						map->HasBehavior = true;
					}
					else if (!stricmp(lumpname, "LIGHTMAP"))
					{
						index = ML_LIGHTMAP;
					}
					else if (!stricmp(lumpname, "ENDMAP"))
					{
						break;
					}
					else continue;
					map->MapLumps[index].Reader = fileSystem.ReopenFileReader(lump_name + i);
					strncpy(map->MapLumps[index].Name, lumpname, 8);
				}
			}
			return map;
		}
		else
		{
			if (embeddedwad)
			{
				lump_wad = lump_name;
			}
			else if (lump_map > lump_wad)
			{
				lump_wad = lump_map;
			}
			if (lump_wad == -1)
			{
				delete map;
				return NULL;
			}
			map->lumpnum = lump_wad;
			auto reader = fileSystem.ReopenFileReader(lump_wad);
			map->resource = FResourceFile::OpenResourceFile(fileSystem.GetFileFullName(lump_wad), reader, true);
			wadReader = map->resource->GetContainerReader();
		}
	}
	uint32_t id;

	// Although we're using the resource system, we still want to be sure we're
	// reading from a wad file.
	wadReader->Seek(0, FileReader::SeekSet);
	wadReader->Read(&id, sizeof(id));

	if (id == IWAD_ID || id == PWAD_ID)
	{
		char maplabel[9]="";
		int index=0;

		map->MapLumps[0].Reader = map->resource->GetEntryReader(0, FileSys::READER_SHARED);
		uppercopy(map->MapLumps[0].Name, map->resource->getName(0));

		for(uint32_t i = 1; i < map->resource->EntryCountU(); i++)
		{
			const char* lumpname = map->resource->getName(i);

			if (i == 1 && !strnicmp(lumpname, "TEXTMAP", 8))
			{
				map->isText = true;
				map->MapLumps[ML_TEXTMAP].Reader = map->resource->GetEntryReader(i, FileSys::READER_SHARED);
				strncpy(map->MapLumps[ML_TEXTMAP].Name, lumpname, 8);
				for(int i = 2;; i++)
				{
					lumpname = map->resource->getName(i);
					if (!strnicmp(lumpname, "ZNODES",8))
					{
						index = ML_GLZNODES;
					}
					else if (!strnicmp(lumpname, "BLOCKMAP",8))
					{
						// there is no real point in creating a blockmap but let's use it anyway
						index = ML_BLOCKMAP;
					}
					else if (!strnicmp(lumpname, "REJECT",8))
					{
						index = ML_REJECT;
					}
					else if (!strnicmp(lumpname, "DIALOGUE",8))
					{
						index = ML_CONVERSATION;
					}
					else if (!strnicmp(lumpname, "BEHAVIOR",8))
					{
						index = ML_BEHAVIOR;
						map->HasBehavior = true;
					}
					else if (!strnicmp(lumpname, "LIGHTMAP", 8))
					{
						index = ML_LIGHTMAP;
					}
					else if (!strnicmp(lumpname, "ENDMAP",8))
					{
						return map;
					}
					else continue;
					map->MapLumps[index].Reader = map->resource->GetEntryReader(i, FileSys::READER_SHARED);
					strncpy(map->MapLumps[index].Name, lumpname, 8);
				}
			}

			// [UCZDoom] In DOOM 64, LEAFS, LIGHTS and MACROS follow BLOCKMAP.
			if (i > 0 && (gameinfo.flags & GI_DOOM64))
			{
				const int d64index = GetDoom64MapIndex(lumpname);
				if (d64index >= 0)
				{
					map->MapLumps[d64index].Reader = map->resource->GetEntryReader(i, FileSys::READER_SHARED);
					strncpy(map->MapLumps[d64index].Name, lumpname, 8);
					map->isDoom64 = true;
					continue;
				}
			}

			if (i>0)
			{
				try
				{
					index = GetMapIndex(maplabel, index, lumpname, !justcheck);
				}
				catch(...)
				{
					delete map;
					throw;
				}
				if (index == -2)
				{
					delete map;
					return NULL;
				}
				if (index == ML_BEHAVIOR) map->HasBehavior = true;

				// The next lump is not part of this map anymore
				if (index < 0) break;
			}
			else
			{
				strncpy(maplabel, lumpname, 8);
				maplabel[8]=0;
			}

			map->MapLumps[index].Reader = map->resource->GetEntryReader(i, FileSys::READER_SHARED);
			strncpy(map->MapLumps[index].Name, lumpname, 8);
		}
	}
	else
	{
		// This is a Build map and not subject to WAD consistency checks.
		//map->MapLumps[0].Size = wadReader->GetLength();
		if (!P_IsBuildMap(map))
		{
			delete map;
			return NULL;
		}
	}
	return map;
}

bool P_CheckMapData(const char *mapname)
{
	MapData *mapd = P_OpenMapData(mapname, true);
	if (mapd == NULL) return false;
	delete mapd;
	return true;
}

//===========================================================================
//
// [UCZDoom] d64_maps
//
// Opens MAP01-MAP99 and shows what each DOOM 64 map contains (record
// counts from the DOOM 64 record sizes), without loading them.
//
//===========================================================================

CCMD(d64_maps)
{
	if (!(gameinfo.flags & GI_DOOM64))
	{
		Printf("d64_maps: only available when playing DOOM 64.\n");
		return;
	}

	int found = 0, doom64 = 0;
	for (int n = 1; n <= 99; n++)
	{
		FString name;
		name.Format("MAP%02d", n);
		if (fileSystem.CheckNumForName(name.GetChars()) < 0) continue;
		found++;

		MapData *map = P_OpenMapData(name.GetChars(), true);
		if (map == nullptr)
		{
			Printf("%s: cannot be opened\n", name.GetChars());
			continue;
		}
		if (map->isDoom64) doom64++;
		Printf("%s: %s, things %u, lines %u, sides %u, vertices %u, sectors %u, lights %u, macros %u bytes, leafs %u bytes\n",
			name.GetChars(), map->isDoom64 ? "DOOM 64" : "other format",
			map->Size(ML_THINGS) / 14, map->Size(ML_LINEDEFS) / 16, map->Size(ML_SIDEDEFS) / 12,
			map->Size(ML_VERTEXES) / 8, map->Size(ML_SECTORS) / 24, map->Size(ML_LIGHTS) / 6,
			map->Size(ML_MACROS), map->Size(ML_LEAFS));
		delete map;
	}
	Printf("%d maps found, %d opened in the DOOM 64 format.\n", found, doom64);
}

//===========================================================================
//
// MapData :: GetChecksum
//
// Hashes a map based on its header, THINGS, LINEDEFS, SIDEDEFS, SECTORS,
// and BEHAVIOR lumps. Node-builder generated lumps are not included.
//
//===========================================================================

void MapData::GetChecksum(uint8_t cksum[16])
{
	MD5Context md5;

	if (isText)
	{
		md5Update(Reader(ML_TEXTMAP), md5, Size(ML_TEXTMAP));
	}
	else
	{
		md5Update(Reader(ML_LABEL), md5, Size(ML_LABEL));
		md5Update(Reader(ML_THINGS), md5, Size(ML_THINGS));
		md5Update(Reader(ML_LINEDEFS), md5, Size(ML_LINEDEFS));
		md5Update(Reader(ML_SIDEDEFS), md5, Size(ML_SIDEDEFS));
		md5Update(Reader(ML_SECTORS), md5, Size(ML_SECTORS));
	}
	if (HasBehavior)
	{
		md5Update(Reader(ML_BEHAVIOR), md5, Size(ML_BEHAVIOR));
	}
	md5.Final(cksum);
}
