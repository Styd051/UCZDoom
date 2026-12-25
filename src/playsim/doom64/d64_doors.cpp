/*
** d64_doors.cpp
**
** [UCZDoom] DOOM 64 doors.
**
** Behaviour of the Kex engine (door functions at 14015a1d0 and 140159e60,
** see docs/doom64/kex/kex-notes.md), which is the same as DOOM64-RE
** (p_doors.c, GPLv3). Written for UZDoom: no code is copied.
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
#include "s_sound.h"
#include "s_sndseq.h"
#include "serializer.h"
#include "serialize_obj.h"
#include "g_levellocals.h"
#include "r_data/r_interpolate.h"

#include "d64_doors.h"

static constexpr double D64_DOORSPEED = 2.;			// units per tic
static constexpr double D64_BLAZEDOORSPEED = 8.;
static constexpr int D64_DOORWAIT = 120;				// tics at the top
static constexpr double D64_DOORLIP = 4.;				// gap left above and below an open door

// Door sounds. The DOOM 64 sound definitions come in a later step; until
// then these names play nothing in DOOM 64.
static const char *const D64_SND_OPEN = "doors/dr1_open";
static const char *const D64_SND_CLOSE = "doors/dr1_clos";
static const char *const D64_SND_BLAZEOPEN = "doors/dr2_open";
static const char *const D64_SND_BLAZECLOSE = "doors/dr2_clos";

IMPLEMENT_CLASS(DDoom64Door, false, false)

//==========================================================================
//
//
//
//==========================================================================

void DDoom64Door::Construct(sector_t *sector, EDoorType type, double speed, double topheight, double bottomheight, int direction)
{
	Super::Construct(sector);
	m_Type = type;
	m_Speed = speed;
	m_TopHeight = topheight;
	m_BottomHeight = bottomheight;
	m_ClosedHeight = sector->CenterFloor();
	m_Direction = direction;
	m_TopWait = D64_DOORWAIT;
	m_TopCountdown = 0;
}

void DDoom64Door::Serialize(FSerializer &arc)
{
	Super::Serialize(arc);
	arc.Enum("type", m_Type)
		("speed", m_Speed)
		("topheight", m_TopHeight)
		("bottomheight", m_BottomHeight)
		("closedheight", m_ClosedHeight)
		("direction", m_Direction)
		("topwait", m_TopWait)
		("topcountdown", m_TopCountdown);
}

void DDoom64Door::PlayDoorSound(const char *sound) const
{
	S_Sound(m_Sector, CHAN_CEILING, 0, S_FindSound(sound), 1, ATTN_NORM);
}

//==========================================================================
//
// DDoom64Door :: Tick
//
// The ceiling moves first, then the floor. When closing, only the ceiling
// can make the door go back up: if the floor is blocked, it waits.
//
//==========================================================================

void DDoom64Door::Tick()
{
	sector_t *sec = m_Sector;

	switch (m_Direction)
	{
	case 0:		// waiting
		if (--m_TopCountdown == 0)
		{
			switch (m_Type)
			{
			case doorBlazeRaise:
				m_Direction = -1;
				PlayDoorSound(D64_SND_BLAZECLOSE);
				break;
			case doorNormal:
				m_Direction = -1;
				PlayDoorSound(D64_SND_CLOSE);
				break;
			case doorClose30ThenOpen:
				m_Direction = 1;
				PlayDoorSound(D64_SND_OPEN);
				break;
			default:
				break;
			}
		}
		break;

	case -1:	// closing
	{
		const EMoveResult ceiling = MoveCeilingTo(m_Speed, m_ClosedHeight, false, -1);
		const EMoveResult floor = sec->CenterFloor() == m_ClosedHeight ? EMoveResult::pastdest :
			MoveFloorTo(m_Speed, m_ClosedHeight, false, 1);

		if (ceiling == EMoveResult::pastdest && floor == EMoveResult::pastdest)
		{
			switch (m_Type)
			{
			case doorBlazeRaise:
			case doorBlazeClose:
				PlayDoorSound(D64_SND_BLAZECLOSE);
				Destroy();
				break;
			case doorNormal:
			case doorClose:
				Destroy();
				break;
			case doorClose30ThenOpen:
				m_Direction = 0;
				m_TopCountdown = 30 * TICRATE;
				break;
			default:
				break;
			}
		}
		else if (ceiling == EMoveResult::crushed)
		{
			switch (m_Type)
			{
			case doorBlazeClose:
			case doorClose:		// do not go back up
				break;
			default:
				m_Direction = 1;
				PlayDoorSound(D64_SND_OPEN);
				break;
			}
		}
		break;
	}

	case 1:		// opening
	{
		const EMoveResult ceiling = MoveCeilingTo(m_Speed, m_TopHeight, false, 1);
		const EMoveResult floor = sec->CenterFloor() == m_BottomHeight ? EMoveResult::pastdest :
			MoveFloorTo(m_Speed, m_BottomHeight, false, -1);

		if (ceiling == EMoveResult::pastdest && floor == EMoveResult::pastdest)
		{
			switch (m_Type)
			{
			case doorBlazeRaise:
			case doorNormal:
				m_Direction = 0;	// wait at the top
				m_TopCountdown = m_TopWait;
				break;
			case doorClose30ThenOpen:
			case doorBlazeOpen:
			case doorOpen:
				Destroy();
				break;
			default:
				break;
			}
		}
		break;
	}
	}
}

static void D64_StartDoorSound(sector_t *sec, const char *sound)
{
	S_Sound(sec, CHAN_CEILING, 0, S_FindSound(sound), 1, ATTN_NORM);
}

//==========================================================================
//
// D64_DoDoor
//
// Doors moved by a tag (specials 2, 3, 4, 16, 108, 109, 110). The floor
// does not move.
//
//==========================================================================

bool D64_DoDoor(FLevelLocals *Level, int tag, DDoom64Door::EDoorType type)
{
	bool done = false;
	int secnum;
	auto it = Level->GetSectorTagIterator(tag);
	while ((secnum = it.Next()) >= 0)
	{
		sector_t *sec = &Level->sectors[secnum];
		if (D64_SectorBusy(sec)) continue;
		done = true;

		const double ceiling = sec->CenterCeiling();
		double top = D64_LowestCeilingSurrounding(sec) - D64_DOORLIP;
		double speed = D64_DOORSPEED;
		int direction = 1;
		const char *sound = nullptr;

		switch (type)
		{
		case DDoom64Door::doorBlazeClose:
			direction = -1;
			speed = D64_BLAZEDOORSPEED;
			sound = D64_SND_BLAZECLOSE;
			break;
		case DDoom64Door::doorClose:
			direction = -1;
			sound = D64_SND_CLOSE;
			break;
		case DDoom64Door::doorClose30ThenOpen:
			top = ceiling;
			direction = -1;
			sound = D64_SND_CLOSE;
			break;
		case DDoom64Door::doorBlazeRaise:
		case DDoom64Door::doorBlazeOpen:
			speed = D64_BLAZEDOORSPEED;
			if (top != ceiling) sound = D64_SND_BLAZEOPEN;
			break;
		default:
			if (top != ceiling) sound = D64_SND_OPEN;
			break;
		}
		if (sound != nullptr) D64_StartDoorSound(sec, sound);
		Level->CreateThinker<DDoom64Door>(sec, type, speed, top, sec->CenterFloor(), direction);
	}
	return done;
}

//==========================================================================
//
// D64_ManualDoor
//
// Doors opened by using the line (specials 1, 31, 117, 118): the sector
// behind the line. The floor goes down to the lowest neighbouring floor,
// 4 units above it, when that one is lower ("split" door). Using a moving
// door of type 1 or 117 again makes it go back up, or close at once if a
// player uses it while it is open; monsters never close doors.
//
//==========================================================================

bool D64_ManualDoor(FLevelLocals *Level, line_t *line, AActor *activator, int number)
{
	if (line == nullptr || line->backsector == nullptr) return false;
	sector_t *sec = line->backsector;

	if (D64_SectorBusy(sec))
	{
		if ((number == 1 || number == 117) && sec->ceilingdata != nullptr && sec->ceilingdata->IsKindOf(RUNTIME_CLASS(DDoom64Door)))
		{
			auto door = static_cast<DDoom64Door *>(sec->ceilingdata.Get());
			if (door->GetDirection() == -1)
			{
				door->SetDirection(1);		// go back up
			}
			else if (activator != nullptr && activator->player != nullptr)
			{
				door->SetDirection(-1);		// start going down immediately
			}
		}
		return true;
	}

	const bool blaze = number == 117 || number == 118;
	D64_StartDoorSound(sec, blaze ? D64_SND_BLAZEOPEN : D64_SND_OPEN);

	DDoom64Door::EDoorType type;
	switch (number)
	{
	case 31:	type = DDoom64Door::doorOpen; break;
	case 117:	type = DDoom64Door::doorBlazeRaise; break;
	case 118:	type = DDoom64Door::doorBlazeOpen; break;
	default:	type = DDoom64Door::doorNormal; break;
	}
	if (number == 31 || number == 118)
	{
		line->special = 0;	// a door that stays open is used once
	}

	const double floor = sec->CenterFloor();
	const double top = D64_LowestCeilingSurrounding(sec) - D64_DOORLIP;
	double bottom = D64_LowestFloorSurrounding(sec);
	if (bottom != floor) bottom += D64_DOORLIP;

	Level->CreateThinker<DDoom64Door>(sec, type, blaze ? D64_BLAZEDOORSPEED : D64_DOORSPEED, top, bottom, 1);
	return true;
}
