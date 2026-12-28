/*
** d64_title.cpp
**
** [UCZDoom] What DOOM 64 shows before a game: its title map, its title screen and its credits.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (screens 14053ef60; warnings 14013c770, 14013cc20; title
** 14013d150, 14013d4b0, 14013ced0; end of the title map 14017f330; keys 14013abe0), checked
** on a video of it, and compared with DOOM64-RE (d_main.c, m_main.c), Doom64EX and DZDoom
** (docs/doom64/kex/kex-notes.md, "Étape 6.8a" and "Étape 6.8b"):
** - two warnings, that no key skips (Doom64WarningScreen, doom64_startup.zs);
** - then the map number 33, played by nobody: always on "I Own Doom!", without a status
**   bar. It ends with the melt;
** - then the title: the logo gfx/Doom64_HiRes.png of Doom64.kpf at (56, 57) on a screen of
**   320x240, 208x108 large, with an opacity of 80 out of 255, and "Start" alone under it;
** - after 900 tics on "Start", the screen fades out and it all comes again. Another menu
**   stops that clock, which then starts again from 0;
** - a key, but for Ctrl and Alt, or a button leaves the map, with the fade, for the title;
** - the credits (Doom64CreditsScreen, doom64_credits.zs) come from the menu "Options", with
**   the fade. A key leaves them as it leaves the map; at their end, the map comes.
**
** The original demos (d64_demo.cpp) come between the map and the title, and after the title
** the next times; the map only comes again after the credits. Without them, it comes after
** the title, as on the N64.
**
** A mod with its own TITLEMAP or its own title page keeps what UZDoom does.
**
*/

#include "d64_title.h"

#include "c_bind.h"
#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d64_demo.h"
#include "d64_menus.h"
#include "d64_story.h"
#include "d64_wipe.h"
#include "d_event.h"
#include "d_gui.h"
#include "d_main.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_game.h"
#include "g_level.h"
#include "g_mapinfo.h"
#include "gametexture.h"
#include "gi.h"
#include "hw_material.h"
#include "i_interface.h"
#include "i_time.h"
#include "keydef.h"
#include "menu.h"
#include "p_setup.h"
#include "texturemanager.h"
#include "v_draw.h"
#include "v_video.h"
#include "vm.h"

void I_UpdateWindowTitle();

// The title map of the Kex engine (false: only the title screen).
CVAR(Bool, d64_titlemap, true, CVAR_ARCHIVE)

// The original demos, after it and after the title screen, as the Kex engine shows them.
CVAR(Bool, d64_titledemos, true, CVAR_ARCHIVE)

static const char TITLE_PICTURE[] = "gfx/Doom64_HiRes.png";
static const int TITLE_MAP = 33;
static const int TITLE_SKILL = 2;

static bool TitleMap;			// the level is the title map

bool D64_IsTitlePage()
{
	return (gameinfo.flags & GI_DOOM64) && !gameinfo.TitlePage.CompareNoCase(TITLE_PICTURE);
}

//==========================================================================
//
// The pictures of Doom64.kpf are large: 4000 pixels and more. They are read
// before they are needed, and the clock does not count that time.
//
//==========================================================================

static void PreparePicture(FTextureID id)
{
	FGameTexture *tex = TexMan.GetGameTexture(id);
	if (screen == nullptr || tex == nullptr || !tex->isValid()) return;

	FMaterial *material = FMaterial::ValidateTexture(tex, shouldUpscale(tex, UF_Texture) ? CTF_Upscale : 0);
	if (material != nullptr) screen->PrecacheMaterial(material, 0);
}

DEFINE_ACTION_FUNCTION(_Screen, D64PreparePicture)
{
	PARAM_PROLOGUE;
	PARAM_INT(id);
	PreparePicture(FSetTextureID(id));
	return 0;
}

void D64_PrepareTitle(FTextureID page)
{
	if (!D64_IsTitlePage()) return;
	PreparePicture(page);
	I_ResetFrameTime();
	I_UpdateWindowTitle();
}

bool D64_DrawTitle(FTextureID page)
{
	if (!(gameinfo.flags & GI_DOOM64) || page != TexMan.CheckForTexture(TITLE_PICTURE, ETextureType::MiscPatch)) return false;

	DrawTexture(twod, TexMan.GetGameTexture(page), 56., 57., DTA_VirtualWidth, 320, DTA_VirtualHeight, 240, DTA_FullscreenScale, FSMode_ScaleToFit43,
		DTA_TopLeft, true, DTA_DestWidth, 208, DTA_DestHeight, 108, DTA_Alpha, 80 / 255., DTA_BilinearFilter, true, TAG_DONE);
	return true;
}

//==========================================================================
//
// The title map
//
//==========================================================================

static bool IsTitleLoop()
{
	return D64_IsTitlePage() && !netgame && !multiplayer && !P_CheckMapData("TITLEMAP");
}

static const level_info_t *FindTitleMap()
{
	if (!d64_titlemap || !IsTitleLoop()) return nullptr;
	const level_info_t *info = FindLevelByNum(TITLE_MAP);
	return info != nullptr && P_CheckMapData(info->MapName.GetChars()) ? info : nullptr;
}

bool D64_AskTitleDemos(bool melt)
{
	return d64_titledemos && IsTitleLoop() && D64_AskFirstDemo(melt);
}

bool D64_AskTitleMap()
{
	if (FindTitleMap() == nullptr) return false;
	gameaction = ga_d64titlemap;
	return true;
}

void D64_ShowTitleMap()
{
	gameaction = ga_nothing;
	const level_info_t *info = FindTitleMap();
	if (info == nullptr)
	{
		D_StartTitle();
		return;
	}
	const FString map = info->MapName;

	D64_LeaveScreen(false, true);
	if (gamestate == GS_STARTUP || gamestate == GS_FULLCONSOLE) C_HideConsole();
	players[consoleplayer].playerstate = PST_LIVE;
	usergame = false;
	paused = 0;

	D64_LeaveTitleMap();
	D64_BorrowSettings(TITLE_SKILL);
	TitleMap = true;
	G_InitNew(map.GetChars(), true);
}

bool D64_IsTitleMap()
{
	return TitleMap && gamestate == GS_TITLELEVEL;
}

bool D64_IsTitleShown()
{
	return D64_IsTitleMap() || (gamestate == GS_DEMOSCREEN && D64_IsTitlePage());
}

void D64_LeaveTitleMap()
{
	D64_LeaveDemo();
	if (!TitleMap) return;
	TitleMap = false;
	D64_ReturnSettings();
}

//==========================================================================
//
// The title map and the demos do not follow the settings of the game: a demo
// only holds buttons, and would go another way with fast monsters or with an
// option of compatibility. They get their first values meanwhile. As they are
// changed in an unsafe context, the configuration file keeps those of the
// player, even if the program is closed now.
//
//==========================================================================

struct FPlayerSetting
{
	FBaseCVar *Var;
	FString Value;
};
static TArray<FPlayerSetting> PlayerSettings;
static int PlayerSkill = -1;

static void SetSkill(int skill)
{
	UCVarValue value;
	value.Int = skill;
	gameskill->ForceSet(value, CVAR_Int);
}

void D64_BorrowSettings(int skill)
{
	UnlatchCVars();
	PlayerSkill = gameskill;
	SetSkill(skill);

	PlayerSettings.Clear();
	decltype(cvarMap)::Iterator it(cvarMap);
	decltype(cvarMap)::Pair *pair;
	while (it.NextPair(pair))
	{
		FBaseCVar *var = pair->Value;
		if (!(var->GetFlags() & CVAR_SERVERINFO) || (var->GetFlags() & (CVAR_LATCH | CVAR_MOD | CVAR_IGNORE))) continue;

		const FString value = var->GetGenericRep(CVAR_String).String;
		const FString first = var->GetGenericRepDefault(CVAR_String).String;
		if (value.Compare(first) != 0) PlayerSettings.Push({ var, value });
	}

	UnsafeExecutionScope unsafe;
	for (const FPlayerSetting &setting : PlayerSettings)
	{
		const FString first = setting.Var->GetGenericRepDefault(CVAR_String).String;
		setting.Var->MarkUnsafe();
		setting.Var->ForceSet(first.GetChars(), CVAR_String);
	}
}

void D64_ReturnSettings()
{
	SetSkill(PlayerSkill);
	for (const FPlayerSetting &setting : PlayerSettings) setting.Var->ForceSet(setting.Value.GetChars(), CVAR_String);
	PlayerSettings.Clear();
}

//==========================================================================
//
// The title screen
//
//==========================================================================

bool D64_TickTitle(FTextureID page, int &tics)
{
	if (!D64_IsTitlePage() || page != TexMan.CheckForTexture(TITLE_PICTURE, ETextureType::MiscPatch)) return false;
	if (gameaction != ga_nothing) return true;	// the menu was just closed, to leave

	if (!D64_OpenStartMenu()) tics = int(gameinfo.titleTime * TICRATE);
	else if (--tics <= 0 && !D64_AskTitleDemos(false) && !D64_AskTitleMap()) D_AdvanceDemo();
	return true;
}

//==========================================================================
//
// The keys, before the console and the menus get them
//
//==========================================================================

// Those of the Kex engine: neither Ctrl nor Alt; nor what is held in a stick.
static bool IsIgnored(int key)
{
	return key == KEY_LCTRL || key == KEY_RCTRL || key == KEY_LALT || key == KEY_RALT || (key >= KEY_JOYAXIS1PLUS && key <= KEY_PAD_RTHUMB_UP);
}

bool D64_TitleKey(const event_t *ev)
{
	if (ConsoleState == c_down || ConsoleState == c_falling) return false;

	if ((D64_IsTitleMap() || D64_IsDemo()) && CurrentMenu == nullptr)
	{
		const bool click = ev->type == EV_GUI_Event && ev->subtype == EV_GUI_LButtonDown;
		if (ev->type != EV_KeyDown && !click) return false;
		if (!click)
		{
			const char *command = Bindings.GetBind(ev->data1);
			if (command != nullptr && (!stricmp(command, "toggleconsole") || !stricmp(command, "screenshot"))) return false;
			if (IsIgnored(ev->data1)) return true;
		}
		if (D64_IsDemo()) D64_EndDemo(true);
		else if (gameaction == ga_nothing) gameaction = ga_titleloop;
		return true;
	}

	// "Start" is always there, but the function keys still do what they are for.
	if (gamestate == GS_DEMOSCREEN && ev->type == EV_GUI_Event && ev->subtype == EV_GUI_KeyDown && ev->data1 >= GK_F1 && ev->data1 <= GK_F12
		&& ev->data3 == 0 && gameaction == ga_nothing && D64_IsStartMenu())
	{
		const int number = ev->data1 - GK_F1;
		event_t key = {};
		key.type = EV_KeyDown;
		key.data1 = int16_t(number < 10 ? KEY_F1 + number : number == 10 ? KEY_F11 : KEY_F12);
		const char *command = Bindings.GetBind(key.data1);
		return command != nullptr && command[0] != '+' && C_DoKey(&key, &Bindings, &DoubleBindings);
	}
	return false;
}

//==========================================================================
//
// The credits
//
//==========================================================================

void D64_AskCredits()
{
	gameaction = ga_d64credits;
}

void D64_ShowCredits()
{
	gameaction = ga_nothing;
	D64_ShowScreens("Doom64CreditsScreen.Show", false);
}

// Their screen stays until the game action, which makes it fade out.
DEFINE_ACTION_FUNCTION(_Doom64Title, KeyInCredits)
{
	PARAM_PROLOGUE;
	PARAM_INT(key);
	if (!IsIgnored(key) && gameaction == ga_nothing) gameaction = ga_titleloop;
	return 0;
}

DEFINE_ACTION_FUNCTION(_Doom64Title, EndCredits)
{
	PARAM_PROLOGUE;
	if (gameaction == ga_nothing && !D64_AskTitleMap()) gameaction = ga_titleloop;
	return 0;
}

CCMD(d64_credits)
{
	if (!(gameinfo.flags & GI_DOOM64) || netgame || gamestate == GS_STARTUP)
	{
		Printf("The credits of DOOM 64 cannot be shown now.\n");
		return;
	}
	D64_AskCredits();
}
