/*
** d64_blocks.h
**
** [UCZDoom] The nodes and the blocks of a DOOM 64 map, and what a vector meets
** in them, as the Kex engine looks through them (whole numbers, d64_fixed.h).
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** A map without valid ones has no Doom64BlockThings: D64_KexMoves (d64_move.h)
** must be true.
**
*/

#pragma once

#include "actor.h"
#include "g_levellocals.h"
#include "d64_fixed.h"

namespace D64Blocks
{
	constexpr int BLOCKSHIFT = 23;		// blocks of 128 units

	inline int FloorOf(const sector_t *sec) { return D64Fixed::Fix(sec->CenterFloor()); }
	inline int CeilingOf(const sector_t *sec) { return D64Fixed::Fix(sec->CenterCeiling()); }

	// Behind this vector (1) or in front of it (0), in whole units.
	int PointOnSide(int x, int y, int lx, int ly, int dx, int dy);
	int PointOnLineSide(int x, int y, const line_t *line);

	// Sector under a point, by the nodes of the map.
	sector_t *PointInSector(const FLevelLocals *Level, int x, int y);

	inline int BlockX(const FLevelLocals *Level, int x) { return D64Fixed::Sub(x, Level->Doom64BlockmapOrigin[0] * D64Fixed::UNIT) >> BLOCKSHIFT; }
	inline int BlockY(const FLevelLocals *Level, int y) { return D64Fixed::Sub(y, Level->Doom64BlockmapOrigin[1] * D64Fixed::UNIT) >> BLOCKSHIFT; }

	// The place of a block in the lists, or -1 outside of the map.
	int BlockIndex(const FLevelLocals *Level, int bx, int by);

	// The blocks touched by a box.
	struct FBlockBox
	{
		int Left, Right, Bottom, Top;
		FBlockBox(const FLevelLocals *Level, int left, int right, int bottom, int top);
	};

	// Gone for the Kex engine, even if it is only removed at the end of the tic.
	inline bool IsRemoved(const AActor *thing)
	{
		return (thing->ObjectFlags & OF_EuthanizeMe) || (thing->flags9 & MF9_D64LATEREMOVE);
	}

	// The lines and the shootable things met by a vector, the nearest first; at most 128, as in the original.
	class FPath
	{
	public:
		struct FMeeting
		{
			int Fraction;		// of the vector
			line_t *Line;		// one of the two
			AActor *Thing;
		};

		int X, Y, DX, DY;		// the vector, a unit off the very edge of a block

		FPath(FLevelLocals *Level, int x, int y, int dx, int dy, bool things);
		const FMeeting *Next();	// nullptr after the last one

	private:
		int Intercept(int x1, int y1, int x2, int y2) const;
		void Meet(int fraction, line_t *line, AActor *thing);

		FMeeting Met[128];
		FMeeting Last;
		unsigned Count = 0;
	};
}
