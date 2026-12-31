/*
** d64_things.cpp
**
** [UCZDoom] DOOM 64 line specials acting on things: held back things
** (224), fade out (242), infighting (93), alert (94), freeze (233) and
** silent teleport (249). Darts and tracers (202, 231) are in d64_enemy.cpp.
** Also the arrival of the player in the next map.
**
** Behaviour of the Kex engine (14017a910 and the functions it calls; see
** docs/doom64/kex/kex-notes.md, "Objets"), compared with DOOM64-RE and
** Doom64EX. Written for UZDoom: no code is copied.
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
#include "p_maputl.h"
#include <algorithm>

#include "actor.h"
#include "actorinlines.h"
#include "d_player.h"
#include "s_sound.h"
#include "g_levellocals.h"
#include "renderstyle.h"
#include "vm.h"

#include "d64_macros.h"
#include "d64_move.h"
#include "d64_things.h"

static FName NAME_D64Mo("mo"), NAME_D64Amount("amount"), NAME_D64Dest("dest"), NAME_D64Restore("restore"), NAME_D64RestoreNormal("restorenormal");

//==========================================================================
//
// D64_FindThings, D64_FindTeleportDest
//
// UZDoom's hash of the thing ids gives the newest first.
//
//==========================================================================

TArray<AActor *> D64_FindThings(FLevelLocals *Level, int tid)
{
	TArray<AActor *> things;
	auto it = Level->GetActorIterator(tid);
	while (AActor *mo = it.Next()) things.Push(mo);
	std::sort(things.begin(), things.end(), [](const AActor *a, const AActor *b) { return a->SpawnOrder < b->SpawnOrder; });
	return things;
}

AActor *D64_FindTeleportDest(FLevelLocals *Level, int tid)
{
	for (AActor *mo : D64_FindThings(Level, tid))
	{
		if (mo->IsKindOf(NAME_TeleportDest)) return mo;
	}
	return nullptr;
}

//==========================================================================
//
// D64_StartFade
//
// Creates the Doom64MobjFade of A_D64Fade (doom64shared.zs). UZDoom shows the
// opacity of a thing only with a translucent render style: an opaque thing
// gets one for the fade, and gets its normal style back once faded in.
//
//==========================================================================

void D64_StartFade(AActor *mo, int amount, int alpha, int restore)
{
	PClass *cls = PClass::FindClass("Doom64MobjFade");
	if (mo == nullptr || cls == nullptr) return;

	const bool normal = mo->RenderStyle == LegacyRenderStyles[STYLE_Normal];
	if (normal) mo->RenderStyle = LegacyRenderStyles[STYLE_Translucent];

	DThinker *fade = mo->Level->CreateThinker(cls, STAT_DEFAULT);
	fade->PointerVar<AActor>(NAME_D64Mo) = mo;
	GC::WriteBarrier(fade, mo);
	fade->IntVar(NAME_D64Amount) = amount;
	fade->IntVar(NAME_D64Dest) = alpha;
	fade->IntVar(NAME_D64Restore) = restore;
	fade->BoolVar(NAME_D64RestoreNormal) = normal;
	D64_NoteThinker(mo->Level, fade);
}

//==========================================================================
//
// Special 224: spawns the held back things (Kex engine, in 14017a910)
//
// Each thing held back by the option 0x20 whose thing id is the tag is
// spawned as at the start of the map (P_SpawnMapThing: a solid thing without
// room is removed), with the spawn sound. A Spectre comes 48 out of 255
// opaque and with SHADOW; any other thing comes from 0 by 8 each tic up to the
// opacity of its class, unhurt and not picked up until then (MF_SHOOTABLE and
// MF_SPECIAL are set back at the end, MF_SOLID stays). DOOM64-RE also takes
// away MF_SOLID from things that are not shootable; Doom64EX gives them a
// reaction time of 18 tics. The list stays: the same tag spawns them again.
//
//==========================================================================

bool D64_SpawnHeldThings(FLevelLocals *Level, int tid)
{
	PClassActor *spectre = PClass::FindActor("Doom64Spectre");
	bool done = false;
	for (unsigned i = 0; i < Level->Doom64HeldThings.Size(); i++)
	{
		if (Level->Doom64HeldThings[i].thingid != tid) continue;

		FMapThing mt = Level->Doom64HeldThings[i];
		AActor *mo = Level->SpawnMapThing(i, &mt, 0);
		if (mo == nullptr) continue;

		done = true;
		S_Sound(mo, CHAN_BODY, 0, S_FindSound("doom64/misc/spawn"), 1, ATTN_NORM);
		if (spectre != nullptr && mo->IsKindOf(spectre))
		{
			mo->Alpha = 48 / 255.;
			mo->flags |= MF_SHADOW;
		}
		else
		{
			const int restore = mo->flags & (MF_SHOOTABLE | MF_SPECIAL);
			mo->flags &= ~(MF_SHOOTABLE | MF_SPECIAL);
			const int alpha = int(mo->GetDefault()->Alpha * 255 + 0.5);
			mo->Alpha = 0;
			D64_StartFade(mo, 8, alpha, restore);
		}
	}
	return done;
}

//==========================================================================
//
// Special 242: fades out the things of a thing id (Kex engine, in 14017a910)
//
// Every thing of this thing id but the teleport destinations fades out by 8
// each tic, then is removed. It can no longer be picked up nor hurt (it
// still blocks); a thing that triggers a line on its death loses all its
// flags (the Kex engine sets them to 0): it no longer blocks, falls nor
// triggers. DOOM64-RE takes away MF_SPECIAL, MF_SOLID and MF_SHOOTABLE from
// every thing of the thing id.
//
//==========================================================================

bool D64_FadeOutThings(FLevelLocals *Level, int tid)
{
	bool done = false;
	for (AActor *mo : D64_FindThings(Level, tid))
	{
		if (mo->IsKindOf(NAME_TeleportDest)) continue;
		done = true;
		mo->flags &= ~(MF_SPECIAL | MF_SHOOTABLE);
		if (mo->flags9 & MF9_D64TRIGDEATH)
		{
			mo->flags &= ~(MF_SOLID | MF_COUNTKILL | MF_COUNTITEM);
			mo->flags |= MF_NOGRAVITY;
			mo->flags9 &= ~(MF9_D64TRIGDEATH | MF9_D64TRIGTOUCH);
		}
		D64_StartFade(mo, -8, 0, 0);
	}
	return done;
}

//==========================================================================
//
// Special 93: the things of a thing id may fight each other again (the
// option 0x200, MF5_NOINFIGHTING, is taken away). As DOOM64-RE.
//
//==========================================================================

bool D64_AllowInfighting(FLevelLocals *Level, int tid)
{
	bool done = false;
	auto it = Level->GetActorIterator(tid);
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		mo->flags5 &= ~MF5_NOINFIGHTING;
		done = true;
	}
	return done;
}

//==========================================================================
//
// Special 94: wakes the things of a thing id (Kex engine, in 14017a910)
//
// Each one with a See state that is not a corpse takes the activator as its
// target and goes to its See state at once, without its action. The Kex
// engine does nothing for an activator that is being removed, and leaves the
// corpses alone (DOOM64-RE wakes them too; Doom64EX brings them back to life).
//
//==========================================================================

bool D64_AlertThings(FLevelLocals *Level, int tid, AActor *activator)
{
	if (activator == nullptr || (activator->ObjectFlags & OF_EuthanizeMe)) return false;

	bool done = false;
	for (AActor *mo : D64_FindThings(Level, tid))
	{
		if (mo->SeeState == nullptr || (mo->flags & MF_CORPSE)) continue;
		mo->target = activator;
		mo->threshold = 0;
		mo->SetState(mo->SeeState, true);
		done = true;
	}
	return done;
}

//==========================================================================
//
// Special 233: the activator cannot move for 'tics' tics (reaction time).
//
//==========================================================================

bool D64_FreezeActivator(AActor *activator, int tics)
{
	if (activator == nullptr) return false;
	activator->reactiontime = tics;
	return true;
}

//==========================================================================
//
// D64_PlayerArrives
//
// The Kex engine makes a new thing for the player at each map (P_SpawnPlayer
// 1401631e0), as DOOM64-RE and Doom64EX. UZDoom takes the same one from map to
// map, so what the last map did to it has to end here: above all the freeze of
// special 233, which a map may ask for much longer than it lasts. The thing id
// becomes that of the start: the specials 200 and 201 look for it to give the
// view back to the player.
// The line tagged 999 runs after this, and may freeze the player again.
//
//==========================================================================

void D64_PlayerArrives(AActor *mo, const FPlayerStart *start)
{
	if (mo->Level->maptype != MAPTYPE_DOOM64) return;

	mo->reactiontime = mo->GetDefault()->reactiontime;
	mo->threshold = 0;
	mo->flags &= ~MF_JUSTATTACKED;
	mo->SetTID(start != nullptr ? start->tid : 0);
}

//==========================================================================
//
// Special 249: silent teleport (Kex engine, in 14017a910)
//
// The activator goes to the first teleport destination of this thing id,
// without fog nor freezing: a player first telefrags what is there (10000
// damage to every shootable thing within reach, which stops blocking,
// 14017e7c0), then the move does not cross lines (MF_TELEPORT), the thing
// stands on the floor, faces the destination's angle and stops.
//
//==========================================================================

bool D64_SilentTeleport(FLevelLocals *Level, int tid, AActor *activator)
{
	if (activator == nullptr) return false;

	AActor *dest = D64_FindTeleportDest(Level, tid);
	if (dest == nullptr) return false;

	const DVector2 spot = dest->Pos().XY();
	const bool exact = D64_MovesExactly(activator);
	if (activator->player != nullptr && !exact)
	{
		TArray<AActor *> victims;
		auto ti = Level->GetThinkerIterator<AActor>();
		AActor *mo;
		while ((mo = ti.Next()) != nullptr)
		{
			if (!(mo->flags & MF_SHOOTABLE)) continue;
			const double reach = activator->radius + 4 + mo->radius;
			if (fabs(mo->X() - spot.X) <= reach && fabs(mo->Y() - spot.Y) <= reach) victims.Push(mo);
		}
		for (auto mo : victims)
		{
			P_DamageMobj(mo, activator, activator, 10000, NAME_None);
			mo->flags &= ~(MF_SOLID | MF_SHOOTABLE);
		}
	}

	if (exact)
	{
		D64_TeleportTo(activator, spot);
	}
	else
	{
		activator->flags |= MF_TELEPORT;
		P_TryMove(activator, spot, false);
		activator->flags &= ~MF_TELEPORT;
	}
	activator->SetZ(activator->floorz);
	if (activator->player != nullptr)
	{
		activator->player->viewz = activator->Z() + activator->player->viewheight;
	}
	activator->Angles.Yaw = dest->Angles.Yaw;
	activator->Vel.Zero();
	activator->ClearInterpolation();
	return true;
}
