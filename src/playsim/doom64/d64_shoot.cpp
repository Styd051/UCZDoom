/*
** d64_shoot.cpp
**
** [UCZDoom] Sight, aim, shots, noise and the use key of DOOM 64, as the Kex
** engine computes them.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Written from the behaviour of the Kex engine (sight 140179ed0, 140179dd0 and
** 140179b40, aim 140179540 and 140179370, shot 1401799d0 and 140179640, puff
** 140163800, blood 1401638b0, noise 140166720 and 1401661f0, use key 140160f30,
** fist 140166ba0, chainsaw 140166cb0), checked with DOOM64-RE (p_sight.c,
** p_shoot.c, p_map.c, p_pspr.c) and with the traces of the original demos.
**
** Whole numbers as in d64_move.cpp, the REJECT, the nodes and the blocks of the
** map (d64_blocks.cpp). With the setting d64_kexmoves off, or on a map without
** valid ones, the same rules follow the paths of UZDoom.
**
*/

#include <algorithm>

#include "actor.h"
#include "actorinlines.h"
#include "d_player.h"
#include "g_levellocals.h"
#include "info.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_maputl.h"
#include "p_spec.h"
#include "r_sky.h"
#include "s_sound.h"
#include "vm.h"

#include "d64_blocks.h"
#include "d64_fixed.h"
#include "d64_move.h"
#include "d64_random.h"
#include "d64_shoot.h"

using namespace D64Fixed;
using namespace D64Blocks;

//==========================================================================
//
// Sight
//
// The REJECT of the map first, then its nodes from the eyes (3/4 of the height)
// to the thing: each line on the way narrows what is seen of its height. The
// places are cut to whole units (DOOM64-RE rounds them to the middle of 2
// units). Neither the direction nor the light count.
//
//==========================================================================

static struct
{
	const FLevelLocals *Level;
	int X1, Y1, X2, Y2;		// the eyes and what is looked at
	int Eyes;				// their height
	int Top, Bottom;		// what is still seen of the thing, above the eyes
	int Stamp;
} Look;

static int Times(int a, int b) { return int(unsigned(a) * unsigned(b)); }

static bool LooksPast(const line_t *line)
{
	const int x = Look.X1 >> 16, y = Look.Y1 >> 16, endx = Look.X2 >> 16, endy = Look.Y2 >> 16, dx = endx - x, dy = endy - y;
	const int x1 = line->v1->fixX() >> 16, y1 = line->v1->fixY() >> 16, x2 = line->v2->fixX() >> 16, y2 = line->v2->fixY() >> 16;
	if ((Times(x1 - x, dy) < Times(y1 - y, dx)) == (Times(x2 - x, dy) < Times(y2 - y, dx))) return true;

	const int normalx = y1 - y2, normaly = x2 - x1;
	const int before = Add(Times(y1 - y, normaly), Times(x1 - x, normalx));
	const int after = Add(Times(endy - y1, normaly), Times(endx - x1, normalx));
	const int fraction = Div(before, Add(before, after));
	if (unsigned(fraction - 4) >= 0xfffd) return true;		// at one of the two ends

	if (line->backsector == nullptr) return false;
	const int frontfloor = FloorOf(line->frontsector), frontceiling = CeilingOf(line->frontsector);
	const int backfloor = FloorOf(line->backsector), backceiling = CeilingOf(line->backsector);
	if (frontfloor == backfloor && frontceiling == backceiling) return true;

	const int floor = std::max(frontfloor, backfloor), ceiling = std::min(frontceiling, backceiling);
	if (ceiling <= floor) return false;
	auto seen = [=](int height) { return Times(Times(height - Look.Eyes, 64) / (fraction >> 2), 256); };
	if (frontfloor != backfloor) Look.Bottom = std::max(Look.Bottom, seen(floor));
	if (frontceiling != backceiling) Look.Top = std::min(Look.Top, seen(ceiling));
	return Look.Bottom < Look.Top;
}

static bool LooksThrough(unsigned num)
{
	auto sideof = [](const FDoom64Node &node, int x, int y)
	{
		return Times(Sub(x, node.x) >> 16, node.dy >> 16) <= Times(Sub(y, node.y) >> 16, node.dx >> 16) ? 1 : 0;
	};
	while (!(num & 0x8000))
	{
		const FDoom64Node &node = Look.Level->Doom64Nodes[num];
		const int side = sideof(node, Look.X1, Look.Y1);
		if (!LooksThrough(node.children[side])) return false;
		if (sideof(node, Look.X2, Look.Y2) == side) return true;
		num = node.children[side ^ 1];
	}

	num &= 0x7fff;
	for (unsigned i = Look.Level->Doom64SubsectorStarts[num]; i < Look.Level->Doom64SubsectorStarts[num + 1]; i++)
	{
		line_t *line = const_cast<line_t *>(&Look.Level->lines[Look.Level->Doom64SubsectorLines[i]]);
		if (line->validcount == Look.Stamp) continue;
		line->validcount = Look.Stamp;
		if (!LooksPast(line)) return false;
	}
	return true;
}

bool D64_CheckSight(AActor *looker, AActor *target)
{
	FLevelLocals *Level = looker->Level;
	if (!D64_KexMoves(Level)) return P_CheckSight(looker, target, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY);

	Look.X1 = Fix(looker->X());
	Look.Y1 = Fix(looker->Y());
	Look.X2 = Fix(target->X());
	Look.Y2 = Fix(target->Y());
	if (!Level->CheckReject(PointInSector(Level, Look.X1, Look.Y1), PointInSector(Level, Look.X2, Look.Y2))) return false;

	const int height = Fix(looker->Height), z = Fix(target->Z());
	Look.Level = Level;
	Look.Eyes = Fix(looker->Z()) + height - (height >> 2);
	Look.Top = z + Fix(target->Height) - Look.Eyes;
	Look.Bottom = z - Look.Eyes;
	Look.Stamp = ++validcount;
	return LooksThrough(Level->Doom64Nodes.Size() == 0 ? 0x8000 : Level->Doom64Nodes.Size() - 1);
}

//==========================================================================
//
// Shots
//
// The shot starts 12 units above the middle of the shooter and keeps a
// vertical window: 1/65536 above and below the slope given. Without one, 0.75
// above and below for a monster; a player (the fist and the chainsaw) only
// strikes along its view, that is level without the free look (DOOM64-RE: as
// for a monster). Each
// two-sided line crossed narrows the window to its opening; the shot stops
// on the first line whose opening closes it, or on the first shootable thing
// inside it, hit in the middle of its visible part. A line with a "shoot"
// special is activated when the shot crosses it. On a line, the puff is
// placed 4 units before it, at the height of the middle of the first window;
// there is none on the sky, nor on a side with a BLANK texture. A thing
// bleeds 3 drops, or gets a puff if it does not bleed, 10 units before it.
//
//==========================================================================

// Range of the last aim or shot. The Kex engine shows the short puff of the fist when it is exactly 80 (the chainsaw reaches
// 1/65536 farther), also for a dart which comes after it.
static int LastRange;

static void D64_SpawnPuff(AActor *shooter, PClassActor *pufftype, DVector3 pos, double range)
{
	if (pufftype == nullptr) return;
	const int r1 = D64_Random();
	const int r2 = D64_Random();
	pos.Z += (r2 - r1) / 64.;
	AActor *puff = Spawn(shooter->Level, pufftype, pos, ALLOW_REPLACE);
	if (puff == nullptr) return;
	puff->target = shooter;
	puff->Vel.Z = 1;
	puff->tics = std::max(1, puff->tics - (D64_Random() & 1));
	if (range == 80 && puff->MeleeState != nullptr)
	{
		puff->SetState(puff->MeleeState);
	}
}

static void D64_SpawnBlood(AActor *bleeder, DVector3 pos, int damage)
{
	PClassActor *bloodtype = bleeder->GetBloodType();
	if (bloodtype == nullptr) return;
	for (int i = 0; i < 3; i++)
	{
		int r1 = D64_Random(), r2 = D64_Random();
		pos.Z += (r1 - r2) / 32.;
		r1 = D64_Random(); r2 = D64_Random();
		pos.X += (r1 - r2) / 16.;
		r1 = D64_Random(); r2 = D64_Random();
		pos.Y += (r1 - r2) / 16.;
		AActor *blood = Spawn(bleeder->Level, bloodtype, pos, ALLOW_REPLACE);
		if (blood == nullptr) continue;
		blood->Vel.Z = 2;
		blood->tics = std::max(1, blood->tics - (D64_Random() & 1));
		if (damage < 9)
		{
			blood->SetState(blood->SpawnState + 2);	// small drops (DOOM64-RE: also from 9 to 12)
		}
	}
}

DEFINE_ACTION_FUNCTION(AActor, D64SpawnPuff)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(pufftype, AActor);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(z);
	D64_SpawnPuff(self, pufftype, DVector3(x, y, z), D64_KexMoves(self->Level) ? Real(LastRange) : 0);
	return 0;
}

DEFINE_ACTION_FUNCTION(AActor, D64SpawnBlood)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(z);
	PARAM_INT(damage);
	D64_SpawnBlood(self, DVector3(x, y, z), damage);
	return 0;
}

static bool D64_BlankSide(FLevelLocals *Level, const line_t *line)
{
	const side_t *side = line->sidedef[0];
	if (side == nullptr) return false;
	const unsigned index = side->Index();
	return index < Level->Doom64BlankSides.Size() && Level->Doom64BlankSides[index] != 0;
}

// The vertical window of an aim or of a shot, in whole numbers.
struct FWindow
{
	int Start;				// height
	int Range;
	int Top = 0xc000, Bottom = -0xc000;		// slopes

	FWindow(int start, int range) : Start(start), Range(range) { LastRange = range; }

	int SlopeTo(int height, int fraction) const { return Div(Sub(height, Start), Mul(Range, fraction)); }

	// The opening of a two-sided line; false if nothing goes through.
	bool Narrow(const line_t *line, int fraction)
	{
		const int frontfloor = FloorOf(line->frontsector), frontceiling = CeilingOf(line->frontsector);
		const int backfloor = FloorOf(line->backsector), backceiling = CeilingOf(line->backsector);
		if (frontfloor != backfloor) Bottom = std::max(Bottom, SlopeTo(std::max(frontfloor, backfloor), fraction));
		if (frontceiling != backceiling) Top = std::min(Top, SlopeTo(std::min(frontceiling, backceiling), fraction));
		return Bottom < Top;
	}

	// The slope to the middle of what is seen of a thing; false if it is above or below.
	bool Meets(const AActor *thing, int fraction, int &slope) const
	{
		const int z = Fix(thing->Z()), top = SlopeTo(Add(z, Fix(thing->Height)), fraction), bottom = SlopeTo(z, fraction);
		if (top < Bottom || bottom > Top) return false;
		slope = (std::min(top, Top) + std::max(bottom, Bottom)) >> 1;
		return true;
	}
};

static FPath ShotPath(const AActor *shooter, unsigned angle, int range)
{
	return FPath(shooter->Level, Fix(shooter->X()), Fix(shooter->Y()), Times(Cosine(angle), range >> 16), Times(Sine(angle), range >> 16), true);
}

static AActor *ExactShot(AActor *shooter, DAngle angle, int range, int damage, PClassActor *pufftype, double slope, DVector3 *laserend)
{
	FLevelLocals *Level = shooter->Level;
	FWindow window(Fix(shooter->Z()) + (Fix(shooter->Height) >> 1) + 12 * UNIT, range);
	if (slope != D64_NOSLOPE || shooter->player != nullptr)
	{
		const int only = slope != D64_NOSLOPE ? Fix(slope) : Sine((-shooter->Angles.Pitch).BAMs());
		window.Top = only + 1;
		window.Bottom = only - 1;
	}
	const int middle = (window.Top + window.Bottom) / 2;

	FPath path = ShotPath(shooter, angle.BAMs(), range);
	auto place = [&](int fraction, int aim)
	{
		return DVector3(Real(Add(path.X, Mul(path.DX, fraction))), Real(Add(path.Y, Mul(path.DY, fraction))),
			Real(Add(window.Start, Mul(Mul(fraction, range), aim))));
	};
	while (const FPath::FMeeting *met = path.Next())
	{
		AActor *thing = met->Thing;
		if (thing != nullptr)
		{
			int aim;
			if (thing == shooter || !(thing->flags & MF_SHOOTABLE) || !window.Meets(thing, met->Fraction, aim)) continue;

			const DVector3 pos = place(met->Fraction - Div(10 * UNIT, range), aim);
			if (laserend != nullptr) *laserend = pos;
			else if (thing->flags & MF_NOBLOOD) D64_SpawnPuff(shooter, pufftype, pos, Real(range));
			else D64_SpawnBlood(thing, pos, damage);
			if (damage != 0) P_DamageMobj(thing, shooter, shooter, damage, NAME_Hitscan);
			return thing;
		}

		line_t *line = met->Line;
		if (line->special != 0 && (line->activation & SPAC_Impact))
		{
			P_ActivateLine(line, shooter, PointOnLineSide(Fix(shooter->X()), Fix(shooter->Y()), line), SPAC_Impact);
		}
		if (line->backsector != nullptr && window.Narrow(line, met->Fraction)) continue;

		const DVector3 pos = place(met->Fraction - Div(4 * UNIT, range), middle);
		if (laserend == nullptr && D64_BlankSide(Level, line)) return nullptr;
		if (line->frontsector->GetTexture(sector_t::ceiling) == skyflatnum)
		{
			if (CeilingOf(line->frontsector) < Fix(pos.Z)) return nullptr;
			if (line->backsector != nullptr && line->backsector->GetTexture(sector_t::ceiling) == skyflatnum)
			{
				if (laserend != nullptr) *laserend = pos;
				return nullptr;
			}
		}
		if (laserend != nullptr) *laserend = pos;
		else D64_SpawnPuff(shooter, pufftype, pos, Real(range));
		return nullptr;
	}
	return nullptr;
}

static double ExactAim(AActor *shooter, DAngle angle, int range, AActor **linetarget, double zheight, double *blockfrac)
{
	FWindow window(Fix(shooter->Z()) + (zheight != 0 ? Fix(zheight) : (Fix(shooter->Height) >> 1) + 12 * UNIT), range);
	FPath path = ShotPath(shooter, angle.BAMs(), range);
	while (const FPath::FMeeting *met = path.Next())
	{
		AActor *thing = met->Thing;
		if (thing != nullptr)
		{
			int slope;
			if (thing == shooter || !window.Meets(thing, met->Fraction, slope)) continue;
			if (linetarget != nullptr) *linetarget = thing;
			return Real(slope);
		}

		const line_t *line = met->Line;
		if ((line->flags & ML_TWOSIDED) && line->backsector != nullptr)
		{
			const int ceiling = std::min(CeilingOf(line->frontsector), CeilingOf(line->backsector));
			const int floor = std::max(FloorOf(line->frontsector), FloorOf(line->backsector));
			if (ceiling > floor && window.Narrow(line, met->Fraction)) continue;
		}
		if (blockfrac != nullptr) *blockfrac = Real(met->Fraction);
		return 0;
	}
	return 0;
}

// laserend, when given, makes the shot that of the Unmaker (Kex 140179640 with the range 4096): no
// puff and no blood, and laserend gets where it stopped (10 units before the thing hit, 4 before
// the wall, under a sky too), or keeps the shooter's position (its feet) when it hit nothing or
// went over a sky ceiling.
AActor *D64_LineAttack(AActor *shooter, DAngle angle, double range, int damage, PClassActor *pufftype, double slope, DVector3 *laserend)
{
	FLevelLocals *Level = shooter->Level;
	if (laserend != nullptr) *laserend = shooter->Pos();
	if (D64_KexMoves(Level)) return ExactShot(shooter, angle, Fix(range), damage, pufftype, slope, laserend);

	const double shootz = shooter->Z() + shooter->Height / 2 + 12;
	double topslope = 0.75, bottomslope = -0.75;
	if (slope != D64_NOSLOPE)
	{
		topslope = slope + 1. / 65536;
		bottomslope = slope - 1. / 65536;
	}
	const double aimslope = (topslope + bottomslope) / 2;
	const DVector2 start = shooter->Pos().XY();
	const DVector2 move = angle.ToVector(range);

	FPathTraverse it(Level, start.X, start.Y, start.X + move.X, start.Y + move.Y, PT_ADDLINES | PT_ADDTHINGS);
	intercept_t *in;
	while ((in = it.Next()) != nullptr)
	{
		const double dist = range * in->frac;

		if (in->isaline)
		{
			line_t *li = in->d.line;
			if (li->special != 0 && (li->activation & SPAC_Impact))
			{
				P_ActivateLine(li, shooter, P_PointOnLineSide(start, li), SPAC_Impact);
			}

			const sector_t *front = li->frontsector;
			const sector_t *back = li->backsector;
			if (back != nullptr && dist > 0)
			{
				FLineOpening open;
				P_LineOpening(open, nullptr, li, it.InterceptPoint(in));
				if (front->floorplane.ZatPoint(li->v1) != back->floorplane.ZatPoint(li->v1))
				{
					bottomslope = std::max(bottomslope, (open.bottom - shootz) / dist);
				}
				if (front->ceilingplane.ZatPoint(li->v1) != back->ceilingplane.ZatPoint(li->v1))
				{
					topslope = std::min(topslope, (open.top - shootz) / dist);
				}
				if (bottomslope < topslope)
				{
					continue;	// the shot goes on
				}
			}

			// the shot stops on this line
			const double frac = in->frac - 4 / range;
			const DVector3 pos(start + move * frac, shootz + aimslope * frac * range);
			if (D64_BlankSide(Level, li) && laserend == nullptr)
			{
				return nullptr;
			}
			if (front->GetTexture(sector_t::ceiling) == skyflatnum)
			{
				if (pos.Z > front->ceilingplane.ZatPoint(pos.XY())) return nullptr;
				if (back != nullptr && back->GetTexture(sector_t::ceiling) == skyflatnum)
				{
					if (laserend != nullptr) *laserend = pos;
					return nullptr;
				}
			}
			if (laserend != nullptr)
			{
				*laserend = pos;
				return nullptr;
			}
			D64_SpawnPuff(shooter, pufftype, pos, range);
			return nullptr;
		}

		AActor *th = in->d.thing;
		if (th == shooter || !(th->flags & MF_SHOOTABLE) || dist <= 0)
		{
			continue;
		}
		double thingtopslope = (th->Top() - shootz) / dist;
		if (thingtopslope < bottomslope)
		{
			continue;	// over it
		}
		double thingbottomslope = (th->Z() - shootz) / dist;
		if (thingbottomslope > topslope)
		{
			continue;	// under it
		}
		thingtopslope = std::min(thingtopslope, topslope);
		thingbottomslope = std::max(thingbottomslope, bottomslope);

		const double frac = in->frac - 10 / range;
		const DVector3 pos(start + move * frac, shootz + (thingtopslope + thingbottomslope) / 2 * frac * range);
		if (laserend != nullptr)
		{
			*laserend = pos;
		}
		else if (th->flags & MF_NOBLOOD)
		{
			D64_SpawnPuff(shooter, pufftype, pos, range);
		}
		else
		{
			D64_SpawnBlood(th, pos, damage);
		}
		if (damage > 0)
		{
			P_DamageMobj(th, shooter, shooter, damage, NAME_Hitscan);
		}
		return th;
	}
	return nullptr;
}

//==========================================================================
//
// D64_AimLineAttack
//
// Aim of the Kex engine, which is DOOM64-RE's: from 12 units above the middle of the
// shooter (or zheight above its feet when given), a vertical window of slope
// 0.75 above and below, narrowed by the openings of the two-sided lines
// crossed; a one-sided line or a closed opening stops it (blockfrac, when
// given, gets the fraction of the range where it stopped, else -1). Returns
// the slope to the middle of the visible part of the first shootable thing
// inside it (stored in linetarget when given), or 0 if there is none.
//
//==========================================================================

double D64_AimLineAttack(AActor *shooter, DAngle angle, double range, AActor **linetarget, double zheight, double *blockfrac)
{
	if (linetarget != nullptr) *linetarget = nullptr;
	if (blockfrac != nullptr) *blockfrac = -1;
	FLevelLocals *Level = shooter->Level;
	if (D64_KexMoves(Level)) return ExactAim(shooter, angle, Fix(range), linetarget, zheight, blockfrac);

	const double shootz = (zheight != 0) ? shooter->Z() + zheight : shooter->Z() + shooter->Height / 2 + 12;
	double topslope = 0.75, bottomslope = -0.75;
	const DVector2 start = shooter->Pos().XY();
	const DVector2 move = angle.ToVector(range);

	FPathTraverse it(Level, start.X, start.Y, start.X + move.X, start.Y + move.Y, PT_ADDLINES | PT_ADDTHINGS);
	intercept_t *in;
	while ((in = it.Next()) != nullptr)
	{
		const double dist = range * in->frac;

		if (in->isaline)
		{
			line_t *li = in->d.line;
			const sector_t *front = li->frontsector;
			const sector_t *back = li->backsector;
			if (back == nullptr)
			{
				if (blockfrac != nullptr) *blockfrac = in->frac;
				return 0;
			}
			FLineOpening open;
			P_LineOpening(open, nullptr, li, it.InterceptPoint(in));
			if (open.bottom >= open.top)
			{
				if (blockfrac != nullptr) *blockfrac = in->frac;
				return 0;
			}
			if (dist > 0)	// a line under the shooter's centre does not narrow the window
			{
				if (front->floorplane.ZatPoint(li->v1) != back->floorplane.ZatPoint(li->v1))
				{
					bottomslope = std::max(bottomslope, (open.bottom - shootz) / dist);
				}
				if (front->ceilingplane.ZatPoint(li->v1) != back->ceilingplane.ZatPoint(li->v1))
				{
					topslope = std::min(topslope, (open.top - shootz) / dist);
				}
			}
			if (topslope <= bottomslope)
			{
				if (blockfrac != nullptr) *blockfrac = in->frac;
				return 0;
			}
			continue;
		}

		AActor *th = in->d.thing;
		if (th == shooter || !(th->flags & MF_SHOOTABLE) || dist <= 0)
		{
			continue;
		}
		double thingtopslope = (th->Top() - shootz) / dist;
		if (thingtopslope < bottomslope)
		{
			continue;	// over it
		}
		double thingbottomslope = (th->Z() - shootz) / dist;
		if (thingbottomslope > topslope)
		{
			continue;	// under it
		}
		thingtopslope = std::min(thingtopslope, topslope);
		thingbottomslope = std::max(thingbottomslope, bottomslope);
		if (linetarget != nullptr) *linetarget = th;
		return (thingtopslope + thingbottomslope) / 2;
	}
	return 0;
}

//==========================================================================
//
// Hitscan of the DOOM 64 weapons
//
// D64BulletSlope: P_BulletSlope of the Kex engine (140167180, as DOOM64-RE
// and Doom64EX): the slope to the first thing in front of the player within
// 1024 units (D64_AimLineAttack), else 5.625 degrees to its left, else to its
// right; 0 when there is none. The Kex engine always aims this way (its
// auto-aim has no setting).
// D64LineAttack: the hitscan of the Kex engine (D64_LineAttack) for the
// weapons: from 12 units above the middle of the shooter, inside the window
// of slope 0.75 above and below, or at the slope given; returns the thing hit.
// D64AngleTo, D64SawTurn: where the fist and the chainsaw turn their player,
// once they hit something. The chainsaw goes to it by 4.5 degrees at a time,
// then stays 4.3 degrees on one side or on the other.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, D64BulletSlope)
{
	PARAM_SELF_PROLOGUE(AActor);
	const DAngle an = self->Angles.Yaw;
	AActor *target;
	double slope = D64_AimLineAttack(self, an, 1024, &target);
	if (target == nullptr)
	{
		slope = D64_AimLineAttack(self, an + DAngle::fromBam(0x4000000u), 1024, &target);
		if (target == nullptr)
		{
			slope = D64_AimLineAttack(self, an - DAngle::fromBam(0x4000000u), 1024, &target);
		}
	}
	ACTION_RETURN_FLOAT(slope);
}

DEFINE_ACTION_FUNCTION(AActor, D64LineAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_ANGLE(angle);
	PARAM_FLOAT(range);
	PARAM_INT(damage);
	PARAM_CLASS(pufftype, AActor);
	PARAM_BOOL(aimed);
	PARAM_FLOAT(slope);
	ACTION_RETURN_OBJECT(D64_LineAttack(self, angle, range, damage, pufftype, aimed ? slope : D64_NOSLOPE));
}

DEFINE_ACTION_FUNCTION(AActor, D64AngleTo)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_OBJECT_NOT_NULL(other, AActor);
	ACTION_RETURN_FLOAT((D64_KexMoves(self->Level) ? D64_Angle(self->Level, self->Pos().XY(), other->Pos().XY()) : self->AngleTo(other)).Degrees());
}

DEFINE_ACTION_FUNCTION(AActor, D64SawTurn)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_OBJECT_NOT_NULL(cut, AActor);
	const unsigned facing = self->Angles.Yaw.BAMs(), target = D64_Angle(self->Level, self->Pos().XY(), cut->Pos().XY()).BAMs();
	const unsigned delta = target - facing;
	unsigned angle;
	if (delta <= 0x80000000u) angle = delta <= 0x3333333u ? facing + 0x3333333u : target - 0x30c30c3u;
	else angle = delta < 0xfccccccdu ? target + 0x30c30c3u : facing - 0x3333333u;
	self->Angles.Yaw = DAngle::fromBam(angle);
	return 0;
}

//==========================================================================
//
// D64_WallBetween: for the soul of a Pain Elemental (Kex engine 14015c4b0)
//
//==========================================================================

bool D64_WallBetween(AActor *from, AActor *to)
{
	FLevelLocals *Level = from->Level;
	if (D64_KexMoves(Level))
	{
		const int x = Fix(from->X()), y = Fix(from->Y());
		FPath path(Level, x, y, Sub(Fix(to->X()), x), Sub(Fix(to->Y()), y), false);
		while (const FPath::FMeeting *met = path.Next())
		{
			if (met->Line->backsector == nullptr) return true;
		}
		return false;
	}

	FPathTraverse path(Level, from->X(), from->Y(), to->X(), to->Y(), PT_ADDLINES);
	while (intercept_t *in = path.Next())
	{
		if (in->isaline && in->d.line->backsector == nullptr) return true;
	}
	return false;
}

//==========================================================================
//
// The noise of a weapon
//
// It only spreads again once the player is in another sector than the last
// time, even if a door was opened since. It goes through a line if the front
// and the back sector meet and the back one is open; a second line which stops
// the sound ends it.
//
//==========================================================================

static void SpreadNoise(sector_t *sec, AActor *maker, int muffled)
{
	if (sec->validcount == validcount && sec->soundtraversed <= muffled + 1) return;
	sec->validcount = validcount;
	sec->soundtraversed = muffled + 1;
	sec->SoundTarget = maker;
	for (AActor *mo = sec->thinglist; mo != nullptr; mo = mo->snext)
	{
		if (mo != maker) mo->LastHeard = maker;		// for the monsters of the mods
	}

	for (const line_t *line : sec->Lines)
	{
		sector_t *front = line->frontsector, *back = line->backsector;
		if (back == nullptr) continue;
		const int backfloor = FloorOf(back), backceiling = CeilingOf(back);
		if (FloorOf(front) >= backceiling || backfloor >= CeilingOf(front) || backfloor == backceiling) continue;
		const int stops = (line->flags & ML_SOUNDBLOCK) ? 1 : 0;
		if (!stops || !muffled) SpreadNoise(front == sec ? back : front, maker, muffled + stops);
	}
}

// Called by PlayerPawn.FireWeapon. False if this is not a DOOM 64 player: the noise is then that of UZDoom.
DEFINE_ACTION_FUNCTION(AActor, D64NoiseAlert)
{
	PARAM_SELF_PROLOGUE(AActor);
	FLevelLocals *Level = self->Level;
	if (self->player == nullptr || !(self->flags9 & MF9_D64PHYSICS) || !D64_KexMoves(Level)) ACTION_RETURN_BOOL(false);
	if (self->player->cheats & CF_NOTARGET) ACTION_RETURN_BOOL(true);

	int &last = Level->Doom64NoiseSectors[Level->PlayerNum(self->player)];
	const int sector = self->Sector->Index() + 1;
	if (last != sector)
	{
		last = sector;
		validcount++;
		SpreadNoise(self->Sector, self, 0);
	}
	ACTION_RETURN_BOOL(true);
}

//==========================================================================
//
// The use key
//
// Not a path: the lines whose box touches the one of the gesture, seen from
// their front. A line with a special goes before any other one, even if it is
// further; else the nearest one, and only if nothing passes there. So a switch
// works from the side, or at the edge of a wall, more often than in UZDoom.
//
//==========================================================================

static line_t *FindUseLine(AActor *mo)
{
	FLevelLocals *Level = mo->Level;
	const int reach = int(mo->FloatVar(NAME_UseRange));
	const unsigned angle = mo->Angles.Yaw.BAMs();
	const int x = Fix(mo->X()), y = Fix(mo->Y()), dx = Times(Cosine(angle), reach), dy = Times(Sine(angle), reach);
	const int left = std::min(x, Add(x, dx)), right = std::max(x, Add(x, dx)), bottom = std::min(y, Add(y, dy)), top = std::max(y, Add(y, dy));

	line_t *best = nullptr;
	int distance = UNIT;		// along the gesture; past its end for a line which it does not reach
	const FBlockBox box(Level, left, right, bottom, top);
	const int stamp = ++validcount;
	for (int by = box.Bottom; by <= box.Top; by++)
	{
		for (int bx = box.Left; bx <= box.Right; bx++)
		{
			const int block = BlockIndex(Level, bx, by);
			for (unsigned i = Level->Doom64BlockStarts[block]; i < Level->Doom64BlockStarts[block + 1]; i++)
			{
				line_t *line = &Level->lines[Level->Doom64BlockLines[i]];
				if (line->validcount == stamp) continue;
				line->validcount = stamp;
				if (Fix(line->bbox[BOXLEFT]) >= right || Fix(line->bbox[BOXRIGHT]) <= left
					|| Fix(line->bbox[BOXBOTTOM]) >= top || Fix(line->bbox[BOXTOP]) <= bottom) continue;

				const bool special = line->special != 0, isbest = best != nullptr && best->special != 0;
				if ((!special && isbest) || PointOnLineSide(x, y, line) != 0) continue;

				const int linex = (line->v2->fixX() - line->v1->fixX()) >> 16, liney = (line->v2->fixY() - line->v1->fixY()) >> 16;
				const int across = (dx >> 16) * liney - (dy >> 16) * linex;
				if (across == 0) continue;
				const int before = Add(Times(Sub(y, line->v1->fixY()) & ~0xffff, linex), Times(Sub(line->v1->fixX(), x) & ~0xffff, liney));
				const int fraction = int(int64_t(before) / across);
				if (fraction < 0 || ((!special || isbest) && fraction > distance)) continue;
				if (!special && line->backsector != nullptr
					&& std::min(CeilingOf(line->frontsector), CeilingOf(line->backsector))
						> std::max(FloorOf(line->frontsector), FloorOf(line->backsector))) continue;
				best = line;
				distance = fraction;
			}
		}
	}
	return best;
}

// A thing of a mod may be used too, as in UZDoom: before the first wall and the first line to use.
static bool UseThing(AActor *mo)
{
	const DVector2 start = mo->Pos().XY(), end = start + mo->Angles.Yaw.ToVector(mo->FloatVar(NAME_UseRange));
	FPathTraverse path(mo->Level, start.X, start.Y, end.X, end.Y, PT_ADDLINES | PT_ADDTHINGS);
	while (intercept_t *in = path.Next())
	{
		if (in->isaline)
		{
			line_t *line = in->d.line;
			if (line->special != 0 && (line->activation & SPAC_Use) && P_PointOnLineSide(start, line) == 0) return false;
			FLineOpening open;
			P_LineOpening(open, nullptr, line, path.InterceptPoint(in));
			if (open.range <= 0) return false;
			continue;
		}
		AActor *thing = in->d.thing;
		if (thing == mo) continue;
		if (((thing->flags5 & MF5_USESPECIAL) || thing->special == UsePuzzleItem) && P_ActivateThingSpecial(thing, mo)) return true;
		IFVIRTUALPTR(thing, AActor, Used)
		{
			VMValue params[] = { thing, mo };
			int used;
			VMReturn result(&used);
			VMCall(func, params, 2, &result, 1);
			if (used) return true;
		}
	}
	return false;
}

bool D64_UseLines(AActor *mo)
{
	if (!(mo->flags9 & MF9_D64PHYSICS) || !D64_KexMoves(mo->Level)) return false;
	if (UseThing(mo)) return true;

	line_t *line = FindUseLine(mo);
	if (line == nullptr)
	{
		if (mo->Sector->SecActTarget != nullptr) mo->Sector->TriggerSectorActions(mo, SECSPAC_Use);
	}
	else if (line->special != 0 && (line->activation & (SPAC_Use | SPAC_UseThrough)))
	{
		P_ActivateLine(line, mo, 0, SPAC_Use);	// not from too low or too high (D64_CheckUseHeight)
	}
	else
	{
		S_Sound(mo, CHAN_VOICE, 0, "*usefail", 1, ATTN_IDLE);
	}
	return true;
}
