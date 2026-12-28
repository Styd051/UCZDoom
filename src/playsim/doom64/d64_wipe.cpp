/*
** d64_wipe.cpp
**
** [UCZDoom] The screen transitions of DOOM 64: the red melt and the fade.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (melt 14019d5c0, 14019d400, tic 14019da60; fade
** 14019d090, tic 14019d220; what starts them: 14017f4c0, 14017f330, 14014acd0),
** checked picture by picture on a video of it and with DOOM64-RE (i_main.c),
** Doom64EX (r_wipe.cc) and DZDoom; docs/doom64/kex/kex-notes.md,
** "Étape 6.4a".
**
** - The melt is shown each time a map is left: end, death, restart, back to
**   the title, other map. All the other changes of screen, and a saved game
**   loaded, only have the fade.
** - Both start from the last picture without its menu, before the next screen
**   is loaded, and end with a black screen. The music stops first.
** - Melt: 80 tics (30 a second), each picture made from the previous one. It is
**   drawn over itself with an alpha of 16/255, lower by d = p / 6 (on 240 lines)
**   and stretched to 240 + d lines, so the bottom goes down twice as much as
**   the top; then 1 is added to the red (2 the first time). p goes from 0 to
**   120, by 1.5 a tic.
** - Fade: the picture is multiplied by 245, 235... 5 (of 255), one step a tic.
**   After a melt, the picture goes on melting meanwhile.
** - The console can be opened, used and closed meanwhile; the menu cannot.
** - The light that rises at the start of a map is not a transition: see
**   DDoom64FadeIn (d64_colors.cpp).
**
*/

#include "d64_wipe.h"

#include <chrono>
#include <thread>

#include "c_bind.h"
#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d64_keys.h"
#include "d_eventbase.h"
#include "d_main.h"
#include "doomstat.h"
#include "g_game.h"
#include "g_levellocals.h"
#include "g_mapinfo.h"
#include "gametexture.h"
#include "gi.h"
#include "i_interface.h"
#include "i_system.h"
#include "i_time.h"
#include "keydef.h"
#include "menu.h"
#include "menustate.h"
#include "m_misc.h"
#include "s_music.h"
#include "s_soundinternal.h"
#include "screenjob.h"
#include "v_2ddrawer.h"
#include "v_draw.h"
#include "v_video.h"

extern int NoWipe;
extern bool AppActive;
extern bool nodrawers;
extern bool singletics;
extern bool C_DelayCommands;
void D_DrawOverlays();
EXTERN_CVAR(Bool, vid_activeinbackground)
EXTERN_CVAR(Int, vid_rendermode)
EXTERN_CVAR(Int, vr_mode)

// The transitions of the Kex engine (false: those of UZDoom, 'wipetype').
CVAR(Bool, d64_wipe, true, CVAR_ARCHIVE)

static const int WIPE_TICRATE = 30;
static const int MELT_TICS = 80;		// before the fade starts
static const float MELT_SPEED = 1.5f;	// of 'p', a tic
static const int MELT_ALPHA = 16;
static const int FADE_STEP = 10;
static const int FADE_TICS = 255 / FADE_STEP + 1;

static bool LastPicture;
static gamestate_t DrawnState = GS_STARTUP;	// of the picture on the screen

bool D64_DrawingLastPicture()
{
	return LastPicture;
}

static bool KexTransitions()
{
	// Not in stereo either, like those of UZDoom.
	return (gameinfo.flags & GI_DOOM64) && d64_wipe && !netgame && (vr_mode == 0 || vid_rendermode != 4);
}

//==========================================================================
//
// A picture of the screen, read with a linear filter.
//
//==========================================================================

static FGameTexture *ScreenPicture(FTexture *image)
{
	return MakeGameTexture(image, nullptr, ETextureType::Special);
}

static void DrawPicture(FGameTexture *tex, double y, double height, int alpha, int light)
{
	// The half keeps the alpha when it is made an integer again.
	DrawTexture(twod, tex, 0, y, DTA_FlipY, screen->RenderTextureIsFlipped(), DTA_Masked, false,
		DTA_DestWidthF, double(twod->GetWidth()), DTA_DestHeightF, height,
		DTA_Alpha, alpha == 255 ? 1. : (alpha + 0.5) / 255., DTA_Color, MAKEARGB(255, light, light, light), TAG_DONE);
	twod->mData.Last().mFlags |= F2DDrawer::DTF_Linear;
}

//==========================================================================
//
// One step of the melt: the next picture, made from this one.
//
//==========================================================================

static FGameTexture *MeltPicture(FGameTexture *tex, float p)
{
	const int width = screen->GetWidth(), height = screen->GetHeight();
	const double down = height / 240. * p / 6.;
	const int red = int(2.f * (1.f - p / 360.f));

	twod->Begin(width, height);
	DrawPicture(tex, 0, height, 255, 255);
	DrawPicture(tex, down, height + down, MELT_ALPHA, 255);
	twod->AddColorOnlyQuad(0, 0, width, height, PalEntry(255, red, 0, 0), &LegacyRenderStyles[STYLE_Add]);
	twod->End();

	FGameTexture *next = ScreenPicture(screen->WipeEndScreen());
	delete tex;
	return next;
}

static void ShowPicture(FGameTexture *tex, int light)
{
	const int width = screen->GetWidth(), height = screen->GetHeight();
	twod->Begin(width, height);
	DrawPicture(tex, 0, height, 255, light);
	D_DrawOverlays();
	twod->End();
	screen->Update();
	twod->OnFrameDone();
}

//==========================================================================
//
// The keys pressed during a transition, read each tic: the console takes
// its own, the rest stays in the queue for the next screen.
//
//==========================================================================

static bool OpensMenu(const event_t &ev)
{
	const char *bind = Bindings.GetBind(ev.data1);
	return ev.data1 == KEY_ESCAPE || (bind != nullptr && !strnicmp(bind, "menu_", 5));
}

static bool TogglesConsole(const event_t &ev)
{
	if (gamestate == GS_INTRO) return false;
	const char *bind = Bindings.GetBind(ev.data1);
	return bind != nullptr && !stricmp(bind, "toggleconsole");
}

static void ReadKeys()
{
	I_StartTic();
	int last = eventtail;
	for (int i = eventtail; i != eventhead; i = (i + 1) & (MAXEVENTS - 1))
	{
		event_t ev = events[i];
		if (D64_ConsoleKey(&ev)) continue;
		if (ev.type == EV_GUI_Event) C_Responder(&ev);
		else if (ev.type == EV_KeyDown && TogglesConsole(ev)) C_ToggleConsole();
		else if (ev.type != EV_None && ev.type != EV_Mouse && !(ev.type == EV_KeyDown && OpensMenu(ev)))
		{
			events[last] = ev;
			last = (last + 1) & (MAXEVENTS - 1);
		}
	}
	eventhead = last;
	C_Ticker();
}

// The key of the console, as if it was pressed (tests).
static void PressConsoleKey()
{
	const bool open = ConsoleState == c_down || ConsoleState == c_falling;
	event_t ev = {};
	ev.type = open ? EV_GUI_Event : EV_KeyDown;
	ev.subtype = open ? EV_GUI_KeyDown : 0;
	ev.data1 = int16_t(open ? '`' : KEY_GRAVE);
	D_PostEvent(&ev);
}

// Until 'tic', counted from 'start'. A late picture shows the tic of its time.
static void WaitForTic(uint64_t start, int &tic)
{
	uint64_t passed;
	while ((passed = I_msTime() - start) * WIPE_TICRATE < uint64_t(tic) * 1000)
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	tic = max(tic, int(passed * WIPE_TICRATE / 1000));
}

//==========================================================================
//
// Shows the transition from what is on the screen. For the tests: stops at
// 'stoptic' without waiting between the pictures; with 'consolekey', the key
// of the console is pressed every 12 tics.
//
//==========================================================================

struct FTransitionPicture
{
	FGameTexture *tex = ScreenPicture(screen->WipeStartScreen());

	FTransitionPicture()
	{
		I_FreezeTime(true);
		C_DelayCommands = true;
	}

	// Also when the window is closed meanwhile (exception).
	~FTransitionPicture()
	{
		C_DelayCommands = false;
		I_FreezeTime(false);
		ClearPrevTime();
		delete tex;
	}
};

static void PlayTransition(bool melt, int stoptic = -1, bool consolekey = false)
{
	FTransitionPicture picture;
	FGameTexture *&tex = picture.tex;
	const uint64_t start = I_msTime();

	for (int tic = 0;;)
	{
		if (consolekey && tic % 12 == 6) PressConsoleKey();
		if (stoptic < 0) ReadKeys();

		// The first step of the fade comes with the last one of the melt.
		const int fade = melt ? tic - MELT_TICS + 1 : tic;
		const int light = fade > 0 ? 255 - FADE_STEP * fade : 255;

		if (melt && light >= 0) tex = MeltPicture(tex, min(tic, MELT_TICS) * MELT_SPEED);
		ShowPicture(tex, max(light, 0));
		if (tic == stoptic) ShowPicture(tex, max(light, 0));	// in both buffers, for the picture saved
		if (light < 0 || tic == stoptic) break;
		tic++;
		if (stoptic < 0) WaitForTic(start, tic);
	}
}

//==========================================================================
//
// What starts the transitions
//
//==========================================================================

static bool CanDrawAgain()
{
	switch (gamestate)
	{
	case GS_LEVEL:
	case GS_TITLELEVEL:
	case GS_DEMOSCREEN:
		return true;

	case GS_CUTSCENE:
	case GS_INTRO:
		return cutscene.runner != nullptr;	// else over: its last picture stays

	default:
		return false;
	}
}

static void DropKeys()
{
	int last = eventtail;
	for (int i = eventtail; i != eventhead; i = (i + 1) & (MAXEVENTS - 1))
	{
		if (events[i].type == EV_KeyDown) continue;
		events[last] = events[i];
		last = (last + 1) & (MAXEVENTS - 1);
	}
	eventhead = last;
}

void D64_NextPicture()
{
	// UZDoom asks for its own transition between two scenes (setTransition).
	if (gamestate == GS_CUTSCENE && DrawnState == GS_CUTSCENE && wipegamestate != GS_CUTSCENE
		&& KexTransitions() && NoWipe == 0 && !LastPicture && CanWipe())
	{
		PlayTransition(false);
		NoWipe = 1;
	}
	DrawnState = gamestate;
}

bool D64_LeaveScreen(bool melt, bool dropkeys)
{
	// A command typed in the console, over a menu.
	if (C_OverMenus && (menuactive == MENU_On || menuactive == MENU_OnNoPause)) M_ClearMenus();

	if (!KexTransitions()) return false;

	// NoWipe: no transition asked, or the screen is already black.
	if (NoWipe != 0 || nodrawers || singletics || screen == nullptr || !CanWipe()) return false;
	if (!AppActive && !vid_activeinbackground) return false;

	if (gamestate != DrawnState || gamestate == GS_STARTUP || gamestate == GS_FULLCONSOLE || gamestate == GS_HIDECONSOLE) return false;

	if (!(melt && (gamestate == GS_LEVEL || gamestate == GS_TITLELEVEL) && primaryLevel->info != nullptr && primaryLevel->info->d64.ContinueMusicOnExit))
		S_StopMusic(false);

	// The sounds of the map; the one of the menu goes on.
	soundEngine->EnumerateChannels([](FSoundChan *chan)
	{
		if (!(chan->ChanFlags & CHANF_UI)) soundEngine->StopChannel(chan);
		return 0;
	});

	if (CanDrawAgain())
	{
		{
			struct Guard { Guard() { LastPicture = true; } ~Guard() { LastPicture = false; } } guard;	// a script may abort
			D_Display();
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(1000 / WIPE_TICRATE));
	}
	PlayTransition(melt);
	if (dropkeys) DropKeys();

	NoWipe = 1;	// the next screen comes at once
	return true;
}

// The Kex engine loads a demo on a screen of its own, which then fades out: only black is seen (140141490).
void D64_KeepBlack()
{
	{
		FTransitionPicture picture;
		const uint64_t start = I_msTime();
		for (int tic = 0; tic < FADE_TICS;)
		{
			ReadKeys();
			ShowPicture(picture.tex, 0);
			tic++;
			WaitForTic(start, tic);
		}
	}
	DropKeys();
}

//==========================================================================
//
// d64_transition melt|fade [tic|console]
//
// Shows a transition from the current screen, which then comes back. With a
// tic, stops there and saves a picture; with 'console', opens and closes the
// console meanwhile (tests).
//
//==========================================================================

CCMD(d64_transition)
{
	const bool melt = argv.argc() > 1 && !stricmp(argv[1], "melt");
	if (argv.argc() < 2 || (!melt && stricmp(argv[1], "fade")))
	{
		Printf("Usage: d64_transition melt|fade [tic|console]\n");
		return;
	}
	if (screen == nullptr || !CanDrawAgain()) return;

	const bool consolekey = argv.argc() > 2 && !stricmp(argv[2], "console");
	const int stoptic = argv.argc() > 2 && !consolekey ? max(atoi(argv[2]), 0) : -1;
	PlayTransition(melt, stoptic, consolekey);
	if (stoptic >= 0) M_ScreenShot(nullptr);
}
