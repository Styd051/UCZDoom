/*
** d64_lights.cpp
**
** [UCZDoom] DOOM 64 sector lights.
**
** Each DOOM 64 sector has a light, added to the texels of its surfaces and
** things before their colour; the light specials of the sectors make it
** flicker, strobe, glow or run along a chain of sectors. Line specials 234
** and 235 turn colours of the light table into others.
**
** Behaviour of the Kex engine (P_AddSectorSpecial 14017dfb0 and the thinkers
** it starts, 14015f150 to 1401600f0, 140160650 / 140160700; see
** docs/doom64/kex/kex-notes.md, "Lumières"), compared with DOOM64-RE
** (p_lights.c) and Doom64EX. Written for UZDoom: no code is copied. The
** random numbers are those of the Kex engine (d64_random.cpp).
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#include "doomdef.h"
#include "p_local.h"
#include "p_spec.h"
#include "g_levellocals.h"
#include "printf.h"
#include "serializer_doom.h"
#include "serialize_obj.h"

#include "d64_defs.h"
#include "d64_colors.h"
#include "d64_copies.h"
#include "d64_macros.h"
#include "d64_movers.h"
#include "d64_random.h"
#include "d64_sky.h"
#include "d64_lights.h"

//==========================================================================
//
// Light and special of a sector
//
//==========================================================================

int D64_GetSectorLight(const sector_t *sec)
{
	return sec->AdditiveColors[sector_t::floor].r;
}

void D64_SetSectorLight(sector_t *sec, int light)
{
	light = clamp(light, 0, 255);
	const PalEntry grey(255, light, light, light);
	for (int i = 0; i < 5; i++) sec->SetAdditiveColor(i, grey);
}

int D64_GetSectorSpecial(const sector_t *sec)
{
	const unsigned index = sec->Index();
	return index < sec->Level->Doom64SectorSpecials.Size() ? sec->Level->Doom64SectorSpecials[index] : 0;
}

void D64_SetSectorSpecial(sector_t *sec, int special)
{
	const unsigned index = sec->Index();
	if (index < sec->Level->Doom64SectorSpecials.Size()) sec->Level->Doom64SectorSpecials[index] = (int16_t)special;
}

static int D64_SectorTag(const sector_t *sec)
{
	return sec->Level->GetFirstSectorTag(sec);
}

//==========================================================================
//
// DDoom64SectorLight: the light thinkers of a sector. Each one stops when
// the special of its sector is no longer the one it was made for, and the
// light of the sector goes back to 0 (the Kex engine and Doom64EX; DOOM64-RE
// leaves the light as it is).
//
//==========================================================================

class DDoom64SectorLight : public DThinker
{
	DECLARE_ABSTRACT_CLASS(DDoom64SectorLight, DThinker)
public:
	static const int DEFAULT_STAT = STAT_LIGHT;

	void Construct(sector_t *sec)
	{
		m_Sector = sec;
		m_Special = D64_GetSectorSpecial(sec);
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("sector", m_Sector)
			("special", m_Special)
			("count", m_Count);
	}

	sector_t *GetSector() const { return m_Sector; }

protected:
	// False (and the thinker is gone) when the special of the sector changed.
	bool SameSpecial()
	{
		if (D64_GetSectorSpecial(m_Sector) == m_Special) return true;
		D64_SetSectorLight(m_Sector, 0);
		Destroy();
		return false;
	}

	int Light() const { return D64_GetSectorLight(m_Sector); }
	void SetLight(int light) { D64_SetSectorLight(m_Sector, light); }

	sector_t *m_Sector = nullptr;
	int m_Special = 0;
	int m_Count = 0;
};

IMPLEMENT_CLASS(DDoom64SectorLight, true, false)

//==========================================================================
//
// Special 1: flashes between 0 and 32 (Kex engine LightFlash, 14015f230).
// DOOM64-RE also clears the special of the sector.
//
//==========================================================================

class DDoom64LightFlash : public DDoom64SectorLight
{
	DECLARE_CLASS(DDoom64LightFlash, DDoom64SectorLight)
public:
	void Construct(sector_t *sec)
	{
		Super::Construct(sec);
		m_Count = (D64_Random() & 63) + 1;
	}

	void Tick() override
	{
		if (--m_Count != 0 || !SameSpecial()) return;
		if (Light() == 32)
		{
			SetLight(0);
			m_Count = (D64_Random() & 7) + 1;
		}
		else
		{
			SetLight(32);
			m_Count = (D64_Random() & 32) + 1;
		}
	}
};

IMPLEMENT_CLASS(DDoom64LightFlash, false, false)

//==========================================================================
//
// Special 17: fire, a light from 0 to 31 every 3 tics (FireFlicker,
// 14015f150).
//
//==========================================================================

class DDoom64FireFlicker : public DDoom64SectorLight
{
	DECLARE_CLASS(DDoom64FireFlicker, DDoom64SectorLight)
public:
	void Construct(sector_t *sec)
	{
		Super::Construct(sec);
		m_Count = 3;
	}

	void Tick() override
	{
		if (--m_Count != 0 || !SameSpecial()) return;
		SetLight(D64_Random() & 31);
		m_Count = 3;
	}
};

IMPLEMENT_CLASS(DDoom64FireFlicker, false, false)

//==========================================================================
//
// Strobes (14015f570): maxlight for brighttime tics, then 0 for darktime.
// Specials 2, 3, 204, 206 and line special 17: 16 for 3 tics, starting after
// 1 to 8 tics (14015f5d0); specials 202 and 208: 127 for 1 tic, starting at
// once (14015f6b0).
//
//==========================================================================

class DDoom64Strobe : public DDoom64SectorLight
{
	DECLARE_CLASS(DDoom64Strobe, DDoom64SectorLight)
public:
	void Construct(sector_t *sec, int darktime, bool bright)
	{
		Super::Construct(sec);
		m_DarkTime = darktime;
		if (bright)
		{
			m_MaxLight = 127;
			m_BrightTime = 1;
			m_Count = 1;
		}
		else
		{
			m_MaxLight = 16;
			m_BrightTime = 3;
			m_Count = (D64_Random() & 7) + 1;
		}
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("maxlight", m_MaxLight)
			("darktime", m_DarkTime)
			("brighttime", m_BrightTime);
	}

	void Tick() override
	{
		if (--m_Count != 0 || !SameSpecial()) return;
		if (Light() != 0)
		{
			SetLight(0);
			m_Count = m_DarkTime;
		}
		else
		{
			SetLight(m_MaxLight);
			m_Count = m_BrightTime;
		}
	}

private:
	int m_MaxLight = 16;
	int m_DarkTime = 0;
	int m_BrightTime = 3;
};

IMPLEMENT_CLASS(DDoom64Strobe, false, false)

//==========================================================================
//
// Glows (14015faf0 / 14015fa00): up and down by 2 every 2 tics, from 0 to 32
// (special 8) or 48 (special 9); special 11 draws its next bounds at each
// end (top 17 to 48, bottom 0 to 15). Doom64EX does not stop at the top.
//
//==========================================================================

class DDoom64Glow : public DDoom64SectorLight
{
	DECLARE_CLASS(DDoom64Glow, DDoom64SectorLight)
public:
	void Construct(sector_t *sec, int type)
	{
		Super::Construct(sec);
		m_Type = type;
		m_Count = 2;
		m_Direction = 1;
		m_MinLight = 0;
		m_MaxLight = type == 0 ? 32 : 48;
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("type", m_Type)
			("direction", m_Direction)
			("minlight", m_MinLight)
			("maxlight", m_MaxLight);
	}

	void Tick() override
	{
		if (--m_Count != 0 || !SameSpecial()) return;
		m_Count = 2;
		// The step is compared before it is stored: the stored light cannot go
		// below 0, but the Kex engine's goes to -2 for a moment when the glow
		// reaches a minimum of 0, and turns back up there.
		int light = Light();
		if (m_Direction == -1)
		{
			light -= 2;
			if (light < m_MinLight)
			{
				light = m_MinLight;
				if (m_Type == 2) m_MaxLight = (D64_Random() & 31) + 17;
				m_Direction = 1;
			}
		}
		else if (m_Direction == 1)
		{
			light += 2;
			if (m_MaxLight < light)
			{
				light = m_MaxLight;
				if (m_Type == 2) m_MinLight = D64_Random() & 15;
				m_Direction = -1;
			}
		}
		SetLight(light);
	}

private:
	int m_Type = 0;
	int m_Direction = 1;
	int m_MinLight = 0;
	int m_MaxLight = 32;
};

IMPLEMENT_CLASS(DDoom64Glow, false, false)

//==========================================================================
//
// Special 205: light running along a chain of sectors (14015ff60 /
// 14015fde0). Each tic, up by 2 to 48 and down by 2 to 0. A sector of the
// map's start waits until its head (a neighbouring sector with its tag) is
// lit; at 8 on the way up, the light starts in each sector behind its lines
// that has no special and the next tag. A sector without a head, at 0, ends
// the chain and loses its special.
//
//==========================================================================

class DDoom64SequenceLight : public DDoom64SectorLight
{
	DECLARE_CLASS(DDoom64SequenceLight, DDoom64SectorLight)
public:
	void Construct(sector_t *sec, sector_t *head)
	{
		Super::Construct(sec);
		m_Count = 1;
		m_Head = head;
		m_Start = head == nullptr ? 1 : 0;
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("head", m_Head)
			("start", m_Start);
	}

	void Tick() override;

private:
	sector_t *m_Head = nullptr;
	int m_Start = 1;	// 1 up, -1 down, 0 waiting for the head
};

IMPLEMENT_CLASS(DDoom64SequenceLight, false, false)

static void D64_SpawnSequenceLight(sector_t *sec, bool first)
{
	if (sec->Lines.Size() == 0) return;
	sector_t *head = nullptr;
	if (first)
	{
		// The front sector of its lines, until one is another sector with its tag (else the last one).
		for (auto line : sec->Lines)
		{
			head = line->frontsector;
			if (head == nullptr) return;
			if (head != sec && D64_SectorTag(head) == D64_SectorTag(sec)) break;
		}
	}
	sec->Level->CreateThinker<DDoom64SequenceLight>(sec, head);
}

void DDoom64SequenceLight::Tick()
{
	if (--m_Count != 0 || !SameSpecial()) return;
	m_Count = 1;
	if (m_Start == -1)
	{
		SetLight(Light() - 2);
		if (Light() > 0) return;
		SetLight(0);
		if (m_Head != nullptr)
		{
			m_Start = 0;
			return;
		}
		D64_SetSectorSpecial(m_Sector, 0);
		Destroy();
	}
	else if (m_Start == 0)
	{
		if (D64_GetSectorLight(m_Head) != 0) m_Start = 1;
	}
	else if (m_Start == 1)
	{
		SetLight(Light() + 2);
		if (Light() > 48)
		{
			SetLight(48);
			m_Start = -1;
			return;
		}
		if (Light() != 8) return;
		for (auto line : m_Sector->Lines)
		{
			sector_t *next = line->backsector;
			if (next != nullptr && D64_GetSectorSpecial(next) == 0 && D64_SectorTag(next) == D64_SectorTag(m_Sector) + 1)
			{
				D64_SetSectorSpecial(next, m_Special);
				D64_SpawnSequenceLight(next, false);
			}
		}
	}
}

//==========================================================================
//
// SYNCSPECIALS (140160240 / 1401600f0): the sector does not get its own
// light thinker, but copies each tic the light of the sector of the first
// light thinker of the same kind (flash: 1; strobe: 2, 3, 202, 203, 204,
// 205, 206, 208; glow: 8, 9, 11; fire: 17), until its special changes or
// that thinker is gone. DOOM64-RE leaves 203 and 205 out.
//
//==========================================================================

class DDoom64CombineLight : public DDoom64SectorLight
{
	DECLARE_CLASS(DDoom64CombineLight, DDoom64SectorLight)
	HAS_OBJECT_POINTERS
public:
	void Construct(sector_t *sec, DDoom64SectorLight *combiner)
	{
		Super::Construct(sec);
		m_Combiner = combiner;
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("combiner", m_Combiner);
	}

	void Tick() override
	{
		DDoom64SectorLight *combiner = m_Combiner;
		if (D64_GetSectorSpecial(m_Sector) != m_Special || combiner == nullptr)
		{
			SetLight(0);
			Destroy();
			return;
		}
		switch (m_Special)
		{
		case 1: case 2: case 3: case 8: case 9: case 11: case 17:
		case 202: case 203: case 204: case 205: case 206: case 208:
			SetLight(D64_GetSectorLight(combiner->GetSector()));
			break;
		default:
			break;
		}
	}

private:
	TObjPtr<DDoom64SectorLight*> m_Combiner;
};

IMPLEMENT_CLASS(DDoom64CombineLight, false, true)

IMPLEMENT_POINTERS_START(DDoom64CombineLight)
	IMPLEMENT_POINTER(m_Combiner)
IMPLEMENT_POINTERS_END

template<class T> static DDoom64SectorLight *D64_FirstLight(FLevelLocals *Level)
{
	auto it = Level->GetThinkerIterator<T>(NAME_None, STAT_LIGHT);
	return it.Next();
}

static void D64_CombineLightSpecials(sector_t *sec)
{
	FLevelLocals *Level = sec->Level;
	DDoom64SectorLight *combiner = nullptr;
	switch (D64_GetSectorSpecial(sec))
	{
	case 1:
		combiner = D64_FirstLight<DDoom64LightFlash>(Level);
		break;
	case 2: case 3: case 202: case 203: case 204: case 205: case 206: case 208:
		combiner = D64_FirstLight<DDoom64Strobe>(Level);
		break;
	case 8: case 9: case 11:
		combiner = D64_FirstLight<DDoom64Glow>(Level);
		break;
	case 17:
		combiner = D64_FirstLight<DDoom64FireFlicker>(Level);
		break;
	default:
		return;
	}
	if (combiner != nullptr) Level->CreateThinker<DDoom64CombineLight>(sec, combiner);
}

//==========================================================================
//
// D64_IsKnownSectorSpecial
//
// The sector specials of the Kex engine's P_AddSectorSpecial (14017dfb0):
// 666 (the crushing of d64_mobj.cpp) and the cases of its switch. With any
// other special, the Kex engine prints "Unknown Sector Special" in its
// console; the sector keeps its special (copied by 221, read by
// SYNCSPECIALS).
//
//==========================================================================

bool D64_IsKnownSectorSpecial(int special)
{
	switch (special)
	{
	case 0: case 1: case 2: case 3: case 8: case 9: case 11: case 17:
	case 202: case 204: case 205: case 206: case 208: case 666:
		return true;
	default:
		return false;
	}
}

//==========================================================================
//
// D64_AddSectorSpecial (Kex engine P_AddSectorSpecial, 14017dfb0)
//
//==========================================================================

void D64_AddSectorSpecial(sector_t *sec)
{
	FLevelLocals *Level = sec->Level;
	const int special = D64_GetSectorSpecial(sec);
	if (special == 0) return;

	const unsigned index = sec->Index();
	if (index < Level->Doom64SectorFlags.Size() && (Level->Doom64SectorFlags[index] & D64_MS_SYNCSPECIALS))
	{
		D64_CombineLightSpecials(sec);
		return;
	}

	switch (special)
	{
	case 1:		Level->CreateThinker<DDoom64LightFlash>(sec); break;
	case 2:		Level->CreateThinker<DDoom64Strobe>(sec, 15, false); break;
	case 3:		Level->CreateThinker<DDoom64Strobe>(sec, 30, false); break;
	case 8:		Level->CreateThinker<DDoom64Glow>(sec, 0); break;
	case 9:		Level->CreateThinker<DDoom64Glow>(sec, 1); break;
	case 11:	Level->CreateThinker<DDoom64Glow>(sec, 2); break;
	case 17:	Level->CreateThinker<DDoom64FireFlicker>(sec); break;
	case 202:	Level->CreateThinker<DDoom64Strobe>(sec, 3, true); break;
	case 204:	Level->CreateThinker<DDoom64Strobe>(sec, 7, false); break;
	case 205:	D64_SpawnSequenceLight(sec, true); break;
	case 206:	Level->CreateThinker<DDoom64Strobe>(sec, 90, false); break;
	case 208:	Level->CreateThinker<DDoom64Strobe>(sec, 6, true); break;
	case 666:	break;	// crushes and kills (d64 effects of the sectors, phase 4)
	default:	// in the console only, as the Kex engine
		Printf(PRINT_NONOTIFY, "P_AddSectorSpecial: Unknown Sector Special %d\n", special);
		break;
	}
}

void D64_SpawnSectorSpecials(FLevelLocals *Level)
{
	// The secret sectors count in the map's total (Kex engine 14017e3c0), as UZDoom counts its own.
	for (unsigned i = 0; i < Level->sectors.Size() && i < Level->Doom64SectorFlags.Size(); i++)
	{
		if (Level->Doom64SectorFlags[i] & D64_MS_SECRET) Level->total_secrets++;
	}
	for (auto &sec : Level->sectors) D64_AddSectorSpecial(&sec);
}

//==========================================================================
//
// Line special 17: a strobe (16 for 3 tics, then dark for 30) in each
// sector of the tag that no floor or ceiling moves, as DOOM64-RE.
//
//==========================================================================

bool D64_StartLightStrobing(FLevelLocals *Level, int tag)
{
	bool done = false;
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = &Level->sectors[secnum];
		if (D64_SectorBusy(sec)) continue;
		Level->CreateThinker<DDoom64Strobe>(sec, 30, false);
		done = true;
	}
	return done;
}

//==========================================================================
//
// Colour morphs (Kex engine 140160700 / 140160650): the light dest of the
// light table takes the colour of the light src. Its base colour becomes the
// source's at once; the colour shown goes from the set colour of dest to the
// one of src by 4 / 256 a tic (64 tics), and the thinker ends at the 65th
// tic, when it becomes the set colour. Many sectors share a light: a special
// 235 then starts several morphs of the same light, which must all start from
// its old colour. Hence the set colour, which stays the old one until the end.
//
//==========================================================================

class DDoom64LightMorph : public DThinker
{
	DECLARE_CLASS(DDoom64LightMorph, DThinker)
public:
	static const int DEFAULT_STAT = STAT_LIGHT;

	void Construct(unsigned dest, unsigned src)
	{
		m_Dest = dest;
		m_Src = src;
		m_Inc = 0;
		if (IsValid())
		{
			m_Start = Level->Doom64LightsSet[dest];
			Level->Doom64Lights[dest] = Level->Doom64Lights[src];
		}
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("dest", m_Dest)
			("src", m_Src)
			("start", m_Start)
			("inc", m_Inc);
	}

	bool IsValid() const
	{
		const unsigned count = Level->Doom64Lights.Size();
		return m_Dest < count && m_Src < count && Level->Doom64LightsSet.Size() == count && Level->Doom64LightsShown.Size() == count;
	}

	void Show()
	{
		if (!IsValid() || m_Inc > 256) return;
		const PalEntry s = m_Start, t = Level->Doom64LightsSet[m_Src];
		auto step = [this](int from, int to) { return from + (((to - from) * m_Inc) >> 8); };
		Level->Doom64LightsShown[m_Dest] = PalEntry(255, step(s.r, t.r), step(s.g, t.g), step(s.b, t.b));
	}

	void Tick() override
	{
		m_Inc += 4;
		if (m_Inc <= 256)
		{
			Show();
			Level->Doom64ColorsDirty = true;
			return;
		}
		if (IsValid()) Level->Doom64LightsSet[m_Dest] = Level->Doom64LightsShown[m_Dest];
		Destroy();
	}

	unsigned m_Dest = 0;
	unsigned m_Src = 0;
	PalEntry m_Start;
	int m_Inc = 0;
};

IMPLEMENT_CLASS(DDoom64LightMorph, false, false)

void D64_ShowLightMorphs(FLevelLocals *Level)
{
	auto it = Level->GetThinkerIterator<DDoom64LightMorph>(NAME_None, STAT_LIGHT);
	while (DDoom64LightMorph *morph = it.Next()) morph->Show();
}

//==========================================================================
//
// Special 234 (in 14017a910): the first light of the LIGHTS lump whose tag
// is the tag of the line takes the colour of each light whose tag is the
// macro integer. DOOM64-RE does the other way round (each light of the
// line's tag takes the colour of the first light of the macro integer's
// tag): the same when each tag has one light, as in the maps.
//
//==========================================================================

bool D64_ChangeLightByTag(FLevelLocals *Level, int tag)
{
	const auto &tags = Level->Doom64LightTags;
	unsigned dest = 256;
	while (dest < tags.Size() && tags[dest] != tag) dest++;
	if (dest >= tags.Size()) return false;

	bool done = false;
	const int value = D64_MacroInteger();
	for (unsigned src = 256; src < tags.Size(); src++)
	{
		if (tags[src] != value) continue;
		Level->CreateThinker<DDoom64LightMorph>(dest, src);
		done = true;
	}
	return done;
}

//==========================================================================
//
// Special 235 (in 14017a910): the five colours of each sector of the tag
// take those of the first sector whose tag is the macro integer, through
// their entries of the light table. The Kex engine does it for grey entries
// too (0 to 255, shared by many sectors; DOOM64-RE only for the colours of
// the LIGHTS lump): in the maps, a grey entry only ever takes itself. True
// once that first sector exists.
//
//==========================================================================

bool D64_DoSectorLightChange(FLevelLocals *Level, int tag)
{
	const int value = D64_MacroInteger();
	int srcnum = -1;
	for (unsigned i = 0; i < Level->sectors.Size(); i++)
	{
		if (D64_SectorTag(&Level->sectors[i]) == value)
		{
			srcnum = i;
			break;
		}
	}
	if (srcnum < 0) return false;

	const auto &colors = Level->Doom64SectorLights;
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		for (int k = 0; k < D64_NUMSECTORLIGHTS; k++)
		{
			const unsigned dslot = secnum * D64_NUMSECTORLIGHTS + k, sslot = srcnum * D64_NUMSECTORLIGHTS + k;
			if (dslot >= colors.Size() || sslot >= colors.Size()) continue;
			Level->CreateThinker<DDoom64LightMorph>(colors[dslot], colors[sslot]);
		}
	}
	return true;
}

//==========================================================================
//
// D64_SerializeLevel
//
//==========================================================================

void D64_SerializeLevel(FSerializer &arc, FLevelLocals *Level)
{
	if (Level->maptype != MAPTYPE_DOOM64) return;
	arc("d64sectorspecials", Level->Doom64SectorSpecials)
		("d64sectorflags", Level->Doom64SectorFlags)
		("d64lineflags", Level->Doom64LineFlags)
		("d64sectorlights", Level->Doom64SectorLights)
		("d64lights", Level->Doom64Lights)
		("d64sidetextures", Level->Doom64SideTextures)
		("d64skyindex", Level->Doom64SkyIndex)
		("d64liquidscroll", Level->Doom64LiquidScroll)
		("d64keyskulls", Level->Doom64KeySkulls)
		.Array("d64noisesectors", Level->Doom64NoiseSectors, MAXPLAYERS);

	// The sky effects start again when a game is loaded, as in the Kex engine, and nothing is frozen any more.
	if (arc.isReading())
	{
		D64_ResetSky(Level);
		Level->frozenstate &= ~FLevelLocals::FROZEN_D64;
	}

	// The BLANK textures of the sides follow their saved texture list entries (the UZDoom
	// textures themselves are saved with the sides).
	if (arc.isReading())
	{
		const auto &textures = Level->Doom64SideTextures;
		auto &blank = Level->Doom64BlankSides;
		for (unsigned i = 0; i < blank.Size() && i * 3 + 2 < textures.Size(); i++)
		{
			blank[i] = uint8_t((textures[i * 3 + side_t::top] == D64_TEX_BLANK ? 1 : 0) |
				(textures[i * 3 + side_t::bottom] == D64_TEX_BLANK ? 2 : 0) | (textures[i * 3 + side_t::mid] == D64_TEX_BLANK ? 4 : 0));
		}
	}
}
