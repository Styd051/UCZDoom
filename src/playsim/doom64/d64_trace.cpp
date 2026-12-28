/*
** d64_trace.cpp
**
** [UCZDoom] Trace of a DOOM 64 demo, to compare it with the original game.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** A demo only stays right if every number of the game is the one of the original at every tic
** (docs/doom64/kex/kex-notes.md, "Démos d'origine"). With d64_demotrace set to a file name, a
** demo writes them all there: the random numbers, the player, each thing and each sector.
** The same is read in the memory of the other games, by tools which are not in this
** repository; the first number that differs tells what to look at.
**
** The file is in the order of the bytes of the computer, without gaps:
** - for each tic: TraceTic, TracePlayer, then TraceThing and TraceSector as many times as
**   TraceTic says;
** - at the end: "NAME", then the number and the text of the names used, up to an empty one.
**
*/

#include "d64_trace.h"

#include <memory>

#include "actor.h"
#include "actorinlines.h"
#include "c_cvars.h"
#include "d64_random.h"
#include "d_player.h"
#include "fs_files.h"
#include "g_levellocals.h"
#include "info.h"
#include "p_pspr.h"
#include "printf.h"

CVAR(String, d64_demotrace, "", 0)

#pragma pack(push, 1)
struct TraceTic
{
	char Mark[4];
	uint32_t Word;
	int32_t Random, MRandom;
	int32_t Things, Sectors;
};

struct TracePlayer
{
	double ViewZ, ViewHeight, DeltaViewHeight, Bob;
	int32_t Thing;
	int32_t Health, Refire;
	int32_t AttackDown, UseDown;
	uint32_t ReadyWeapon, PendingWeapon;
	struct
	{
		int32_t Tics;
		uint32_t Sprite;
		int32_t Frame;
		double X, Y;
	} Sprites[2];		// the weapon and its flash; no tics: -2
};

struct TraceThing
{
	double X, Y, Z, VelX, VelY, VelZ, FloorZ, CeilingZ;
	uint32_t Class;
	uint32_t Yaw;
	int32_t Tics;
	uint32_t Sprite;
	int32_t Frame;
	int32_t Health;
	uint32_t Flags;
	int32_t MoveDir, MoveCount, ReactionTime, Threshold;
	int32_t Tid;
	int32_t Target;		// its place in the list, or -1
	double Radius, Height;
	uint32_t Id;
};

struct TraceSector
{
	double Floor, Ceiling;
};
#pragma pack(pop)

static std::unique_ptr<FileSys::FileWriter> File;
static TMap<int, bool> Names;

static uint32_t UseName(FName name)
{
	Names[name.GetIndex()] = true;
	return name.GetIndex();
}

void D64_StartTrace()
{
	D64_EndTrace();
	if (*d64_demotrace == 0) return;
	File.reset(FileSys::FileWriter::Open(d64_demotrace));
	if (File == nullptr) Printf("Cannot write %s\n", *d64_demotrace);
}

void D64_EndTrace()
{
	if (File == nullptr) return;

	File->Write("NAME", 4);
	TMap<int, bool>::Iterator it(Names);
	TMap<int, bool>::Pair *pair;
	while (it.NextPair(pair))
	{
		const char *text = FName(ENamedName(pair->Key)).GetChars();
		File->Write(&pair->Key, 4);
		File->Write(text, strlen(text) + 1);
	}
	File->Write("\0\0\0\0", 5);
	File.reset();
	Names.Clear();
}

static uint32_t TraceFlags(const AActor *mo)
{
	const bool on[] =
	{
		!!(mo->flags & MF_SOLID), !!(mo->flags & MF_SHOOTABLE), !!(mo->flags & MF_CORPSE), !!(mo->flags & MF_COUNTKILL),
		!!(mo->flags & MF_MISSILE), !!(mo->flags9 & MF9_D64SEETARGET), !!(mo->flags & MF_JUSTATTACKED), !!(mo->flags & MF_JUSTHIT),
		!!(mo->flags & MF_AMBUSH), !!(mo->flags & MF_SKULLFLY), mo->player != nullptr, !!(mo->flags & MF_NOGRAVITY),
		!!(mo->flags & MF_NOBLOCKMAP), !!(mo->flags & MF_FLOAT), !!(mo->flags & MF_DROPOFF), !!(mo->flags & MF_NOCLIP), !!(mo->flags & MF_SPECIAL),
	};
	uint32_t flags = 0;
	for (unsigned i = 0; i < countof(on); i++) flags |= on[i] << i;
	return flags;
}

void D64_TraceTic(FLevelLocals *Level, uint32_t word)
{
	if (File == nullptr) return;

	// The things of the map, but not what is carried.
	TArray<AActor *> things;
	TMap<AActor *, int> places;
	auto it = Level->GetThinkerIterator<AActor>();
	while (AActor *mo = it.Next())
	{
		if (mo->IsKindOf(NAME_Inventory) && (mo->flags & MF_NOSECTOR)) continue;
		places[mo] = things.Push(mo);
	}

	TraceTic tic = { { 'T', 'I', 'C', '2' }, word, D64_RandomIndex(), D64_MRandomIndex(), int32_t(things.Size()), int32_t(Level->sectors.Size()) };
	File->Write(&tic, sizeof(tic));

	player_t *player = Level->Players[0];
	TracePlayer view = { player->viewz, player->viewheight, player->deltaviewheight, player->bob };
	const int *place = player->mo != nullptr ? places.CheckKey(player->mo) : nullptr;
	view.Thing = place != nullptr ? *place : -1;
	view.Health = player->health;
	view.Refire = player->refire;
	view.AttackDown = player->attackdown;
	view.UseDown = player->usedown;
	view.ReadyWeapon = player->ReadyWeapon != nullptr ? UseName(player->ReadyWeapon->GetClass()->TypeName) : 0;
	view.PendingWeapon = player->PendingWeapon != nullptr && player->PendingWeapon != WP_NOCHANGE ? UseName(player->PendingWeapon->GetClass()->TypeName) : 0;
	for (auto &sprite : view.Sprites) sprite.Tics = -2;
	for (DPSprite *psp = player->psprites; psp != nullptr; psp = psp->GetNext())
	{
		if ((psp->GetID() != PSP_WEAPON && psp->GetID() != PSP_FLASH) || psp->GetState() == nullptr) continue;
		auto &sprite = view.Sprites[psp->GetID() == PSP_FLASH];
		sprite.Tics = psp->GetTics();
		memcpy(&sprite.Sprite, sprites[psp->GetState()->sprite].name, 4);
		sprite.Frame = psp->GetState()->GetFrame();
		sprite.X = psp->x;
		sprite.Y = psp->y;
	}
	File->Write(&view, sizeof(view));

	for (AActor *mo : things)
	{
		TraceThing thing = { mo->X(), mo->Y(), mo->Z(), mo->Vel.X, mo->Vel.Y, mo->Vel.Z, mo->floorz, mo->ceilingz };
		thing.Class = UseName(mo->GetClass()->TypeName);
		thing.Yaw = mo->Angles.Yaw.BAMs();
		thing.Tics = mo->tics;
		memcpy(&thing.Sprite, sprites[mo->sprite].name, 4);
		thing.Frame = mo->frame;
		thing.Health = mo->health;
		thing.Flags = TraceFlags(mo);
		thing.MoveDir = mo->movedir;
		thing.MoveCount = mo->movecount;
		thing.ReactionTime = mo->reactiontime;
		thing.Threshold = mo->threshold;
		thing.Tid = mo->tid;
		const int *target = mo->target != nullptr ? places.CheckKey(mo->target) : nullptr;
		thing.Target = target != nullptr ? *target : -1;
		thing.Radius = mo->radius;
		thing.Height = mo->Height;
		thing.Id = mo->SpawnOrder;
		File->Write(&thing, sizeof(thing));
	}

	for (auto &sec : Level->sectors)
	{
		const TraceSector planes = { sec.CenterFloor(), sec.CenterCeiling() };
		File->Write(&planes, sizeof(planes));
	}
}
