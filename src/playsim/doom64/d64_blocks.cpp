/*
** d64_blocks.cpp
**
** [UCZDoom] The nodes and the blocks of a DOOM 64 map, as the Kex engine looks
** through them.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Written from the behaviour of the Kex engine (nodes 140188a50, path
** 140161a80, meetings 140161890 and 140161a20), checked with DOOM64-RE
** (p_maputl.c, p_slide.c, p_shoot.c) and with the traces of the original demos.
**
*/

#include <algorithm>

#include "p_maputl.h"

#include "d64_blocks.h"

using namespace D64Fixed;

namespace D64Blocks
{

int PointOnSide(int x, int y, int lx, int ly, int dx, int dy)
{
	if (dx == 0) return x <= lx ? dy > 0 : dy < 0;
	if (dy == 0) return y <= ly ? dx < 0 : dx > 0;
	return (Sub(x, lx) >> 16) * (dy >> 16) <= (Sub(y, ly) >> 16) * (dx >> 16);
}

int PointOnLineSide(int x, int y, const line_t *line)
{
	const int lx = line->v1->fixX(), ly = line->v1->fixY();
	return PointOnSide(x, y, lx, ly, line->v2->fixX() - lx, line->v2->fixY() - ly);
}

sector_t *PointInSector(const FLevelLocals *Level, int x, int y)
{
	const auto &nodes = Level->Doom64Nodes;
	unsigned num = nodes.Size() == 0 ? 0x8000 : nodes.Size() - 1;
	while (!(num & 0x8000))
	{
		const FDoom64Node &node = nodes[num];
		num = node.children[PointOnSide(x, y, node.x, node.y, node.dx, node.dy)];
	}
	return const_cast<sector_t *>(&Level->sectors[Level->Doom64SubsectorSectors[num & 0x7fff]]);
}

int BlockIndex(const FLevelLocals *Level, int bx, int by)
{
	const int columns = Level->Doom64BlockmapSize[0], rows = Level->Doom64BlockmapSize[1];
	return bx >= 0 && by >= 0 && bx < columns && by < rows ? by * columns + bx : -1;
}

FBlockBox::FBlockBox(const FLevelLocals *Level, int left, int right, int bottom, int top)
{
	Left = std::max(0, BlockX(Level, left));
	Right = std::min(Level->Doom64BlockmapSize[0] - 1, BlockX(Level, right));
	Bottom = std::max(0, BlockY(Level, bottom));
	Top = std::min(Level->Doom64BlockmapSize[1] - 1, BlockY(Level, top));
}

// Which part of the vector is before this other one, or -1 if they do not meet.
int FPath::Intercept(int x1, int y1, int x2, int y2) const
{
	const int normalx = DY >> 8, normaly = -DX >> 8;
	const int tox = Sub(x1, X) >> 8, toy = Sub(y1, Y) >> 8;
	const int side1 = Add(Mul(tox, normalx), Mul(toy, normaly));
	const int side2 = Add(Mul(Sub(x2, X) >> 8, normalx), Mul(Sub(y2, Y) >> 8, normaly));
	if ((side1 < 0) == (side2 < 0)) return -1;

	const int linex = Sub(x2, x1) >> 8, liney = Sub(y1, y2) >> 8;
	const int before = Add(Mul(tox, liney), Mul(toy, linex));
	const int after = Add(Mul(Sub(Add(X, DX), x1) >> 8, liney), Mul(Sub(Add(Y, DY), y1) >> 8, linex));
	return Div(before, Add(before, after));
}

void FPath::Meet(int fraction, line_t *line, AActor *thing)
{
	if (fraction >= 0 && Count < countof(Met)) Met[Count++] = { fraction, line, thing };
}

FPath::FPath(FLevelLocals *Level, int x, int y, int dx, int dy, bool things)
{
	const int orgx = Level->Doom64BlockmapOrigin[0] * UNIT, orgy = Level->Doom64BlockmapOrigin[1] * UNIT;
	const int endx = Sub(Add(x, dx), orgx), endy = Sub(Add(y, dy), orgy);

	// Not from the very edge of a block; the vector is shortened as much.
	constexpr int EDGE = (1 << BLOCKSHIFT) - 1;
	if ((Sub(x, orgx) & EDGE) == 0) x += UNIT, dx -= UNIT;
	if ((Sub(y, orgy) & EDGE) == 0) y += UNIT, dy -= UNIT;
	X = x, Y = y, DX = dx, DY = dy;

	const int startx = Sub(x, orgx), starty = Sub(y, orgy);
	int bx = startx >> BLOCKSHIFT, by = starty >> BLOCKSHIFT;
	const int lastx = endx >> BLOCKSHIFT, lasty = endy >> BLOCKSHIFT;
	const int inx = startx >> 7, iny = starty >> 7;		// in blocks, 16.16

	auto partial = [](int in, int step) { return step > 0 ? UNIT - (in & 0xffff) : step < 0 ? in & 0xffff : UNIT; };
	const int stepx = (lastx > bx) - (lastx < bx), stepy = (lasty > by) - (lasty < by);
	const int slopey = stepx != 0 ? Div(Sub(endy, starty), abs(Sub(endx, startx))) : 256 * UNIT;
	const int slopex = stepy != 0 ? Div(Sub(endx, startx), abs(Sub(endy, starty))) : 256 * UNIT;
	int crossy = Add(iny, Mul(partial(inx, stepx), slopey));
	int crossx = Add(inx, Mul(partial(iny, stepy), slopex));

	const int stamp = ++validcount;
	for (int i = 0; i < 64; i++)
	{
		const int block = BlockIndex(Level, bx, by);
		if (block >= 0)
		{
			// A thing is met by a diagonal of its square, and only in the block of its centre.
			for (AActor *mo = things ? Level->Doom64BlockThings[block] : nullptr; mo != nullptr; mo = mo->D64BlockNext)
			{
				if (!(mo->flags & MF_SHOOTABLE) || IsRemoved(mo)) continue;
				const int mx = Fix(mo->X()), my = Fix(mo->Y()), radius = Fix(mo->radius), rise = (DX ^ DY) >= 1 ? radius : -radius;
				Meet(Intercept(Sub(mx, radius), Add(my, rise), Add(mx, radius), Sub(my, rise)), nullptr, mo);
			}
			for (unsigned j = Level->Doom64BlockStarts[block]; j < Level->Doom64BlockStarts[block + 1]; j++)
			{
				line_t *line = &Level->lines[Level->Doom64BlockLines[j]];
				if (line->validcount == stamp) continue;
				line->validcount = stamp;
				Meet(Intercept(line->v1->fixX(), line->v1->fixY(), line->v2->fixX(), line->v2->fixY()), line, nullptr);
			}
		}
		if (bx == lastx && by == lasty) break;

		if (crossy >> 16 == by)
		{
			crossy = Add(crossy, slopey);
			bx += stepx;
		}
		else if (crossx >> 16 == bx)
		{
			crossx = Add(crossx, slopex);
			by += stepy;
		}
	}
}

const FPath::FMeeting *FPath::Next()
{
	FMeeting *nearest = nullptr;
	for (unsigned i = 0; i < Count; i++)
	{
		if (nearest == nullptr || Met[i].Fraction < nearest->Fraction) nearest = &Met[i];
	}
	if (nearest == nullptr || nearest->Fraction > UNIT) return nullptr;
	Last = *nearest;
	nearest->Fraction = INT_MAX;
	return &Last;
}

}
