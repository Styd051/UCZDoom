/*
** d64_mobj.cpp
**
** [UCZDoom] DOOM 64 things: state timing ("latecall", flag D64LATECALL) and
** stuck map things.
**
** Behaviour of the Kex engine (game tic 14017f4c0, P_SetMobjState 140162af0,
** docs/doom64/kex/kex-notes.md, "Déroulement d'un tic"), which is that of
** DOOM64-RE (P_RunMobjBase, P_MobjThinker and P_SetMobjState). Doom64EX and
** DZDoom keep the timing of Doom. Written for UZDoom: no code is copied.
**
** Every thing but the players:
** - moves, then counts down its tics; when they run out, it goes to the next
**   state, only one, without playing the action;
** - the action is played in a last pass, once all the things have moved;
** - a state of 0 tics therefore lasts 1 tic;
** - a state set any other way (an action, a pain, a death...) plays its action
**   at once, without going through the states of 0 tics, and cancels the
**   action waiting for the end of the tic (AActor::SetState);
** - a thing whose last state ends is removed in the last pass;
** - when it dies, its first death state loses 0 or 1 tic, not 0 to 3 as in
**   Doom (Kex engine P_KillMobj 14015ea20, DOOM64-RE; AActor::Die).
** The players keep UZDoom's timing: in the Kex engine too, their states follow
** each other at once.
**
** The flag D64LATECALL turns this on. It is an actor flag like any other, so
** DECORATE and ZScript actors can use it.
**
** Stuck map things (Kex engine P_SpawnMapThing 140163410 and position test
** 140153430, which is DOOM64-RE's PB_CheckPosition; Doom64EX does the same):
** a solid thing that is not a player is removed right after it is spawned,
** and taken off the kill and item totals, if its box crosses a one-sided line,
** a line that blocks monsters (flags 0x1, 0x2) or everything (0x800), or
** overlaps (as a square) a solid thing already there. Only the blocks of the
** map's own BLOCKMAP covered by the box are searched, without Doom's margin:
** a thing whose centre is in another block is not seen.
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

#include "actor.h"
#include "info.h"
#include "doomdata.h"
#include "g_levellocals.h"
#include "printf.h"
#include "vm.h"
#include "p_local.h"
#include "m_random.h"

#include "actorinlines.h"

#include "d64_defs.h"
#include "d64_lights.h"
#include "d64_mobj.h"
#include "d64_random.h"

//==========================================================================
//
// D64_AddLateCall
//
//==========================================================================

static void D64_AddLateCall(AActor *mo)
{
	mo->Level->D64LateCalls.Push(MakeObjPtr<AActor*>(mo));
	GC::WriteBarrier(mo);
}

//==========================================================================
//
// D64_DeferRemoval
//
// Removed at the end of the tic; until then nothing meets it any more.
//
//==========================================================================

void D64_DeferRemoval(AActor *mo)
{
	mo->flags9 |= MF9_D64LATEREMOVE;
	D64_AddLateCall(mo);
}

//==========================================================================
//
// D64_AdvanceState
//
//==========================================================================

bool D64_AdvanceState(AActor *mo)
{
	FState *next = mo->state->GetNextState();

	if (next == nullptr)
	{
		D64_DeferRemoval(mo);
		return false;
	}

	if (!mo->SetState(next, true))
	{
		return false;
	}

	if (mo->state->ActionFunc != nullptr)
	{
		mo->flags9 |= MF9_D64LATEACTION;
		D64_AddLateCall(mo);
	}
	return true;
}

//==========================================================================
//
// D64_DeferMissileImpact
//
// Kex engine (P_XYMovement 1401538f0, P_ZMovement 140153bb0, the game tic
// 14017f4c0): a missile that hits something while it moves does not explode
// there. The thing it hit is kept (DOOM64-RE and the Kex engine keep it in
// the same pointer as the seeker missiles' target, here tracer), and its
// impact waits for the end of the tic (D64_RunLateCalls): damage, then
// explosion. After a hit in its XY move, it neither moves vertically nor
// counts its tics this tic (AActor::Tick). Against a one-sided line with a
// BLANK middle texture, it vanishes at the end of the tic instead.
//
// A thing that the missile may not hurt is not kept: the missile explodes
// without damage and without drawing a random number. In the Kex engine
// (position test 140153430, impact 140162d00), as in DOOM64-RE and Doom64EX
// (PIT_CheckThing), these are the things of its shooter's type but the
// players. UZDoom's rule decides here (CanAttackHurt: same species, infighting
// settings); each DOOM 64 monster is its own species (Doom64Monster.BeginPlay).
//
//==========================================================================

bool D64_DeferMissileImpact(AActor *mo, AActor *hit)
{
	if (!(mo->flags9 & MF9_D64LATECALL) || mo->player != nullptr)
	{
		return false;
	}

	if (hit != nullptr && mo->target != nullptr && hit != mo->target && !P_CanAttackHurt(hit, mo->target))
	{
		hit = nullptr;
	}

	const line_t *line = mo->BlockingLine;
	if (hit == nullptr && line != nullptr && line->sidedef[1] == nullptr && line->sidedef[0] != nullptr)
	{
		const unsigned side = line->sidedef[0]->Index();
		auto &blank = mo->Level->Doom64BlankSides;
		if (side < blank.Size() && (blank[side] & 4))
		{
			D64_DeferRemoval(mo);
			return true;
		}
	}

	mo->tracer = hit;
	mo->flags9 |= MF9_D64LATEIMPACT;
	D64_AddLateCall(mo);
	return true;
}

//==========================================================================
//
// D64_DeferSkullBash
//
// Kex engine (P_XYMovement 1401538f0), like DOOM64-RE and Doom64EX: a charging
// skull whose move is blocked, by a thing or a wall, keeps the thing hit and
// bashes at the end of the tic (140162df0, D64_RunLateCalls). UZDoom slams at
// once in PIT_CheckThing and goes to the See state.
//
//==========================================================================

bool D64_DeferSkullBash(AActor *mo, AActor *hit)
{
	if (!(mo->flags9 & MF9_D64LATECALL))
	{
		return false;
	}
	mo->tracer = hit;
	mo->flags9 |= MF9_D64LATEBASH;
	D64_AddLateCall(mo);
	return true;
}

//==========================================================================
//
// D64_ExplodeMissile
//
// The explosion of the Kex engine (P_ExplodeMissile 140162bb0): UZDoom's
// explosion (death state, stopped, no longer a missile, death sound on the
// channel of its flying sound), then its first image shortened by 0 or 1 tic.
//
//==========================================================================

void D64_ExplodeMissile(AActor *mo, line_t *line, AActor *hit)
{
	P_ExplodeMissile(mo, line, hit);
	if (!(mo->ObjectFlags & OF_EuthanizeMe) && mo->tics > 0)
	{
		mo->tics = std::max(1, mo->tics - (D64_Random() & 1));
	}
}

//==========================================================================
//
// D64_RunLateCalls
//
// In the order the things thought, which is the order of the Kex engine's
// thing list (oldest first).
//
//==========================================================================

void D64_RunLateCalls(FLevelLocals *Level)
{
	auto &calls = Level->D64LateCalls;

	for (unsigned i = 0; i < calls.Size(); i++)
	{
		AActor *mo = calls[i];
		if (mo == nullptr)
		{
			continue;	// destroyed meanwhile
		}

		if (mo->flags9 & MF9_D64LATEREMOVE)
		{
			mo->flags9 &= ~MF9_D64LATEREMOVE;
			mo->Destroy();
			continue;
		}

		if (mo->flags9 & MF9_D64LATEIMPACT)
		{
			// A missile that hit something: damage to the thing hit, then explosion.
			mo->flags9 &= ~(MF9_D64LATEIMPACT | MF9_D64LATEACTION);
			AActor *hit = mo->tracer;
			int damage = 0;
			if (hit != nullptr && !(hit->ObjectFlags & OF_EuthanizeMe))
			{
				damage = P_DoMissileDamage(mo, hit);
			}
			// What else it does there (Kex engine 140162d00), but not on the floor or the ceiling.
			if (!(mo->ObjectFlags & OF_EuthanizeMe) && mo->BlockingFloor == nullptr && mo->BlockingCeiling == nullptr)
			{
				IFVIRTUALPTR(mo, AActor, D64MissileHit)
				{
					VMValue params[] = { mo, hit != nullptr && (hit->ObjectFlags & OF_EuthanizeMe) ? nullptr : hit, damage };
					VMCall(func, params, countof(params), nullptr, 0);
				}
			}
			if (!(mo->ObjectFlags & OF_EuthanizeMe))
			{
				D64_ExplodeMissile(mo, hit != nullptr ? nullptr : mo->BlockingLine, hit);
			}
			continue;
		}

		if (mo->flags9 & MF9_D64LATEBASH)
		{
			// A charging skull that hit something (Kex engine 140162df0): damage
			// (1 to 8) x its damage to the thing hit, then stopped, back to its spawn
			// state.
			mo->flags9 &= ~(MF9_D64LATEBASH | MF9_D64LATEACTION);
			AActor *hit = mo->tracer;
			mo->tracer = nullptr;
			if (hit != nullptr && !(hit->ObjectFlags & OF_EuthanizeMe))
			{
				const int damage = ((D64_Random() & 7) + 1) * mo->GetMissileDamage(0, 1);
				P_DamageMobj(hit, mo, mo, damage, mo->DamageType);
			}
			if (!(mo->ObjectFlags & OF_EuthanizeMe))
			{
				mo->flags &= ~MF_SKULLFLY;
				mo->Vel.Zero();
				mo->SetState(mo->SpawnState);
			}
			continue;
		}

		if (!(mo->flags9 & MF9_D64LATEACTION))
		{
			continue;	// another state was set meanwhile
		}
		mo->flags9 &= ~MF9_D64LATEACTION;

		FState *st = mo->state;
		FState *returned_state = nullptr;
		FStateParamInfo stp = { st, STATE_Actor, PSP_WEAPON };
		if (st->CallAction(mo, mo, &stp, &returned_state))
		{
			if (mo->ObjectFlags & OF_EuthanizeMe)
			{
				continue;
			}
			if (returned_state != nullptr)
			{
				// An A_Jump-style action: the new state plays its action at once.
				mo->SetState(returned_state);
			}
		}
	}
	calls.Clear();
}

//==========================================================================
//
// D64_IsStuck
//
// The position test of the Kex engine for a thing that is not a missile.
//
//==========================================================================

static bool D64_IsStuck(AActor *mo, bool atload)
{
	FLevelLocals *Level = mo->Level;
	const double x = mo->X(), y = mo->Y(), r = mo->radius;
	const double left = x - r, right = x + r, bottom = y - r, top = y + r;

	// Lines: those the box crosses (the bounding boxes overlap, and two opposite corners of the
	// box are on both sides of the line, as the Kex engine tests them, in whole units).
	for (auto &ld : Level->lines)
	{
		if (right <= ld.bbox[BOXLEFT] || left >= ld.bbox[BOXRIGHT] ||
			top <= ld.bbox[BOXBOTTOM] || bottom >= ld.bbox[BOXTOP])
		{
			continue;
		}
		const double ldx = floor(ld.Delta().X), ldy = floor(ld.Delta().Y);
		const bool positive = ld.Delta().X * ld.Delta().Y > 0;
		const double x1 = positive ? left : right, x2 = positive ? right : left;
		const double lx = ld.v1->fX(), ly = ld.v1->fY();
		const bool side1 = ldy * floor(x1 - lx) < floor(top - ly) * ldx;
		const bool side2 = ldy * floor(x2 - lx) < floor(bottom - ly) * ldx;
		if (side1 == side2)
		{
			continue;
		}

		const unsigned index = unsigned(&ld - Level->lines.Data());
		const uint32_t flags = index < Level->Doom64LineFlags.Size() ? Level->Doom64LineFlags[index] : 0;
		if (ld.backsector == nullptr || (flags & (uint32_t(ML_BLOCKING | ML_BLOCKMONSTERS) | D64_ML_BLOCKALL)))
		{
			return true;
		}
	}

	// Things: the solid ones whose centre is in a block covered by the box.
	const double ox = Level->Doom64BlockmapOrigin[0], oy = Level->Doom64BlockmapOrigin[1];
	const int xl = max(0, int(floor((left - ox) / 128.))), xh = min(Level->Doom64BlockmapSize[0] - 1, int(floor((right - ox) / 128.)));
	const int yl = max(0, int(floor((bottom - oy) / 128.))), yh = min(Level->Doom64BlockmapSize[1] - 1, int(floor((top - oy) / 128.)));

	auto it = Level->GetThinkerIterator<AActor>();
	AActor *other;
	while ((other = it.Next()) != nullptr)
	{
		if (other == mo || !(other->flags & MF_SOLID) || (other->flags & MF_NOBLOCKMAP) ||
			(atload && other->player != nullptr))
		{
			continue;
		}
		const int bx = int(floor((other->X() - ox) / 128.)), by = int(floor((other->Y() - oy) / 128.));
		if (bx < xl || bx > xh || by < yl || by > yh)
		{
			continue;
		}
		const double blockdist = other->radius + r;
		if (fabs(other->X() - x) < blockdist && fabs(other->Y() - y) < blockdist)
		{
			return true;
		}
	}
	return false;
}

//==========================================================================
//
// D64_RemoveIfStuck
//
//==========================================================================

AActor *D64_RemoveIfStuck(AActor *mo, const FMapThing *mt, bool atload)
{
	if (!(mo->flags & MF_SOLID) || mo->player != nullptr || !D64_IsStuck(mo, atload))
	{
		return mo;
	}

	DPrintf(DMSG_NOTIFY, "Stuck thing %s (type %d) was removed at (%d, %d)\n",
		mo->GetClass()->TypeName.GetChars(), mt->EdNum, int(mt->pos.X), int(mt->pos.Y));
	mo->ClearCounters();
	mo->Destroy();
	return nullptr;
}

//==========================================================================
//
// D64_Crunch
//
// The blood of the Kex engine: its blood thing at half the height of the
// crushed one, thrown by (P_Random - P_Random) / 16 units a tic on each
// axis, without UZDoom's blood trail and splashes. Sector special 666 deals
// 0x7fffffff (DOOM64-RE: MAXINT; Doom64EX: 99999): it kills everything, but
// for an invulnerable player, whom no damage reaches (14015ec10). UZDoom's
// telefrag damage would: one less.
//
//==========================================================================

void D64_Crunch(AActor *thing, sector_t *sector, int crush)
{
	if (sector != nullptr && D64_GetSectorSpecial(sector) == 666)
	{
		P_DamageMobj(thing, nullptr, nullptr, TELEFRAG_DAMAGE - 1, NAME_Crush);
		return;
	}
	if (crush <= 0 || (thing->Level->maptime & 3)) return;

	P_DamageMobj(thing, nullptr, nullptr, crush, NAME_Crush);
	static PClassActor *bloodclass = PClass::FindActor("Doom64Blood");
	if (bloodclass == nullptr) return;
	AActor *blood = Spawn(thing->Level, bloodclass, thing->PosPlusZ(thing->Height / 2), ALLOW_REPLACE);
	if (blood == nullptr) return;
	const int vx = D64_Random() - D64_Random();
	const int vy = D64_Random() - D64_Random();
	blood->Vel.X = vx / 16.;
	blood->Vel.Y = vy / 16.;
}
