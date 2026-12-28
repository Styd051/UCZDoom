/*
** d64_specials.cpp
**
** [UCZDoom] DOOM 64 line specials.
**
** A DOOM 64 line keeps its special word (number, key, activation) as the
** UZDoom special Doom64_Special; UZDoom activates it with its own code
** (crossing, use, hitscan, repeat), and this file runs it with the rules of
** the Kex engine, which are those of DOOM64-RE (docs/doom64/kex/kex-notes.md,
** "Specials de base" and "Specials, macros et lumières"). A special of 256
** and up starts a macro (d64_macros.cpp). Written for UZDoom: no code is
** copied.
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

#include <string.h>

#include "doomdef.h"
#include "doomdata.h"
#include "p_local.h"
#include "p_spec.h"
#include "p_lnspec.h"
#include "actor.h"
#include "d_player.h"
#include "s_sound.h"
#include "g_levellocals.h"
#include "gstrings.h"
#include "printf.h"
#include "p_maputl.h"
#include "actorinlines.h"
#include "serializer_doom.h"
#include "g_mapinfo.h"
#include "vm.h"

#include "d64_sky.h"
#include "d64_defs.h"
#include "d64_copies.h"
#include "d64_demo.h"
#include "d64_doors.h"
#include "d64_lights.h"
#include "d64_macros.h"
#include "d64_things.h"
#include "d64_move.h"
#include "d64_movers.h"
#include "d64_random.h"
#include "d64_view.h"
#include "d64_specials.h"
#include "doomstat.h"
#include "c_cvars.h"

//==========================================================================
//
// Things other than players can activate a line only if it has the flag
// THINGTRIGGER, or else if it is neither secret nor locked and is one of:
// use + 1 (manual door), cross + 4, 10, 39 or 125, shoot + 2. Projectiles
// never activate lines.
//
//==========================================================================

static bool D64_MonsterMayActivate(int word, uint32_t d64flags)
{
	if (d64flags & D64_ML_THINGTRIGGER) return true;
	if ((d64flags & ML_SECRET) || (word & D64_SPECIAL_KEYS)) return false;	// ML_SECRET: same bit in DOOM 64

	const int number = word & D64_SPECIAL_NUMBER;
	return ((word & D64_SPECIAL_USE) && number == 1) ||
		((word & D64_SPECIAL_CROSS) && (number == 4 || number == 10 || number == 39 || number == 125)) ||
		((word & D64_SPECIAL_SHOOT) && number == 2);
}

//==========================================================================
//
// D64_SetLineSpecial
//
//==========================================================================

void D64_SetLineSpecial(line_t *line, int word, int tag, uint32_t d64flags)
{
	line->special = 0;
	line->activation = 0;
	line->flags &= ~(ML_REPEAT_SPECIAL | ML_FIRSTSIDEONLY | ML_MONSTERSCANACTIVATE);
	memset(line->args, 0, sizeof(line->args));

	word &= 0xFFFF;
	if ((word & D64_SPECIAL_NUMBER) == 0) return;

	line->special = Doom64_Special;
	line->args[0] = word;
	line->args[1] = tag;
	if (word & D64_SPECIAL_CROSS) line->activation |= SPAC_Cross;
	if (word & D64_SPECIAL_SHOOT) line->activation |= SPAC_Impact;
	if (word & D64_SPECIAL_USE) line->activation |= SPAC_Use;
	if (word & D64_SPECIAL_REPEAT) line->flags |= ML_REPEAT_SPECIAL;

	// TRIGGERFRONT: a crossing counts only from the front side to the back side.
	if ((d64flags & D64_ML_TRIGGERFRONT) && (word & D64_SPECIAL_CROSS)) line->flags |= ML_FIRSTSIDEONLY;

	if (D64_MonsterMayActivate(word, d64flags))
	{
		line->flags |= ML_MONSTERSCANACTIVATE;
		if (word & D64_SPECIAL_CROSS) line->activation |= SPAC_MCross;
	}
}

//==========================================================================
//
// An item of this class, of a class derived from it, or whose Species is
// this name (the DOOM 64 keys keep the name of the Doom keys as Species), as
// the locks of UZDoom check keys (a_keys.cpp).
//
//==========================================================================

static bool D64_HasItem(AActor *owner, FName name)
{
	for (AActor *item = owner->Inventory; item != nullptr; item = item->Inventory)
	{
		if (item->IsKindOf(name) || item->GetSpecies() == name) return true;
	}
	return false;
}

static void D64_PlayerMessage(AActor *player, const char *label)
{
	if (player->CheckLocalView())
	{
		const char *text = GStrings.CheckString(label);
		Printf(PRINT_LOW, "%s\n", text != nullptr ? text : label);
	}
}

//==========================================================================
//
// Keys: the card or the skull of the colour opens the line. Like the Kex
// engine, only one colour is checked (blue, else yellow, else red); without
// the key, the player gets the message of Doom64.kpf and the "oof" sound, and
// the display flashes the key: the skull if the map has one of this colour,
// else the card (Kex engine 14017e3c0; in DOOM64-RE, one skull is enough for
// the three colours).
//
//==========================================================================

struct FD64Key
{
	int bit;
	const char *card;
	const char *skull;
	const char *message;
};

static const FD64Key D64Keys[] =
{
	{ D64_SPECIAL_BLUE,		"BlueCard",		"BlueSkull",	"p_need_blue_key" },
	{ D64_SPECIAL_YELLOW,	"YellowCard",	"YellowSkull",	"p_need_yellow_key" },
	{ D64_SPECIAL_RED,		"RedCard",		"RedSkull",		"p_need_red_key" },
};

static bool D64_CheckKeys(AActor *player, int word)
{
	for (const auto &key : D64Keys)
	{
		if (!(word & key.bit)) continue;
		if (D64_HasItem(player, key.card) || D64_HasItem(player, key.skull)) return true;

		D64_PlayerMessage(player, key.message);
		S_Sound(player, CHAN_VOICE, 0, "*usefail", 1, ATTN_NORM);

		const int color = int(&key - D64Keys);
		if (player->IsKindOf(NAME_PlayerPawn))
		{
			IFVM(PlayerPawn, D64KeyRefused)
			{
				CallVM<void>(func, player, color + (player->Level->Doom64KeySkulls & (1 << color) ? 3 : 0));
			}
		}
		return false;
	}
	return true;
}

//==========================================================================
//
// Artifact switches (specials 90, 91 and 92)
//
// Kex engine (1401624f0): a player without the first, second or third
// artifact gets the message $p_need_artifact of Doom64.kpf, without a sound.
// With it, the first line whose tag is this tag + 1 is run as if the player
// had used it, whatever its own activation (D64_UseSpecialLine). DOOM64-RE
// checks the first artifact for all three switches and plays the "oof"
// sound; Doom64EX is like Kex. Things that are not players do nothing (the
// Kex engine would crash), nor does a missing line (Kex reads line -1).
//
//==========================================================================

static line_t *D64_FindLineByTag(FLevelLocals *Level, int tag)
{
	for (auto &line : Level->lines)
	{
		if (Level->LineHasId(&line, tag)) return &line;
	}
	return nullptr;
}

static bool D64_ArtifactSwitch(FLevelLocals *Level, AActor *activator, int tag, int artifact)
{
	static const char *const artifacts[] = { "Doom64Artifact1", "Doom64Artifact2", "Doom64Artifact3" };

	if (activator == nullptr || activator->player == nullptr) return false;
	if (!D64_HasItem(activator, artifacts[artifact]))
	{
		D64_PlayerMessage(activator, "p_need_artifact");
		return false;
	}

	line_t *target = D64_FindLineByTag(Level, tag + 1);
	return target != nullptr && D64_UseSpecialLine(Level, target, activator);
}

//==========================================================================
//
// Teleport (specials 39 and 125)
//
// To the TeleportDest (type 14) whose tid is the tag of the line, only for
// a thing that crossed the line from the front to the back. Fog at both
// ends, half-way up the thing (20 units in front of the destination); a
// player is frozen for 9 tics and telefrags. Kex engine (14017e880) and
// DOOM64-RE (EV_Teleport). The Kex engine checks again with half the speed
// for fast players (p_fixlineskips, d64_move.cpp).
//
//==========================================================================

static bool D64_Teleport(FLevelLocals *Level, line_t *line, AActor *thing, int tag)
{
	if (thing == nullptr || (thing->flags & MF_MISSILE)) return false;
	const bool exact = D64_MovesExactly(thing);
	if (line != nullptr && (exact ? D64_CrossedSide(thing, line) : P_PointOnLineSide(thing->Pos().XY(), line)) == 0) return false;	// still in front

	AActor *dest;
	auto it = Level->GetActorIterator(tag);
	while ((dest = it.Next()) != nullptr)
	{
		if (dest->IsKindOf(NAME_TeleportDest)) break;
	}
	if (dest == nullptr) return false;

	const DVector3 oldpos = thing->Pos();
	const double halfheight = thing->GetDefault()->Height / 2;
	const DVector2 destpos = dest->Pos().XY();
	const sector_t *destsec = Level->PointInSector(destpos);
	if (exact ? !D64_TeleportPlayer(thing, destpos) : !P_TeleportMove(thing, DVector3(destpos, destsec->floorplane.ZatPoint(destpos)), thing->player != nullptr)) return false;
	thing->SetZ(thing->floorz);

	Spawn(Level, "TeleportFog", DVector3(oldpos.XY(), oldpos.Z + halfheight), ALLOW_REPLACE);
	Spawn(Level, "TeleportFog", DVector3(destpos + dest->Angles.Yaw.ToVector(20), thing->Z() + halfheight), ALLOW_REPLACE);

	thing->Angles.Yaw = dest->Angles.Yaw;
	thing->Vel.Zero();
	thing->ClearInterpolation();
	if (thing->player != nullptr)
	{
		thing->reactiontime = 9;
		thing->player->viewz = thing->Z() + thing->player->viewheight;
	}
	return true;
}

//==========================================================================
//
// Exits (specials 52 and 124)
//
// The level ends after the exitdelay of its MAPINFO entry (15 tics, 120
// for two maps), on the next map (52) or on the map whose number is the tag
// (124). Kex engine: delay thinker and 14017f330.
//
//==========================================================================

class DDoom64ExitDelay : public DThinker
{
	DECLARE_CLASS(DDoom64ExitDelay, DThinker)
public:
	void Construct(int tics, int map, bool secret)
	{
		m_Tics = tics;
		m_Map = map;
		m_Secret = secret;
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("tics", m_Tics)
			("map", m_Map)
			("secret", m_Secret);
	}

	void Tick() override
	{
		if (--m_Tics > 0) return;
		const level_info_t *info = FindLevelByNum(m_Map);
		if (info == nullptr)
		{
			DPrintf(DMSG_NOTIFY, "DOOM 64 exit to map %d, which does not exist: end of the game\n", m_Map);
			Level->ChangeLevel("", 0, 0);
		}
		else
		{
			DPrintf(DMSG_NOTIFY, "DOOM 64 %s exit to %s\n", m_Secret ? "secret" : "normal", info->MapName.GetChars());
			Level->flags3 |= m_Secret ? LEVEL3_EXITSECRETUSED : LEVEL3_EXITNORMALUSED;
			Level->ChangeLevel(info->MapName.GetChars(), 0, 0);
		}
		Destroy();
	}

	int m_Tics;
	int m_Map;
	bool m_Secret;
};

IMPLEMENT_CLASS(DDoom64ExitDelay, false, false)

static bool D64_Exit(FLevelLocals *Level, int map, bool secret)
{
	Level->CreateThinker<DDoom64ExitDelay>(Level->info->d64.ExitDelay, map, secret);
	return true;
}

static uint32_t D64_LineFlags(FLevelLocals *Level, const line_t *line)
{
	if (line == nullptr) return 0;
	const unsigned index = line->Index();
	return index < Level->Doom64LineFlags.Size() ? Level->Doom64LineFlags[index] : 0;
}

//==========================================================================
//
// Special 240 (Kex engine 14017a910, case 0xf0)
//
// Among the lines of the tag whose special number is not this one's (240),
// one drawn at random (P_Random % count) is used by the activator, with its
// own special, switch and repeat. Succeeds when there is such a line,
// whatever that line does. DOOM64-RE keeps 16 lines at most and does nothing
// while a macro runs; the Kex engine has neither limit.
//
//==========================================================================

static bool D64_RandomLineTrigger(FLevelLocals *Level, int word, int tag, AActor *activator)
{
	TArray<line_t *> candidates;
	for (auto &other : Level->lines)
	{
		if (Level->GetFirstLineId(&other) != tag) continue;
		const int otherword = other.special == Doom64_Special ? other.args[0] : 0;
		if ((otherword ^ word) & D64_SPECIAL_NUMBER) candidates.Push(&other);
	}
	if (candidates.Size() == 0) return false;
	D64_UseSpecialLine(Level, candidates[D64_Random() % candidates.Size()], activator);
	return true;
}

//==========================================================================
//
// Special 253 (Kex engine 14017a910, case 0xfd): unlocks the Features menu
// (its cvar g_unlockfeatures), except during a demo; the menu comes with the
// DOOM 64 menus (phase 6).
//
//==========================================================================

CVAR(Bool, d64_unlockfeatures, false, CVAR_ARCHIVE)

static bool D64_UnlockFeatures()
{
	if (!demoplayback && !D64_IsDemo()) d64_unlockfeatures = true;
	return true;
}

//==========================================================================
//
// D64_IsKnownSpecial
//
// The special numbers of the Kex engine's P_UseSpecialLine (14017a910, the
// cases of its switch), each run by D64_RunSpecial. The Kex engine does
// nothing with any other number but print "Unknown Special" in its console.
//
//==========================================================================

static const uint8_t D64KexSpecials[] =
{
	1, 2, 3, 4, 5, 6, 8, 10, 16, 17, 19, 22, 25, 30, 31, 36, 37, 38, 39, 43, 44,
	52, 53, 54, 56, 57, 58, 59, 66, 67, 90, 91, 92, 93, 94, 100, 108, 109, 110,
	117, 118, 119, 121, 122, 123, 124, 125, 141,
	200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 212, 214,
	218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233,
	234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249,
	250, 251, 252, 253, 254,
};

bool D64_IsKnownSpecial(int number)
{
	for (const int known : D64KexSpecials)
	{
		if (known == number) return true;
	}
	return false;
}

//==========================================================================
//
// D64_RunSpecial
//
// 'd64flags' are the DOOM 64 flags of the line: those of the line now, or,
// for a macro, those of the line that started it when it started (the Kex
// engine runs the macros with a copy of that line).
//
//==========================================================================

static bool D64_RunSpecial(FLevelLocals *Level, line_t *line, uint32_t d64flags, AActor *activator, int word, int tag)
{
	const int number = word & D64_SPECIAL_NUMBER;
	if (number == 0) return false;

	if (activator != nullptr && activator->player == nullptr)
	{
		if (activator->flags & MF_MISSILE) return false;
		if (!D64_MonsterMayActivate(word, d64flags)) return false;
	}
	else if (activator != nullptr)
	{
		if (!D64_CheckKeys(activator, word)) return false;
	}

	// 256 and up: macro number - 256
	if (number & D64_SPECIAL_MACRO) return D64_StartMacro(Level, line, activator, number - D64_SPECIAL_MACRO);

	// Kex engine: the whole special word in the console, nothing done (not on the screen here either).
	if (!D64_IsKnownSpecial(number))
	{
		Printf(PRINT_NONOTIFY, "P_UseSpecialLine: Unknown Special: %d\n", (int16_t)word);
		return false;
	}

	switch (number)
	{
	case 1:		// manual door: open, wait, close
	case 31:	// manual door: open
	case 117:	// fast manual door: open, wait, close
	case 118:	// fast manual door: open
		return D64_ManualDoor(Level, line, activator, number);

	case 2:		return D64_DoDoor(Level, tag, DDoom64Door::doorOpen);
	case 3:		return D64_DoDoor(Level, tag, DDoom64Door::doorClose);
	case 4:		return D64_DoDoor(Level, tag, DDoom64Door::doorNormal);
	case 16:	return D64_DoDoor(Level, tag, DDoom64Door::doorClose30ThenOpen);
	case 108:	return D64_DoDoor(Level, tag, DDoom64Door::doorBlazeRaise);
	case 109:	return D64_DoDoor(Level, tag, DDoom64Door::doorBlazeOpen);
	case 110:	return D64_DoDoor(Level, tag, DDoom64Door::doorBlazeClose);

	// Teleports: 39 never counts as done (never cleared, no switch), 125 is for monsters only.
	case 39:
		D64_Teleport(Level, line, activator, tag);
		return false;
	case 125:
		return activator != nullptr && activator->player == nullptr && D64_Teleport(Level, line, activator, tag);

	// Artifact switches
	case 90:
	case 91:
	case 92:
		return D64_ArtifactSwitch(Level, activator, tag, number - 90);

	// Exits
	case 52:	return D64_Exit(Level, Level->levelnum + 1, false);
	case 124:	return D64_Exit(Level, tag, true);

	// Floors (speed 3 units per tic, turbo 12)
	case 5:		return D64_DoFloor(Level, line, tag, DDoom64Floor::floorRaiseToLowestCeiling, 3);
	case 19:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorLowerToHighest, 3);
	case 30:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorRaiseToTexture, 3);
	case 36:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorTurboLower, 12);
	case 37:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorLowerAndChange, 3);
	case 38:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorLowerToLowest, 3);
	case 56:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorRaiseAndCrush, 3);
	case 58:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorRaise24, 3);
	case 59:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorRaise24AndChange, 3);
	case 119:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorRaiseToNearest, 3);

	// Stairs
	case 8:		return D64_BuildStairs(Level, tag, 8, 1.5);
	case 100:	return D64_BuildStairs(Level, tag, 16, 6);

	// Ceilings and crushers (speed 2 units per tic, fast 4)
	case 6:		return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilFastCrushAndRaise, 4);
	case 25:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilCrushAndRaise, 2);
	case 43:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilLowerToFloor, 2);
	case 44:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilLowerAndCrush, 2);
	case 57:	return D64_CeilingCrushStop(Level, tag);
	case 141:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilSilentCrushAndRaise, 4);

	// Platforms
	case 10:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platDownWaitUpStay, 0);
	case 22:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platRaiseToNearestAndChange, 0);
	case 53:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platPerpetualRaise, 0);
	case 54:	return D64_StopPlat(Level, tag);
	case 66:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platRaiseAndChange, 24);
	case 67:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platRaiseAndChange, 32);
	case 121:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platBlazeDWUS, 0);
	case 122:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platUpWaitDownStay, 0);
	case 123:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platBlazeUWDS, 0);

	// Cameras and quake (d64_view.cpp), random line, Features menu
	case 200:	return D64_SetAimCamera(Level, activator, tag, true);
	case 201:	return D64_SetAimCamera(Level, activator, tag, false);
	case 243:	return D64_SetMovingCamera(Level, activator, tag);
	case 225:	return D64_StartQuake(Level, tag);
	case 240:	return D64_RandomLineTrigger(Level, word, tag, activator);
	case 253:	return D64_UnlockFeatures();

	// 254: the logo of the title map (MAP33). The Kex engine starts the fade-in of the sky's
	// background image (its SKYDEFS flag "fadeinbackground", + 8 a tic up to 255, d64_sky.cpp),
	// and the special fails.
	case 254:	return D64_StartSkyFade(Level);

	// Lights (d64_lights.cpp)
	case 17:	return D64_StartLightStrobing(Level, tag);
	case 234:	return D64_ChangeLightByTag(Level, tag);
	case 235:	return D64_DoSectorLightChange(Level, tag);

	// Sector colours set by the macro integer, and copies between lines or sectors (d64_copies.cpp)
	case 205:	return D64_ModifySectorColor(Level, tag, D64_LIGHT_FLOOR);
	case 206:	return D64_ModifySectorColor(Level, tag, D64_LIGHT_CEILING);
	case 207:	return D64_ModifySectorColor(Level, tag, D64_LIGHT_THING);
	case 208:	return D64_ModifySectorColor(Level, tag, D64_LIGHT_UPPERWALL);
	case 209:	return D64_ModifySectorColor(Level, tag, D64_LIGHT_LOWERWALL);
	case 218:	return D64_ModifyLine(Level, tag, D64_MODL_FLAGS);
	case 219:	return D64_ModifyLine(Level, tag, D64_MODL_TEXTURES);
	case 230:	return D64_ModifyLine(Level, tag, D64_MODL_SPECIAL);
	case 220:	return D64_ModifySector(Level, tag, D64_MODS_FLAGS);
	case 221:	return D64_ModifySector(Level, tag, D64_MODS_SPECIAL);
	case 222:	return D64_ModifySector(Level, tag, D64_MODS_LIGHTS);
	case 223:	return D64_ModifySector(Level, tag, D64_MODS_FLATS);

	// Things (d64_things.cpp)
	case 93:	return D64_AllowInfighting(Level, tag);
	case 94:	return D64_AlertThings(Level, tag, activator);
	case 202:	return D64_SpawnTrapMissile(Level, tag, false, activator);
	case 224:	return D64_SpawnHeldThings(Level, tag);
	case 231:	return D64_SpawnTrapMissile(Level, tag, true, activator);
	case 233:	return D64_FreezeActivator(activator, tag);
	case 242:	return D64_FadeOutThings(Level, tag);
	case 249:	return D64_SilentTeleport(Level, tag, activator);

	// Moved by the macro integer (special 204). Instant: 8192 units per tic for
	// ceilings and 12288 for floors in the Kex engine (4096 in DOOM64-RE).
	case 210:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilCustom, 2);
	case 212:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorCustom, 3);
	case 214:	return D64_SplitSector(Level, tag, true);
	case 226:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilCustom, 8);
	case 227:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilCustom, 8192);
	case 228:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorCustom, 12);
	case 229:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorCustom, 12288);
	case 232:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilCrushAndRaiseOnce, 8);
	case 236:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platCustomDownUp, 0);
	case 237:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platCustomDownUpFast, 0);
	case 238:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platCustomUpDown, 0);
	case 239:	return D64_DoPlat(Level, line, tag, DDoom64Plat::platCustomUpDownFast, 0);
	case 241:	return D64_SplitSector(Level, tag, false);
	case 244:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorCustomToHeight, 12288);
	case 245:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilCustomToHeight, 8192);
	case 247:	return D64_DoFloor(Level, line, tag, DDoom64Floor::floorCustomToHeight, 3);
	case 252:	return D64_DoCeiling(Level, tag, DDoom64Ceiling::ceilCustomToHeight, 2);

	// Macros (d64_macros.cpp)
	case 203:	return D64_Delay(Level, tag);
	case 204:	return D64_SetMacroInteger(tag);
	case 246:	return D64_RestartMacro(Level, tag);
	case 248:	return D64_SuspendMacro(Level);
	case 250:	return D64_ToggleMacro(Level, tag, true);
	case 251:	return D64_ToggleMacro(Level, tag, false);

	default:	// a number of D64KexSpecials without its case here
		Printf("DOOM 64 special %d is not handled\n", number);
		return false;
	}
}

//==========================================================================
//
// D64_ExecuteLineSpecial
//
//==========================================================================

bool D64_ExecuteLineSpecial(FLevelLocals *Level, line_t *line, AActor *activator, int word, int tag)
{
	return D64_RunSpecial(Level, line, D64_LineFlags(Level, line), activator, word, tag);
}

//==========================================================================
//
// D64_RunMacroRecord
//
// A record of a macro, run as the Kex engine runs it: P_UseSpecialLine on
// its copy of the line that started the macro, with the record's special
// and tag. When the record's special word has use or shoot (none in the
// maps), the switch of that line turns.
//
//==========================================================================

bool D64_RunMacroRecord(FLevelLocals *Level, line_t *line, uint32_t d64flags, AActor *activator, int word, int tag)
{
	word &= 0xFFFF;
	if (!D64_RunSpecial(Level, line, d64flags, activator, word, tag)) return false;
	if (line != nullptr && (word & (D64_SPECIAL_USE | D64_SPECIAL_SHOOT)))
	{
		P_ChangeSwitchTexture(line->sidedef[0], (word & D64_SPECIAL_REPEAT) != 0, line->special);
	}
	return true;
}

//==========================================================================
//
// D64_UseSpecialLine
//
// A line run by a trigger, an artifact switch or a queued trigger, whatever
// its own activation, as the Kex engine's P_UseSpecialLine (14017a910): its
// special with the rules of the activator (keys for a player; the rules of
// the monsters for any other thing: THINGTRIGGER, or the few specials they
// may use), then, if it did something, its switch if it is a use or shoot
// line, and its special is cleared unless it repeats. Returns true when the
// special did something, as the Kex engine (DOOM64-RE returns true for any
// special it knows).
//
//==========================================================================

bool D64_UseSpecialLine(FLevelLocals *Level, line_t *line, AActor *activator)
{
	if (line == nullptr || line->special != Doom64_Special) return false;

	// Without an activator (a queued trigger whose thing is gone), the first player, as the Kex engine.
	if (activator == nullptr && Level->PlayerInGame(0)) activator = Level->Players[0]->mo;

	const int word = line->args[0];
	if (!D64_ExecuteLineSpecial(Level, line, activator, word, line->args[1])) return false;

	const bool repeat = (line->flags & ML_REPEAT_SPECIAL) != 0;
	if (word & (D64_SPECIAL_USE | D64_SPECIAL_SHOOT))
	{
		P_ChangeSwitchTexture(line->sidedef[0], repeat, line->special);
	}
	if (!repeat) line->special = 0;
	return true;
}

//==========================================================================
//
// D64_ActivateLineByTag
//
// Kex engine P_ActivateLineByTag (14017a8c0): D64_UseSpecialLine on the
// first line whose tag is 'tag' (tag 0 included). True when no line has this
// tag, as in Doom64EX; DOOM64-RE returns false, and its triggers then wait
// in the macro queue.
//
//==========================================================================

bool D64_ActivateLineByTag(FLevelLocals *Level, int tag, AActor *activator)
{
	line_t *line = D64_FindLineByTag(Level, tag);
	return line == nullptr || D64_UseSpecialLine(Level, line, activator);
}

//==========================================================================
//
// D64_RunTrigger / D64TouchTrigger
//
// Triggers on touch and on death (Kex engine 14015de30 and 14015b2d0): the
// line whose tag is the thing id, with the toucher or the dead thing as its
// activator. When that line does nothing, the Kex engine keeps the thing id
// and the activator in the queue of the macros (4 places), run when the
// current macro ends (d64_macros.cpp).
//
// D64TouchTrigger, for the pickups with D64TRIGTOUCH (Inventory.Touch) and
// the trigger item 89: nothing for thing id 0 (Kex engine and Doom64EX;
// DOOM64-RE has no such test).
//
//==========================================================================

void D64_RunTrigger(FLevelLocals *Level, int tid, AActor *activator)
{
	if (!D64_ActivateLineByTag(Level, tid, activator))
	{
		D64_QueueTrigger(Level, activator, tid);
	}
}

DEFINE_ACTION_FUNCTION(AActor, D64TouchTrigger)
{
	PARAM_PROLOGUE;
	PARAM_INT(tid);
	PARAM_OBJECT(toucher, AActor);

	if (tid != 0 && toucher != nullptr)
	{
		D64_RunTrigger(toucher->Level, tid, toucher);
	}
	return 0;
}
