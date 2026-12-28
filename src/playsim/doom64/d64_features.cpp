/*
** d64_features.cpp
**
** [UCZDoom] The cheats of DOOM 64: the menus "Features" and "Development".
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (menu 14002f340, values 14014f3a0, levels 14014f2a0
** and 14014f8c0, invulnerability 14017fc70, health 14014ef30, keys 14014efb0,
** weapons 14017fdb0, map 140134f30, start and end of a level 14017eb30 and
** 14017ee20), checked on a video of it, and compared with DOOM64-RE (m_main.c) and
** Doom64EX (m_menu.cc) (docs/doom64/kex/kex-notes.md, "Étape 6.6b"). Written for
** UZDoom: no code is copied.
** - Levels: MAP01, MAP02 and so on, up to the first that does not exist, without
**   MAP33, the title map. The level starts again with the first weapons.
** - Invulnerability and map stay from a level to the next, and in saved games.
** - Keys: the three colours, as a card or as a skull, whichever the map has.
** - Weapons: all of them, and 200 bullets, 50 shells, 300 cells and 50 rockets,
**   even if the player had more. The last new weapon comes up.
**
** "Development" is a hidden menu of the Kex engine, that only two secret words open
** (menu 14002ec50, values 14014e790, levels 14014e6c0 and 14014ec70, commands
** 14017fb30, 14017fbd0 and 14017eac0, tic 14017f4c0, damage 14015ec10), checked on a
** video too ("Étape 6.7b"). It has the invulnerability and the weapons of "Features",
** and:
** - demigod: the player is hurt as usual, but his health goes back to 10 when he
**   should die, without a cry (p_interaction.cpp, as Doom64EX does for its authors);
** - no clipping: that of UZDoom;
** - frozen game: only the players go on, with their weapons, their powers and what
**   hurts them; the messages, the automap and the sky too. Neither doors nor lights
**   move, unlike when UZDoom freezes a game (dthinker.cpp, p_tick.cpp). It ends with
**   the level, and is not in saved games;
** - locked monsters: what counts as a kill does not move any more, not even to die
**   (AActor::isFrozen; the same rule in Doom64EX, and in what the GEC team added to
**   DOOM64-RE). It stays until it is switched off, and in saved games;
** - levels: MAP33 as well. The screen fades out, where "Features" melts it.
**
** The look of the menus is in zscript/ui/menu/doom64_menus.zs and
** doom64_development.zs, their lines in menudef.txt. The cheats go through the network commands, as those of UZDoom, so
** that they work in a paused game and in a recorded one.
**
*/

#include "d64_features.h"
#include "d64_demo.h"

#include "actor.h"
#include "c_cvars.h"
#include "d64_menus.h"
#include "d64_password.h"
#include "d64_story.h"
#include "d_net.h"
#include "d_player.h"
#include "d_protocol.h"
#include "doomstat.h"
#include "g_level.h"
#include "g_levellocals.h"
#include "gi.h"
#include "menu.h"
#include "p_setup.h"
#include "printf.h"
#include "serializer.h"
#include "vm.h"

//==========================================================================
//
// The levels
//
//==========================================================================

enum
{
	TITLE_MAP = 33,
	CLASS_FUN = 1,
	CLASS_LOST = 3,
};

static int WarpMap = 1, NumWarpMaps;		// the choice is remembered, the same for both menus
static bool InDevelopment;					// which one is open
static bool WarpFade;

static level_info_t *WarpLevel(int map)
{
	return FindLevelInfo(FStringf("MAP%02d", map).GetChars(), false);
}

static void FindWarpMaps()
{
	for (NumWarpMaps = 0; ; NumWarpMaps++)
	{
		level_info_t *info = WarpLevel(NumWarpMaps + 1);
		if (info == nullptr || !P_CheckMapData(info->MapName.GetChars())) break;
	}
	if ((WarpMap == TITLE_MAP && !InDevelopment) || WarpMap > NumWarpMaps) WarpMap = 1;
}

// Chooses the previous (-1) or the next (1) level. False at both ends.
static bool MoveWarpMap(int step)
{
	int map = WarpMap + step;
	if (map == TITLE_MAP && !InDevelopment) map += step;
	if (step == 0 || map < 1 || map > NumWarpMaps) return false;
	WarpMap = map;
	return true;
}

DEFINE_ACTION_FUNCTION(_Doom64Features, FindLevels)
{
	PARAM_PROLOGUE;
	PARAM_BOOL(development);
	InDevelopment = development;
	FindWarpMaps();
	return 0;
}

DEFINE_ACTION_FUNCTION(_Doom64Features, MoveLevel)
{
	PARAM_PROLOGUE;
	PARAM_INT(step);
	ACTION_RETURN_BOOL(MoveWarpMap(step));
}

// Label of the line, and name of the level.
DEFINE_ACTION_FUNCTION(_Doom64Features, GetLevel)
{
	PARAM_PROLOGUE;
	level_info_t *info = WarpLevel(WarpMap);
	const int type = info != nullptr ? info->d64.ClassType : 0;
	if (numret > 0) ret[0].SetString(type == CLASS_FUN ? "$M_WARP_FUN" : type == CLASS_LOST ? "$M_WARP_LOST" : "$M_WARP_LEVEL");
	if (numret > 1) ret[1].SetString(info != nullptr ? info->LookupLevelName() : FString());
	return min(numret, 2);
}

DEFINE_ACTION_FUNCTION(_Doom64Features, Warp)
{
	PARAM_PROLOGUE;
	const level_info_t *info = WarpLevel(WarpMap);
	if (netgame || info == nullptr) return 0;
	const FString map = info->MapName;
	D64_ForgetPassword();
	M_ClearMenus();
	WarpFade = InDevelopment;
	G_DeferedInitNew(map.GetChars());
	return 0;
}

bool D64_TakeWarpFade()
{
	const bool fade = WarpFade;
	WarpFade = false;
	return fade;
}

// To see the cast unlocks the Lost Levels (14013f130).
DEFINE_ACTION_FUNCTION(_Doom64Features, ShowCast)
{
	PARAM_PROLOGUE;
	D64_UnlockLostLevels();
	M_ClearMenus();
	if (!netgame) D64_AskCast(true);
	return 0;
}

// The next demo of the title loop, or the first one again (14014e650). False if there is none.
DEFINE_ACTION_FUNCTION(_Doom64Features, TestDemos)
{
	PARAM_PROLOGUE;
	const bool found = D64_AskNextDemo(false) || D64_AskNextDemo(false);
	if (found) M_ClearMenus();
	ACTION_RETURN_BOOL(found);
}

//==========================================================================
//
// The cheats
//
//==========================================================================

bool D64_MonstersLocked;

static const int D64Cheats[] =
{
	CHT_D64INVULNERABLE, CHT_D64HEALTH, CHT_D64KEYS, CHT_D64WEAPONS, CHT_D64MAP,
	CHT_D64DEMIGOD, CHT_D64NOCLIP, CHT_D64FREEZE, CHT_D64LOCKMONSTERS,
};

DEFINE_ACTION_FUNCTION(_Doom64Features, Cheat)
{
	PARAM_PROLOGUE;
	PARAM_INT(which);
	if (netgame || which < 0 || which >= (int)countof(D64Cheats)) return 0;
	Net_WriteInt8(DEM_GENERICCHEAT);
	Net_WriteInt8(D64Cheats[which]);
	return 0;
}

DEFINE_ACTION_FUNCTION(_Doom64Features, AreMonstersLocked)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_BOOL(D64_MonstersLocked);
}

static bool Give(AActor *mo, const char *name, int amount = 0)
{
	PClassActor *type = PClass::FindActor(name);
	if (type == nullptr) return false;
	AActor *item = mo->FindInventory(type);
	const bool had = item != nullptr;
	if (!had)
	{
		type = type->GetReplacement(mo->Level);
		item = mo->FindInventory(type);
		if (item == nullptr)
		{
			mo->GiveInventoryType(type);
			item = mo->FindInventory(type);
		}
	}
	if (item != nullptr && amount > 0) item->IntVar(NAME_Amount) = amount;
	return !had;
}

static void GiveKeys(AActor *mo)
{
	static const char *const cards[] = { "Doom64BlueCard", "Doom64YellowCard", "Doom64RedCard" };
	static const char *const skulls[] = { "Doom64BlueSkull", "Doom64YellowSkull", "Doom64RedSkull" };
	for (int color = 0; color < 3; color++)
	{
		Give(mo, (mo->Level->Doom64KeySkulls & (1 << color) ? skulls : cards)[color]);
	}
}

static void GiveWeapons(AActor *mo)
{
	static const struct { const char *type; int amount; } ammo[] = { { "Clip", 200 }, { "Shell", 50 }, { "Cell", 300 }, { "RocketAmmo", 50 } };
	static const char *const weapons[] =
	{
		"Doom64Chainsaw", "Doom64Fist", "Doom64Pistol", "Doom64Shotgun", "Doom64SuperShotgun", "Doom64Chaingun",
		"Doom64RocketLauncher", "Doom64PlasmaRifle", "Doom64BFG9000", "Doom64Unmaker",
	};
	for (const auto &a : ammo) Give(mo, a.type, a.amount);
	for (const char *weapon : weapons) Give(mo, weapon);
	for (const auto &a : ammo) Give(mo, a.type, a.amount);		// a weapon comes with some
}

static void SetGodMode(player_t *player, bool on)
{
	// Nothing hurts the player in the Kex engine: the first one of UZDoom lets a telefrag through.
	player->cheats &= ~(CF_GODMODE | CF_GODMODE2);
	if (on) player->cheats |= CF_GODMODE2;
}

static void FreezeGame()
{
	const bool on = !(primaryLevel->isFrozen() & FLevelLocals::FROZEN_D64);
	for (auto Level : AllLevels())
	{
		Level->frozenstate = on ? Level->frozenstate | FLevelLocals::FROZEN_D64 : Level->frozenstate & ~FLevelLocals::FROZEN_D64;
	}
	Printf(PRINT_NONOTIFY, TEXTCOLOR_YELLOW "Game logic %s\n", on ? "frozen" : "unfrozen");
}

void D64_DoFeature(player_t *player, int cheat)
{
	AActor *mo = player->mo;
	const bool alive = mo != nullptr && player->playerstate == PST_LIVE && player->health > 0;
	const int bonuscount = player->bonuscount;

	switch (cheat)
	{
	case CHT_D64INVULNERABLE:
		SetGodMode(player, !(player->cheats & (CF_GODMODE | CF_GODMODE2)));
		break;

	case CHT_D64HEALTH:
		if (alive) player->health = mo->health = 100;
		break;

	case CHT_D64KEYS:
		if (mo != nullptr) GiveKeys(mo);
		break;

	case CHT_D64WEAPONS:
		if (alive) GiveWeapons(mo);
		break;

	case CHT_D64MAP:
		player->cheats ^= CF_D64ALLMAP;
		break;

	case CHT_D64DEMIGOD:
		player->cheats ^= CF_D64DEMIGOD;
		break;

	case CHT_D64NOCLIP:
		player->cheats = player->cheats & CF_NOCLIP ? player->cheats & ~(CF_NOCLIP | CF_NOCLIP2) : player->cheats | CF_NOCLIP;
		break;

	case CHT_D64FREEZE:
		FreezeGame();
		break;

	case CHT_D64LOCKMONSTERS:
		D64_MonstersLocked = !D64_MonstersLocked;
		break;
	}
	player->bonuscount = bonuscount;	// the screen does not flash as when something is picked up
}

void D64_SerializeFeatures(FSerializer &arc)
{
	if (!(gameinfo.flags & GI_DOOM64)) return;
	if (arc.isReading()) D64_MonstersLocked = false;	// a game saved by an older version
	arc("d64monsterslocked", D64_MonstersLocked);
}

//==========================================================================
//
// MAPINFO: the title map makes the player invulnerable as long as it lasts,
// and "Hectic" takes that away. It can be put back in the menu.
//
//==========================================================================

static void SetAllGodModes(FLevelLocals *Level, bool on)
{
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (Level->PlayerInGame(i)) SetGodMode(Level->Players[i], on);
	}
}

void D64_StartMapCheats(FLevelLocals *Level)
{
	if (Level->info->d64.ForceGodMode) SetAllGodModes(Level, true);
	else if (Level->info->d64.ClearCheats) SetAllGodModes(Level, false);
}

void D64_EndMapCheats(FLevelLocals *Level)
{
	if (Level->info != nullptr && Level->info->d64.ForceGodMode) SetAllGodModes(Level, false);
}
