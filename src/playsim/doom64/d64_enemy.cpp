/*
** d64_enemy.cpp
**
** [UCZDoom] Actions of DOOM 64 things: explosions, monster AI and hitscan
** attacks (the last two are described further down).
**
** Behaviour of the Kex engine (radius attack 140161360, barrel 14015c900,
** docs/doom64/kex/kex-notes.md, "Tonneau et explosions"), which is that of
** Doom64EX (P_RadiusAttack, A_BarrelExplode). DOOM64-RE (p_map.c,
** p_enemy.c) differs only by the range searched and the place of the barrel's
** explosion. Written for UZDoom: no code is copied.
**
** Radius attack (A_D64Explode, 128 in the DOOM 64 data):
** - only the shootable things linked in the blockmap whose centre is in a block
**   of the map's own BLOCKMAP covered by the explosion's range are seen
**   (DOOM64-RE widens the range by 32 units, the Kex engine does not);
** - distance = the larger of |dx| and |dy| minus the thing's radius, in whole
**   units (rounded down), at least 0; there is no height test;
** - a thing at a distance below the damage that sees the explosion takes
**   damage - distance; the inflictor is the exploding thing, the source its
**   target;
** - things with NORADIUSDMG (the Cyberdemon of DOOM 64) are spared; the Lost
**   Soul and Pain Elemental rule comes with them.
**
** Barrel (A_D64BarrelExplode): its death sound, the explosion thing 1 unit
** east and north of it, twice its height above its feet (a dead thing is a
** quarter of its height: 25 units for the barrel; DOOM64-RE: half its full
** height, at its centre), then the radius attack of 128, then its trigger on
** death.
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

#include <algorithm>
#include <cfloat>
#include <climits>

#include "actor.h"
#include "info.h"
#include "p_local.h"
#include "p_spec.h"
#include "p_checkposition.h"
#include "p_maputl.h"
#include "m_random.h"
#include "r_sky.h"
#include "d_player.h"
#include "s_sound.h"
#include "g_levellocals.h"
#include "actorinlines.h"
#include "vm.h"

#include "d64_fixed.h"
#include "d64_mobj.h"
#include "d64_move.h"
#include "d64_laser.h"
#include "d64_specials.h"
#include "d64_random.h"
#include "d64_things.h"

using namespace D64Fixed;

//==========================================================================
//
// D64_RadiusAttack
//
// Returns the number of things that took damage.
//
//==========================================================================

// In the whole numbers of the Kex engine, and in the order of its blocks: rows, then columns, then the last thing which came in
// the block first.
static int D64_ExactRadiusAttack(AActor *spot, AActor *source, int damage, PClassActor *spare1, PClassActor *spare2)
{
	FLevelLocals *Level = spot->Level;
	const int x = Fix(spot->X()), y = Fix(spot->Y()), range = damage * UNIT;
	const int orgx = Level->Doom64BlockmapOrigin[0] * UNIT, orgy = Level->Doom64BlockmapOrigin[1] * UNIT;
	const int width = Level->Doom64BlockmapSize[0], height = Level->Doom64BlockmapSize[1];
	const int left = std::max(0, Sub(Sub(x, orgx), range) >> 23), right = std::min(width - 1, Add(Sub(x, orgx), range) >> 23);
	const int bottom = std::max(0, Sub(Sub(y, orgy), range) >> 23), top = std::min(height - 1, Add(Sub(y, orgy), range) >> 23);

	int count = 0;
	TArray<AActor *> things;
	for (int by = bottom; by <= top; by++)
	{
		for (int bx = left; bx <= right; bx++)
		{
			things.Clear();
			for (AActor *mo = Level->Doom64BlockThings[by * width + bx]; mo != nullptr; mo = mo->D64BlockNext) things.Push(mo);
			for (AActor *mo : things)
			{
				if ((mo->ObjectFlags & OF_EuthanizeMe) || (mo->flags9 & MF9_D64LATEREMOVE) || !(mo->flags & MF_SHOOTABLE)) continue;
				if ((mo->flags3 & MF3_NORADIUSDMG) && !(spot->flags4 & MF4_FORCERADIUSDMG)) continue;
				if ((spare1 != nullptr && mo->IsKindOf(spare1)) || (spare2 != nullptr && mo->IsKindOf(spare2))) continue;

				const int side = std::max(abs(Sub(Fix(mo->X()), x)), abs(Sub(Fix(mo->Y()), y)));
				const int distance = std::max(0, Sub(side, Fix(mo->radius)) >> 16);
				if (distance >= damage || !P_CheckSight(mo, spot, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY)) continue;

				const int before = mo->health;
				const int dealt = P_DamageMobj(mo, spot, source, damage - distance, NAME_None, DMG_EXPLOSION);
				P_TraceBleed(dealt > 0 ? dealt : damage - distance, mo, spot);
				if (mo->health < before) count++;
			}
		}
	}
	return count;
}

static int D64_RadiusAttack(AActor *spot, AActor *source, int damage, PClassActor *spare1 = nullptr, PClassActor *spare2 = nullptr)
{
	FLevelLocals *Level = spot->Level;
	if (damage <= 0)
	{
		return 0;
	}
	if (D64_KexMoves(Level))
	{
		return D64_ExactRadiusAttack(spot, source, damage, spare1, spare2);
	}

	// The map's own BLOCKMAP (DOOM 64 maps), else UZDoom's.
	double ox, oy;
	int width, height;
	if (Level->Doom64BlockmapSize[0] > 0 && Level->Doom64BlockmapSize[1] > 0)
	{
		ox = Level->Doom64BlockmapOrigin[0];
		oy = Level->Doom64BlockmapOrigin[1];
		width = Level->Doom64BlockmapSize[0];
		height = Level->Doom64BlockmapSize[1];
	}
	else
	{
		ox = Level->blockmap.bmaporgx;
		oy = Level->blockmap.bmaporgy;
		width = Level->blockmap.bmapwidth;
		height = Level->blockmap.bmapheight;
	}

	const double x = spot->X(), y = spot->Y();
	const int xl = int(floor((x - damage - ox) / 128.)), xh = int(floor((x + damage - ox) / 128.));
	const int yl = int(floor((y - damage - oy) / 128.)), yh = int(floor((y + damage - oy) / 128.));

	// The things in the order the Kex engine meets them: block by block, rows first.
	struct Target { AActor *mo; int bx, by; };
	TArray<Target> targets;
	auto it = Level->GetThinkerIterator<AActor>();
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		if (!(mo->flags & MF_SHOOTABLE) || (mo->flags & MF_NOBLOCKMAP))
		{
			continue;
		}
		if ((mo->flags3 & MF3_NORADIUSDMG) && !(spot->flags4 & MF4_FORCERADIUSDMG))
		{
			continue;
		}
		const int bx = int(floor((mo->X() - ox) / 128.)), by = int(floor((mo->Y() - oy) / 128.));
		if (bx < 0 || bx >= width || by < 0 || by >= height || bx < xl || bx > xh || by < yl || by > yh)
		{
			continue;
		}
		targets.Push({ mo, bx, by });
	}
	std::stable_sort(targets.begin(), targets.end(), [](const Target &a, const Target &b)
	{
		return a.by != b.by ? a.by < b.by : a.bx < b.bx;
	});

	int count = 0;
	for (auto &t : targets)
	{
		AActor *thing = t.mo;
		if ((thing->ObjectFlags & OF_EuthanizeMe) || !(thing->flags & MF_SHOOTABLE))
		{
			continue;
		}
		if ((spare1 != nullptr && thing->IsKindOf(spare1)) || (spare2 != nullptr && thing->IsKindOf(spare2)))
		{
			continue;
		}
		const double dist = max(fabs(thing->X() - x), fabs(thing->Y() - y)) - thing->radius;
		const int idist = max(0, int(floor(dist)));
		if (idist >= damage)
		{
			continue;
		}
		if (P_CheckSight(thing, spot, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY))
		{
			const int prehealth = thing->health;
			const int newdam = P_DamageMobj(thing, spot, source, damage - idist, NAME_None, DMG_EXPLOSION);
			P_TraceBleed(newdam > 0 ? newdam : damage - idist, thing, spot);
			if (thing->health < prehealth)
			{
				count++;
			}
		}
	}
	return count;
}

//==========================================================================
//
// A_D64OnDeathTrigger
//
// Kex engine A_OnDeathTrigger (14015b2d0), which is DOOM64-RE's: for a thing
// with D64TRIGDEATH, once no thing with its thing id is alive any more, the
// line whose tag is its thing id is run with it as the activator
// (D64_RunTrigger). Any thing with health counts, players, items and
// decorations included (thing id 0: the living player keeps it off); things
// waiting for their removal at the end of the tic do not, like the removed
// things of the Kex engine. An item kept in an inventory has lost its thing
// id. Doom64EX and DOOM 64 CE count only the shootable things other than
// players, and Doom64EX also makes the thing fall (A_Fall).
//
// The DOOM 64 monsters run it on one frame of their death (the same in the
// Kex engine and DOOM64-RE); the Pain Elemental and the barrel at the end of
// A_D64PainDie and A_D64BarrelExplode. The marine bots, which die like the
// player, have none.
//
//==========================================================================

static void D64_OnDeathTrigger(AActor *self)
{
	if (!(self->flags9 & MF9_D64TRIGDEATH))
	{
		return;
	}

	const int tid = self->tid;
	AActor *other;
	if (tid != 0)
	{
		auto it = self->Level->GetActorIterator(tid);
		while ((other = it.Next()) != nullptr)
		{
			if (other->health > 0 && !(other->flags9 & MF9_D64LATEREMOVE)) return;
		}
	}
	else
	{
		// Thing id 0 is not in the hash of thing ids.
		auto it = self->Level->GetThinkerIterator<AActor>();
		while ((other = it.Next()) != nullptr)
		{
			if (other->tid == 0 && other->health > 0 && !(other->flags9 & MF9_D64LATEREMOVE)) return;
		}
	}
	D64_RunTrigger(self->Level, tid, self);
}

DEFINE_ACTION_FUNCTION(AActor, A_D64OnDeathTrigger)
{
	PARAM_SELF_PROLOGUE(AActor);
	D64_OnDeathTrigger(self);
	return 0;
}

//==========================================================================
//
// A_D64Scream
//
// Kex engine A_Scream (14015c800, decoded by hand): the death sound from the
// place of the thing, also for the bosses; the pairs of death sounds are
// picked with P_Random & 1 (D64_PickSound).
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64Scream)
{
	PARAM_SELF_PROLOGUE(AActor);
	S_Sound(self, CHAN_VOICE, 0, D64_PickSound(self->DeathSound), 1, ATTN_NORM);
	return 0;
}

//==========================================================================
//
// A_D64Explode
//
// The radius attack of DOOM 64 explosions (rockets, barrels), from this thing,
// on behalf of its target.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64Explode)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(damage);
	ACTION_RETURN_INT(D64_RadiusAttack(self, self->target, damage));
}

//==========================================================================
//
// A_D64BarrelExplode
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64BarrelExplode)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(spawntype, AActor);

	S_Sound(self, CHAN_VOICE, 0, self->DeathSound, 1, ATTN_NORM);
	if (spawntype != nullptr)
	{
		Spawn(self->Level, spawntype, self->Pos() + DVector3(1, 1, self->Height * 2), ALLOW_REPLACE);
	}
	D64_RadiusAttack(self, self->target, 128);
	D64_OnDeathTrigger(self);
	return 0;
}

//==========================================================================
//
// Monster AI of the Kex engine
//
// Behaviour of the Kex engine (docs/doom64/kex/kex-notes.md, "IA des
// monstres"), which is that of DOOM64-RE: A_Look 14015ac70, A_Chase
// 14015ada0, A_FaceTarget 14015b070, P_LookForPlayers 14015a910,
// P_CheckMeleeRange 14015a4f0, P_Move 14015a550, P_TryWalk 14015a640,
// P_NewChaseDir 14015a690 (Doom's algorithm), vision pass in the game tic
// 14017f4c0. Written for UZDoom: no code is copied. What differs from Doom:
// - the monsters see their target only at the vision pass, on the last tic of
//   each state, before anything moves (MF9_D64SEETARGET); the missile and
//   melee attacks need it;
// - a monster without a living, visible target takes player 0, without seeing
//   it; it wakes up when it sees it, unless it is behind it more than 80
//   units away (or when a sound woke its sector, as in Doom); a marine bot
//   (D64BOT) takes the nearest living monster instead;
// - melee: within 80 units of the centre, no height check;
// - after a move, 0 to 7 moves before choosing again (Doom: 0 to 15);
// - a monster in the air does not walk; a blocked monster only uses the line
//   that blocked it, if it is a "use" line (Doom: every special line it
//   touched);
// - diagonal speed 47000 / 65536 (Doom: 0.7071).
//
//==========================================================================

enum
{
	D64_DI_EAST, D64_DI_NORTHEAST, D64_DI_NORTH, D64_DI_NORTHWEST,
	D64_DI_WEST, D64_DI_SOUTHWEST, D64_DI_SOUTH, D64_DI_SOUTHEAST,
	D64_DI_NODIR
};

static const double D64Diagonal = 47000. / 65536.;
static const double D64XSpeed[8] = { 1, D64Diagonal, 0, -D64Diagonal, -1, -D64Diagonal, 0, D64Diagonal };
static const double D64YSpeed[8] = { 0, D64Diagonal, 1, D64Diagonal, 0, -D64Diagonal, -1, -D64Diagonal };
static const int D64Opposite[9] = { 4, 5, 6, 7, 0, 1, 2, 3, 8 };
static const int D64Diagonals[4] = { D64_DI_NORTHWEST, D64_DI_NORTHEAST, D64_DI_SOUTHWEST, D64_DI_SOUTHEAST };

// Approximate distance of the Kex engine: the larger of |dx| and |dy| plus
// half of the smaller one.
static double D64_ApproxDistance(AActor *a, AActor *b)
{
	const DVector2 d = a->Vec2To(b);
	if (D64_KexMoves(a->Level)) return Real(Length(Fix(d.X), Fix(d.Y)));
	const double ax = fabs(d.X), ay = fabs(d.Y);
	return ax + ay - std::min(ax, ay) / 2;
}

static DAngle D64_AngleTo(AActor *from, AActor *to)
{
	return D64_KexMoves(from->Level) ? D64_Angle(from->Level, from->Pos().XY(), to->Pos().XY()) : from->AngleTo(to);
}

// The vertical speed which climbs that high while something flies that far: in distance / speed tics, at least 1.
static double D64_ClimbSpeed(const FLevelLocals *Level, double height, double distance, double speed)
{
	if (D64_KexMoves(Level)) return Real(Fix(height) / std::max(1, Fix(distance) / Fix(speed)));
	return height / std::max(1., floor(distance / speed));
}

//==========================================================================
//
// D64_FloatTowardsTarget
//
// Kex engine (P_ZMovement 140153bb0), which is DOOM64-RE's P_FloatChange and
// Doom64EX: also while charging and while P_Move floats it, with the mover's
// own half height above the target's feet and the approximate distance.
// UZDoom: not while charging or floating, the target's centre, the exact
// distance.
//
//==========================================================================

void D64_FloatTowardsTarget(AActor *mo)
{
	AActor *target = mo->target;
	if (target == nullptr)
	{
		return;
	}
	const double delta = target->Z() + mo->Height / 2 - mo->Z();
	const double dist = D64_ApproxDistance(mo, target);
	if (delta < 0 && dist < -3 * delta)
	{
		mo->AddZ(-mo->FloatSpeed);
	}
	else if (delta >= 0 && dist < 3 * delta)
	{
		mo->AddZ(mo->FloatSpeed);
	}
}

static bool D64_SeesTarget(AActor *self)
{
	return (self->flags9 & MF9_D64SEETARGET) != 0;
}

//==========================================================================
//
// D64_UpdateSight
//
// Vision pass of the Kex engine (14017f4c0), before the things move: a living
// monster (counted as a kill, not a corpse) on the last tic of its state
// forgets its target, then sees it again if the sight check succeeds. The Kex
// engine checks the sight with the REJECT and the BSP; UZDoom's check is used.
//
//==========================================================================

void D64_UpdateSight(FLevelLocals *Level)
{
	auto it = Level->GetThinkerIterator<AActor>(NAME_None, STAT_DEFAULT);
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		if (!(mo->flags9 & MF9_D64LATECALL) || !(mo->flags & MF_COUNTKILL) || (mo->flags & MF_CORPSE) || mo->tics != 1)
		{
			continue;
		}
		mo->flags9 &= ~MF9_D64SEETARGET;
		if (mo->target != nullptr && P_CheckSight(mo, mo->target, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY))
		{
			mo->flags9 |= MF9_D64SEETARGET;
		}
	}
}

//==========================================================================
//
// D64_LookForPlayers
//
// Without a living target seen at the last vision pass, the monster takes
// player 0 if it is alive (the Kex engine knows only player 0 for this) and
// returns false. A marine bot (D64BOT, the Kex engine's things 1 to 3) takes
// instead the nearest living thing counted as a kill that is not a bot, by
// approximate distance (the first one found on a tie), still without seeing
// it. With a target, it returns true, unless the target is behind it (more
// than 90 degrees aside) more than 80 units away while its sector heard no
// sound and allaround is false.
//
//==========================================================================

static void D64_BotLookForMonsters(AActor *self)
{
	double bestdist = DBL_MAX;
	auto it = self->Level->GetThinkerIterator<AActor>();
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		if (!(mo->flags & MF_COUNTKILL) || (mo->flags9 & (MF9_D64BOT | MF9_D64LATEREMOVE)) || mo->health <= 0 || mo == self)
		{
			continue;
		}
		const double dist = D64_ApproxDistance(self, mo);
		if (dist < bestdist)
		{
			self->target = mo;
			bestdist = dist;
		}
	}
}

static bool D64_LookForPlayers(AActor *self, bool allaround)
{
	AActor *target = self->target;
	if (target == nullptr || target->health <= 0 || !D64_SeesTarget(self))
	{
		FLevelLocals *Level = self->Level;
		if (self->flags9 & MF9_D64BOT)
		{
			D64_BotLookForMonsters(self);
		}
		else if (Level->PlayerInGame(0))
		{
			AActor *pmo = Level->Players[0]->mo;
			if (pmo != nullptr && pmo->health > 0)
			{
				self->target = pmo;
			}
		}
		return false;
	}

	if (self->Sector->SoundTarget == nullptr && !allaround)
	{
		const DAngle an = absangle(D64_AngleTo(self, target), self->Angles.Yaw);
		if (an > DAngle::fromDeg(90) && D64_ApproxDistance(self, target) > 80)
		{
			return false;
		}
	}
	return true;
}

//==========================================================================
//
// D64_CheckMeleeRange
//
//==========================================================================

static bool D64_CheckMeleeRange(AActor *self)
{
	return D64_SeesTarget(self) && self->target != nullptr && D64_ApproxDistance(self, self->target) < 80;
}

//==========================================================================
//
// D64_Move
//
// One step in the direction of movedir, at the speed of the thing. A thing
// that falls and is not on its floor does not walk. A floating thing that does
// not fit goes up or down by 4 units. Otherwise, if the line that blocked it
// has a special, the thing stops choosing this direction and, if it is a
// "use" line, uses it (manual doors).
//
//==========================================================================

static bool D64_Move(AActor *self)
{
	if (self->movedir >= D64_DI_NODIR)
	{
		self->movedir = D64_DI_NODIR;
		return false;
	}
	if (!(self->flags & MF_NOGRAVITY) && self->Z() != self->floorz)
	{
		return false;
	}

	if (D64_MovesExactly(self))
	{
		line_t *door;
		if (D64_Step(self, self->movedir, door)) return true;
		if (door == nullptr || door->special == 0) return false;
		self->movedir = D64_DI_NODIR;
		return (door->activation & SPAC_Use) && P_ActivateLine(door, self, 0, SPAC_Use);
	}

	const DVector2 trypos = self->Pos().XY() + DVector2(self->Speed * D64XSpeed[self->movedir], self->Speed * D64YSpeed[self->movedir]);
	FCheckPosition tm;
	tm.FromPMove = true;
	const bool ok = P_TryMove(self, trypos, 0, nullptr, tm);
	spechit.Clear();
	if (ok)
	{
		return true;
	}

	if ((self->flags & MF_FLOAT) && tm.floatok)
	{
		self->AddZ(self->Z() < tm.floorz ? 4. : -4.);
		return true;
	}

	line_t *line = self->BlockingLine;
	if (line == nullptr || line->special == 0)
	{
		return false;
	}
	self->movedir = D64_DI_NODIR;
	if (!(line->activation & SPAC_Use))
	{
		return false;
	}
	return P_ActivateLine(line, self, 0, SPAC_Use);
}

static bool D64_TryWalk(AActor *self)
{
	if (!D64_Move(self))
	{
		return false;
	}
	self->movecount = D64_Random() & 7;
	return true;
}

//==========================================================================
//
// D64_NewChaseDir
//
// Doom's choice of direction: straight at the target, else along the axis
// with the larger distance (or the other, one time in five), else the old
// direction, else any other one, else back; never back first.
//
//==========================================================================

static void D64_NewChaseDir(AActor *self)
{
	if (self->target == nullptr)
	{
		return;
	}

	const int olddir = self->movedir;
	const int turnaround = D64Opposite[olddir < D64_DI_NODIR ? olddir : D64_DI_NODIR];
	const DVector2 delta = self->Vec2To(self->target);

	int d1 = delta.X > 10 ? D64_DI_EAST : delta.X < -10 ? D64_DI_WEST : D64_DI_NODIR;
	int d2 = delta.Y < -10 ? D64_DI_SOUTH : delta.Y > 10 ? D64_DI_NORTH : D64_DI_NODIR;

	// try straight at the target
	if (d1 != D64_DI_NODIR && d2 != D64_DI_NODIR)
	{
		self->movedir = D64Diagonals[((delta.Y < 0) << 1) + (delta.X > 0)];
		if (self->movedir != turnaround && D64_TryWalk(self))
		{
			return;
		}
	}

	// try the other directions
	if (D64_Random() > 200 || fabs(delta.Y) > fabs(delta.X))
	{
		std::swap(d1, d2);
	}
	if (d1 == turnaround) d1 = D64_DI_NODIR;
	if (d2 == turnaround) d2 = D64_DI_NODIR;

	if (d1 != D64_DI_NODIR)
	{
		self->movedir = d1;
		if (D64_TryWalk(self)) return;
	}
	if (d2 != D64_DI_NODIR)
	{
		self->movedir = d2;
		if (D64_TryWalk(self)) return;
	}

	// no direct path to the target: the old direction, then any other one
	if (olddir != D64_DI_NODIR)
	{
		self->movedir = olddir;
		if (D64_TryWalk(self)) return;
	}
	if (D64_Random() & 1)
	{
		for (int dir = D64_DI_EAST; dir <= D64_DI_SOUTHEAST; dir++)
		{
			if (dir == turnaround) continue;
			self->movedir = dir;
			if (D64_TryWalk(self)) return;
		}
	}
	else
	{
		for (int dir = D64_DI_SOUTHEAST; dir >= D64_DI_EAST; dir--)
		{
			if (dir == turnaround) continue;
			self->movedir = dir;
			if (D64_TryWalk(self)) return;
		}
	}
	if (turnaround != D64_DI_NODIR)
	{
		self->movedir = turnaround;
		if (D64_TryWalk(self)) return;
	}
	self->movedir = D64_DI_NODIR;
}

//==========================================================================
//
// A_D64FaceTarget
//
// Turns to the target; a target with SHADOW (the invisibility) makes the
// angle err by up to 45 degrees.
//
//==========================================================================

static void D64_FaceTarget(AActor *self)
{
	if (self->target == nullptr)
	{
		return;
	}
	self->flags &= ~MF_AMBUSH;
	self->Angles.Yaw = D64_AngleTo(self, self->target);
	if (self->target->flags & MF_SHADOW)
	{
		const int r1 = D64_Random();
		const int r2 = D64_Random();
		self->Angles.Yaw += DAngle::fromBam(unsigned(r2 - r1) << 21);
	}
}

DEFINE_ACTION_FUNCTION(AActor, A_D64FaceTarget)
{
	PARAM_SELF_PROLOGUE(AActor);
	D64_FaceTarget(self);
	return 0;
}

//==========================================================================
//
// A_D64Look
//
// Waits for the target: wakes up when it sees it, or when a sound woke its
// sector (unless it is an ambush), with its sight sound, then goes to its See
// state. The sight sound comes from the place of the monster, except for the
// Cyberdemon and the Mother Demon (Kex engine A_Look 14015ac70, types 16 and
// 19), heard at full volume everywhere: here the things with FULLVOLSEE.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64Look)
{
	PARAM_SELF_PROLOGUE(AActor);

	if (!D64_LookForPlayers(self, false))
	{
		self->threshold = 0;	// any shot will wake up
		AActor *heard = self->Sector->SoundTarget;
		if (heard == nullptr || !(heard->flags & MF_SHOOTABLE) || (self->flags & MF_AMBUSH))
		{
			return 0;
		}
		self->target = heard;
	}

	if (self->SeeSound.isvalid())
	{
		S_Sound(self, CHAN_VOICE, 0, D64_PickSound(self->SeeSound), 1, (self->flags8 & MF8_FULLVOLSEE) ? ATTN_NONE : ATTN_NORM);
	}
	self->SetState(self->SeeState);
	return 0;
}

//==========================================================================
//
// A_D64Chase
//
//==========================================================================

static void D64_Chase(AActor *self)
{
	if (self->reactiontime)
	{
		self->reactiontime--;
	}
	if (self->threshold)
	{
		if (self->target == nullptr || self->target->health <= 0) self->threshold = 0;
		else self->threshold--;
	}

	// turn towards the direction of movement, 45 degrees at a time
	if (self->movedir < D64_DI_NODIR)
	{
		unsigned bam = self->Angles.Yaw.BAMs() & 0xe0000000u;
		const int delta = int(bam - unsigned(self->movedir) * 0x20000000u);
		if (delta > 0) bam -= 0x20000000u;
		else if (delta < 0) bam += 0x20000000u;
		self->Angles.Yaw = DAngle::fromBam(bam);
	}

	if (self->target == nullptr || !(self->target->flags & MF_SHOOTABLE))
	{
		// look for a new target
		if (!D64_LookForPlayers(self, true))
		{
			self->SetState(self->SpawnState);
		}
		return;
	}

	// do not attack twice in a row
	if (self->flags & MF_JUSTATTACKED)
	{
		self->flags &= ~MF_JUSTATTACKED;
		if (!self->isFast())
		{
			D64_NewChaseDir(self);
		}
		return;
	}

	// melee attack
	if (self->MeleeState != nullptr && D64_CheckMeleeRange(self))
	{
		if (self->AttackSound.isvalid())
		{
			S_Sound(self, CHAN_WEAPON, 0, self->AttackSound, 1, ATTN_NORM);
		}
		self->SetState(self->MeleeState);
		return;
	}

	// missile attack: the farther the target, the less often (at most 200 in 256)
	if (self->MissileState != nullptr && (self->isFast() || self->movecount == 0) && D64_SeesTarget(self))
	{
		bool attack = false;
		if (self->flags & MF_JUSTHIT)
		{
			self->flags &= ~MF_JUSTHIT;
			attack = true;
		}
		else if (self->reactiontime == 0)
		{
			// MissileChanceMult 0.5: the Lost Soul (Kex engine: half the distance);
			// MinMissileChance: 200 by default, as in the Kex engine.
			const double dist = (D64_ApproxDistance(self, self->target) - (self->MeleeState != nullptr ? 64 : 192)) * self->missilechancemult;
			const int idist = std::min(int(floor(dist)), int(self->MinMissileChance));
			attack = idist <= D64_Random();
		}
		if (attack)
		{
			self->SetState(self->MissileState);
			self->flags |= MF_JUSTATTACKED;
			return;
		}
	}

	// chase towards the target
	if (--self->movecount < 0 || !D64_Move(self))
	{
		D64_NewChaseDir(self);
	}

	if (self->ActiveSound.isvalid() && D64_Random() < 3)
	{
		S_Sound(self, CHAN_VOICE, 0, self->ActiveSound, 1, ATTN_NORM);
	}
}

DEFINE_ACTION_FUNCTION(AActor, A_D64Chase)
{
	PARAM_SELF_PROLOGUE(AActor);
	D64_Chase(self);
	return 0;
}

//==========================================================================
//
// Hitscan attacks of the Kex engine
//
// P_LineAttack 1401799d0, PTR_ShootTraverse 140179640, P_AimLineAttack
// 140179540, PTR_AimTraverse 140179370, P_SpawnPuff 140163800, P_SpawnBlood
// 1401638b0 (DOOM64-RE p_shoot.c and p_mobj.c, with the differences noted).
// Written for UZDoom: no code is copied.
//
// The shot starts 12 units above the middle of the shooter and keeps a
// vertical window, slope 0.75 above and below without a given slope, 1/65536
// above and below a given one (the Kex engine has no other shot height). Each
// two-sided line crossed narrows the window to its opening; the shot stops
// on the first line whose opening closes it, or on the first shootable thing
// inside it, hit in the middle of its visible part. A line with a "shoot"
// special is activated when the shot crosses it. On a line, the puff is
// placed 4 units before it, at the height of the middle of the first window;
// there is none on the sky, nor on a side with a BLANK texture. A thing
// bleeds 3 drops, or gets a puff if it does not bleed, 10 units before it.
//
//==========================================================================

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
		puff->SetState(puff->MeleeState);	// the fist (the chainsaw reaches 1/65536 farther)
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
	D64_SpawnPuff(self, pufftype, DVector3(x, y, z), 0);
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

static constexpr double D64_NOSLOPE = DBL_MAX;

// laserend, when given, makes the shot that of the Unmaker (Kex 140179640 with the range 4096): no
// puff and no blood, and laserend gets where it stopped (10 units before the thing hit, 4 before
// the wall, under a sky too), or keeps the shooter's position (its feet) when it hit nothing or
// went over a sky ceiling.
static AActor *D64_LineAttack(AActor *shooter, DAngle angle, double range, int damage, PClassActor *pufftype, double slope = D64_NOSLOPE, DVector3 *laserend = nullptr)
{
	FLevelLocals *Level = shooter->Level;
	if (laserend != nullptr) *laserend = shooter->Pos();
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
// Aim of the Kex engine (P_AimLineAttack 140179540, PTR_AimTraverse
// 140179370, which are DOOM64-RE's): from 12 units above the middle of the
// shooter (or zheight above its feet when given), a vertical window of slope
// 0.75 above and below, narrowed by the openings of the two-sided lines
// crossed; a one-sided line or a closed opening stops it (blockfrac, when
// given, gets the fraction of the range where it stopped, else -1). Returns
// the slope to the middle of the visible part of the first shootable thing
// inside it (stored in linetarget when given), or 0 if there is none.
//
//==========================================================================

static double D64_AimLineAttack(AActor *shooter, DAngle angle, double range, AActor **linetarget = nullptr, double zheight = 0, double *blockfrac = nullptr)
{
	if (linetarget != nullptr) *linetarget = nullptr;
	if (blockfrac != nullptr) *blockfrac = -1;
	FLevelLocals *Level = shooter->Level;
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
// A_D64PosAttack
//
// The Zombieman's shot (Kex engine 14015b3a0): attack sound, turn to the
// target, angle off by up to 22 degrees, 3 to 24 damage, range 2048, with
// the hitscan of the Kex engine (D64_LineAttack).
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64PosAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(pufftype, AActor);

	if (self->target == nullptr)
	{
		return 0;
	}
	if (self->AttackSound.isvalid())
	{
		S_Sound(self, CHAN_WEAPON, 0, self->AttackSound, 1, ATTN_NORM);
	}
	D64_FaceTarget(self);

	const int r1 = D64_Random();
	const int r2 = D64_Random();
	const DAngle angle = self->Angles.Yaw + DAngle::fromBam(unsigned(r2 - r1) << 20);
	const int damage = ((D64_Random() & 7) + 1) * 3;
	D64_LineAttack(self, angle, MISSILERANGE, damage, pufftype);
	return 0;
}

//==========================================================================
//
// A_D64SPosAttack
//
// The shotgun guy's shot (Kex engine A_SPosAttack 14015b430): attack sound,
// turn to the target, then three pellets, each one angle off by up to 22
// degrees (the two draws the other way round from the Zombieman) and 3 to 15
// damage, range 2048, with the hitscan of the Kex engine. DOOM64-RE: the same;
// Doom64EX aims them up or down at the target.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64SPosAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(pufftype, AActor);

	if (self->target == nullptr)
	{
		return 0;
	}
	if (self->AttackSound.isvalid())
	{
		S_Sound(self, CHAN_WEAPON, 0, self->AttackSound, 1, ATTN_NORM);
	}
	D64_FaceTarget(self);

	const DAngle bangle = self->Angles.Yaw;
	for (int i = 0; i < 3; i++)
	{
		const int r1 = D64_Random();
		const int r2 = D64_Random();
		const DAngle angle = bangle + DAngle::fromBam(unsigned(r1 - r2) << 20);
		const int damage = ((D64_Random() % 5) + 1) * 3;
		D64_LineAttack(self, angle, MISSILERANGE, damage, pufftype);
	}
	return 0;
}

//==========================================================================
//
// A_D64PlayAttack
//
// The shot of the second marine bot (Kex engine A_PlayAttack 14015b510, which
// is DOOM64-RE's): attack sound, turn to the target, aim at the first thing in
// front of it (D64_AimLineAttack, range 2048), then one bullet angle off by up
// to 22 degrees at that slope, 3 to 15 damage. The other monsters do not aim.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64PlayAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(pufftype, AActor);

	if (self->target == nullptr)
	{
		return 0;
	}
	if (self->AttackSound.isvalid())
	{
		S_Sound(self, CHAN_WEAPON, 0, self->AttackSound, 1, ATTN_NORM);
	}
	D64_FaceTarget(self);

	const DAngle bangle = self->Angles.Yaw;
	const double slope = D64_AimLineAttack(self, bangle, MISSILERANGE);
	const int r1 = D64_Random();
	const int r2 = D64_Random();
	const DAngle angle = bangle + DAngle::fromBam(unsigned(r1 - r2) << 20);
	const int damage = ((D64_Random() % 5) + 1) * 3;
	D64_LineAttack(self, angle, MISSILERANGE, damage, pufftype, slope);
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
// The fist puff (Melee state) is for a range of exactly 80, as P_SpawnPuff
// 140163800 (the chainsaw reaches 1/65536 farther).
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

//==========================================================================
//
// D64SpawnPlayerMissile
//
// P_SpawnPlayerMissile of the Kex engine (140163c20, as DOOM64-RE; the Kex
// engine picks height and offset by missile type: rocket 42 and 30, plasma
// 32 and 40, BFG 32 and 30, others 32 and 0):
// - it aims from height units above the shooter's feet, up to 1024 units, at
//   its angle, then 5.625 degrees to the left, then to the right; with no
//   target, at its angle without slope;
// - the missile starts height units above the shooter's feet, plays its
//   SeeSound from itself, and flies at its speed along the angle and slope;
// - if the last aim stopped at a wall within 50 units (0xC80 of the trace),
//   it explodes at once; else it moves offset units ahead of the shooter
//   (P_TryMove 140160e10, which is DOOM64-RE's): a shootable thing in the
//   way is hurt at once, (1 to 8) x the missile's damage, and the missile
//   explodes.
//
// D64PlasmaAnimPic: the frame of the plasma rifle's coil that A_PlasmaAnimate
// shows next (Kex 140167060: a counter of the whole game, 0, 1, 2, 0...).
//
//==========================================================================

static AActor *D64_SpawnPlayerMissile(AActor *source, PClassActor *type, double height, double offset)
{
	if (type == nullptr)
	{
		return nullptr;
	}
	const DAngle facing = source->Angles.Yaw;
	DAngle an = facing;
	AActor *target;
	double blockfrac;
	double slope = D64_AimLineAttack(source, an, 1024, &target, height, &blockfrac);
	if (target == nullptr)
	{
		an = facing + DAngle::fromBam(0x4000000u);
		slope = D64_AimLineAttack(source, an, 1024, &target, height, &blockfrac);
		if (target == nullptr)
		{
			an = facing - DAngle::fromBam(0x4000000u);
			slope = D64_AimLineAttack(source, an, 1024, &target, height, &blockfrac);
			if (target == nullptr)
			{
				an = facing;
				slope = 0;
			}
		}
	}

	AActor *th = Spawn(source->Level, type, source->Pos() + DVector3(0, 0, height), ALLOW_REPLACE);
	if (th == nullptr)
	{
		return nullptr;
	}
	if (th->SeeSound.isvalid())
	{
		S_Sound(th, CHAN_VOICE, 0, th->SeeSound, 1, ATTN_NORM);
	}
	th->target = source;
	th->Angles.Yaw = an;
	const bool exact = D64_MovesExactly(th);
	th->Vel = DVector3(D64_Vector(source->Level, an, th->Speed), exact ? Real(Mul(Fix(th->Speed), Fix(slope))) : th->Speed * slope);

	const DVector2 ahead = source->Pos().XY() + D64_Vector(source->Level, an, offset);
	bool blocked = blockfrac >= 0 && blockfrac <= 0xC80 / 65536.;
	if (!blocked && !(exact ? D64_MoveTo(th, ahead) : P_TryMove(th, ahead, false)))
	{
		blocked = true;
		AActor *hit = th->BlockingMobj;
		if (hit != nullptr && (hit->flags & MF_SHOOTABLE) && !(th->ObjectFlags & OF_EuthanizeMe))
		{
			P_DoMissileDamage(th, hit);	// the Kex engine's random numbers for D64LATECALL missiles
		}
	}
	if (blocked)
	{
		if (th->ObjectFlags & OF_EuthanizeMe)
		{
			return nullptr;
		}
		D64_ExplodeMissile(th, th->BlockingLine, th->BlockingMobj);
	}
	return (th->ObjectFlags & OF_EuthanizeMe) ? nullptr : th;
}

DEFINE_ACTION_FUNCTION(AActor, D64SpawnPlayerMissile)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(type, AActor);
	PARAM_FLOAT(height);
	PARAM_FLOAT(offset);
	ACTION_RETURN_OBJECT(D64_SpawnPlayerMissile(self, type, height, offset));
}

//==========================================================================
//
// A_D64BFGSpray
//
// A_BFGSpray of the Kex engine (140167820, as DOOM64-RE): 40 aims from the
// missile's target (the one who fired it), from 45 degrees to the left of the
// missile's angle, 2.25 degrees apart, up to 1024 units (D64_AimLineAttack);
// each thing found gets a spraytype at the middle of its height and
// 15 + (15 draws of 0 to 7) damage from the shooter. Then the missile keeps
// 3/4 of its opacity.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64BFGSpray)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(spraytype, AActor);

	AActor *shooter = self->target;
	if (shooter != nullptr)
	{
		const uint32_t first = self->Angles.Yaw.BAMs() - 0x20000000u;
		for (unsigned i = 0; i < 40; i++)
		{
			AActor *hit;
			D64_AimLineAttack(shooter, DAngle::fromBam(first + i * 0x1999999u), 1024, &hit);
			if (hit == nullptr)
			{
				continue;
			}
			if (spraytype != nullptr)
			{
				Spawn(self->Level, spraytype, hit->PosPlusZ(hit->Height / 2), ALLOW_REPLACE);
			}
			int damage = 15;
			for (int j = 0; j < 15; j++)
			{
				damage += D64_Random() & 7;
			}
			P_DamageMobj(hit, shooter, shooter, damage, NAME_BFGSplash);
		}
	}
	self->Alpha = (int(round(self->Alpha * 255)) * 3 / 4) / 255.;
	return 0;
}

//==========================================================================
//
// D64FireLaser
//
// One laser of the Unmaker, as the Kex engine's A_FireLaser (140168b00) fires
// each of them: it aims from 40 units above the shooter's feet, up to 4096
// units (D64_AimLineAttack: the slope to the thing found, else 0); then the
// shot of the Kex engine at that slope, from 12 units above the middle of the
// shooter, with (1 to 8) x 10 damage, without puff or blood (D64_LineAttack's
// laser mode); then the laser from 30 units ahead of the shooter (along its
// own angle), 40 units up, to where the shot stopped (D64_SpawnLaser).
// Returns true if the shot hit a thing.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, D64FireLaser)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_ANGLE(angle);
	PARAM_CLASS(markertype, AActor);
	PARAM_CLASS(pufftype, AActor);

	AActor *target;
	const double slope = D64_AimLineAttack(self, angle, 4096, &target, 40);
	const int damage = ((D64_Random() & 7) + 1) * 10;
	DVector3 end;
	AActor *hit = D64_LineAttack(self, angle, 4096, damage, nullptr, slope, &end);
	const DVector3 start = self->Pos() + DVector3(self->Angles.Yaw.ToVector(30), 40);
	D64_SpawnLaser(self, start, end, angle, slope, markertype, pufftype);
	ACTION_RETURN_BOOL(hit != nullptr);
}

static int d64_plasmaanimpic;

DEFINE_ACTION_FUNCTION(AActor, D64PlasmaAnimPic)
{
	PARAM_PROLOGUE;
	const int pic = d64_plasmaanimpic;
	d64_plasmaanimpic = (pic + 1) % 3;
	ACTION_RETURN_INT(pic);
}

//==========================================================================
//
// A_D64MeleeAttack
//
// Melee attacks of the Kex engine (A_TroopMelee 14015b6e0; A_SargAttack and
// A_BruisAttack follow the same pattern): turn to the target, then, if it is
// in melee range (seen, under 80 units from the centre), the sound and
// ((P_Random & 7) + 1) x damage. DOOM64-RE: the same; Doom64EX does not turn.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64MeleeAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(damage);
	PARAM_SOUND(hitsound);

	if (self->target == nullptr)
	{
		return 0;
	}
	D64_FaceTarget(self);
	if (D64_CheckMeleeRange(self))
	{
		if (hitsound.isvalid())
		{
			S_Sound(self, CHAN_WEAPON, 0, hitsound, 1, ATTN_NORM);
		}
		P_DamageMobj(self->target, self, self, ((D64_Random() & 7) + 1) * damage, NAME_Melee);
	}
	return 0;
}

//==========================================================================
//
// D64_SpawnMissile
//
// P_SpawnMissile of the Kex engine (1401639d0), which is that of DOOM64-RE
// with the launch sound from the missile (DOOM64-RE: from the monster), like
// Doom64EX:
// - the missile starts offset from its source, height above its feet;
// - it flies towards dest when aim is set (else the source's angle), up to 22
//   degrees off if dest is invisible (SHADOW);
// - its speed is its own (FastSpeed with fast monsters: -fast in the Kex
//   engine, 20 for the Imp's fireball); from a nightmare source
//   (D64NIGHTMARE), twice the speed of its class instead, and the missile is
//   a nightmare thing too;
// - its vertical speed brings it to the middle of dest's height after
//   distance / speed tics (at least 1);
// - with a dest, if it has no room where it starts, it explodes at once; the
//   Kex engine does not check without one (the darts of special 202, which
//   start in the niches of the walls), DOOM64-RE always does.
//
//==========================================================================

static AActor *D64_SpawnMissile(AActor *source, AActor *dest, PClassActor *type, double xoffs, double yoffs, double height, bool aim)
{
	if (type == nullptr)
	{
		return nullptr;
	}
	const DVector3 pos(source->X() + xoffs, source->Y() + yoffs, source->Z() + height);
	AActor *th = Spawn(source->Level, type, pos, ALLOW_REPLACE);
	if (th == nullptr)
	{
		return nullptr;
	}
	if (th->SeeSound.isvalid())
	{
		S_Sound(th, CHAN_VOICE, 0, th->SeeSound, 1, ATTN_NORM);
	}
	th->target = source;

	DAngle an = (aim && dest != nullptr) ? D64_Angle(source->Level, pos.XY(), dest->Pos().XY()) : source->Angles.Yaw;
	if (dest != nullptr && (dest->flags & MF_SHADOW))
	{
		const int r1 = D64_Random();
		const int r2 = D64_Random();
		an += DAngle::fromBam(unsigned(r2 - r1) << 20);
	}
	th->Angles.Yaw = an;
	double speed = th->Speed;
	if (source->flags9 & MF9_D64NIGHTMARE)
	{
		th->flags9 |= MF9_D64NIGHTMARE;
		speed = th->GetDefault()->Speed * 2;	// its Speed stays that of its class (turned shots, tracers)
	}
	th->Vel = DVector3(D64_Vector(source->Level, an, speed), 0);

	if (dest != nullptr && speed > 0)
	{
		th->Vel.Z = D64_ClimbSpeed(source->Level, dest->Z() + dest->Height / 2 - pos.Z, D64_ApproxDistance(th, dest), speed);
	}

	if (dest != nullptr && !(D64_MovesExactly(th) ? D64_HasRoom(th) : P_TestMobjLocation(th)))
	{
		D64_ExplodeMissile(th, th->BlockingLine, th->BlockingMobj);
	}
	return th;
}

//==========================================================================
//
// D64_SpawnTrapMissile: specials 202 (darts) and 231 (tracers)
//
// Kex engine 1401646c0, as DOOM64-RE EV_SpawnTrapMissile: from every dart
// launcher (2050) of thing id tid, a Doom64Dart flies the way the launcher
// faces, from its feet; a Doom64TracerMissile flies at the activator from
// twice the launcher's height above its feet (32 units), starts one move
// ahead and homes on the activator. The launcher is the missile's owner.
// True when there is a launcher, even if no missile was spawned.
//
//==========================================================================

bool D64_SpawnTrapMissile(FLevelLocals *Level, int tid, bool tracer, AActor *activator)
{
	PClassActor *launcher = PClass::FindActor("Doom64DartLauncher");
	PClassActor *type = PClass::FindActor(tracer ? "Doom64TracerMissile" : "Doom64Dart");
	if (launcher == nullptr) return false;

	bool found = false;
	for (AActor *source : D64_FindThings(Level, tid))
	{
		if (!source->IsKindOf(launcher)) continue;
		found = true;
		if (!tracer)
		{
			D64_SpawnMissile(source, nullptr, type, 0, 0, 0, false);
			continue;
		}
		AActor *th = D64_SpawnMissile(source, activator, type, 0, 0, double(int(source->Height * 2)), true);
		if (th != nullptr && !(th->ObjectFlags & OF_EuthanizeMe))
		{
			const double floorz = th->floorz, ceilingz = th->ceilingz;
			th->SetOrigin(DVector3(th->Pos().XY() + th->Vel.XY(), th->Z()), false);
			if (D64_MovesExactly(th))	// only its next move finds the heights there
			{
				th->floorz = floorz;
				th->ceilingz = ceilingz;
			}
			th->tracer = activator;
		}
	}
	return found;
}

//==========================================================================
//
// A_D64MissileAttack
//
// The missile attack of the Kex engine (14015ab10, called by A_TroopAttack,
// A_HeadAttack, A_BruisAttack...): the missile given starts height units above
// the monster's feet and offset units ahead of it (turned by angle degrees,
// for the Mancubus' sides), towards its target when aim is set. The values of
// the Kex engine: Imp 64; Cacodemon 46; Baron and Hell Knight 48; Mancubus 69,
// 50 ahead; Arachnotron 28, 20 ahead, not aimed; Cyberdemon 88, 45 ahead.
// turn then turns the missile, which keeps its vertical speed and flies at the
// speed of its class (the Mancubus' A_FatAttack1-3 14015c180 / 14015c210 /
// 14015c2a0: 22.5 and 5.625 degrees).
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64MissileAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(missiletype, AActor);
	PARAM_FLOAT(height);
	PARAM_FLOAT(offset);
	PARAM_ANGLE(angle);
	PARAM_BOOL(aim);
	PARAM_ANGLE(turn);

	if (self->target == nullptr)
	{
		return 0;
	}
	const DVector2 offs = D64_Vector(self->Level, self->Angles.Yaw + angle, offset);
	AActor *th = D64_SpawnMissile(self, self->target, missiletype, offs.X, offs.Y, height, aim);
	if (th != nullptr && turn != nullAngle && !(th->ObjectFlags & OF_EuthanizeMe) && (th->flags & MF_MISSILE))
	{
		th->Angles.Yaw += turn;
		const DVector2 v = D64_Vector(self->Level, th->Angles.Yaw, th->GetDefault()->Speed);
		th->Vel.X = v.X;
		th->Vel.Y = v.Y;
	}
	return 0;
}

//==========================================================================
//
// Combo, charge and Pain Elemental attacks of the Kex engine
//
//==========================================================================

//==========================================================================
//
// A_D64ComboAttack
//
// Kex engine A_HeadAttack 14015b7f0 and A_BruisAttack 14015b900: turn to the
// target (A_HeadAttack only: face); in melee range, the sound and (1 to 8) x
// damage; else the missile, height units above the feet, towards the target
// (the missile attack 14015ab10). Cacodemon: 8, its ball at 46, no sound;
// Baron and Hell Knight: 11, their ball at 48, the claw sound, not turning.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64ComboAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(missiletype, AActor);
	PARAM_INT(damage);
	PARAM_FLOAT(height);
	PARAM_SOUND(meleesound);
	PARAM_BOOL(face);

	if (self->target == nullptr)
	{
		return 0;
	}
	if (face)
	{
		D64_FaceTarget(self);
	}
	if (D64_CheckMeleeRange(self))
	{
		if (meleesound.isvalid())
		{
			S_Sound(self, CHAN_WEAPON, 0, meleesound, 1, ATTN_NORM);
		}
		P_DamageMobj(self->target, self, self, ((D64_Random() & 7) + 1) * damage, NAME_Melee);
		return 0;
	}
	D64_SpawnMissile(self, self->target, missiletype, 0, 0, height, true);
	return 0;
}

//==========================================================================
//
// D64_SkullAttack
//
// Kex engine A_SkullAttack 14015c3a0 (DOOM64-RE, Doom64EX): charge (SKULLFLY),
// attack sound, turn to the target, then speed units a tic ahead, rising or
// sinking to the middle of the target's height after distance / speed tics
// (approximate distance, whole tics, at least 1).
//
//==========================================================================

static void D64_SkullAttack(AActor *self, double speed)
{
	AActor *dest = self->target;
	if (dest == nullptr)
	{
		return;
	}
	self->flags |= MF_SKULLFLY;
	if (self->AttackSound.isvalid())
	{
		S_Sound(self, CHAN_VOICE, 0, self->AttackSound, 1, ATTN_NORM);
	}
	D64_FaceTarget(self);
	self->Vel = DVector3(D64_Vector(self->Level, self->Angles.Yaw, speed),
		D64_ClimbSpeed(self->Level, dest->Z() + dest->Height / 2 - self->Z(), D64_ApproxDistance(self, dest), speed));
}

DEFINE_ACTION_FUNCTION(AActor, A_D64SkullAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_FLOAT(speed);
	D64_SkullAttack(self, speed);
	return 0;
}

//==========================================================================
//
// D64_PainShootSkull
//
// Kex engine A_PainShootSkull 14015c4c0 (Doom64EX; DOOM64-RE stops at 17):
// - none if there are already more than 17 things of that type;
// - it starts (radius + its radius) x 3 / 2 + 4 units ahead (136 for the
//   Pain Elemental and the Lost Soul), 16 units above the feet;
// - if it has no room there, or a one-sided line is between them, it is
//   killed at once and explodes (128) without hurting Lost Souls and Pain
//   Elementals (the radius attack 140161360 spares them when a Lost Soul
//   explodes);
// - else it takes the target and charges at once (its missile state, then
//   A_SkullAttack's charge at 40).
//
//==========================================================================

static void D64_PainShootSkull(AActor *self, PClassActor *spawntype, unsigned angle)
{
	if (spawntype == nullptr)
	{
		return;
	}

	int count = 0;
	auto it = self->Level->GetThinkerIterator<AActor>();
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		if (mo->IsKindOf(spawntype) && !(mo->flags9 & MF9_D64LATEREMOVE))
		{
			count++;
		}
	}
	if (count > 17)
	{
		return;
	}

	const DAngle an = DAngle::fromBam(angle);
	const double prestep = floor((self->GetDefault()->radius + GetDefaultByType(spawntype)->radius) * 3 / 2) + 4;
	const DVector2 offs = D64_Vector(self->Level, an, prestep);
	AActor *soul = Spawn(self->Level, spawntype, DVector3(self->X() + offs.X, self->Y() + offs.Y, self->Z() + 16), ALLOW_REPLACE);
	if (soul == nullptr)
	{
		return;
	}

	bool blocked = !(D64_MovesExactly(soul) ? D64_MoveTo(soul, soul->Pos().XY()) : P_TryMove(soul, soul->Pos().XY(), false));
	if (!blocked)
	{
		FPathTraverse trav(self->Level, self->X(), self->Y(), soul->X(), soul->Y(), PT_ADDLINES);
		intercept_t *in;
		while ((in = trav.Next()) != nullptr)
		{
			if (in->isaline && in->d.line->backsector == nullptr)
			{
				blocked = true;
				break;
			}
		}
	}
	if (blocked)
	{
		P_DamageMobj(soul, self, self, 10000, NAME_None);
		D64_RadiusAttack(soul, soul, 128, spawntype, self->GetClass());
		return;
	}

	soul->target = self->target;
	soul->SetState(soul->MissileState);
	if (!(soul->ObjectFlags & OF_EuthanizeMe))
	{
		D64_SkullAttack(soul, 40);
	}
}

//==========================================================================
//
// A_D64PainAttack / A_D64PainDie
//
// Kex engine A_PainAttack 14015c720: turn to the target, then two souls, one
// 30 degrees to each side. A_PainDie 14015c770: no longer solid, three souls,
// to the left, behind and to the right, then its trigger on death.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64PainAttack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(spawntype, AActor);

	if (self->target == nullptr)
	{
		return 0;
	}
	D64_FaceTarget(self);
	const unsigned angle = self->Angles.Yaw.BAMs();
	D64_PainShootSkull(self, spawntype, angle + 0x15550000u);
	D64_PainShootSkull(self, spawntype, angle - 0x15550000u);
	return 0;
}

DEFINE_ACTION_FUNCTION(AActor, A_D64PainDie)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(spawntype, AActor);

	self->flags &= ~MF_SOLID;
	const unsigned angle = self->Angles.Yaw.BAMs();
	D64_PainShootSkull(self, spawntype, angle + 0x40000000u);
	D64_PainShootSkull(self, spawntype, angle + 0x80000000u);
	D64_PainShootSkull(self, spawntype, angle + 0xC0000000u);
	D64_OnDeathTrigger(self);
	return 0;
}

//==========================================================================
//
// A_D64SpidRefire
//
// Kex engine A_SpidRefire 14015b650, which is DOOM64-RE's (Doom64EX counts the
// shots one less): turn to the target; 10 times in 256 nothing more; without a
// living target in sight, back to the See state; else, after the number of
// shots kept in special1 (5, set when the attack starts), back to the Missile
// state to aim again.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64SpidRefire)
{
	PARAM_SELF_PROLOGUE(AActor);

	D64_FaceTarget(self);
	if (D64_Random() < 10)
	{
		return 0;
	}
	if (self->target == nullptr || self->target->health <= 0 || !D64_SeesTarget(self))
	{
		self->SetState(self->SeeState);
		self->special1 = 5;
		return 0;
	}
	if (--self->special1 > 0)
	{
		return 0;
	}
	self->SetState(self->MissileState);
	self->special1 = 5;
	return 0;
}

//==========================================================================
//
// Bosses of the Kex engine: the Mother Demon, the homing missiles and the
// Cyberdemon of the title map
//
// Kex engine A_RectChase 14015b980, A_RectGroundFire 14015be60, A_RectMissile
// 14015ba20, A_Tracer 14015b0f0 and A_TargetCamera 14015ca50 (decoded by
// hand), compared with DOOM64-RE (p_enemy.c), Doom64EX (p_enemy.cc) and DZDoom
// (docs/doom64/kex/kex-notes.md, "Cyberdemon et Mother Demon"). Written for
// UZDoom: no code is copied.
//
//==========================================================================

//==========================================================================
//
// A_D64RectChase
//
// With a living target less than 600 units away (approximate distance): turns
// to it, its attack sound (from its place; DOOM64-RE: everywhere) and its Melee
// state; else A_D64Chase.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64RectChase)
{
	PARAM_SELF_PROLOGUE(AActor);

	AActor *target = self->target;
	if (target != nullptr && target->health > 0 && self->MeleeState != nullptr && D64_ApproxDistance(self, target) < 600)
	{
		D64_FaceTarget(self);
		if (self->AttackSound.isvalid())
		{
			S_Sound(self, CHAN_WEAPON, 0, self->AttackSound, 1, ATTN_NORM);
		}
		self->SetState(self->MeleeState);
		return 0;
	}
	D64_Chase(self);
	return 0;
}

//==========================================================================
//
// A_D64RectGroundFire
//
// With a target: turns to it, then three firetype at its own place, ahead and
// 45 degrees to each side, at the speed of their class, without vertical
// speed; the third plays its sight sound. The Kex engine and Doom64EX add to
// its angle the angle from it to the fires' own target, which is the monster
// itself (0): the fires leave in the direction it faces, off its target when
// that one is invisible (DOOM64-RE aims at the target, without testing that
// it has one).
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64RectGroundFire)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(firetype, AActor);

	if (self->target == nullptr || firetype == nullptr)
	{
		return 0;
	}
	D64_FaceTarget(self);
	static const unsigned turns[3] = { 0, 0xe0000000u, 0x20000000u };
	AActor *mo = nullptr;
	for (unsigned turn : turns)
	{
		mo = Spawn(self->Level, firetype, self->Pos(), ALLOW_REPLACE);
		if (mo == nullptr)
		{
			continue;
		}
		mo->target = self;
		mo->Angles.Yaw = DAngle::fromBam(self->Angles.Yaw.BAMs() + turn);
		mo->Vel = DVector3(D64_Vector(self->Level, mo->Angles.Yaw, mo->Speed), 0);
	}
	if (mo != nullptr && mo->SeeSound.isvalid())
	{
		S_Sound(mo, CHAN_VOICE, 0, mo->SeeSound, 1, ATTN_NORM);
	}
	return 0;
}

//==========================================================================
//
// A_D64RectMissile
//
// With a target: turns to it; if 9 or more missiletype already exist, nothing
// more; else four of them, from its arms: 68 units to its left, 68 above its
// feet, then 50 to its left, 139 above, then the same to its right. They fly
// sideways at the speed of their class, without vertical speed, with its
// target as theirs to home on (tracer) after 5 tics (low arms) or 1 tic (high
// arms), counted in threshold (A_D64RectTracer). No sound. DOOM64-RE: half the
// speed.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64RectMissile)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(missiletype, AActor);

	if (self->target == nullptr || missiletype == nullptr)
	{
		return 0;
	}
	D64_FaceTarget(self);

	int count = 0;
	auto it = self->Level->GetThinkerIterator<AActor>();
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		if (mo->IsKindOf(missiletype) && !(mo->flags9 & MF9_D64LATEREMOVE) && ++count > 8)
		{
			return 0;
		}
	}

	struct Arm { unsigned side; double offset, height; int delay; };
	static const Arm arms[4] = { { 0xc0000000u, 68, 68, 5 }, { 0xc0000000u, 50, 139, 1 }, { 0x40000000u, 68, 68, 5 }, { 0x40000000u, 50, 139, 1 } };
	for (const Arm &arm : arms)
	{
		const DAngle an = DAngle::fromBam(self->Angles.Yaw.BAMs() + arm.side);
		const DVector2 offs = D64_Vector(self->Level, an, arm.offset);
		mo = Spawn(self->Level, missiletype, DVector3(self->X() + offs.X, self->Y() + offs.Y, self->Z() + arm.height), ALLOW_REPLACE);
		if (mo == nullptr)
		{
			continue;
		}
		mo->target = self;
		mo->tracer = self->target;
		mo->threshold = arm.delay;
		mo->Angles.Yaw = an;
		mo->Vel = DVector3(D64_Vector(self->Level, an, mo->Speed), 0);
	}
	return 0;
}

//==========================================================================
//
// A_D64Tracer
//
// Kex engine A_Tracer, which is DOOM64-RE's (Doom64EX: smoke rising twice as
// fast, climbing and falling speeds swapped), every time it is called:
// - a smoketype where the missile was a tic ago, rising 1 unit a tic, its
//   first image shortened by 0 to 3 tics (at least 1);
// - threshold counts down; below -100 the missile no longer homes;
// - towards a living tracer: turns 22.5 degrees towards it (exactly towards it
//   when closer than that), flies that way at the speed of its class, and
//   climbs by 0.25 or falls by 0.125 a tic towards three quarters of its
//   height, reached in approximate distance / speed tics (at least 1).
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64Tracer)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_CLASS(smoketype, AActor);

	if (smoketype != nullptr)
	{
		AActor *smoke = Spawn(self->Level, smoketype, DVector3(self->X() - self->Vel.X, self->Y() - self->Vel.Y, self->Z()), ALLOW_REPLACE);
		if (smoke != nullptr)
		{
			smoke->Vel.Z = 1;
			smoke->tics -= D64_Random() & 3;
			if (smoke->tics < 1)
			{
				smoke->tics = 1;
			}
		}
	}

	if (self->threshold-- < -100)
	{
		return 0;
	}
	AActor *dest = self->tracer;
	if (dest == nullptr || dest->health <= 0)
	{
		return 0;
	}

	const unsigned exact = D64_AngleTo(self, dest).BAMs();
	unsigned angle = self->Angles.Yaw.BAMs();
	if (exact != angle)
	{
		if (exact - angle <= 0x80000000u)
		{
			angle += 0x10000000u;
			if (exact - angle > 0x80000000u) angle = exact;
		}
		else
		{
			angle -= 0x10000000u;
			if (exact - angle < 0x80000000u) angle = exact;
		}
		self->Angles.Yaw = DAngle::fromBam(angle);
	}
	const double speed = self->Speed;
	const DVector2 v = D64_Vector(self->Level, self->Angles.Yaw, speed);
	self->Vel.X = v.X;
	self->Vel.Y = v.Y;

	if (speed > 0)
	{
		const double slope = D64_ClimbSpeed(self->Level, dest->Z() + dest->Height * 3 / 4 - self->Z(), D64_ApproxDistance(self, dest), speed);
		self->Vel.Z += self->Vel.Z <= slope ? 0.25 : -0.125;
	}
	return 0;
}

//==========================================================================
//
// A_D64TargetCamera
//
// The Cyberdemon of the title map: never changes target (threshold), takes
// as its target the first thing (oldest first) whose tid is its own plus 1,
// and goes to its Missile state; nothing while there is none.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, A_D64TargetCamera)
{
	PARAM_SELF_PROLOGUE(AActor);

	self->threshold = INT_MAX;
	auto it = self->Level->GetThinkerIterator<AActor>();
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		if (mo->tid == self->tid + 1 && !(mo->flags9 & MF9_D64LATEREMOVE))
		{
			self->target = mo;
			if (self->MissileState != nullptr)
			{
				self->SetState(self->MissileState);
			}
			return 0;
		}
	}
	return 0;
}
