/*
** d64_demo.cpp
**
** [UCZDoom] The demos of DOOM 64, recorded on the Nintendo 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** DOOM64.WAD has the four demos of the cartridge, DEMO1LMP to DEMO4LMP: nothing but the
** buttons of the controller, as big-endian words of 32 bits. 13 words tell which button does
** what, one is the sensitivity of the stick, then comes a word for each tic: the buttons in
** its upper half, the place of the stick in its lower half.
**
** Behaviour of the Kex engine (start 140140e00, tic 140141290, moves 1401801e0, picture
** 140141120, which demo 140141490), compared with DOOM64-RE (g_game.c, d_main.c, p_user.c):
** - MAP03, 09, 17 and 32, on "I Own Doom!", with the random numbers from their start;
** - the first word of the tics is skipped;
** - START ends the demo, with the melt. A key leaves it for the title, with the fade;
** - in the title loop, the next demo then comes, after the time of a fade on a black screen.
**   But the title comes if the player has left the map (14017f330);
** - if the player is dead and would live again, the map starts again without the buttons, and
**   runs alone until its exit. The four demos never do it, but the story of DOOM64RR does;
** - "Demo" is written at the top, and there is no status bar. The field of view is the
**   first one, whatever the settings;
** - none of these demos uses the stick: it only gives -1, 0 or 1. But the N64 takes its
**   vertical place for the running speed when it turns the player, unless that place is 0 or
**   a button moves the player forwards or backwards. The Kex engine does it too, in demos.
** At the end of the words, the Kex engine goes on without buttons; the demo ends here, as on
** the N64.
**
** A demo only stays right if the whole game counts as the N64 does (d64_move.cpp,
** d64_shoot.cpp) and if the settings of the player do not change it (D64_BorrowSettings).
**
*/

#include "d64_demo.h"

#include "c_console.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d64_random.h"
#include "d64_title.h"
#include "d64_trace.h"
#include "d64_wipe.h"
#include "d_event.h"
#include "d_player.h"
#include "doomstat.h"
#include "filesystem.h"
#include "g_game.h"
#include "g_level.h"
#include "g_levellocals.h"
#include "g_mapinfo.h"
#include "gi.h"
#include "i_interface.h"
#include "m_swap.h"
#include "p_setup.h"
#include "p_tick.h"
#include "printf.h"
#include "vm.h"

void G_NewInit();
EXTERN_CVAR(Bool, d64_unlockhecticdemo)

// Writes in the console what each tic of a demo gives to the player, and where it takes them.
CVAR(Bool, d64_debugdemo, false, 0)

// Plays the demos without a picture, as fast as the computer can.
CVAR(Bool, d64_demofast, false, 0)

static const int DEMO_SKILL = 2;
static const float DEMO_FOV = 90;	// 74 from top to bottom (D64_FieldOfView)
static const int DEMO_MAPS[] = { 3, 9, 17, 32 };

static const uint32_t PAD_START = 0x10000000;

// What the buttons do, in the order of the configuration.
enum EDemoButton
{
	DB_RIGHT,
	DB_LEFT,
	DB_FORWARD,
	DB_BACK,
	DB_ATTACK,
	DB_USE,
	DB_MAP,
	DB_RUN,
	DB_STRAFE,
	DB_STRAFELEFT,
	DB_STRAFERIGHT,
	DB_WEAPONBACK,
	DB_WEAPONNEXT,
	NUM_DEMOBUTTONS
};
static const unsigned FIRST_TIC = NUM_DEMOBUTTONS + 1 + 1;

struct D64Demo
{
	FString Name;
	int Map = 0;
	TArray<uint32_t> Words;
	unsigned Next = 0;
	uint32_t Held = 0;		// 1 << EDemoButton
	int TurnHeld = 0;
	bool Playing = false;
	bool Starting = false;	// its map is being loaded
	bool Over = false;		// the next screen comes, maybe at the next tic only
	bool Left = false;		// by a key
	bool Loop = false;		// of the title loop: the next demo follows
	bool Last = false;		// no other one follows
	bool Alone = false;		// the map runs again without the buttons, after the death of the player
};
static D64Demo Demo;

// The one asked for.
struct D64NextDemo
{
	FString Name;
	int Map = 0;
	bool Loop = false;
	bool Melt = false;
	bool Alone = false;
};
static D64NextDemo NextDemo;

static int LoopDemo;	// the last one started by the title loop, 0 if the first one comes

//==========================================================================
//
// Start and end
//
//==========================================================================

// False if the lump is not a demo: its first words are buttons, never START nor the stick.
static bool ReadWords(const char *name, TArray<uint32_t> &words)
{
	const int lump = fileSystem.CheckNumForName(name);
	if (lump < 0 || fileSystem.FileLength(lump) <= ptrdiff_t(FIRST_TIC * sizeof(uint32_t))) return false;

	auto data = fileSystem.ReadFile(lump);
	words.Resize(unsigned(data.size() / sizeof(uint32_t)));
	memcpy(words.Data(), data.data(), words.Size() * sizeof(uint32_t));
	for (uint32_t &word : words) word = BigLong(word);

	for (int button = 0; button < NUM_DEMOBUTTONS; button++)
	{
		if (words[button] & (PAD_START | 0xffff)) return false;
	}
	return true;
}

bool D64_AskDemo(const char *name, int map)
{
	TArray<uint32_t> words;
	const level_info_t *info = FindLevelByNum(map);
	if (!(gameinfo.flags & GI_DOOM64) || netgame || multiplayer || info == nullptr || !P_CheckMapData(info->MapName.GetChars())
		|| !ReadWords(name, words)) return false;

	NextDemo.Name = name;
	NextDemo.Map = map;
	NextDemo.Loop = NextDemo.Alone = false;
	NextDemo.Melt = gamestate == GS_LEVEL;
	gameaction = ga_d64demo;
	return true;
}

bool D64_AskDemo(int number)
{
	return number >= 1 && number <= int(countof(DEMO_MAPS)) && D64_AskDemo(FStringf("DEMO%dLMP", number).GetChars(), DEMO_MAPS[number - 1]);
}

// The title loop (Kex engine 140141490): demos 1 to 3, the fourth one once it is unlocked, then the title.
bool D64_AskNextDemo(bool melt)
{
	const int count = d64_unlockhecticdemo ? 4 : 3;
	if (LoopDemo >= count || !D64_AskDemo(LoopDemo + 1))
	{
		LoopDemo = 0;
		return false;
	}
	LoopDemo++;
	NextDemo.Loop = true;
	NextDemo.Melt = melt;
	return true;
}

bool D64_AskFirstDemo(bool melt)
{
	LoopDemo = 0;
	return D64_AskNextDemo(melt);
}

void D64_ShowDemo()
{
	gameaction = ga_nothing;
	const D64NextDemo next = NextDemo;
	TArray<uint32_t> words;
	const level_info_t *info = FindLevelByNum(next.Map);
	if (info == nullptr || (!next.Alone && !ReadWords(next.Name.GetChars(), words))) return;
	const FString map = info->MapName;

	if (D64_LeaveScreen(next.Melt, true) && next.Loop) D64_KeepBlack();
	D64_LeaveTitleMap();
	G_NewInit();
	playeringame[consoleplayer] = true;

	Demo.Name = next.Name;
	Demo.Map = next.Map;
	Demo.Loop = next.Loop;
	Demo.Alone = next.Alone;
	Demo.Last = false;
	Demo.Words = std::move(words);
	Demo.Next = FIRST_TIC;
	Demo.Held = 0;
	Demo.TurnHeld = 0;
	Demo.Over = Demo.Left = false;
	Demo.Playing = Demo.Starting = true;
	if (!Demo.Alone) D64_StartTrace();
	D64_BorrowSettings(DEMO_SKILL);
	G_InitNew(map.GetChars(), false);
	Demo.Starting = false;
	if (!Demo.Loop && !Demo.Alone) C_HideConsole();	// the command comes from there

	usergame = false;
	players[consoleplayer].FOV = players[consoleplayer].DesiredFOV = DEMO_FOV;
}

bool D64_IsDemo()
{
	return Demo.Playing;
}

bool D64_IsDemoShown()
{
	return Demo.Playing && !Demo.Alone;
}

bool D64_IsDemoLeft()
{
	return Demo.Playing && Demo.Left;
}

bool D64_IsLastDemo()
{
	return Demo.Playing && Demo.Last;
}

static bool FinishDemo(const char *how)
{
	if (!Demo.Playing || Demo.Over || gameaction != ga_nothing) return false;
	DPrintf(DMSG_NOTIFY, "%s: %s after %d tics\n", Demo.Name.GetChars(), how, int(Demo.Next - FIRST_TIC));
	Demo.Over = true;
	return true;
}

void D64_EndDemo(bool key)
{
	if (!FinishDemo(key ? "left" : "over")) return;
	Demo.Left = key;
	gameaction = ga_titleloop;
}

// Its last button is START: the next one of the loop.
static void EndButtons()
{
	if (!FinishDemo("over") || (Demo.Loop && D64_AskNextDemo(true))) return;
	Demo.Last = Demo.Loop;
	gameaction = ga_titleloop;
}

// The dead player asked to live again: the map starts again, but nobody plays (Kex engine 14017f4c0,
// 140140ce0). DOOM64RR tells its story this way.
void D64_RestartDemoMap()
{
	if (!FinishDemo("dead")) return;
	NextDemo.Name = Demo.Name;
	NextDemo.Map = Demo.Map;
	NextDemo.Loop = false;
	NextDemo.Melt = NextDemo.Alone = true;
	gameaction = ga_d64demo;
}

void D64_LeaveDemo()
{
	if (!Demo.Playing || Demo.Starting) return;
	Demo.Playing = Demo.Left = false;
	Demo.Words.Reset();
	D64_EndTrace();
	D64_ReturnSettings();
}

void D64_TraceDemo(FLevelLocals *Level)
{
	if (Demo.Playing && !Demo.Alone) D64_TraceTic(Level, Demo.Next - (NUM_DEMOBUTTONS + 1));
}

void D64_HurryDemo()
{
	while (d64_demofast && Demo.Playing && !Demo.Over && !Demo.Alone && gameaction == ga_nothing && !paused && players[consoleplayer].playerstate != PST_REBORN
		&& players[consoleplayer].playerstate != PST_ENTER) P_Ticker();
}

//==========================================================================
//
// The buttons
//
//==========================================================================

static bool IsHeld(int button)
{
	return (Demo.Held >> button) & 1;
}

static void ChangeWeapon(player_t *player, bool next)
{
	AActor *mo = player->mo, *weapon = nullptr;
	if (next)
	{
		IFVIRTUALPTRNAME(mo, NAME_PlayerPawn, PickNextWeapon) weapon = CallVM<AActor *>(func, mo);
	}
	else
	{
		IFVIRTUALPTRNAME(mo, NAME_PlayerPawn, PickPrevWeapon) weapon = CallVM<AActor *>(func, mo);
	}
	if (weapon != nullptr) mo->UseInventory(weapon);
}

bool D64_ReadDemo()
{
	if (!Demo.Playing) return true;
	if (Demo.Over) return false;
	if (Demo.Alone)
	{
		memset(&players[consoleplayer].cmd, 0, sizeof(usercmd_t));
		return true;
	}

	const uint32_t word = Demo.Next < Demo.Words.Size() ? Demo.Words[Demo.Next] : PAD_START;
	if (word & PAD_START)
	{
		EndButtons();
		return false;
	}
	Demo.Next++;

	const uint32_t before = Demo.Held;
	Demo.Held = 0;
	for (int button = 0; button < NUM_DEMOBUTTONS; button++)
	{
		if (word & Demo.Words[button]) Demo.Held |= 1 << button;
	}
	const uint32_t again = before & Demo.Held;

	if (again & ((1 << DB_LEFT) | (1 << DB_RIGHT))) Demo.TurnHeld = min(Demo.TurnHeld + 1, 9);
	else Demo.TurnHeld = 0;

	const bool run = IsHeld(DB_RUN);
	const int step = run ? 0x2C00 : 0x1C00;
	int forward = 0, side = 0, turn = 0;
	int stick = 0;	// up and down

	if (IsHeld(DB_FORWARD)) forward = step;
	else if (IsHeld(DB_BACK)) forward = -step;
	else stick = int8_t(word & 0xff);

	if (IsHeld(DB_STRAFELEFT)) side -= step;
	if (IsHeld(DB_STRAFERIGHT)) side += step;

	if (IsHeld(DB_STRAFE))
	{
		if (IsHeld(DB_LEFT)) side = -step;
		else if (IsHeld(DB_RIGHT)) side = step;
	}
	else
	{
		const int angle = G_D64TurnStep(run && stick != 0, Demo.TurnHeld);
		if (IsHeld(DB_LEFT)) turn = angle;
		else if (IsHeld(DB_RIGHT)) turn = -angle;
	}

	player_t *player = &players[consoleplayer];
	usercmd_t &cmd = player->cmd;
	player->oldbuttons = cmd.buttons;
	memset(&cmd, 0, sizeof(cmd));
	cmd.forwardmove = forward;
	cmd.sidemove = side;
	cmd.yaw = turn;
	if (IsHeld(DB_ATTACK)) cmd.buttons |= BT_ATTACK;
	if (IsHeld(DB_USE)) cmd.buttons |= BT_USE;

	if (player->mo != nullptr && player->playerstate == PST_LIVE)
	{
		const uint32_t pressed = Demo.Held & ~before;
		if (pressed & (1 << DB_WEAPONBACK)) ChangeWeapon(player, false);
		if (pressed & (1 << DB_WEAPONNEXT)) ChangeWeapon(player, true);
	}

	if (d64_debugdemo && player->mo != nullptr)
	{
		const AActor *mo = player->mo;
		Printf(PRINT_LOG, "demo %d %08x move %d %d %d buttons %d at %d %d %d %08x health %d random %d\n", int(Demo.Next - FIRST_TIC), word,
			forward, side, turn, cmd.buttons, int(floor(mo->X() * 65536)), int(floor(mo->Y() * 65536)), int(floor(mo->Z() * 65536)), mo->Angles.Yaw.BAMs(),
			mo->health, D64_RandomIndex());
	}
	return true;
}

//==========================================================================
//
// d64_playdemo <1 to 4> | <lump> <map number>
//
//==========================================================================

CCMD(d64_playdemo)
{
	const bool named = argv.argc() > 2;
	if (argv.argc() < 2)
	{
		Printf("Usage: d64_playdemo <1 to 4>, or d64_playdemo <lump> <map number>\n");
		return;
	}
	if (gamestate == GS_STARTUP || !(named ? D64_AskDemo(argv[1], atoi(argv[2])) : D64_AskDemo(atoi(argv[1]))))
	{
		Printf("This demo cannot be played now.\n");
	}
}

DEFINE_ACTION_FUNCTION(_Doom64Title, InDemo)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_BOOL(D64_IsDemo());
}

DEFINE_ACTION_FUNCTION(_Doom64Title, IsDemoShown)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_BOOL(D64_IsDemoShown());
}
