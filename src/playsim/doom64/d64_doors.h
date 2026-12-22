/*
** d64_doors.h
**
** [UZDoom-64] DOOM 64 doors.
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

#pragma once

#include "d64_movers.h"

class AActor;
struct FLevelLocals;
struct line_t;

//==========================================================================
//
// A DOOM 64 door moves the ceiling of its sector and, for manual doors, the
// floor too: the bottom half of a "split" door goes down while the top half
// goes up. It closes at the height the floor had when it opened. Behaviour
// of the Kex engine, which follows DOOM64-RE (docs/doom64/kex/kex-notes.md,
// "Specials de base").
//
//==========================================================================

class DDoom64Door : public DDoom64Mover
{
	DECLARE_CLASS(DDoom64Door, DDoom64Mover)
public:
	enum EDoorType
	{
		doorNormal,				// open, wait, close
		doorClose30ThenOpen,	// close, wait 30 seconds, open
		doorClose,
		doorOpen,
		doorBlazeRaise,			// fast: open, wait, close
		doorBlazeOpen,
		doorBlazeClose,
	};

	void Construct(sector_t *sector, EDoorType type, double speed, double topheight, double bottomheight, int direction);

	void Serialize(FSerializer &arc) override;
	void Tick() override;

	int GetDirection() const { return m_Direction; }
	void SetDirection(int direction) { m_Direction = direction; }

protected:
	void PlayDoorSound(const char *sound) const;

	EDoorType	m_Type;
	double		m_Speed;
	double		m_TopHeight;		// ceiling height when open
	double		m_BottomHeight;		// floor height when open
	double		m_ClosedHeight;		// floor and ceiling height when closed
	int			m_Direction;		// 1 = opening, 0 = waiting, -1 = closing
	int			m_TopWait;
	int			m_TopCountdown;
};

bool D64_DoDoor(FLevelLocals *Level, int tag, DDoom64Door::EDoorType type);
bool D64_ManualDoor(FLevelLocals *Level, line_t *line, AActor *activator, int number);
