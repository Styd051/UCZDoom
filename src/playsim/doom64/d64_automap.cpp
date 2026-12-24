/*
** d64_automap.cpp
**
** [UZDoom-64] The automap of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (AM_Control 1401356d0, AM_Drawer 140136ed0,
** AM_DrawLine 140136300, AM_DrawSubsectors 140136700, AM_DrawThings 140135e50,
** bounds 140134fd0), checked on videos of it and with DOOM64-RE (am_main.c),
** Doom64EX (am_map.cc, am_draw.cc) and DZDoom; docs/doom64/kex/kex-notes.md,
** "Étape 6.3".
**
** - The key shows the floors, then the lines, then closes the map. It is not
**   read once the player is dead: an open map stays.
** - The map turns with the player, who points to the top of the screen. It is
**   seen from a height of 850 at the start of each map, from 200 to 3000 with
**   the zoom keys, 32 a tic, with a field of view of 45 degrees.
** - Floors: the subsectors of the map's own nodes (LEAFS), once the line of
**   their first seg has been seen; not the sky nor the sectors with
**   HIDESSECTOR. Their colour is the floor's, without the light, their texture
**   the floor's (64 units), without its scrolling, and a liquid has one layer.
** - Lines: not those with DONTDRAW. Red when one-sided or secret, yellow with a
**   special (unless HIDEAUTOMAPTRIGGER), brown for the others; grey if not seen
**   yet, shown by the computer map or the cheat. The computer map does not show
**   the floors (it does in DOOM64-RE).
** - am_showcrosslines shows the lines to walk over: green, or blue if only from
**   their front side. Here, am_showtriggerlines.
** - The player is a green triangle of 32 units, filled over the floors, whose
**   colour goes from 79 to 255 and back by 16 a tic (stopped at 79 once dead).
**   With the cheat, so are the things: red if they can be shot or are missiles,
**   else blue.
** - While 'use' is held, the mouse and the sticks move the map instead of
**   turning the player, inside the bounds of the BLOCKMAP lump.
** - The display brightness is added to the map (not to the texts nor to the
**   artifacts, drawn by the status bar), and the quake moves it.
**
*/

#include "d64_automap.h"

#include "actor.h"
#include "am_map.h"
#include "c_buttons.h"
#include "c_cvars.h"
#include "d_buttons.h"
#include "d64_defs.h"
#include "d64_view.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_levellocals.h"
#include "g_mapinfo.h"
#include "gstrings.h"
#include "p_lnspec.h"
#include "menustate.h"
#include "r_utility.h"
#include "vm.h"

#include "actorinlines.h"

EXTERN_CVAR(Bool, am_followplayer)
EXTERN_CVAR(Float, d64_displaybrightness)
EXTERN_CVAR(Int, am_showtriggerlines)

// 1: the automap of the Kex engine on the DOOM 64 maps; 0: UZDoom's, with all its options.
CUSTOM_CVAR(Bool, d64_automap, true, CVAR_ARCHIVE | CVAR_NOINITCALL)
{
	if (primaryLevel != nullptr && primaryLevel->automap && primaryLevel->maptype == MAPTYPE_DOOM64)
	{
		primaryLevel->automap->LevelInit();	// another scale
	}
}

static constexpr PalEntry D64_AM_RED(255, 0xa4, 0, 0);
static constexpr PalEntry D64_AM_YELLOW(255, 0xcc, 0xcc, 0);
static constexpr PalEntry D64_AM_BROWN(255, 0x8a, 0x5c, 0x30);
static constexpr PalEntry D64_AM_GREY(255, 0x80, 0x80, 0x80);
static constexpr PalEntry D64_AM_AQUA(255, 0x33, 0x73, 0xb3);
static constexpr PalEntry D64_AM_CROSS(255, 0x10, 0xa4, 0x10);
static constexpr PalEntry D64_AM_CROSSFRONT(255, 0x10, 0x10, 0xa4);

static constexpr int D64_AM_DEADCOLOR = 0x4f;
static constexpr int D64_AM_FIRSTCOLOR = 0x5f;
static constexpr int D64_AM_BLINK = 0x10;
static constexpr double D64_AM_MAXLOOK = 128;	// a tic, in 1024th of a radian

// What the console shows, not a part of the game.
static bool LineView;			// lines instead of floors
static int PlayerColor = D64_AM_FIRSTCOLOR;
static int PlayerBlink = D64_AM_BLINK;
static bool Panning;			// the view is moved away from the player
static DVector2 PanOrigin;		// where the player was
static DVector2 Pan;			// from there, to the right and to the top of the screen
static double PanLook[2];		// turn and look of this tic
static double PanScale;			// units for a look of 1
static int LastTime;

//==========================================================================
//
// Views
//
//==========================================================================

bool D64_KexAutomap(FLevelLocals *Level)
{
	return d64_automap && Level != nullptr && Level->maptype == MAPTYPE_DOOM64;
}

void D64_ResetAutomap()
{
	LineView = false;
	Panning = false;
	PlayerColor = D64_AM_FIRSTCOLOR;
	PlayerBlink = D64_AM_BLINK;
}

void D64_OpenAutomap()
{
	LineView = false;
	Panning = false;
}

bool D64_NextAutomapView()
{
	if (LineView) return false;
	LineView = true;
	return true;
}

bool D64_AutomapShowsLines()
{
	return LineView || viewactive;	// over the 3D view, an option of UZDoom, only the lines
}

player_t *D64_AutomapPlayer()
{
	player_t *player = &players[consoleplayer];
	if (player->camera != nullptr && player->camera->player != nullptr) player = player->camera->player;
	return player->mo != nullptr ? player : nullptr;
}

void D64_TickAutomap(FLevelLocals *Level)
{
	PanLook[0] = PanLook[1] = 0;

	const player_t *player = D64_AutomapPlayer();
	if (player == nullptr || Level->time == LastTime) return;	// not while the game is paused
	LastTime = Level->time;

	if (player->playerstate != PST_LIVE)
	{
		PlayerColor = D64_AM_DEADCOLOR;
		return;
	}
	PlayerColor += PlayerBlink;
	if (PlayerColor < 0x50 || PlayerColor > 0xfe) PlayerBlink = -PlayerBlink;
}

//==========================================================================
//
// D64_AutomapCenter
//
//==========================================================================

static bool D64_WantsPan(const player_t *player)
{
	return automapactive && !viewactive && am_followplayer && menuactive == MENU_Off &&
		player == &players[consoleplayer] && player->playerstate == PST_LIVE && buttonMap.ButtonDown(Button_Use);
}

DVector2 D64_AutomapCenter(FLevelLocals *Level, DAngle yaw, double height)
{
	const player_t *player = D64_AutomapPlayer();
	if (player == nullptr) return DVector2(0, 0);

	DVector2 center = player->mo->InterpolatedPosition(r_viewpoint.TicFrac).XY();
	const bool pan = D64_WantsPan(player);
	if (pan != Panning)
	{
		Panning = pan;
		PanOrigin = center;
		Pan = DVector2(0, 0);
	}
	if (Panning)
	{
		PanScale = height * (32768. / 1500) * 256 / 80 / 65536;

		// The box around the corners of the block map, turned as the view.
		DVector2 low(DBL_MAX, DBL_MAX), high(-DBL_MAX, -DBL_MAX);
		for (int i = 0; i < 4; i++)
		{
			const DVector2 corner(Level->Doom64BlockmapOrigin[0] + ((i & 1) ? Level->Doom64BlockmapSize[0] * 128. : 0.),
				Level->Doom64BlockmapOrigin[1] + ((i & 2) ? Level->Doom64BlockmapSize[1] * 128. : 0.));
			const DVector2 turned = (corner - PanOrigin).Rotated(DAngle::fromDeg(90.) - yaw);
			low.X = min(low.X, turned.X);
			low.Y = min(low.Y, turned.Y);
			high.X = max(high.X, turned.X);
			high.Y = max(high.Y, turned.Y);
		}
		Pan.X = clamp(Pan.X, low.X, high.X);
		Pan.Y = clamp(Pan.Y, low.Y, high.Y);
		center = PanOrigin + Pan.Rotated(yaw - DAngle::fromDeg(90.));
	}
	if (player->onground) center += D64_GetQuakeMapOffset();
	return center;
}

bool D64_AutomapLook(int turn, int look)
{
	const player_t *player = D64_AutomapPlayer();
	if (!Panning || player == nullptr || !D64_WantsPan(player)) return false;	// the map can be closed meanwhile

	const double unit = (M_PI / 0x80000000u) * 1024;
	const double moves[2] = { turn * unit, look * unit };
	double added[2];
	for (int i = 0; i < 2; i++)
	{
		const double sum = clamp(PanLook[i] + moves[i], -D64_AM_MAXLOOK, D64_AM_MAXLOOK);
		added[i] = sum - PanLook[i];
		PanLook[i] = sum;
	}
	Pan += DVector2(added[0], added[1]) * PanScale;
	return true;
}

//==========================================================================
//
// What the map shows
//
//==========================================================================

bool D64_AutomapShowsFloor(FLevelLocals *Level, const FDoom64Subsector &sub, bool cheat)
{
	if (!cheat && !(Level->lines[sub.line].flags & ML_MAPPED)) return false;
	return unsigned(sub.sector) >= Level->Doom64SectorFlags.Size() || !(Level->Doom64SectorFlags[sub.sector] & D64_MS_HIDESSECTOR);
}

bool D64_AutomapLineColor(FLevelLocals *Level, const line_t &line, bool cheat, bool allmap, bool showall, PalEntry &color)
{
	const unsigned linenum = line.Index();
	const uint32_t flags = linenum < Level->Doom64LineFlags.Size() ? Level->Doom64LineFlags[linenum] : 0;
	const int word = line.special == Doom64_Special ? line.args[0] : line.special;	// a mod can set another special
	const bool cross = am_showtriggerlines != 0 && line.special == Doom64_Special && (word & D64_SPECIAL_CROSS);

	if ((flags & ML_DONTDRAW) && !cross && !showall) return false;
	if (!(line.flags & ML_MAPPED))
	{
		color = D64_AM_GREY;
		return cheat || allmap;
	}
	if (cross) color = (flags & D64_ML_TRIGGERFRONT) ? D64_AM_CROSSFRONT : D64_AM_CROSS;
	else if (flags & ML_SECRET) color = D64_AM_RED;
	else if (word != 0 && !(flags & D64_ML_HIDEAUTOMAPTRIGGER)) color = D64_AM_YELLOW;
	else if (!(flags & ML_TWOSIDED)) color = D64_AM_RED;
	else color = D64_AM_BROWN;
	return true;
}

bool D64_AutomapThingColor(const AActor *thing, PalEntry &color)
{
	if (thing->player != nullptr || (thing->flags & MF_NOSECTOR) || (thing->flags6 & MF6_NOTONAUTOMAP) ||
		(thing->flags9 & MF9_D64RENDERLASER) || thing->state == nullptr) return false;
	color = (thing->flags & (MF_SHOOTABLE | MF_MISSILE)) ? D64_AM_RED : D64_AM_AQUA;
	return true;
}

PalEntry D64_AutomapPlayerColor(const player_t *player)
{
	return PalEntry(255, 0, player->playerstate == PST_LIVE ? clamp(PlayerColor, 0, 255) : D64_AM_DEADCOLOR, 0);
}

PalEntry D64_AutomapBrightColor(PalEntry color)
{
	// Drawn over the picture once, then again for what is over 1 (d64_colors.cpp).
	const float amount = clamp<float>(d64_displaybrightness, 0.f, 2.f);
	const float factor = (1 + min(amount, 1.f)) * (1 + max(amount - 1, 0.f));
	return PalEntry(255, min(int(color.r * factor), 255), min(int(color.g * factor), 255), min(int(color.b * factor), 255));
}

//==========================================================================
//
// The title: "Level 1: Staging Area", in the language of the game, or the
// name alone for a map with classtype 2. Empty with the automap of UZDoom.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(FLevelLocals, D64AutomapTitle)
{
	PARAM_SELF_STRUCT_PROLOGUE(FLevelLocals);
	if (!D64_KexAutomap(self) || self->info == nullptr) ACTION_RETURN_STRING(FString());

	const FString name = self->info->LookupLevelName();
	if (self->info->d64.ClassType == 2) ACTION_RETURN_STRING(name);

	FString title = GStrings.GetString("am_level_name");
	FString number;
	number.Format("%d", self->levelnum);
	title.Substitute("${0}", number.GetChars());
	title.Substitute("${1}", name.GetChars());
	ACTION_RETURN_STRING(title);
}
