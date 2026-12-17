/*
** d64_scroll.cpp
**
** [UZDoom-64] DOOM 64 scrolling walls, floors and ceilings.
**
** Behaviour of the Kex engine (P_UpdateSpecials 14017d950 and
** P_PlayerInSpecialSector 14017dd30, docs/doom64/kex/kex-notes.md,
** "Défilements, miroirs et sols liquides"), which is that of DOOM64-RE.
** Written for UZDoom: no code is copied.
**
** - Walls: the front side of a line with a scroll flag moves 1 unit per tic
**   (x offset + 1 to the right, - 1 to the left; y offset + 1 up, - 1 down),
**   all its sections together.
** - Floors and ceilings with the floor or ceiling scroll flag move 1 unit per
**   tic, 3 with the fast flag: x offset + to the left (west), - to the right;
**   y offset + up (north), - down. UZDoom maps the flat offsets to the
**   texture like the Kex engine (u = x + x offset, v = -y + y offset).
** - A player standing on a scrolling floor gets 0.125 unit per tic of speed
**   (0.375 with the fast flag) in the scroll direction. Monsters and items
**   are not pushed.
** - Liquid floors (sector flag 4): one counter for the whole map, + 0.5 unit
**   a tic at the end of P_UpdateSpecials, back to 0 at 64 units (& 0x3fffff),
**   set to 0 when the map starts (P_SpawnSpecials 14017e3c0) and saved. The
**   renderer reads it as it is, without interpolation, as the Kex engine does
**   (hw_flats.cpp draws the two layers).
**
** UZDoom's scrollers do the moving: they are interpolated and saved with the
** game.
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

#include "actor.h"
#include "d_player.h"
#include "g_levellocals.h"
#include "p_spec.h"
#include "a_scroll.h"
#include "actorinlines.h"
#include "gstrings.h"
#include "printf.h"
#include "c_cvars.h"
#include "c_dispatch.h"

#include "d64_defs.h"
#include "d64_random.h"
#include "d64_scroll.h"

EXTERN_CVAR(Bool, cl_showsecretmessage)

static constexpr uint32_t D64_ML_SCROLL = D64_ML_SCROLLRIGHT | D64_ML_SCROLLLEFT | D64_ML_SCROLLUP | D64_ML_SCROLLDOWN;

// Speed of a scrolling floor or ceiling, and push given to the player
// (Kex: 0x2000, 0x6000 with the fast flag; DOOM64-RE: 0x1000 for 2 vblanks).
static constexpr double D64_FLATSCROLL_SPEED = 1.;
static constexpr double D64_FLATSCROLL_FASTSPEED = 3.;
static constexpr double D64_FLOORPUSH = 0.125;
static constexpr double D64_FLOORPUSH_FAST = 0.375;

// -1, 0 or 1 from two opposite flags (both set: they cancel, as in the Kex engine).
static int D64_ScrollDir(unsigned flags, unsigned plus, unsigned minus)
{
	return ((flags & plus) ? 1 : 0) - ((flags & minus) ? 1 : 0);
}

//==========================================================================
//
// D64_SpawnScrollers
//
//==========================================================================

// Speed of a scrolling floor or ceiling (units per tic) from the DOOM 64 flags of its sector.
static DVector2 D64_FlatScrollSpeed(uint16_t flags)
{
	const double speed = (flags & D64_MS_SCROLLFAST) ? D64_FLATSCROLL_FASTSPEED : D64_FLATSCROLL_SPEED;
	return DVector2(speed * D64_ScrollDir(flags, D64_MS_SCROLLLEFT, D64_MS_SCROLLRIGHT),
		speed * D64_ScrollDir(flags, D64_MS_SCROLLUP, D64_MS_SCROLLDOWN));
}

//==========================================================================
//
// D64_SpawnScrollers
//
// Walls: the Kex engine makes the list of the scrolling lines when the map
// starts (P_SpawnSpecials 14017e3c0, lines with a scroll flag) and reads
// their flags each tic (P_UpdateSpecials 14017d950): every line of the list
// gets a scroller, even when its flags cancel, so that special 218 can
// change its direction later (D64_UpdateLineScroller). A line outside the
// list never scrolls.
//
//==========================================================================

void D64_SpawnScrollers(FLevelLocals *Level)
{
	Level->Doom64LiquidScroll = 0;

	const unsigned numlines = min(Level->lines.Size(), Level->Doom64LineFlags.Size());
	for (unsigned i = 0; i < numlines; i++)
	{
		const uint32_t flags = Level->Doom64LineFlags[i];
		side_t *side = Level->lines[i].sidedef[0];
		if (!(flags & D64_ML_SCROLL) || side == nullptr) continue;

		const int dx = D64_ScrollDir(flags, D64_ML_SCROLLRIGHT, D64_ML_SCROLLLEFT);
		const int dy = D64_ScrollDir(flags, D64_ML_SCROLLUP, D64_ML_SCROLLDOWN);
		Level->CreateThinker<DScroller>(EScroll::sc_side, (double)dx, (double)dy, nullptr, nullptr, side, 0);
	}

	const unsigned numsectors = min(Level->sectors.Size(), Level->Doom64SectorFlags.Size());
	for (unsigned i = 0; i < numsectors; i++)
	{
		const uint16_t flags = Level->Doom64SectorFlags[i];
		if (!(flags & (D64_MS_SCROLLFLOOR | D64_MS_SCROLLCEILING))) continue;

		const DVector2 speed = D64_FlatScrollSpeed(flags);
		if (speed.isZero()) continue;

		sector_t *sec = &Level->sectors[i];
		if (flags & D64_MS_SCROLLFLOOR) Level->CreateThinker<DScroller>(EScroll::sc_floor, speed.X, speed.Y, nullptr, sec, nullptr, 0);
		if (flags & D64_MS_SCROLLCEILING) Level->CreateThinker<DScroller>(EScroll::sc_ceiling, speed.X, speed.Y, nullptr, sec, nullptr, 0);
	}
}

//==========================================================================
//
// D64_UpdateLineScroller
//
// After special 218: the line scrolls the way its new flags say, if it was
// in the list of the scrolling lines when the map started.
//
//==========================================================================

void D64_UpdateLineScroller(FLevelLocals *Level, line_t *line)
{
	side_t *side = line->sidedef[0];
	const unsigned linenum = unsigned(line - Level->lines.Data());
	if (side == nullptr || linenum >= Level->Doom64LineFlags.Size()) return;
	const uint32_t flags = Level->Doom64LineFlags[linenum];

	auto it = Level->GetThinkerIterator<DScroller>();
	DScroller *scroller;
	while ((scroller = it.Next()) != nullptr)
	{
		if (scroller->IsType(EScroll::sc_side) && scroller->AffectsWall(side))
		{
			scroller->SetRate(D64_ScrollDir(flags, D64_ML_SCROLLRIGHT, D64_ML_SCROLLLEFT),
				D64_ScrollDir(flags, D64_ML_SCROLLUP, D64_ML_SCROLLDOWN));
			return;
		}
	}
}

//==========================================================================
//
// D64_UpdateSectorScrollers
//
// After special 220. The Kex engine reads the flags of every sector each
// tic: a floor or ceiling scrolls as soon as its flag is set. Its sector has
// a single pair of offsets, moved while the floor or the ceiling scrolls and
// drawn on the floor (or ceiling) only while that one has its flag. Here
// each plane has its own scroller: a plane that stops scrolling goes back to
// its unmoved texture, and a plane that starts while the other scrolls takes
// the other's offsets.
//
//==========================================================================

void D64_UpdateSectorScrollers(FLevelLocals *Level, sector_t *sec, uint16_t oldflags)
{
	const unsigned secnum = sec->Index();
	if (secnum >= Level->Doom64SectorFlags.Size()) return;
	const uint16_t flags = Level->Doom64SectorFlags[secnum];
	const DVector2 speed = D64_FlatScrollSpeed(flags);

	DScroller *scrollers[2] = {};
	auto it = Level->GetThinkerIterator<DScroller>();
	DScroller *scroller;
	while ((scroller = it.Next()) != nullptr)
	{
		if (scroller->GetSector() != sec) continue;
		if (scroller->IsType(EScroll::sc_floor)) scrollers[sector_t::floor] = scroller;
		else if (scroller->IsType(EScroll::sc_ceiling)) scrollers[sector_t::ceiling] = scroller;
	}

	static const uint16_t planeflag[2] = { D64_MS_SCROLLFLOOR, D64_MS_SCROLLCEILING };
	static const EScroll planetype[2] = { EScroll::sc_floor, EScroll::sc_ceiling };
	for (int pos = sector_t::floor; pos <= sector_t::ceiling; pos++)
	{
		const int other = pos == sector_t::floor ? sector_t::ceiling : sector_t::floor;
		if (flags & planeflag[pos])
		{
			if (!(oldflags & planeflag[pos]) && (oldflags & planeflag[other]))
			{
				sec->SetXOffset(pos, sec->GetXOffset(other));
				sec->SetYOffset(pos, sec->GetYOffset(other));
			}
			if (scrollers[pos] != nullptr) scrollers[pos]->SetRate(speed.X, speed.Y);
			else if (!speed.isZero()) Level->CreateThinker<DScroller>(planetype[pos], speed.X, speed.Y, nullptr, sec, nullptr, 0);
		}
		else
		{
			if (scrollers[pos] != nullptr) scrollers[pos]->SetRate(0, 0);
			if (oldflags & planeflag[pos])
			{
				sec->SetXOffset(pos, 0);
				sec->SetYOffset(pos, 0);
			}
		}
	}
}

//==========================================================================
//
// D64_PlayerInSpecialSector (Kex engine P_PlayerInSpecialSector 14017dd30)
//
// Each tic, for a player (even dead, as the Kex engine calls it before the
// death test) whose sector has one of these flags, and only all the way down
// on its floor:
// - secret (0x20): the player finds it (count, message $p_found_secret_area
//   of Doom64.kpf among the other messages, no sound), and the sector loses
//   the flag;
// - damage 5 (0x40) and 10 (0x80) every 32 tics without the radiation suit;
//   20 (0x100) every 32 tics, with the suit too when a random number is below
//   5 (drawn each tic while the suit is worn, as in the Kex engine);
// - a scrolling floor pushes the player (step 2.6a).
// The Kex engine and Doom64EX time the damage with the map's tic count;
// DOOM64-RE with the game's.
//
//==========================================================================

static constexpr uint16_t D64_MS_PLAYERSPECIALS = D64_MS_SECRET | D64_MS_DAMAGEX5 | D64_MS_DAMAGEX10 | D64_MS_DAMAGEX20 | D64_MS_SCROLLFLOOR;

void D64_PlayerInSpecialSector(player_t *player)
{
	AActor *mo = player->mo;
	if (mo == nullptr || mo->Level->maptype != MAPTYPE_DOOM64) return;
	FLevelLocals *Level = mo->Level;

	const sector_t *sec = mo->Sector;
	const unsigned index = sec->Index();
	if (index >= Level->Doom64SectorFlags.Size()) return;
	uint16_t flags = Level->Doom64SectorFlags[index];
	if (!(flags & D64_MS_PLAYERSPECIALS)) return;

	// Not all the way down yet: the Kex engine compares with the floor of the sector.
	if (!mo->isAtZ(sec->floorplane.ZatPoint(mo))) return;

	if (flags & D64_MS_SECRET)
	{
		P_GiveSecret(Level, mo, false, false, index);	// the counts, without UZDoom's message and sound
		if (cl_showsecretmessage && mo->CheckLocalView())
		{
			const char *text = GStrings.CheckString("p_found_secret_area");
			Printf(PRINT_LOW, "%s\n", text != nullptr ? text : "You found a secret area!");
		}
		flags &= ~D64_MS_SECRET;
		Level->Doom64SectorFlags[index] = flags;
	}

	static PClassActor *ironfeet = PClass::FindActor(NAME_PowerIronFeet);
	const bool suit = ironfeet != nullptr && mo->FindInventory(ironfeet, true) != nullptr;
	const bool damagetic = (Level->maptime & 31) == 0;
	if ((flags & D64_MS_DAMAGEX5) && !suit && damagetic) P_DamageMobj(mo, nullptr, nullptr, 5, NAME_None);
	if ((flags & D64_MS_DAMAGEX10) && !suit && damagetic) P_DamageMobj(mo, nullptr, nullptr, 10, NAME_None);
	if ((flags & D64_MS_DAMAGEX20) && (!suit || D64_Random() < 5) && damagetic) P_DamageMobj(mo, nullptr, nullptr, 20, NAME_None);

	if (!(flags & D64_MS_SCROLLFLOOR)) return;
	const double push = (flags & D64_MS_SCROLLFAST) ? D64_FLOORPUSH_FAST : D64_FLOORPUSH;
	mo->Vel.X += push * D64_ScrollDir(flags, D64_MS_SCROLLRIGHT, D64_MS_SCROLLLEFT);
	mo->Vel.Y += push * D64_ScrollDir(flags, D64_MS_SCROLLUP, D64_MS_SCROLLDOWN);
}

//==========================================================================
//
// D64_UpdateLiquids (end of the Kex engine's P_UpdateSpecials 14017d950)
//
//==========================================================================

void D64_UpdateLiquids(FLevelLocals *Level)
{
	if (Level->maptype != MAPTYPE_DOOM64) return;
	Level->Doom64LiquidScroll = (Level->Doom64LiquidScroll + 0x8000) & 0x3fffff;
}

//==========================================================================
//
// d64_liquid
//
// Shows the scroll of the liquid floors.
//
//==========================================================================

CCMD(d64_liquid)
{
	if (primaryLevel == nullptr || primaryLevel->maptype != MAPTYPE_DOOM64)
	{
		Printf("d64_liquid: only available on a DOOM 64 map.\n");
		return;
	}
	Printf("D64 liquid scroll %.4f (%d tics into the map)\n", primaryLevel->Doom64LiquidScroll / 65536., primaryLevel->maptime);
}
