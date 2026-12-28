/*
** p_tick.cpp
**
** Ticker.
**
**---------------------------------------------------------------------------
**
** Copyright 1993-1996 id Software
** Copyright 1999-2016 Marisa Heit
** Copyright 2002-2016 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#include "p_local.h"
#include "p_effect.h"
#include "c_console.h"
#include "b_bot.h"
#include "doomstat.h"
#include "sbar.h"
#include "r_data/r_interpolate.h"
#include "d_player.h"
#include "r_utility.h"
#include "p_spec.h"
#include "g_levellocals.h"
#include "events.h"
#include "actorinlines.h"
#include "g_game.h"
#include "gi.h"
#include "p_tick.h"
#include "am_map.h"
#include "i_interface.h"
#include "d64_mobj.h"
#include "d64_move.h"
#include "d64_macros.h"
#include "d64_colors.h"
#include "d64_sky.h"
#include "d64_scroll.h"
#include "d64_demo.h"
#include "animations.h"

extern gamestate_t wipegamestate;
extern uint8_t globalfreeze, globalchangefreeze;

void C_Ticker();
void M_Ticker();
void D_RunCutscene();

//==========================================================================
//
// P_RunClientsideLogic
//
// Handles all logic that should be ran every tick including while
// predicting. Only put non-playsim behaviors in here to avoid desyncs
// when playing online.
//
//==========================================================================

void P_RunClientSideLogic()
{
	C_Ticker();
	M_Ticker();

	// [ZZ] also tick the UI part of the events
	primaryLevel->localEventManager->UiTick();

	if (gamestate == GS_LEVEL || gamestate == GS_TITLELEVEL)
	{
		if (!WorldPaused(false))
		{
			for (unsigned int i = 0; i < MAXPLAYERS; ++i)
			{
				if (playeringame[i] && players[i].inventorytics > 0)
					--players[i].inventorytics;
			}
		}

		for (auto level : AllLevels())
		{
			auto it = level->GetClientSideThinkerIterator<AActor>();
			AActor* ac = nullptr;
			while ((ac = it.Next()) != nullptr)
			{
				ac->ClearInterpolation();
				ac->ClearFOVInterpolation();
			}

			level->ClientSideThinkers.RunClientSideThinkers(level);
		}

		StatusBar->CallTick();

		// TODO: Should this be called on all maps...?
		if (gamestate == GS_LEVEL)
			primaryLevel->automap->Ticker();
	}
	else if (gamestate == GS_CUTSCENE || gamestate == GS_INTRO)
	{
		D_RunCutscene();
	}

	// [MK] Additional ticker for UI events right after all others
	primaryLevel->localEventManager->PostUiTick();
}

//==========================================================================
//
// P_ConsolePauses
//
// [UCZDoom] True if the console is open and pauses the game. That of the
// Kex engine does not: with DOOM 64, only if asked for.
//
//==========================================================================

CVAR(Bool, d64_consolepause, false, CVAR_ARCHIVE)

bool P_ConsolePauses()
{
	return (ConsoleState == c_down || ConsoleState == c_falling) && (!(gameinfo.flags & GI_DOOM64) || d64_consolepause);
}

//==========================================================================
//
// P_CheckTickerPaused
//
// Returns true if the ticker should be paused. In that case, it also
// pauses sound effects and possibly music. If the ticker should not be
// paused, then it returns false but does not unpause anything.
//
//==========================================================================

bool P_CheckTickerPaused ()
{
	// pause if in menu or console and at least one tic has been run
	if ( !netgame
		 && gamestate != GS_TITLELEVEL
		 && ((menuactive != MENU_Off && menuactive != MENU_OnNoPause && menuactive != MENU_GameplayMenu) ||
			 P_ConsolePauses())	// [UCZDoom]
		 && !demoplayback
		 && !demorecording
		 && players[consoleplayer].viewz != NO_VALUE
		 && wipegamestate == gamestate)
	{
		// Only the current UI level's settings are relevant for sound.
		S_PauseSound (!(primaryLevel->flags2 & LEVEL2_PAUSE_MUSIC_IN_MENUS), false);
		return true;
	}
	return false;
}

void P_ClearLevelInterpolation()
{
	for (auto Level : AllLevels())
	{
		Level->interpolator.UpdateInterpolations();

		auto it = Level->GetThinkerIterator<AActor>();
		AActor* ac;

		while ((ac = it.Next()))
		{
			ac->ClearInterpolation();
			ac->ClearFOVInterpolation();
		}
	}

	for (unsigned int i = 0; i < MAXPLAYERS; i++)
	{
		if (playeringame[i])
		{
			DPSprite* pspr = players[i].psprites;
			while (pspr)
			{
				pspr->ResetInterpolation();

				pspr = pspr->Next;
			}
		}
	}

	R_ClearInterpolationPath();
	if (StatusBar != nullptr)
		StatusBar->ClearInterpolation();
}

//
// P_Ticker
//
void P_Ticker (void)
{
	unsigned int i;

	for (auto Level : AllLevels())
	{
		Level->interpolator.UpdateInterpolations();
	}
	r_NoInterpolate = true;

	if (!demoplayback)
	{
		// This is a separate slot from the wipe in D_Display(), because this
		// is delayed slightly due to latency. (Even on a singleplayer game!)
//		GSnd->SetSfxPaused(!!playerswiping, 2);
	}

	// run the tic
	if (paused || P_CheckTickerPaused())
	{
		// This must run even when the game is paused to catch changes from netevents before the frame is rendered.
		for (auto Level : AllLevels())
		{
			auto it = Level->GetThinkerIterator<AActor>();
			AActor* ac;

			while ((ac = it.Next()))
			{
				if (ac->flags8 & MF8_RECREATELIGHTS)
				{
					ac->flags8 &= ~MF8_RECREATELIGHTS;
					ac->SetDynamicLights();
				}
			}
		}
		return;
	}

	if (!D64_ReadDemo()) return;	// [UCZDoom] a DOOM 64 demo is over

	DPSprite::NewTick();

	// [RH] Frozen mode is only changed every 4 tics, to make it work with A_Tracer().
	// This may not be perfect but it is not really relevant for sublevels that tracer homing behavior is preserved.
	if ((primaryLevel->maptime & 3) == 0)
	{
		if (globalchangefreeze)
		{
			globalfreeze ^= 1;
			globalchangefreeze = 0;
			for (auto Level : AllLevels())
			{
				Level->frozenstate = (Level->frozenstate & ~2) | (2 * globalfreeze);
			}
		}
	}

	// [BC] Do a quick check to see if anyone has the freeze time power. If they do,
	// then don't resume the sound, since one of the effects of that power is to shut
	// off the music.
	for (i = 0; i < MAXPLAYERS; i++ )
	{
		if (playeringame[i] && players[i].timefreezer != 0)
			break;
	}

	if ( i == MAXPLAYERS )
		S_ResumeSound (false);

	P_ResetSightCounters (false);
	R_ClearInterpolationPath();

	// Since things will be moving, it's okay to interpolate them in the renderer.
	r_NoInterpolate = false;

	// Reset all actor interpolations on all levels before the current thinking turn so that indirect actor movement gets properly interpolated.
	for (auto Level : AllLevels())
	{
		// todo: set up a sandbox for secondary levels here.
		auto it = Level->GetThinkerIterator<AActor>();
		AActor *ac;

		while ((ac = it.Next()))
		{
			ac->ClearInterpolation();
			ac->ClearFOVInterpolation();
		}

		P_ThinkParticles(Level);	// [RH] make the particles think

		for (i = 0; i < MAXPLAYERS; i++)
			if (Level->PlayerInGame(i))
				P_PlayerThink(Level->Players[i]);
		if (Level == primaryLevel) D64_TraceDemo(Level);	// [UCZDoom]

		// [ZZ] call the WorldTick hook
		Level->localEventManager->WorldTick();
		Level->Tick();			// [RH] let the level tick
		const bool d64frozen = !!(Level->isFrozen() & FLevelLocals::FROZEN_D64);	// [UCZDoom]
		const bool d64order = D64_KexMoves(Level);	// [UCZDoom] the order of a tic of the Kex engine: doors and lights, things, macros, the move of the player
		if (d64order) Level->Thinkers.RunThinkers(Level, FThinkerCollection::RUN_SECTORS);
		if (!d64frozen) D64_UpdateSight(Level);	// [UCZDoom] vision of the DOOM 64 monsters, before they move
		Level->Thinkers.RunThinkers(Level, d64order ? FThinkerCollection::RUN_REST : FThinkerCollection::RUN_ALL);
		D64_RunLateCalls(Level);	// [UCZDoom] actions of the DOOM 64 things, once all have moved
		if (!d64frozen) D64_RunMacros(Level);	// [UCZDoom] then the DOOM 64 macros
		D64_MovePlayers(Level);		// [UCZDoom] and the DOOM 64 players
		D64_RefreshColors(Level);	// [UCZDoom] and the colours, if the light table changed
		D64_SkyTicker(Level);		// [UCZDoom] and the effects of the DOOM 64 sky

		//if added by MC: Freeze mode.
		if (!Level->isFrozen())
		{
			P_UpdateSpecials(Level);
			D64_UpdateLiquids(Level);	// [UCZDoom] the DOOM 64 liquid floors
			if (Level == primaryLevel) TexAnim.TickDoom64Animations(Level->maptime);	// [UCZDoom] and texture animations
		}

		// for par times
		Level->time++;
		Level->maptime++;
		Level->totaltime++;
	}
}
