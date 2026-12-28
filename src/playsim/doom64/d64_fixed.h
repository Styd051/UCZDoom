/*
** d64_fixed.h
**
** [UCZDoom] Whole numbers of the DOOM 64 Kex engine.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The Kex engine computes with whole numbers: 1/65536 of a unit (16.16), and
** angles of 2^32 for a turn. The actors keep them in floating point, which
** holds them exactly. In a namespace: the names are short, as the formulas are
** long.
**
*/

#pragma once

#include <climits>
#include <cstdint>
#include <cstdlib>

#include "m_fixed.h"

namespace D64Fixed
{
	constexpr int UNIT = 1 << 16;

	inline int Fix(double value) { return FloatToFixed(value); }
	inline double Real(int value) { return value / 65536.; }

	// With the overflows of 32 bits.
	inline int Add(int a, int b) { return int(unsigned(a) + unsigned(b)); }
	inline int Sub(int a, int b) { return int(unsigned(a) - unsigned(b)); }
	inline int Mul(int a, int b) { return int((int64_t(a) * b) >> 16); }

	inline int Div(int a, int b)
	{
		if (abs(a) >> 14 >= abs(b)) return (a ^ b) < 0 ? INT_MIN : INT_MAX;
		return int((int64_t(a) << 16) / b);
	}

	// The sines of the original, from sinetable.lmp of Doom64.kpf.
	int Sine(unsigned angle);
	int Cosine(unsigned angle);

	// The angle of this vector (Kex engine 1401887e0, DOOM's R_PointToAngle2).
	unsigned AngleOf(int dx, int dy);

	// Its approximate length: the larger side and half of the other one.
	inline int Length(int dx, int dy)
	{
		dx = abs(dx);
		dy = abs(dy);
		return dx + dy - ((dx < dy ? dx : dy) >> 1);
	}
}
