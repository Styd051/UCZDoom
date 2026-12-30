/*
** d64_debug.cpp
**
** [UCZDoom] Console commands to inspect DOOM 64 levels.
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

#include "c_dispatch.h"
#include "g_levellocals.h"
#include "printf.h"
#include "texturemanager.h"
#include "d_main.h"
#include "d_player.h"
#include "doomstat.h"
#include "p_spec.h"
#include "p_local.h"
#include "p_checkposition.h"
#include "actor.h"
#include "filesystem.h"
#include "s_sound.h"
#include "d64_copies.h"
#include "d64_defs.h"
#include "d64_random.h"
#include "d64_textures.h"
#include "d64_macros.h"
#include "d64_lights.h"
#include "d64_specials.h"

static FString TexName(FTextureID id)
{
	if (!id.isValid()) return "-";
	auto tex = TexMan.GetGameTexture(id);
	return tex ? FString(tex->GetName().GetChars()) : FString("?");
}

//==========================================================================
//
// d64_line <number>
//
// Shows what the level holds for a line: flags, sides and their textures,
// and the segs the node builder made for it.
//
//==========================================================================

CCMD(d64_line)
{
	auto Level = primaryLevel;
	if (argv.argc() < 2 || Level == nullptr)
	{
		Printf("Usage: d64_line <line number>\n");
		return;
	}
	const unsigned n = (unsigned)atoi(argv[1]);
	if (n >= Level->lines.Size())
	{
		Printf("Line %u does not exist (%u lines).\n", n, Level->lines.Size());
		return;
	}

	const line_t &line = Level->lines[n];
	Printf("Line %u: (%g, %g) - (%g, %g), flags %08x, flags2 %08x, special %d\n", n,
		line.v1->fX(), line.v1->fY(), line.v2->fX(), line.v2->fY(), line.flags, line.flags2, line.special);
	if (n < Level->Doom64LineFlags.Size()) Printf("  DOOM 64 flags %08x\n", Level->Doom64LineFlags[n]);
	if (line.special != 0)
	{
		Printf("  args %d, %d, %d, %d, %d, activation %04x\n", line.args[0], line.args[1], line.args[2],
			line.args[3], line.args[4], line.activation);
	}

	for (int i = 0; i < 2; i++)
	{
		const side_t *side = line.sidedef[i];
		if (side == nullptr) continue;
		Printf("  side %d (#%d): sector %d, top %s, mid %s, bottom %s, flags %04x, offsets %g %g\n", i, side->Index(), side->sector->Index(),
			TexName(side->GetTexture(side_t::top)).GetChars(), TexName(side->GetTexture(side_t::mid)).GetChars(),
			TexName(side->GetTexture(side_t::bottom)).GetChars(), side->Flags, side->GetTextureXOffset(side_t::mid),
			side->GetTextureYOffset(side_t::mid));
		Printf("    DOOM 64 textures: top %s, mid %s, bottom %s\n",
			Doom64Textures.Name(D64_GetSideTexture(side, side_t::top)).GetChars(),
			Doom64Textures.Name(D64_GetSideTexture(side, side_t::mid)).GetChars(),
			Doom64Textures.Name(D64_GetSideTexture(side, side_t::bottom)).GetChars());
		const sector_t *front = side->sector, *back = i == 0 ? line.backsector : line.frontsector;
		if (back != nullptr && side->GetTexture(side_t::mid).isValid())
		{
			double top, bottom;
			D64_MiddleRange(side, front->GetTexture(sector_t::ceiling) == skyflatnum && back->GetTexture(sector_t::ceiling) == skyflatnum,
				front->CenterCeiling(), front->CenterFloor(), back->CenterCeiling(), back->CenterFloor(), top, bottom);
			Printf("    middle drawn from %g to %g\n", bottom, top);
		}
	}

	int count = 0;
	for (auto &seg : Level->segs)
	{
		if (seg.linedef != &line) continue;
		count++;
		Printf("  seg %d: side #%d, front %d, back %d, subsector %d (render sector %d)\n", seg.Index(),
			seg.sidedef ? seg.sidedef->Index() : -1, seg.frontsector ? seg.frontsector->Index() : -1,
			seg.backsector ? seg.backsector->Index() : -1, seg.Subsector ? seg.Subsector->Index() : -1,
			seg.Subsector && seg.Subsector->render_sector ? seg.Subsector->render_sector->Index() : -1);
	}
	Printf("  %d seg(s)\n", count);
}

//==========================================================================
//
// d64_activate <line number> [use|cross|shoot]
//
// Activates a line as if the player had used, crossed or shot it (cheat).
// Used by the automatic tests.
//
//==========================================================================

//==========================================================================
//
// d64_special <number> <tag> [macro integer] [line]: runs a DOOM 64 special
// as a macro would, with the console player as activator (tests).
//
//==========================================================================

CCMD(d64_special)
{
	auto Level = primaryLevel;
	if (argv.argc() < 3 || Level == nullptr)
	{
		Printf("Usage: d64_special <number> <tag> [macro integer] [line]\n");
		return;
	}
	if (CheckCheatmode()) return;

	if (argv.argc() > 3) D64_SetMacroInteger(atoi(argv[3]));
	line_t *line = nullptr;
	if (argv.argc() > 4)
	{
		const unsigned n = (unsigned)atoi(argv[4]);
		if (n < Level->lines.Size()) line = &Level->lines[n];
	}
	const bool done = D64_ExecuteLineSpecial(Level, line, players[consoleplayer].mo, atoi(argv[1]), atoi(argv[2]));
	Printf("DOOM 64 special %s, tag %s, macro integer %d: %s\n", argv[1], argv[2], D64_MacroInteger(), done ? "done" : "nothing");
}

CCMD(d64_activate)
{
	auto Level = primaryLevel;
	if (argv.argc() < 2 || Level == nullptr)
	{
		Printf("Usage: d64_activate <line number> [use|cross|shoot]\n");
		return;
	}
	if (CheckCheatmode()) return;

	const unsigned n = (unsigned)atoi(argv[1]);
	AActor *mo = players[consoleplayer].mo;
	if (n >= Level->lines.Size() || mo == nullptr)
	{
		Printf("Line %u does not exist (%u lines).\n", n, Level->lines.Size());
		return;
	}
	int type = SPAC_Use;
	if (argv.argc() > 2)
	{
		if (!stricmp(argv[2], "cross")) type = SPAC_Cross;
		else if (!stricmp(argv[2], "shoot")) type = SPAC_Impact;
	}
	line_t &line = Level->lines[n];
	const int special = line.special;
	P_ActivateLine(&line, mo, 0, type);
	Printf("Line %u: special %d -> %d, player at (%g, %g, %g) angle %g\n", n, special, line.special,
		mo->X(), mo->Y(), mo->Z(), mo->Angles.Yaw.Degrees());
	if (line.backsector != nullptr)
	{
		const sector_t *sec = line.backsector;
		Printf("  back sector %d: floor %g, ceiling %g%s\n", sec->Index(), sec->CenterFloor(), sec->CenterCeiling(),
			sec->ceilingdata != nullptr || sec->floordata != nullptr ? ", moving" : "");
	}
}

//==========================================================================
//
// d64_viewline <line number> [distance]
//
// Puts the player in front of a line, facing its middle (cheat). Used to
// take screenshots at the same place as in the Kex engine.
//
//==========================================================================

CCMD(d64_viewline)
{
	auto Level = primaryLevel;
	if (argv.argc() < 2 || Level == nullptr)
	{
		Printf("Usage: d64_viewline <line number> [distance]\n");
		return;
	}
	if (CheckCheatmode()) return;

	const unsigned n = (unsigned)atoi(argv[1]);
	AActor *mo = players[consoleplayer].mo;
	if (n >= Level->lines.Size() || mo == nullptr)
	{
		Printf("Line %u does not exist (%u lines).\n", n, Level->lines.Size());
		return;
	}
	const double distance = argv.argc() > 2 ? atof(argv[2]) : 64.;
	const line_t &line = Level->lines[n];
	const DVector2 dir = line.Delta().Unit();
	const DVector2 front(dir.Y, -dir.X);
	const DVector2 pos = line.v1->fPos() + line.Delta() / 2 + front * distance;
	const sector_t *sec = Level->PointInSector(pos);
	P_TeleportMove(mo, DVector3(pos, sec->floorplane.ZatPoint(pos)), false);
	mo->Angles.Yaw = (-front).Angle();
	mo->Angles.Pitch = nullAngle;
	mo->Vel.Zero();
	Printf("Line %u viewed from (%g, %g)\n", n, pos.X, pos.Y);
}

//==========================================================================
//
// d64_sector <sector number>
//
// Shows the floor and ceiling heights of a sector and its mover, if any.
//
//==========================================================================

CCMD(d64_sector)
{
	auto Level = primaryLevel;
	if (argv.argc() < 2 || Level == nullptr)
	{
		Printf("Usage: d64_sector <sector number>\n");
		return;
	}
	const unsigned n = (unsigned)atoi(argv[1]);
	if (n >= Level->sectors.Size())
	{
		Printf("Sector %u does not exist (%u sectors).\n", n, Level->sectors.Size());
		return;
	}
	const sector_t &sec = Level->sectors[n];
	const DObject *mover = sec.ceilingdata != nullptr ? (const DObject *)sec.ceilingdata.Get() : (const DObject *)sec.floordata.Get();
	Printf("Sector %u: floor %g (%s), ceiling %g, special %d, light %d, mover %s, floor colour %06x\n", n, sec.CenterFloor(),
		TexName(sec.GetTexture(sector_t::floor)).GetChars(), sec.CenterCeiling(), D64_GetSectorSpecial(&sec), D64_GetSectorLight(&sec),
		mover != nullptr ? mover->GetClass()->TypeName.GetChars() : "-", (uint32_t)sec.SpecialColors[sector_t::floor] & 0xffffff);
	Printf("  DOOM 64 flags %04x, floor offsets %g %g, ceiling offsets %g %g\n",
		n < Level->Doom64SectorFlags.Size() ? Level->Doom64SectorFlags[n] : 0,
		sec.GetXOffset(sector_t::floor), sec.GetYOffset(sector_t::floor), sec.GetXOffset(sector_t::ceiling),
		sec.GetYOffset(sector_t::ceiling));
	const auto &lights = Level->Doom64SectorLights;
	auto light = [&](int k) { const unsigned slot = n * D64_NUMSECTORLIGHTS + k; return slot < lights.Size() ? (int)lights[slot] : -1; };
	Printf("  light table entries: floor %d, ceiling %d, things %d, upper walls %d, lower walls %d; ceiling %s\n",
		light(D64_LIGHT_FLOOR), light(D64_LIGHT_CEILING), light(D64_LIGHT_THING), light(D64_LIGHT_UPPERWALL),
		light(D64_LIGHT_LOWERWALL), TexName(sec.GetTexture(sector_t::ceiling)).GetChars());
}

//==========================================================================
//
// d64_player
//
// Shows where the player is, the speed, the direction and whether the player
// stands on the floor of the sector (as the DOOM 64 sector effects require),
// the eye height, bobbing and view recoil, and the compatibility settings
// that mapinfo/doom64.txt gives the DOOM 64 maps.
//
//==========================================================================

CCMD(d64_player)
{
	AActor *mo = players[consoleplayer].mo;
	if (mo == nullptr) return;
	const sector_t *sec = mo->Sector;
	Printf("Player at (%g, %g, %g), speed (%g, %g, %g), angle %g, pitch %g, sector %d%s\n", mo->X(), mo->Y(), mo->Z(),
		mo->Vel.X, mo->Vel.Y, mo->Vel.Z, mo->Angles.Yaw.Degrees(), mo->Angles.Pitch.Degrees(), sec->Index(),
		mo->isAtZ(sec->floorplane.ZatPoint(mo)) ? ", on its floor" : "");
	const player_t *player = mo->player;
	if (player != nullptr)
	{
		Printf("  view z %g (height %g, delta %g, bob %g), view pitch offset %g, %s\n", player->viewz, player->viewheight,
			player->deltaviewheight, player->bob, mo->ViewAngles.Pitch.Degrees(),
			player->playerstate == PST_DEAD ? "dead" : "alive");
	}
	const auto compat = mo->Level->i_compatflags;
	Printf("Things infinitely tall: %s, drops not tossed: %s\n", (compat & COMPATF_NO_PASSMOBJ) ? "yes" : "no",
		(compat & COMPATF_NOTOSSDROPS) ? "yes" : "no");
	const AActor *camera = player != nullptr ? player->camera.Get() : nullptr;
	if (camera != nullptr && camera != mo)
	{
		Printf("  view from %s (thing id %d) at (%g, %g, %g), angle %g, pitch %g\n", camera->GetClass()->TypeName.GetChars(),
			camera->tid, camera->X(), camera->Y(), camera->Z(), camera->Angles.Yaw.Degrees(), camera->Angles.Pitch.Degrees());
	}
}

//==========================================================================
//
// d64_recoil
//
// Gives the DOOM 64 player the view recoil of a shotgun shot (Kex engine:
// 0x2AA8000, 3.75 degrees), to test it before the DOOM 64 weapons (cheat).
//
//==========================================================================

CCMD(d64_recoil)
{
	if (CheckCheatmode()) return;
	AActor *mo = players[consoleplayer].mo;
	if (mo == nullptr || !mo->IsKindOf(FName("Doom64Player")))
	{
		Printf("The player is not a DOOM 64 player.\n");
		return;
	}
	mo->IntVar(FName("D64RecoilPitch")) = 0x2AA8000;
}

//==========================================================================
//
// d64_checkpos <x> <y>
//
// Tells whether a thing would block the player at a position, and which one
// (to test the DOOM 64 thing collision). Walls are not checked and the
// player does not move; do not use it next to pickups, which the check
// would collect.
//
//==========================================================================

CCMD(d64_checkpos)
{
	if (argv.argc() < 3)
	{
		Printf("Usage: d64_checkpos <x> <y>\n");
		return;
	}
	AActor *mo = players[consoleplayer].mo;
	if (mo == nullptr) return;
	const DVector2 pos(atof(argv[1]), atof(argv[2]));
	FCheckPosition tm;
	if (P_CheckPosition(mo, pos, tm, true))
	{
		Printf("Position (%g, %g): free\n", pos.X, pos.Y);
	}
	else
	{
		const AActor *block = mo->BlockingMobj;
		Printf("Position (%g, %g): blocked by %s at (%g, %g)\n", pos.X, pos.Y,
			block ? block->GetClass()->TypeName.GetChars() : "?", block ? block->X() : 0., block ? block->Y() : 0.);
	}
}

//==========================================================================
//
// d64_sound <sound name> [distance]
//
// Shows the lump a sound plays (for the player, a player sound such as
// *usefail), its SNDINFO volume and its distance attenuation.
//
//==========================================================================

CCMD(d64_sound)
{
	if (argv.argc() < 2 || soundEngine == nullptr)
	{
		Printf("Usage: d64_sound <sound name> [distance]\n");
		return;
	}
	const FSoundID id = S_FindSound(argv[1]);
	if (!id.isvalid())
	{
		Printf("Sound %s does not exist.\n", argv[1]);
		return;
	}
	const sfxinfo_t *sfx = soundEngine->GetSfx(id);
	FSoundID played = id;
	AActor *mo = players[consoleplayer].mo;
	if (sfx->UserData.Size() > 0 && (sfx->UserData[0] & SND_PlayerReserve) && mo != nullptr) played = S_FindSkinnedSound(mo, id);
	const sfxinfo_t *playedsfx = soundEngine->GetSfx(played);
	const int lump = playedsfx != nullptr ? playedsfx->lumpnum : -1;

	const FRolloffInfo *rolloff = &sfx->Rolloff;
	if (rolloff->MinDistance == 0 && playedsfx != nullptr) rolloff = &playedsfx->Rolloff;
	if (rolloff->MinDistance == 0) rolloff = &soundEngine->GlobalRolloff();
	const float distance = argv.argc() > 2 ? (float)atof(argv[2]) : 0.f;

	Printf("Sound %s: lump %s, volume %g, rolloff type %d from %g to %g, distance %g -> %.4f\n", argv[1],
		lump >= 0 ? fileSystem.GetFileShortName(lump) : "-", sfx->Volume, rolloff->RolloffType, rolloff->MinDistance,
		rolloff->MaxDistance, distance, soundEngine->GetRolloff(rolloff, distance));
}

//==========================================================================
//
// d64_random [index]
//
// The indices of the random numbers of the Kex engine (P_Random and
// M_Random, d64_random.cpp) and the next number of each; with an index
// (cheat), sets the P_Random one.
//
//==========================================================================

CCMD(d64_random)
{
	if (argv.argc() > 1)
	{
		if (CheckCheatmode()) return;
		D64_SetRandomIndex(atoi(argv[1]));
	}
	const int p = D64_RandomIndex(), m = D64_MRandomIndex();
	Printf("DOOM 64 random numbers: P_Random index %d (next %d), M_Random index %d (next %d)\n",
		p, D64_RandomTableValue(p + 1), m, D64_RandomTableValue(m + 1));
}
