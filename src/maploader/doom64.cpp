/*
** doom64.cpp
**
** [UCZDoom] Loader for the DOOM 64 binary map format.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The DOOM 64 maps of DOOM64.WAD (Kex engine) are WAD files nested in the
** MAPxx lumps. Their records are described in docs/doom64/specs.md. The
** functions here follow their Doom counterparts in maploader.cpp and must
** be kept in sync with them: they fill the same level structures, so the
** rest of the map loading is shared.
**
** Step 2.1 loads the geometry: vertices, sectors with their flat textures,
** lines with the flags shared with Doom and sides with their textures.
** Step 2.2 adds the wall drawing rules of the Kex engine (docs/doom64/
** specs.md, section 12), step 2.3 the things, step 2.4 the sector colours
** (applied by src/playsim/doom64/d64_colors.cpp); step 4.1 the macros
** (run by src/playsim/doom64/d64_macros.cpp). Specials and the other line
** flags follow in the next steps.
**
*/

#include "maploader.h"
#include "actor.h"
#include "colorspace.h"
#include "d64_colors.h"
#include "d64_copies.h"
#include "d64_defs.h"
#include "d64_macros.h"
#include "d64_scroll.h"
#include "d64_sky.h"
#include "d64_skydefs.h"
#include "animations.h"
#include "d64_specials.h"
#include "d64_textures.h"
#include "engineerrors.h"
#include "g_levellocals.h"
#include "g_mapinfo.h"
#include "info.h"
#include "p_setup.h"
#include "printf.h"
#include "r_sky.h"

//===========================================================================
//
// DOOM 64 map records (little-endian)
//
//===========================================================================

struct mapvertex64_t
{
	int32_t x, y;			// 16.16 fixed point
};

struct mapsector64_t
{
	int16_t floorheight;
	int16_t ceilingheight;
	uint16_t floorpic;		// texture name hashes
	uint16_t ceilingpic;
	uint16_t colors[5];		// floor, ceiling, things, upper wall, lower wall
	int16_t special;
	int16_t tag;
	uint16_t flags;
};

struct mapsubsector64_t
{
	uint16_t numsegs;
	uint16_t firstseg;
};

struct mapnode64_t
{
	int16_t x, y, dx, dy;	// partition line
	int16_t bbox[2][4];
	uint16_t children[2];	// NF_SUBSECTOR (0x8000): a subsector
};

struct mapseg64_t
{
	uint16_t v1, v2;
	int16_t angle;
	uint16_t linedef;
	int16_t side;
	int16_t offset;
};

struct mapsidedef64_t
{
	int16_t textureoffset;
	int16_t rowoffset;
	uint16_t toptexture;	// texture name hashes
	uint16_t bottomtexture;
	uint16_t midtexture;
	int16_t sector;
};

struct maplinedef64_t
{
	uint16_t v1;
	uint16_t v2;
	uint32_t flags;
	uint16_t special;
	uint16_t tag;
	uint16_t sidenum[2];	// NO_INDEX if absent
};

struct mapthing64_t
{
	int16_t x, y, z;
	int16_t angle;
	int16_t type;
	int16_t options;
	int16_t tid;
};

static_assert(sizeof(mapvertex64_t) == 8, "DOOM 64 vertex record must be 8 bytes");
static_assert(sizeof(mapsector64_t) == 24, "DOOM 64 sector record must be 24 bytes");
static_assert(sizeof(mapsidedef64_t) == 12, "DOOM 64 sidedef record must be 12 bytes");
static_assert(sizeof(maplinedef64_t) == 16, "DOOM 64 linedef record must be 16 bytes");
static_assert(sizeof(mapthing64_t) == 14, "DOOM 64 thing record must be 14 bytes");
static_assert(sizeof(mapnode64_t) == 28, "DOOM 64 node record must be 28 bytes");

//===========================================================================
//
// MapLoader :: LoadDoom64Vertexes
//
//===========================================================================

void MapLoader::LoadDoom64Vertexes(MapData *map)
{
	const unsigned numvertexes = map->Size(ML_VERTEXES) / sizeof(mapvertex64_t);
	if (numvertexes == 0)
	{
		I_Error("Map has no vertices.");
	}

	Level->vertexes.Alloc(numvertexes);
	auto &fr = map->Reader(ML_VERTEXES);
	for (auto &v : Level->vertexes)
	{
		const int32_t x = fr.ReadInt32();
		const int32_t y = fr.ReadInt32();
		v.set(x / 65536., y / 65536.);
	}
}

//===========================================================================
//
// MapLoader :: LoadDoom64Sectors
//
// Same initialisation as LoadSectors. DOOM 64 sectors have no light level:
// their light comes from their 5 colours (light table entries, kept in
// Level->Doom64SectorLights and applied by D64_UpdateColors). Their light
// level stays at 255 so that UZDoom does not darken those colours; the
// DOOM 64 light effects add to it (phase 4).
//
//===========================================================================

void MapLoader::LoadDoom64Sectors(MapData *map)
{
	const unsigned numsectors = map->Size(ML_SECTORS) / sizeof(mapsector64_t);
	Level->sectors.Alloc(numsectors);
	Level->extsectors.Alloc(numsectors);
	memset(&Level->sectors[0], 0, numsectors * sizeof(sector_t));
	Level->Doom64SectorLights.Resize(numsectors * D64_NUMSECTORLIGHTS);
	Level->Doom64SectorFlags.Resize(numsectors);
	Level->Doom64SectorSpecials.Resize(numsectors);

	const int defSeqType = (Level->flags & LEVEL_SNDSEQTOTALCTRL) ? 0 : -1;

	auto data = map->Read(ML_SECTORS);
	auto ms = (const mapsector64_t *)data.Data();
	sector_t *ss = &Level->sectors[0];

	// The sky, as the Kex engine chooses it: the last sector whose ceiling flat has a SKYDEFS
	// entry gives the map's sky; that texture list entry alone is the sky, on ceilings and floors
	// (d64_sky.cpp). Other sky flats stay ordinary flats.
	Level->Doom64SkyIndex = -1;
	for (unsigned i = 0; i < numsectors; i++)
	{
		const unsigned index = Doom64Textures.FindHash(LittleShort(ms[i].ceilingpic) & 0xffff);
		if (D64_FindSkyDef(int(index)) != nullptr) Level->Doom64SkyIndex = int(index);
	}
	D64_ResetSky(Level);

	for (unsigned i = 0; i < numsectors; i++, ss++, ms++)
	{
		ss->e = &Level->extsectors[i];
		ss->Level = Level;
		ss->Flags |= SECF_FLOORDROP;
		ss->SetPlaneTexZ(sector_t::floor, (double)LittleShort(ms->floorheight));
		ss->floorplane.set(0, 0, 1., -ss->GetPlaneTexZ(sector_t::floor));
		ss->SetPlaneTexZ(sector_t::ceiling, (double)LittleShort(ms->ceilingheight));
		ss->ceilingplane.set(0, 0, -1., ss->GetPlaneTexZ(sector_t::ceiling));
		ss->SetTexture(sector_t::floor, D64_PlaneTexture(Level, Doom64Textures.FindHash(LittleShort(ms->floorpic) & 0xffff)), false);
		ss->SetTexture(sector_t::ceiling, D64_PlaneTexture(Level, Doom64Textures.FindHash(LittleShort(ms->ceilingpic) & 0xffff)), false);
		ss->lightlevel = 255;
		for (int c = 0; c < D64_NUMSECTORLIGHTS; c++)
		{
			Level->Doom64SectorLights[i * D64_NUMSECTORLIGHTS + c] = LittleShort(ms->colors[c]);
		}
		Level->Doom64SectorFlags[i] = (uint16_t)LittleShort(ms->flags);
		ss->special = 0;	// the DOOM 64 special is kept apart (Doom64SectorSpecials)
		Level->Doom64SectorSpecials[i] = LittleShort(ms->special);
		Level->tagManager.AddSectorTag(i, LittleShort(ms->tag));
		ss->thinglist = nullptr;
		ss->touching_thinglist = nullptr;
		ss->sectorportal_thinglist = nullptr;
		ss->touching_renderthings = nullptr;
		ss->seqType = defSeqType;
		ss->SeqName = NAME_None;
		ss->nextsec = -1;
		ss->prevsec = -1;
		ss->LastDamage = -1;
		memset(ss->SpecialColors, -1, sizeof(ss->SpecialColors));
		memset(ss->AdditiveColors, 0, sizeof(ss->AdditiveColors));

		ss->SetAlpha(sector_t::floor, 1.);
		ss->SetAlpha(sector_t::ceiling, 1.);
		ss->SetXScale(sector_t::floor, 1.);
		ss->SetYScale(sector_t::floor, 1.);
		ss->SetXScale(sector_t::ceiling, 1.);
		ss->SetYScale(sector_t::ceiling, 1.);

		ss->heightsec = nullptr;
		ss->gravity = 1.f;
		ss->ZoneNumber = 0xFFFF;
		ss->terrainnum[sector_t::ceiling] = ss->terrainnum[sector_t::floor] = -1;

		ss->Colormap.LightColor = PalEntry(255, 255, 255);
		if (Level->outsidefog != 0xff000000 && ss->GetTexture(sector_t::ceiling) == skyflatnum)
		{
			ss->Colormap.FadeColor.SetRGB(Level->outsidefog);
		}
		else if (Level->flags & LEVEL_HASFADETABLE)
		{
			ss->Colormap.FadeColor = Color::str("#939393");
		}
		else
		{
			ss->Colormap.FadeColor.SetRGB(Level->fadeto);
		}

		ss->friction = ORIG_FRICTION;
		ss->movefactor = ORIG_FRICTION_FACTOR;
		ss->sectornum = i;
		ss->ibocount = -1;
	}
}

//===========================================================================
//
// MapLoader :: LoadDoom64LineDefs
//
// Same structure as LoadLineDefs, with 32-bit flags. Specials come later.
//
//===========================================================================

void MapLoader::LoadDoom64LineDefs(MapData *map)
{
	auto data = map->Read(ML_LINEDEFS);
	int numlines = data.Size() / sizeof(maplinedef64_t);
	const int numsides = map->Size(ML_SIDEDEFS) / sizeof(mapsidedef64_t);
	auto mldf = (maplinedef64_t *)data.Data();
	linemap.Resize(numlines);

	// Count the sidedef references and remove the lines of length 0.
	int i, skipped;
	for (skipped = sidecount = i = 0; i < numlines; )
	{
		maplinedef64_t *mld = mldf + i;
		const unsigned v1 = LittleShort(mld->v1);
		const unsigned v2 = LittleShort(mld->v2);

		if (v1 >= Level->vertexes.Size() || v2 >= Level->vertexes.Size())
		{
			I_Error("Line %d has invalid vertices: %d and/or %d.\nThe map only contains %u vertices.", i + skipped, v1, v2, Level->vertexes.Size());
		}
		else if (v1 == v2 || Level->vertexes[v1].fPos() == Level->vertexes[v2].fPos())
		{
			Printf("Removing 0-length line %d\n", i + skipped);
			memmove(mld, mld + 1, sizeof(*mld) * (numlines - i - 1));
			skipped++;
			numlines--;
		}
		else
		{
			sidecount++;
			if (LittleShort(mld->sidenum[1]) != NO_INDEX) sidecount++;
			linemap[i] = i + skipped;
			i++;
		}
	}
	Level->lines.Alloc(numlines);
	memset(&Level->lines[0], 0, numlines * sizeof(line_t));

	AllocateSideDefs(map, sidecount);
	Level->Doom64LineFlags.Resize(numlines);

	line_t *ld = &Level->lines[0];
	maplinedef64_t *mld = mldf;
	for (i = 0; i < numlines; i++, mld++, ld++)
	{
		ld->alpha = 1.;
		ld->portalindex = UINT_MAX;
		ld->portaltransferred = UINT_MAX;

		const uint32_t flags = LittleLong(mld->flags);
		Level->Doom64LineFlags[i] = flags;
		D64_TranslateLineFlags(Level, ld);	// the wall rules of the Kex engine (d64_copies.cpp)
		Level->tagManager.AddLineID(i, LittleShort(mld->tag));
		D64_SetLineSpecial(ld, (uint16_t)LittleShort(mld->special), LittleShort(mld->tag), flags);

		uint16_t sidenum[2] = { LittleShort(mld->sidenum[0]), LittleShort(mld->sidenum[1]) };
		for (int j = 0; j < 2; j++)
		{
			if (sidenum[j] != NO_INDEX && sidenum[j] >= numsides)
			{
				sidenum[j] = 0;
				Printf("Linedef %d has a bad sidedef\n", i);
			}
		}
		if (sidenum[0] == NO_INDEX)
		{
			Printf("Line %d has no first side.\n", i);
			sidenum[0] = 0;
		}

		ld->v1 = &Level->vertexes[LittleShort(mld->v1)];
		ld->v2 = &Level->vertexes[LittleShort(mld->v2)];

		SetSideNum(&ld->sidedef[0], sidenum[0]);
		SetSideNum(&ld->sidedef[1], sidenum[1]);

		ld->AdjustLine();
		SaveLineSpecial(ld);
		if (Level->flags2 & LEVEL2_CLIPMIDTEX) ld->flags |= ML_CLIP_MIDTEX;
		if (Level->flags2 & LEVEL2_WRAPMIDTEX) ld->flags |= ML_WRAP_MIDTEX;
		if (Level->flags2 & LEVEL2_CHECKSWITCHRANGE) ld->flags |= ML_CHECKSWITCHRANGE;
	}
}

//===========================================================================
//
// MapLoader :: LoadDoom64SideDefs
//
// The textures of a side are kept as entries of the DOOM 64 texture list
// (Level->Doom64SideTextures), as in the Kex engine: special 219 copies
// them and the switches turn them. D64_ApplySideTextures makes the UZDoom
// textures from them.
//
//===========================================================================

void MapLoader::LoadDoom64SideDefs(MapData *map)
{
	auto data = map->Read(ML_SIDEDEFS);
	auto msdf = (const mapsidedef64_t *)data.Data();
	const unsigned nummapsides = data.Size() / sizeof(mapsidedef64_t);

	Level->Doom64BlankSides.Resize(Level->sides.Size());
	Level->Doom64SideTextures.Resize(Level->sides.Size() * 3);
	for (unsigned i = 0; i < Level->sides.Size(); i++)
	{
		if (sidetemp[i].a.map >= nummapsides)
		{
			I_Error("Side %u refers to sidedef %u, but the map only has %u.", i, sidetemp[i].a.map, nummapsides);
		}
		const mapsidedef64_t *msd = msdf + sidetemp[i].a.map;
		side_t *sd = &Level->sides[i];

		sd->SetTextureXOffset(LittleShort(msd->textureoffset));
		sd->SetTextureYOffset(LittleShort(msd->rowoffset));
		sd->SetTextureXScale(1.);
		sd->SetTextureYScale(1.);
		sd->ClearAlpha();
		sd->linedef = nullptr;
		sd->Flags = 0;
		sd->UDMFIndex = i;

		const int secnum = LittleShort(msd->sector);
		if ((unsigned)secnum >= Level->sectors.Size())
		{
			Printf(PRINT_HIGH, "Sidedef %d has a bad sector\n", i);
			sd->sector = &Level->sectors[0];
		}
		else
		{
			sd->sector = &Level->sectors[secnum];
		}

		Level->Doom64SideTextures[i * 3 + side_t::top] = (uint16_t)Doom64Textures.FindHash(LittleShort(msd->toptexture));
		Level->Doom64SideTextures[i * 3 + side_t::mid] = (uint16_t)Doom64Textures.FindHash(LittleShort(msd->midtexture));
		Level->Doom64SideTextures[i * 3 + side_t::bottom] = (uint16_t)Doom64Textures.FindHash(LittleShort(msd->bottomtexture));
		D64_ApplySideTextures(Level, sd);	// the side does not know its line yet: FinishLoadingDoom64Sides
	}
}

//===========================================================================
//
// MapLoader :: FinishLoadingDoom64Sides
//
// Once the sides know their line: the middle texture of a two-sided line is
// only drawn with DRAWMASKED, and never when it is BLANK
// (D64_ApplySideTextures). The DOOM 64 line flags are read from
// Level->Doom64LineFlags (the side records of MapLoader are reused by
// SaveLineSpecial).
//
//===========================================================================

void MapLoader::FinishLoadingDoom64Sides()
{
	for (auto &side : Level->sides)
	{
		D64_ApplySideTextures(Level, &side);
	}
}

//===========================================================================
//
// MapLoader :: LoadDoom64Things
//
// Converts the things as the Kex engine spawns them (P_SpawnMapThing,
// docs/doom64/specs.md, section 2): skill bits 1, 2 and 4, angle rounded
// down to 45 degrees, height added to the floor (or to the ceiling for
// SPAWNCEILING things, which UZDoom counts downwards), also for the start of
// a player (P_SpawnPlayer, 1401631e0), thing id, triggers
// on touch (0x40) and on death (0x80) as the flags D64TRIGTOUCH and
// D64TRIGDEATH. Things with option 0x20 are held back: converted the same
// way, without the option, into FLevelLocals::Doom64HeldThings, until special
// 224 spawns them (d64_things.cpp), as in the Kex engine. Returns their number.
//
// Thing type 0 is the camera of DOOM 64, but UZDoom never spawns editor
// number 0: the camera is given its class (Doom64Camera) directly, under a
// number no DOOM 64 thing uses. The other thing numbers are mapped by the
// DoomEdNums of mapinfo/doom64.txt. Solid things without room are removed
// when they are spawned (D64_RemoveIfStuck, d64_mobj.cpp).
//
//===========================================================================

uint16_t MakeSkill(int flags);	// maploader.cpp

static constexpr int D64_MTF_AMBUSH = 0x8;
static constexpr int D64_MTF_SPAWN = 0x20;			// held back until special 224
static constexpr int D64_MTF_TRIGTOUCH = 0x40;		// picked up, runs the line whose tag is its thing id
static constexpr int D64_MTF_TRIGDEATH = 0x80;		// dead, runs the line whose tag is its thing id (A_D64OnDeathTrigger)
static constexpr int D64_MTF_SECRET = 0x100;		// counts as a secret when picked up
static constexpr int D64_MTF_NOINFIGHTING = 0x200;
static constexpr int D64_MTF_NIGHTMARE = 0x1000;	// twice the health, D64NIGHTMARE (Kex)
static constexpr int D64_CAMERA_EDNUM = 32000;		// thing type 0, given its class directly

static FDoomEdEntry *D64_CameraEntry()
{
	static FDoomEdEntry entry = {};
	entry.Type = PClass::FindActor("Doom64Camera");
	return &entry;
}

int MapLoader::LoadDoom64Things(MapData *map)
{
	auto data = map->Read(ML_THINGS);
	const int numthings = data.Size() / sizeof(mapthing64_t);
	auto mt = (const mapthing64_t *)data.Data();
	int retained = 0;

	MapThingsConverted.Clear();
	Level->Doom64HeldThings.Clear();
	Level->flags |= LEVEL_USEPLAYERSTARTZ;
	for (int i = 0; i < numthings; i++, mt++)
	{
		const int type = LittleShort(mt->type);
		int options = LittleShort(mt->options);

		// Held back until special 224 (Kex engine P_SpawnMapThing 140163410: kept in a list,
		// without the option, once the difficulty and the game mode allow the thing).
		const bool held = (options & D64_MTF_SPAWN) && (type < 1 || type > 4);
		if (held)
		{
			retained++;
			options &= ~D64_MTF_SPAWN;
		}

		auto &list = held ? Level->Doom64HeldThings : MapThingsConverted;
		FMapThing &mti = list[list.Reserve(1)];
		memset(&mti, 0, sizeof(mti));
		mti.thingid = LittleShort(mt->tid);
		mti.pos.X = LittleShort(mt->x);
		mti.pos.Y = LittleShort(mt->y);
		mti.pos.Z = LittleShort(mt->z);
		mti.angle = (LittleShort(mt->angle) / 45) * 45;
		mti.EdNum = type == 0 ? D64_CAMERA_EDNUM : type;
		mti.info = type == 0 ? D64_CameraEntry() : DoomEdMap.CheckKey(mti.EdNum);
		mti.SkillFilter = MakeSkill(options);
		mti.ClassFilter = 0xffff;
		mti.flags = MTF_SINGLE | MTF_COOPERATIVE | MTF_DEATHMATCH;
		if (options & D64_MTF_AMBUSH) mti.flags |= MTF_AMBUSH;
		if (options & D64_MTF_SECRET) mti.flags |= MTF_SECRET;
		if (options & D64_MTF_NOINFIGHTING) mti.flags |= MTF_NOINFIGHTING;
		if (options & D64_MTF_TRIGTOUCH) mti.flags |= MTF_D64TRIGTOUCH;
		if (options & D64_MTF_TRIGDEATH) mti.flags |= MTF_D64TRIGDEATH;
		if (options & D64_MTF_NIGHTMARE) mti.flags |= MTF_D64NIGHTMARE;
		mti.Gravity = 1;
		mti.RenderStyle = STYLE_Count;
		mti.Alpha = -1;
		mti.Health = 1;	// a nightmare thing doubles its health in HandleSpawnFlags (MTF_D64NIGHTMARE)
		mti.FloatbobPhase = -1;
		mti.friendlyseeblocks = -1;

		// The Kex engine adds the height to the ceiling as well; UZDoom subtracts it.
		if (mti.info != nullptr && mti.info->Type != nullptr && (GetDefaultByType(mti.info->Type)->flags & MF_SPAWNCEILING))
		{
			mti.pos.Z = -mti.pos.Z;
		}
	}
	return retained;
}

//===========================================================================
//
// D64_FindKeySkulls
//
// The colours whose key is a skull in this map, for the display (Kex engine
// 14017e3c0): with the things this difficulty has, held back ones too.
//
//===========================================================================

static uint8_t D64_FindKeySkulls(const TArray<FMapThing> &things, const TArray<FMapThing> &held)
{
	const int skill = G_SkillProperty(SKILLP_SpawnFilter);
	uint8_t skulls = 0;
	for (auto list : { &things, &held })
	{
		for (auto &thing : *list)
		{
			if (!(thing.SkillFilter & skill)) continue;
			if (thing.EdNum == 40) skulls |= 1;			// blue
			else if (thing.EdNum == 39) skulls |= 2;	// yellow
			else if (thing.EdNum == 38) skulls |= 4;	// red
		}
	}
	return skulls;
}

//===========================================================================
//
// MapLoader :: LoadDoom64Lights
//
// Light table of the map: entries 0-255 are greys, the next ones come from
// the LIGHTS lump (6 bytes each: red, green, blue, unused, tag). The tags
// are used by light specials (phase 4).
//
//===========================================================================

struct maplight64_t
{
	uint8_t r, g, b, pad;
	int16_t tag;
};
static_assert(sizeof(maplight64_t) == 6, "DOOM 64 light record must be 6 bytes");

void MapLoader::LoadDoom64Lights(MapData *map)
{
	auto data = map->Read(ML_LIGHTS);
	const unsigned numlights = data.Size() / sizeof(maplight64_t);
	auto ml = (const maplight64_t *)data.Data();

	auto &table = Level->Doom64Lights;
	auto &tags = Level->Doom64LightTags;
	table.Resize(256 + numlights);
	tags.Resize(256 + numlights);
	for (unsigned i = 0; i < 256; i++)
	{
		table[i] = PalEntry(255, i, i, i);
		tags[i] = 0;
	}
	for (unsigned i = 0; i < numlights; i++)
	{
		table[256 + i] = PalEntry(255, ml[i].r, ml[i].g, ml[i].b);
		tags[256 + i] = LittleShort(ml[i].tag);
	}
}

//===========================================================================
//
// MapLoader :: LoadDoom64Macros
//
// MACROS lump: the number of macros and of records, then for each macro its
// number of records 'count' and count + 1 records (batch, tag, special). As
// the Kex engine (in P_SetupLevel 140178df0), the batch of the last record
// is set to 0 to end the macro, and a lump of fewer than 8 bytes has no
// macro. Then the macro engine of the map is created (d64_macros.cpp).
//
//===========================================================================

void MapLoader::LoadDoom64Macros(MapData *map)
{
	auto &records = Level->Doom64MacroRecords;
	auto &starts = Level->Doom64MacroStarts;
	records.Clear();
	starts.Clear();

	auto data = map->Read(ML_MACROS);
	if (data.Size() >= 8)
	{
		const uint8_t *raw = data.Data();
		const size_t size = data.Size();
		auto word = [&](size_t pos) -> int { return pos + 2 <= size ? (int16_t)(raw[pos] | (raw[pos + 1] << 8)) : 0; };

		const int nummacros = word(0);
		size_t pos = 4;
		for (int m = 0; m < nummacros; m++)
		{
			const int count = max(word(pos), 0);
			pos += 2;
			starts.Push(records.Size());
			for (int r = 0; r <= count; r++, pos += 6)
			{
				records.Push({ r == count ? 0 : word(pos), word(pos + 2), word(pos + 4) });
			}
		}
	}
	D64_InitMacros(Level);
}

//===========================================================================
//
// MapLoader :: LoadDoom64Subsectors
//
// The subsectors of the map's own nodes, whose floors the automap of the Kex
// engine shows. The game and the renderer use the nodes UZDoom builds. LEAFS
// gives the outline of each subsector: a count, then vertices and segs.
//
//===========================================================================

void MapLoader::LoadDoom64Subsectors(MapData *map)
{
	Level->Doom64Subsectors.Clear();
	Level->Doom64Outlines.Clear();

	auto ssdata = map->Read(ML_SSECTORS);
	auto segdata = map->Read(ML_SEGS);
	auto leafdata = map->Read(ML_LEAFS);
	auto subs = (const mapsubsector64_t *)ssdata.Data();
	auto segs = (const mapseg64_t *)segdata.Data();
	auto leafs = (const uint16_t *)leafdata.Data();
	const unsigned numsubs = ssdata.Size() / sizeof(mapsubsector64_t);
	const unsigned numsegs = segdata.Size() / sizeof(mapseg64_t);
	const unsigned leafsize = leafdata.Size() / sizeof(uint16_t);

	// The loader leaves out the lines of length 0.
	TArray<int> newlines(map->Size(ML_LINEDEFS) / sizeof(maplinedef64_t), true);
	for (auto &line : newlines) line = -1;
	for (unsigned i = 0; i < linemap.Size(); i++) newlines[linemap[i]] = i;

	unsigned pos = 0;
	for (unsigned i = 0; i < numsubs; i++)
	{
		const unsigned count = pos < leafsize ? (uint16_t)LittleShort(leafs[pos]) : 0xffff;
		pos++;
		if (count * 2 > leafsize - min(pos, leafsize))
		{
			Printf("LEAFS ends before the outline of subsector %u: the automap shows no floor from there\n", i);
			return;
		}

		const unsigned first = (uint16_t)LittleShort(subs[i].firstseg);
		const unsigned linenum = first < numsegs ? (uint16_t)LittleShort(segs[first].linedef) : 0xffff;
		const int line = linenum < newlines.Size() ? newlines[linenum] : -1;
		if (count >= 3 && line >= 0)
		{
			const sector_t *sector = LittleShort(segs[first].side) ? Level->lines[line].backsector : Level->lines[line].frontsector;
			const unsigned firstpoint = Level->Doom64Outlines.Size();
			bool valid = sector != nullptr;
			for (unsigned j = 0; j < count && valid; j++)
			{
				const unsigned vertex = (uint16_t)LittleShort(leafs[pos + j * 2]);
				valid = vertex < Level->vertexes.Size();
				if (valid) Level->Doom64Outlines.Push(Level->vertexes[vertex].fPos());
			}
			if (valid) Level->Doom64Subsectors.Push({ sector->sectornum, line, firstpoint, count });
			else Level->Doom64Outlines.Clamp(firstpoint);
		}
		pos += count * 2;
	}
}

//===========================================================================
//
// MapLoader :: LoadDoom64Blocks
//
// The map's own NODES and BLOCKMAP, for the moves and the shots of the Kex
// engine (d64_move.cpp, d64_shoot.cpp): the sector under a point, the lines
// which may hide something in each subsector, and the lines tried in each
// block. A line left out of the BLOCKMAP stops nobody there. The direction of
// a line comes from the segs which start with it, as in the Kex engine
// (140176fc0). A map without valid ones keeps the moves of UZDoom.
//
//===========================================================================

void MapLoader::LoadDoom64Blocks(MapData *map)
{
	auto blockdata = map->Read(ML_BLOCKMAP);
	auto nodedata = map->Read(ML_NODES);
	auto ssdata = map->Read(ML_SSECTORS);
	auto segdata = map->Read(ML_SEGS);
	auto linedata = map->Read(ML_LINEDEFS);
	auto words = (const int16_t *)blockdata.Data();
	auto nodes = (const mapnode64_t *)nodedata.Data();
	auto subs = (const mapsubsector64_t *)ssdata.Data();
	auto segs = (const mapseg64_t *)segdata.Data();
	auto lines = (const maplinedef64_t *)linedata.Data();
	const unsigned numwords = blockdata.Size() / sizeof(int16_t);
	const unsigned numnodes = nodedata.Size() / sizeof(mapnode64_t);
	const unsigned numsubs = ssdata.Size() / sizeof(mapsubsector64_t);
	const unsigned numsegs = segdata.Size() / sizeof(mapseg64_t);

	Level->Doom64BlockThings.Clear();
	for (int &sector : Level->Doom64NoiseSectors) sector = 0;
	auto reject = [](const char *what) { Printf("%s: the moves of the player are those of UZDoom on this map\n", what); };

	// The loader leaves out the lines of length 0.
	TArray<int> newlines(linedata.Size() / sizeof(maplinedef64_t), true);
	for (auto &line : newlines) line = -1;
	for (unsigned i = 0; i < linemap.Size(); i++) newlines[linemap[i]] = i;
	auto findline = [&](unsigned num) { return num < newlines.Size() ? newlines[num] : -1; };

	Level->Doom64LineAngles.Resize(Level->lines.Size());
	Level->Doom64LineCrossed.Resize(Level->lines.Size());
	for (auto &angle : Level->Doom64LineAngles) angle = 0;
	for (auto &tic : Level->Doom64LineCrossed) tic = -2;
	for (unsigned i = 0; i < numsegs; i++)
	{
		const unsigned num = (uint16_t)LittleShort(segs[i].linedef);
		const int line = findline(num);
		if (line >= 0 && segs[i].v1 == lines[num].v1) Level->Doom64LineAngles[line] = (uint16_t)LittleShort(segs[i].angle);
	}

	// A node only leads to the ones before it, so that a search always ends.
	Level->Doom64Nodes.Resize(numnodes);
	for (unsigned i = 0; i < numnodes; i++)
	{
		FDoom64Node &node = Level->Doom64Nodes[i];
		node.x = LittleShort(nodes[i].x) * 65536;
		node.y = LittleShort(nodes[i].y) * 65536;
		node.dx = LittleShort(nodes[i].dx) * 65536;
		node.dy = LittleShort(nodes[i].dy) * 65536;
		for (int j = 0; j < 2; j++)
		{
			const unsigned child = node.children[j] = (uint16_t)LittleShort(nodes[i].children[j]);
			if ((child & 0x8000) ? (child & 0x7fff) >= numsubs : child >= i) return reject("Bad NODES");
		}
	}

	Level->Doom64SubsectorSectors.Resize(numsubs);
	for (unsigned i = 0; i < numsubs; i++)
	{
		const unsigned first = (uint16_t)LittleShort(subs[i].firstseg);
		const int line = first < numsegs ? findline((uint16_t)LittleShort(segs[first].linedef)) : -1;
		const sector_t *sector = line < 0 ? nullptr : LittleShort(segs[first].side) ? Level->lines[line].backsector : Level->lines[line].frontsector;
		if (sector == nullptr) return reject("Bad SSECTORS");
		Level->Doom64SubsectorSectors[i] = sector->sectornum;
	}
	if (numsubs == 0) return reject("Bad SSECTORS");

	Level->Doom64SubsectorStarts.Clear();
	Level->Doom64SubsectorLines.Clear();
	for (unsigned i = 0; i < numsubs; i++)
	{
		Level->Doom64SubsectorStarts.Push(Level->Doom64SubsectorLines.Size());
		const unsigned first = (uint16_t)LittleShort(subs[i].firstseg), count = (uint16_t)LittleShort(subs[i].numsegs);
		for (unsigned j = first; j < first + count && j < numsegs; j++)
		{
			const int line = findline((uint16_t)LittleShort(segs[j].linedef));
			if (line >= 0) Level->Doom64SubsectorLines.Push(line);
		}
	}
	Level->Doom64SubsectorStarts.Push(Level->Doom64SubsectorLines.Size());

	const int columns = numwords >= 4 ? LittleShort(words[2]) : 0, rows = numwords >= 4 ? LittleShort(words[3]) : 0;
	const unsigned numblocks = columns > 0 && rows > 0 ? columns * rows : 0;
	if (numblocks == 0 || numwords < 4 + numblocks) return reject("Bad BLOCKMAP");
	Level->Doom64BlockStarts.Clear();
	Level->Doom64BlockLines.Clear();
	for (unsigned i = 0; i < numblocks; i++)
	{
		Level->Doom64BlockStarts.Push(Level->Doom64BlockLines.Size());
		for (int pos = LittleShort(words[4 + i]); ; pos++)
		{
			if (pos < 0 || unsigned(pos) >= numwords) return reject("Bad BLOCKMAP");
			const int num = LittleShort(words[pos]);
			if (num == -1) break;
			const int line = num < 0 ? -1 : findline(num);
			if (line >= 0) Level->Doom64BlockLines.Push(line);
		}
	}
	Level->Doom64BlockStarts.Push(Level->Doom64BlockLines.Size());

	Level->Doom64BlockThings.Resize(numblocks);
	for (auto &thing : Level->Doom64BlockThings) thing = nullptr;
}

//===========================================================================
//
// MapLoader :: LoadDoom64Map
//
// Called by LoadLevel instead of the Doom format loaders. UZDoom builds its
// own nodes and its own blockmap (DOOM 64 block lists do not start with the 0
// of Doom's); those of the map are kept for the moves of the Kex engine.
//
//===========================================================================

void MapLoader::LoadDoom64Map(MapData *map)
{
	LoadDoom64Vertexes(map);
	LoadDoom64Sectors(map);
	LoadDoom64LineDefs(map);
	LoadDoom64SideDefs(map);
	FinishLoadingLineDefs();
	FinishLoadingDoom64Sides();
	LoadDoom64Lights(map);
	LoadDoom64Macros(map);		// the macros and their engine (idem)
	D64_StartFadeIn(Level);		// the light comes up from black (replaced by the saved state when loading a game)
	D64_SpawnScrollers(Level);	// scrolling walls, floors and ceilings (idem)
	TexAnim.ResetDoom64Animations();	// the texture animations start over, also when loading a game (Kex 14017a470)
	LoadDoom64Subsectors(map);
	LoadDoom64Blocks(map);
	const int retained = LoadDoom64Things(map);
	Level->Doom64KeySkulls = D64_FindKeySkulls(MapThingsConverted, Level->Doom64HeldThings);
	ForceNodeBuild = true;

	// UZDoom builds its own blockmap, but the Kex engine tests the room of a spawned thing in the
	// blocks of the map's own one (D64_RemoveIfStuck): keep its origin and size.
	auto blockmap = map->Read(ML_BLOCKMAP);
	if (blockmap.Size() >= 8)
	{
		auto header = (const int16_t *)blockmap.Data();
		Level->Doom64BlockmapOrigin[0] = LittleShort(header[0]);
		Level->Doom64BlockmapOrigin[1] = LittleShort(header[1]);
		Level->Doom64BlockmapSize[0] = (uint16_t)LittleShort(header[2]);
		Level->Doom64BlockmapSize[1] = (uint16_t)LittleShort(header[3]);
	}

	DPrintf(DMSG_NOTIFY, "DOOM 64 map: %u vertices, %u sectors, %u lines, %u sides, %u things, %d held back\n",
		Level->vertexes.Size(), Level->sectors.Size(), Level->lines.Size(), Level->sides.Size(), MapThingsConverted.Size(), retained);
}
