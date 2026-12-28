/*
** d64_fixed.cpp
**
** [UCZDoom] Sines and angles of the DOOM 64 Kex engine.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Written from the behaviour of the Kex engine (1401887e0). Its sines are data
** of the game, read from Doom64.kpf. Its table of angles is the one of DOOM,
** which was made by a formula in single precision: the same formula gives the
** same 2049 numbers here.
**
*/

#include <cmath>

#include "filesystem.h"
#include "m_swap.h"
#include "printf.h"

#include "d64_fixed.h"

namespace D64Fixed
{

// They are up to 27 / 65536 away from the real ones.
static const int *Sines()
{
	static constexpr int COUNT = 10240;		// 8192 for a turn, and a quarter more for the cosines
	static int table[COUNT];
	static int fromlump = -2;

	const int lump = fileSystem.CheckNumForFullName("sinetable.lmp");
	if (lump == fromlump) return table;
	fromlump = lump;

	if (lump >= 0 && fileSystem.FileLength(lump) >= ptrdiff_t(sizeof(table)))
	{
		auto data = fileSystem.ReadFile(lump);
		for (int i = 0; i < COUNT; i++) table[i] = LittleLong(((const int *)data.data())[i]);
	}
	else
	{
		Printf("No sinetable.lmp of Doom64.kpf: the moves will not be exactly those of the original\n");
		for (int i = 0; i < COUNT; i++) table[i] = int(sin((i + 0.5) * (M_PI / 4096)) * UNIT);
	}
	return table;
}

int Sine(unsigned angle) { return Sines()[angle >> 19]; }
int Cosine(unsigned angle) { return Sines()[(angle >> 19) + 2048]; }

// The angle, up to 45 degrees, of a vector whose sides are short and wide.
static unsigned SlopeAngle(int shorter, int wide)
{
	static constexpr int RANGE = 2048;
	static unsigned table[RANGE + 1];
	if (table[RANGE] == 0)
	{
		for (int i = 0; i <= RANGE; i++)
		{
			const float turns = float(atan(double(float(i) / RANGE)) / (3.141592657 * 2));
			const float angle = 4294967296.f * turns;
			table[i] = unsigned(angle);
		}
	}

	if (wide < 512) return table[RANGE];
	const unsigned slope = (unsigned(shorter) << 3) / (unsigned(wide) >> 8);
	return table[slope < RANGE ? slope : RANGE];
}

unsigned AngleOf(int dx, int dy)
{
	constexpr unsigned QUARTER = 0x40000000u, HALF = 0x80000000u;
	if (dx == 0 && dy == 0) return 0;

	const int x = abs(dx), y = abs(dy);
	if (dx >= 0)
	{
		if (dy >= 0) return x > y ? SlopeAngle(y, x) : QUARTER - 1 - SlopeAngle(x, y);
		return x > y ? 0u - SlopeAngle(y, x) : SlopeAngle(x, y) - QUARTER;
	}
	if (dy >= 0) return x > y ? HALF - 1 - SlopeAngle(y, x) : QUARTER + SlopeAngle(x, y);
	return x > y ? HALF + SlopeAngle(y, x) : 0u - QUARTER - 1 - SlopeAngle(x, y);
}

}
