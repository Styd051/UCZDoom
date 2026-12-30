/*
** d64_movers.cpp
**
** [UCZDoom] DOOM 64 floors, ceilings, platforms and stairs.
**
** Behaviour of the Kex engine (14017a910 and the functions it calls,
** 140154c40 for ceilings, 14015d040 for floors, 14015d450 for stairs,
** 140165890 for platforms, 14015da70 and 14015d960 for split sectors; see
** docs/doom64/kex/kex-notes.md), which is the same as DOOM64-RE (p_floor.c,
** p_ceilng.c, p_plats.c, GPLv3), except for special 37, which takes the
** texture of the neighbour whose floor is at the destination, like Doom and
** the Kex engine, for the speed under which a mover is heard, and for the
** platforms moved by the macro integer, which do not go past the floor.
** Written for UZDoom: no code is copied.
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

#include <float.h>
#include <algorithm>

#include "doomdef.h"
#include "p_local.h"
#include "p_spec.h"
#include "p_3dmidtex.h"
#include "m_random.h"
#include "s_sound.h"
#include "s_sndseq.h"
#include "serializer_doom.h"
#include "serialize_obj.h"
#include "g_levellocals.h"
#include "r_data/r_interpolate.h"

#include "d64_lights.h"
#include "d64_macros.h"
#include "d64_movers.h"
#include "d64_random.h"

static constexpr int D64_CRUSHDAMAGE = 10;			// every 4 tics
static constexpr double D64_CEILSPEED = 2.;
static constexpr int D64_PLATWAIT = 90;				// 3 seconds at 30 tics per second
static constexpr double D64_FLOORSILENT = 12288.;	// floors this fast make no sound (Kex engine: 0x30000000)
static constexpr double D64_CEILSILENT = 8192.;		// ceilings this fast make no sound (Kex engine: above 0x1fffffff)
static constexpr double D64_SPLITSPEED = 2.;			// split sectors (214, 241)

// Mover sounds. The DOOM 64 sound definitions come in a later step; until
// then these names play nothing in DOOM 64.
static const char *const D64_SND_MOVE = "plats/pt1_mid";
static const char *const D64_SND_PLATSTART = "plats/pt1_strt";
static const char *const D64_SND_PLATSTOP = "plats/pt1_stop";

//==========================================================================
//
// Helpers
//
//==========================================================================

bool D64_SectorBusy(const sector_t *sec)
{
	return sec->floordata != nullptr || sec->ceilingdata != nullptr;
}

double D64_LowestCeilingSurrounding(const sector_t *sec)
{
	vertex_t *spot;
	return FindLowestCeilingSurrounding(sec, &spot);
}

double D64_HighestCeilingSurrounding(const sector_t *sec)
{
	vertex_t *spot;
	return std::max(FindHighestCeilingSurrounding(sec, &spot), 0.);	// DOOM 64 starts from 0
}

double D64_LowestFloorSurrounding(const sector_t *sec)
{
	vertex_t *spot;
	return FindLowestFloorSurrounding(sec, &spot);
}

double D64_HighestFloorSurrounding(const sector_t *sec)
{
	vertex_t *spot;
	return std::max(FindHighestFloorSurrounding(sec, &spot), -500.);	// DOOM 64 starts from -500
}

double D64_NextHighestFloor(const sector_t *sec)
{
	vertex_t *spot;
	return FindNextHighestFloor(sec, &spot);
}

//==========================================================================
//
// DDoom64Mover
//
//==========================================================================

IMPLEMENT_CLASS(DDoom64Mover, true, true)

IMPLEMENT_POINTERS_START(DDoom64Mover)
	IMPLEMENT_POINTER(m_Interp_Ceiling)
	IMPLEMENT_POINTER(m_Interp_Floor)
IMPLEMENT_POINTERS_END

void DDoom64Mover::Construct(sector_t *sector)
{
	Super::Construct(sector);
	sector->floordata = sector->ceilingdata = this;
	m_Interp_Ceiling = sector->SetInterpolation(sector_t::CeilingMove, true);
	m_Interp_Floor = sector->SetInterpolation(sector_t::FloorMove, true);
	D64_NoteThinker(Level, this);	// a macro may wait for it
}

void DDoom64Mover::OnDestroy()
{
	if (m_Interp_Ceiling != nullptr)
	{
		m_Interp_Ceiling->DelRef();
		m_Interp_Ceiling = nullptr;
	}
	if (m_Interp_Floor != nullptr)
	{
		m_Interp_Floor->DelRef();
		m_Interp_Floor = nullptr;
	}
	Super::OnDestroy();
}

void DDoom64Mover::Serialize(FSerializer &arc)
{
	Super::Serialize(arc);
	arc("interp_ceiling", m_Interp_Ceiling)
		("interp_floor", m_Interp_Floor);
}

// Returns how far the plane moved.
double DDoom64Mover::SetPlane(int pos, double height)
{
	secplane_t &plane = pos == sector_t::floor ? m_Sector->floorplane : m_Sector->ceilingplane;
	const double moved = height - plane.ZatPoint(m_Sector->centerspot);
	plane.setD(plane.PointToDist(m_Sector->centerspot, height));
	m_Sector->ChangePlaneTexZ(pos, moved);
	return moved;
}

bool DDoom64Mover::HasRoom(int pos, double moved, bool crush, bool goback)
{
	const int damage = crush ? D64_CRUSHDAMAGE : -1;
	// What a mod may have tied to the sector goes with it.
	bool room = P_Scroll3dMidtex(m_Sector, damage, moved, pos == sector_t::ceiling, false);
	if (!P_MoveLinkedSectors(m_Sector, damage, moved, pos == sector_t::ceiling, false)) room = false;
	if (P_ChangeSector(m_Sector, damage, moved, pos, goback)) room = false;
	if (pos == sector_t::floor) m_Sector->AdjustFloorClip();
	return room;
}

bool DDoom64Mover::PutFloor(double height, bool crush, bool goback)
{
	return HasRoom(sector_t::floor, SetPlane(sector_t::floor, height), crush, goback);
}

bool DDoom64Mover::PutCeiling(double height, bool crush, bool goback)
{
	return HasRoom(sector_t::ceiling, SetPlane(sector_t::ceiling, height), crush, goback);
}

bool DDoom64Mover::PutPlanes(double floor, double ceiling, bool goback)
{
	const double floormoved = SetPlane(sector_t::floor, floor);
	const double ceilingmoved = SetPlane(sector_t::ceiling, ceiling);
	const bool room = HasRoom(sector_t::floor, floormoved, false, goback);
	return HasRoom(sector_t::ceiling, ceilingmoved, false, goback) && room;
}

//==========================================================================
//
// DDoom64Mover :: MoveFloorTo, MoveCeilingTo
//
// The rule of the Kex engine (14015cad0, the same as T_MovePlane of
// DOOM64-RE). sector_t::MoveFloor and MoveCeiling differ:
//
// - a ceiling on its way up is never held by what is under it: only its last
//   step is taken back. UZDoom takes back every step, which kept a crusher
//   down for ever on what it had crushed (MAP02, macro 22);
// - a crushing ceiling goes down through what is in its way, except for the
//   last step: the ceiling goes back up by one, and the thing is looked at,
//   and maybe hurt, a second time in this tic;
// - a floor held by something always goes back to where it was, and it has not
//   arrived, even with its last step;
// - a floor may go above the ceiling of its sector, and a ceiling below the
//   floor (macros of MAP06 and MAP23).
//
//==========================================================================

EMoveResult DDoom64Mover::MoveFloorTo(double speed, double height, bool crush, int direction)
{
	const double old = m_Sector->CenterFloor();
	const double next = old + speed * direction;
	const bool last = direction < 0 ? next <= height : next >= height;

	if (PutFloor(last ? height : next, crush)) return last ? EMoveResult::pastdest : EMoveResult::ok;
	PutFloor(old, crush, true);
	return EMoveResult::crushed;
}

EMoveResult DDoom64Mover::MoveCeilingTo(double speed, double height, bool crush, int direction)
{
	const double old = m_Sector->CenterCeiling();
	const double next = old + speed * direction;
	const bool last = direction < 0 ? next <= height : next >= height;

	if (PutCeiling(last ? height : next, crush)) return last ? EMoveResult::pastdest : EMoveResult::ok;
	if (!last)
	{
		if (direction > 0) return EMoveResult::ok;
		if (crush) return EMoveResult::crushed;
	}
	PutCeiling(old, crush, true);
	return last ? EMoveResult::pastdest : EMoveResult::crushed;
}

void DDoom64Mover::PlayMoverSound(const char *sound) const
{
	S_Sound(m_Sector, CHAN_FLOOR, 0, S_FindSound(sound), 1, ATTN_NORM);
}

//==========================================================================
//
// DDoom64Floor
//
//==========================================================================

IMPLEMENT_CLASS(DDoom64Floor, false, false)

void DDoom64Floor::Construct(sector_t *sector, EFloorType type, double speed, double destheight, int direction, bool crush)
{
	Super::Construct(sector);
	m_Type = type;
	m_Speed = speed;
	m_DestHeight = destheight;
	m_Direction = direction;
	m_Crush = crush;
	m_Texture = sector->GetTexture(sector_t::floor);
	m_NewSpecial = 0;
}

void DDoom64Floor::Serialize(FSerializer &arc)
{
	Super::Serialize(arc);
	arc.Enum("type", m_Type)
		("speed", m_Speed)
		("destheight", m_DestHeight)
		("direction", m_Direction)
		("crush", m_Crush)
		("texture", m_Texture)
		("newspecial", m_NewSpecial);
}

void DDoom64Floor::Tick()
{
	const EMoveResult res = MoveFloorTo(m_Speed, m_DestHeight, m_Crush, m_Direction);

	if (m_Speed < D64_FLOORSILENT && !(Level->maptime & 3))
	{
		PlayMoverSound(D64_SND_MOVE);
	}

	if (res == EMoveResult::pastdest)
	{
		if (m_Direction == -1 && m_Type == floorLowerAndChange)
		{
			D64_SetSectorSpecial(m_Sector, m_NewSpecial);
			m_Sector->SetTexture(sector_t::floor, m_Texture);
		}
		Destroy();
	}
}

//==========================================================================
//
// D64_DoFloor
//
//==========================================================================

bool D64_DoFloor(FLevelLocals *Level, line_t *line, int tag, DDoom64Floor::EFloorType type, double speed)
{
	bool done = false;
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = &Level->sectors[secnum];
		if (D64_SectorBusy(sec)) continue;
		done = true;

		const double floor = sec->CenterFloor();
		double dest = floor;
		int direction = 1;
		bool crush = false;
		FTextureID texture = sec->GetTexture(sector_t::floor);
		int newspecial = 0;

		switch (type)
		{
		case DDoom64Floor::floorLowerToHighest:
			direction = -1;
			dest = D64_HighestFloorSurrounding(sec);
			break;

		case DDoom64Floor::floorLowerToLowest:
			direction = -1;
			dest = D64_LowestFloorSurrounding(sec);
			break;

		case DDoom64Floor::floorTurboLower:
			direction = -1;
			dest = D64_HighestFloorSurrounding(sec);
			if (dest != floor) dest += 8;
			break;

		case DDoom64Floor::floorRaiseAndCrush:
			crush = true;
			[[fallthrough]];
		case DDoom64Floor::floorRaiseToLowestCeiling:
			dest = std::min(D64_LowestCeilingSurrounding(sec), sec->CenterCeiling());
			if (crush) dest -= 8;
			break;

		case DDoom64Floor::floorRaiseToNearest:
			dest = D64_NextHighestFloor(sec);
			break;

		case DDoom64Floor::floorRaise24AndChange:
			if (line != nullptr && line->frontsector != nullptr)
			{
				sec->SetTexture(sector_t::floor, line->frontsector->GetTexture(sector_t::floor));
				D64_SetSectorSpecial(sec, D64_GetSectorSpecial(line->frontsector));
			}
			[[fallthrough]];
		case DDoom64Floor::floorRaise24:
			dest = floor + 24;
			break;

		case DDoom64Floor::floorLowerAndChange:
			// Texture and special of the first neighbour whose floor is at the destination
			// (Kex engine); without one, the special is cleared at the end.
			direction = -1;
			dest = D64_LowestFloorSurrounding(sec);
			for (auto check : sec->Lines)
			{
				if (!(check->flags & ML_TWOSIDED) || check->backsector == nullptr) continue;
				sector_t *other = check->frontsector == sec ? check->backsector : check->frontsector;
				if (other->CenterFloor() == dest)
				{
					texture = other->GetTexture(sector_t::floor);
					newspecial = D64_GetSectorSpecial(other);
					break;
				}
			}
			break;

		case DDoom64Floor::floorRaiseToTexture:
			// The Kex engine starts this one without a speed, a direction or a goal:
			// the sector stays busy and does not move (no map uses it).
			direction = 0;
			speed = 0;
			break;

		case DDoom64Floor::floorCustom:
			direction = D64_MacroInteger() > 0 ? 1 : -1;
			dest = floor + D64_MacroInteger();
			break;

		case DDoom64Floor::floorCustomToHeight:
			// The Kex engine compares the macro integer with the whole units of the floor.
			direction = D64_MacroInteger() > (int)floor ? 1 : -1;
			dest = D64_MacroInteger();
			break;

		default:
			break;
		}

		auto mover = Level->CreateThinker<DDoom64Floor>(sec, type, speed, dest, direction, crush);
		if (type == DDoom64Floor::floorLowerAndChange) mover->SetChange(texture, newspecial);
	}
	return done;
}

//==========================================================================
//
// D64_BuildStairs
//
// Each tagged sector rises by one step; the stairs go on through the back
// sector of its two-sided lines whose front sector it is, as long as the
// floor texture is the same (a busy sector is skipped but still counted).
//
//==========================================================================

bool D64_BuildStairs(FLevelLocals *Level, int tag, double stepsize, double speed)
{
	bool done = false;
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = &Level->sectors[secnum];
		if (D64_SectorBusy(sec)) continue;
		done = true;

		double height = sec->CenterFloor() + stepsize;
		const FTextureID texture = sec->GetTexture(sector_t::floor);
		Level->CreateThinker<DDoom64Floor>(sec, DDoom64Floor::floorStairs, speed, height, 1, false);

		bool found;
		do
		{
			found = false;
			for (auto check : sec->Lines)
			{
				if (!(check->flags & ML_TWOSIDED) || check->frontsector != sec || check->backsector == nullptr) continue;
				sector_t *next = check->backsector;
				if (next->GetTexture(sector_t::floor) != texture) continue;
				height += stepsize;
				if (D64_SectorBusy(next)) continue;
				sec = next;
				Level->CreateThinker<DDoom64Floor>(sec, DDoom64Floor::floorStairs, speed, height, 1, false);
				found = true;
				break;
			}
		} while (found);
	}
	return done;
}

//==========================================================================
//
// DDoom64Ceiling
//
//==========================================================================

IMPLEMENT_CLASS(DDoom64Ceiling, false, false)

void DDoom64Ceiling::Construct(sector_t *sector, ECeilingType type, int tag, double speed, double bottom, double top, int direction, bool crush, bool silent)
{
	Super::Construct(sector);
	m_Type = type;
	m_Tag = tag;
	m_Speed = speed;
	m_BottomHeight = bottom;
	m_TopHeight = top;
	m_Direction = direction;
	m_OldDirection = direction;
	m_Crush = crush;
	m_Silent = silent;
}

void DDoom64Ceiling::Serialize(FSerializer &arc)
{
	Super::Serialize(arc);
	arc.Enum("type", m_Type)
		("tag", m_Tag)
		("speed", m_Speed)
		("bottomheight", m_BottomHeight)
		("topheight", m_TopHeight)
		("direction", m_Direction)
		("olddirection", m_OldDirection)
		("crush", m_Crush)
		("silent", m_Silent);
}

void DDoom64Ceiling::Tick()
{
	if (m_Direction == 0) return;	// in stasis

	const EMoveResult res = m_Direction == 1 ?
		MoveCeilingTo(m_Speed, m_TopHeight, false, 1) :
		MoveCeilingTo(m_Speed, m_BottomHeight, m_Crush, -1);

	if (!m_Silent && !(Level->maptime & 7))
	{
		S_Sound(m_Sector, CHAN_CEILING, 0, S_FindSound(D64_SND_MOVE), 1, ATTN_NORM);
	}

	if (m_Direction == 1)
	{
		if (res != EMoveResult::pastdest) return;
		switch (m_Type)
		{
		case ceilCrushAndRaise:
		case ceilFastCrushAndRaise:
		case ceilSilentCrushAndRaise:
			m_Direction = -1;
			break;
		default:
			Destroy();
			break;
		}
	}
	else if (res == EMoveResult::pastdest)
	{
		switch (m_Type)
		{
		case ceilCrushAndRaise:
		case ceilSilentCrushAndRaise:
			m_Speed = D64_CEILSPEED;	// the silent crusher is faster only the first time down
			[[fallthrough]];
		case ceilFastCrushAndRaise:
		case ceilCrushAndRaiseOnce:		// then stops at the top
			m_Direction = 1;
			break;
		default:
			Destroy();
			break;
		}
	}
	else if (res == EMoveResult::crushed && (m_Type == ceilCrushAndRaise || m_Type == ceilLowerAndCrush))
	{
		m_Speed = D64_CEILSPEED / 8;	// slow down on what is in the way
	}
}

//==========================================================================
//
// D64_DoCeiling
//
//==========================================================================

bool D64_DoCeiling(FLevelLocals *Level, int tag, DDoom64Ceiling::ECeilingType type, double speed)
{
	// Crushers stopped with special 57 start again.
	if (type == DDoom64Ceiling::ceilCrushAndRaise || type == DDoom64Ceiling::ceilFastCrushAndRaise ||
		type == DDoom64Ceiling::ceilSilentCrushAndRaise)
	{
		auto iterator = Level->GetThinkerIterator<DDoom64Ceiling>();
		DDoom64Ceiling *ceiling;
		while ((ceiling = iterator.Next()) != nullptr)
		{
			if (ceiling->GetTag() == tag && !ceiling->IsMoving()) ceiling->Resume();
		}
	}

	bool done = false;
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = &Level->sectors[secnum];
		if (D64_SectorBusy(sec)) continue;
		done = true;

		const double floor = sec->CenterFloor();
		const double ceiling = sec->CenterCeiling();
		double top = ceiling;
		double bottom = floor + 8;
		int direction = -1;
		bool crush = true;
		bool silent = speed >= D64_CEILSILENT;
		const int value = D64_MacroInteger();
		switch (type)
		{
		case DDoom64Ceiling::ceilSilentCrushAndRaise:
			silent = true;
			break;
		case DDoom64Ceiling::ceilCustom:
			crush = false;
			if (value < 0)
			{
				bottom = ceiling + value;
			}
			else
			{
				top = ceiling + value;
				direction = 1;
			}
			break;
		case DDoom64Ceiling::ceilCustomToHeight:
			crush = false;
			if (ceiling <= value)
			{
				top = value;
				direction = 1;
			}
			else
			{
				bottom = value;
			}
			break;
		case DDoom64Ceiling::ceilLowerAndCrush:
			crush = false;		// only slows down, like DOOM 64
			break;
		case DDoom64Ceiling::ceilLowerToFloor:
			crush = false;
			bottom = floor;
			break;
		default:
			break;
		}
		Level->CreateThinker<DDoom64Ceiling>(sec, type, tag, speed, bottom, top, direction, crush, silent);
	}
	return done;
}

//==========================================================================
//
// D64_CeilingCrushStop (special 57)
//
//==========================================================================

bool D64_CeilingCrushStop(FLevelLocals *Level, int tag)
{
	bool done = false;
	auto iterator = Level->GetThinkerIterator<DDoom64Ceiling>();
	DDoom64Ceiling *ceiling;
	while ((ceiling = iterator.Next()) != nullptr)
	{
		if (ceiling->GetTag() == tag && ceiling->IsMoving())
		{
			ceiling->Stop();
			done = true;
		}
	}
	return done;
}

//==========================================================================
//
// DDoom64Plat
//
//==========================================================================

IMPLEMENT_CLASS(DDoom64Plat, false, false)

void DDoom64Plat::Construct(sector_t *sector, EPlatType type, int tag, double speed, double low, double high, int wait, EPlatState status)
{
	Super::Construct(sector);
	m_Type = type;
	m_Tag = tag;
	m_Speed = speed;
	m_Low = low;
	m_High = high;
	m_Wait = wait;
	m_Count = 0;
	m_Status = status;
	m_OldStatus = status;
}

void DDoom64Plat::Serialize(FSerializer &arc)
{
	Super::Serialize(arc);
	arc.Enum("type", m_Type)
		("tag", m_Tag)
		("speed", m_Speed)
		("low", m_Low)
		("high", m_High)
		("wait", m_Wait)
		("count", m_Count)
		.Enum("status", m_Status)
		.Enum("oldstatus", m_OldStatus);
}

void DDoom64Plat::Tick()
{
	switch (m_Status)
	{
	case up:
	{
		const EMoveResult res = MoveFloorTo(m_Speed, m_High, false, 1);
		if ((m_Type == platRaiseAndChange || m_Type == platRaiseToNearestAndChange) && !(Level->maptime & 7))
		{
			PlayMoverSound(D64_SND_MOVE);
		}

		if (res == EMoveResult::crushed)	// blocked: go back down
		{
			m_Count = m_Wait;
			m_Status = down;
			PlayMoverSound(D64_SND_PLATSTART);
		}
		else if (res == EMoveResult::pastdest)
		{
			m_Count = m_Wait;
			m_Status = waiting;
			PlayMoverSound(D64_SND_PLATSTOP);
			switch (m_Type)
			{
			case platRaiseAndChange:
			case platRaiseToNearestAndChange:
			case platDownWaitUpStay:
			case platBlazeDWUS:
			case platCustomDownUp:
			case platCustomDownUpFast:
				Destroy();
				break;
			default:
				break;
			}
		}
		break;
	}

	case down:
		if (MoveFloorTo(m_Speed, m_Low, false, -1) == EMoveResult::pastdest)
		{
			m_Count = m_Wait;
			m_Status = waiting;
			PlayMoverSound(D64_SND_PLATSTOP);
			if (m_Type == platUpWaitDownStay || m_Type == platBlazeUWDS ||
				m_Type == platCustomUpDown || m_Type == platCustomUpDownFast)
			{
				Destroy();
			}
		}
		break;

	case waiting:
		if (--m_Count == 0)
		{
			m_Status = m_Sector->CenterFloor() == m_Low ? up : down;
			PlayMoverSound(D64_SND_PLATSTART);
		}
		break;

	default:	// in stasis
		break;
	}
}

//==========================================================================
//
// D64_DoPlat
//
//==========================================================================

bool D64_DoPlat(FLevelLocals *Level, line_t *line, int tag, DDoom64Plat::EPlatType type, int amount)
{
	// Perpetual platforms stopped with special 54 start again.
	if (type == DDoom64Plat::platPerpetualRaise)
	{
		auto iterator = Level->GetThinkerIterator<DDoom64Plat>();
		DDoom64Plat *plat;
		while ((plat = iterator.Next()) != nullptr)
		{
			if (plat->GetTag() == tag && plat->IsStopped()) plat->Resume();
		}
	}

	bool done = false;
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = &Level->sectors[secnum];
		if (D64_SectorBusy(sec)) continue;
		done = true;

		const double floor = sec->CenterFloor();
		double speed = 0, low = floor, high = floor;
		int wait = D64_PLATWAIT;
		DDoom64Plat::EPlatState status = DDoom64Plat::up;
		const char *sound = D64_SND_PLATSTART;

		switch (type)
		{
		case DDoom64Plat::platRaiseToNearestAndChange:
			speed = 1;
			if (line != nullptr && line->frontsector != nullptr) sec->SetTexture(sector_t::floor, line->frontsector->GetTexture(sector_t::floor));
			high = D64_NextHighestFloor(sec);
			wait = 0;
			D64_SetSectorSpecial(sec, 0);	// no more light special
			sound = D64_SND_MOVE;
			break;

		case DDoom64Plat::platRaiseAndChange:
			speed = 1;
			if (line != nullptr && line->frontsector != nullptr) sec->SetTexture(sector_t::floor, line->frontsector->GetTexture(sector_t::floor));
			high = floor + amount;
			wait = 0;
			sound = D64_SND_MOVE;
			break;

		case DDoom64Plat::platDownWaitUpStay:
		case DDoom64Plat::platBlazeDWUS:
			speed = type == DDoom64Plat::platBlazeDWUS ? 16 : 8;
			low = std::min(D64_LowestFloorSurrounding(sec), floor);
			status = DDoom64Plat::down;
			break;

		case DDoom64Plat::platUpWaitDownStay:
		case DDoom64Plat::platBlazeUWDS:
			speed = type == DDoom64Plat::platBlazeUWDS ? 16 : 8;
			high = D64_HighestFloorSurrounding(sec);
			break;

		case DDoom64Plat::platCustomDownUp:
		case DDoom64Plat::platCustomDownUpFast:
			// The Kex engine (not DOOM64-RE) keeps the bottom under the floor.
			speed = type == DDoom64Plat::platCustomDownUpFast ? 16 : 8;
			low = std::min(floor - D64_MacroInteger(), floor);
			status = DDoom64Plat::down;
			break;

		case DDoom64Plat::platCustomUpDown:
		case DDoom64Plat::platCustomUpDownFast:
			// ... and the top over the floor.
			speed = type == DDoom64Plat::platCustomUpDownFast ? 16 : 8;
			high = std::max(floor + D64_MacroInteger(), floor);
			break;

		case DDoom64Plat::platPerpetualRaise:
			speed = 2;
			low = std::min(D64_LowestFloorSurrounding(sec), floor);
			high = std::max(D64_HighestFloorSurrounding(sec), floor);
			status = (D64_Random() & 1) ? DDoom64Plat::up : DDoom64Plat::down;
			break;
		}

		S_Sound(sec, CHAN_FLOOR, 0, S_FindSound(sound), 1, ATTN_NORM);
		Level->CreateThinker<DDoom64Plat>(sec, type, tag, speed, low, high, wait, status);
	}
	return done;
}

//==========================================================================
//
// D64_StopPlat (special 54)
//
//==========================================================================

bool D64_StopPlat(FLevelLocals *Level, int tag)
{
	bool done = false;
	auto iterator = Level->GetThinkerIterator<DDoom64Plat>();
	DDoom64Plat *plat;
	while ((plat = iterator.Next()) != nullptr)
	{
		if (plat->GetTag() == tag && !plat->IsStopped())
		{
			plat->Stop();
			done = true;
		}
	}
	return done;
}

//==========================================================================
//
// DDoom64Split (Kex engine 14015d960, as DOOM64-RE T_MoveSplitPlane)
//
// Floor and ceiling move by 2 units per tic towards their goals, without a
// sound. Both move, then the things are looked at: when one is in the way,
// both planes go back to where they were (nothing is crushed). The thinker
// ends once both are there.
//
//==========================================================================

IMPLEMENT_CLASS(DDoom64Split, false, false)

void DDoom64Split::Construct(sector_t *sector, double ceilingdest, int ceilingdir, double floordest, int floordir)
{
	Super::Construct(sector);
	m_CeilingDest = ceilingdest;
	m_CeilingDir = ceilingdir;
	m_FloorDest = floordest;
	m_FloorDir = floordir;
}

void DDoom64Split::Serialize(FSerializer &arc)
{
	Super::Serialize(arc);
	arc("ceilingdest", m_CeilingDest)
		("ceilingdir", m_CeilingDir)
		("floordest", m_FloorDest)
		("floordir", m_FloorDir);
}

void DDoom64Split::Tick()
{
	const double oldceiling = m_Sector->CenterCeiling();
	const double oldfloor = m_Sector->CenterFloor();
	double ceiling = oldceiling + D64_SPLITSPEED * m_CeilingDir;
	double floor = oldfloor + D64_SPLITSPEED * m_FloorDir;
	const bool ceilingthere = m_CeilingDir < 0 ? ceiling <= m_CeilingDest : ceiling >= m_CeilingDest;
	const bool floorthere = m_FloorDir < 0 ? floor <= m_FloorDest : floor >= m_FloorDest;
	if (ceilingthere) ceiling = m_CeilingDest;
	if (floorthere) floor = m_FloorDest;

	if (!PutPlanes(floor, ceiling))
	{
		PutPlanes(oldfloor, oldceiling, true);
	}
	else if (ceilingthere && floorthere)
	{
		Destroy();
	}
}

//==========================================================================
//
// D64_SplitSector (specials 214 and 241; Kex engine 14015da70)
//
// The ceiling goes to its height + the macro integer; the floor to its
// height + the macro integer for 214, - the macro integer for 241. A
// macro integer of 0 or more moves the ceiling up.
//
//==========================================================================

bool D64_SplitSector(FLevelLocals *Level, int tag, bool together)
{
	bool done = false;
	const int value = D64_MacroInteger();
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = &Level->sectors[secnum];
		if (D64_SectorBusy(sec)) continue;
		done = true;

		const int ceilingdir = value >= 0 ? 1 : -1;
		const int floordir = together ? ceilingdir : -ceilingdir;
		const double floordest = sec->CenterFloor() + (together ? value : -value);
		Level->CreateThinker<DDoom64Split>(sec, sec->CenterCeiling() + value, ceilingdir, floordest, floordir);
	}
	return done;
}
