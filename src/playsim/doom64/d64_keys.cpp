/*
** d64_keys.cpp
**
** [UZDoom-64] The keys of DOOM 64, for its menus.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (names 14004ed20 and 14004edd0, from its tables
** 1404af840, 1404b7740 and 1404b7320; "Reset Bindings" 14014d680; autorun
** 140180b20; docs/doom64/kex/kex-notes.md, "Étape 6.6d"):
** - the names of the keys come from Doom64.kpf, in the language of the game. Those
**   of the mouse and of the gamepad are not translated;
** - a letter or a sign is that of the keyboard. UZDoom only knows the places of the
**   keys, with the names of an American keyboard: Windows tells what they give;
** - "Autorun: On" or "Autorun: Off" is told as what the player picks up.
**
*/

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "d64_keys.h"

#include "c_bind.h"
#include "c_console.h"
#include "c_cvars.h"
#include "d_eventbase.h"
#include "d_gui.h"
#include "gamestate.h"
#include "gi.h"
#include "gstrings.h"
#include "utf8.h"
#include "keydef.h"
#include "menu.h"
#include "menustate.h"
#include "v_font.h"
#include "vm.h"

#ifdef _WIN32
EXTERN_CVAR(Bool, k_mergekeys)
#endif

struct KeyLabel
{
	int key;
	const char *name;
};

static const KeyLabel KeyLabels[] =
{
	{ KEY_ENTER, "KEY_ENTER" }, { KEY_ESCAPE, "KEY_ESCAPE" }, { KEY_BACKSPACE, "KEY_BACKSPACE" }, { KEY_TAB, "KEY_TAB" },
	{ KEY_SPACE, "KEY_SPACE" }, { 0x3a, "KEY_CAPS_LOCK" }, { 0xb7, "KEY_PRNSCREEN" }, { 0x46, "KEY_SCRLOCK" }, { KEY_PAUSE, "KEY_PAUSE" },
	{ KEY_INS, "KEY_INSERT" }, { KEY_HOME, "KEY_HOME" }, { KEY_PGUP, "KEY_PAGEUP" }, { KEY_DEL, "KEY_DELETE" }, { KEY_END, "KEY_END" },
	{ KEY_PGDN, "KEY_PAGEDOWN" }, { KEY_RIGHTARROW, "KEY_RIGHT" }, { KEY_LEFTARROW, "KEY_LEFT" }, { KEY_DOWNARROW, "KEY_DOWN" },
	{ KEY_UPARROW, "KEY_UP" }, { 0x45, "KEY_NUMLOCK" }, { 0xb5, "KEY_KP_DIVIDE" }, { 0x37, "KEY_KP_MUL" }, { 0x4a, "KEY_KP_MINUS" },
	{ 0x4e, "KEY_KP_PLUS" }, { 0x9c, "KEY_KP_ENTER" }, { 0x4f, "KEY_KP_1" }, { 0x50, "KEY_KP_2" }, { 0x51, "KEY_KP_3" }, { 0x4b, "KEY_KP_4" },
	{ 0x4c, "KEY_KP_5" }, { 0x4d, "KEY_KP_6" }, { 0x47, "KEY_KP_7" }, { 0x48, "KEY_KP_8" }, { 0x49, "KEY_KP_9" }, { 0x52, "KEY_KP_0" },
	{ 0x53, "KEY_KP_PERIOD" }, { KEY_LCTRL, "KEY_LCTRL" }, { KEY_LSHIFT, "KEY_LSHIFT" }, { KEY_LALT, "KEY_LALT" }, { 0x9d, "KEY_RCTRL" },
	{ 0x36, "KEY_RSHIFT" }, { 0xb8, "KEY_RALT" }, { 0xdd, "KEY_APPLICATION" }, { KEY_VOLUMEDOWN, "KEY_VOLUMEDOWN" }, { KEY_VOLUMEUP, "KEY_VOLUMEUP" },
	{ KEY_MOUSE1, "Mouse Left" }, { KEY_MOUSE2, "Mouse Right" }, { KEY_MOUSE3, "Mouse Middle" }, { KEY_MWHEELUP, "Mouse Wheel Up" },
	{ KEY_MWHEELDOWN, "Mouse Wheel Down" }, { KEY_MOUSE4, "Mouse X1" }, { KEY_MOUSE5, "Mouse X2" }, { KEY_MOUSE6, "Mouse X3" },
	{ KEY_PAD_A, "Gamepad A" }, { KEY_PAD_B, "Gamepad B" }, { KEY_PAD_X, "Gamepad X" }, { KEY_PAD_Y, "Gamepad Y" }, { KEY_PAD_BACK, "Back" },
	{ KEY_PAD_START, "Start" }, { KEY_PAD_GUIDE, "Guide" }, { KEY_PAD_LTHUMB, "Left Stick" }, { KEY_PAD_RTHUMB, "Right Stick" },
	{ KEY_PAD_LSHOULDER, "Left Bumper" }, { KEY_PAD_RSHOULDER, "Right Bumper" }, { KEY_PAD_DPAD_UP, "D-Pad Up" }, { KEY_PAD_DPAD_DOWN, "D-Pad Down" },
	{ KEY_PAD_DPAD_LEFT, "D-Pad Left" }, { KEY_PAD_DPAD_RIGHT, "D-Pad Right" }, { KEY_PAD_LTRIGGER, "Left Trigger" }, { KEY_PAD_RTRIGGER, "Right Trigger" },
	// Not in the Kex engine.
	{ KEY_PAD_LTHUMB_UP, "Left Stick Up" }, { KEY_PAD_LTHUMB_DOWN, "Left Stick Down" }, { KEY_PAD_LTHUMB_LEFT, "Left Stick Left" },
	{ KEY_PAD_LTHUMB_RIGHT, "Left Stick Right" }, { KEY_PAD_RTHUMB_UP, "Right Stick Up" }, { KEY_PAD_RTHUMB_DOWN, "Right Stick Down" },
	{ KEY_PAD_RTHUMB_LEFT, "Right Stick Left" }, { KEY_PAD_RTHUMB_RIGHT, "Right Stick Right" },
};

static const KeyLabel SignLabels[] =
{
	{ ';', "KEY_SEMICOLON" }, { '<', "KEY_LESS" }, { '=', "KEY_EQUALS" }, { '>', "KEY_GREATER" }, { '?', "KEY_QUESTION_MARK" }, { '[', "KEY_LEFT_BRACK" },
	{ '\\', "KEY_BACKSLASH" }, { ']', "KEY_RIGHT_BRACK" }, { '^', "KEY_CARET" }, { '-', "KEY_MINUS" }, { ',', "KEY_COMMA" }, { '.', "KEY_PERIOD" },
	{ '/', "KEY_SLASH" }, { '\'', "KEY_QUOTE" }, { '+', "KEY_PLUS" }, { '`', "KEY_BACKQUOTE" },
};

template<size_t count> static FString FindLabel(const KeyLabel (&labels)[count], int key)
{
	for (const KeyLabel &label : labels)
	{
		if (label.key != key) continue;
		const char *text = GStrings.CheckString(label.name);
		return text != nullptr ? text : label.name;
	}
	return "";
}

// UZDoom may count the keys on the left and on the right as the same one.
static bool IsMerged(int key)
{
#ifdef _WIN32
	return k_mergekeys && (key == KEY_LSHIFT || key == KEY_LCTRL || key == KEY_LALT);
#else
	return false;
#endif
}

//==========================================================================
//
// What a key gives without another one, or 0. The upper row of a keyboard
// always counts for its digits, as the first keys of the game.
//
//==========================================================================

static int KeySign(int key)
{
	const bool digit = key >= 0x02 && key <= 0x0b;
	const bool other = (key >= 0x0c && key <= 0x0d) || (key >= 0x10 && key <= 0x1b) || (key >= 0x1e && key <= 0x29) || (key >= 0x2b && key <= 0x35) || key == 0x56;
	if (digit) return "1234567890"[key - 0x02];
	if (!other) return 0;

#ifdef _WIN32
	const int sign = MapVirtualKeyW(MapVirtualKeyW(key, MAPVK_VSC_TO_VK), MAPVK_VK_TO_CHAR) & 0x7fff;
	if (sign > ' ') return sign >= 'A' && sign <= 'Z' ? sign - 'A' + 'a' : sign;
#endif
	const char *name = KeyNames[key];
	return name != nullptr && name[1] == 0 ? tolower(name[0]) : 0;
}

FString D64_KeyName(int key)
{
	if (key <= 0 || key >= NUM_KEYS) return "";
	FString engine = KeyNames[key] != nullptr ? FString(KeyNames[key]) : FStringf("Key_%d", key);
	engine.ReplaceChars('_', ' ');
	if (IsMerged(key)) return engine;
	if ((key >= KEY_F1 && key <= KEY_F10) || key == KEY_F11 || key == KEY_F12) engine.ToLower();

	FString name = FindLabel(KeyLabels, key);
	if (name.IsNotEmpty()) return name;

	const int sign = KeySign(key);
	if (sign == 0) return engine;
	name = FindLabel(SignLabels, sign);
	if (name.IsNotEmpty()) return name;

	name.AppendCharacter(sign);
	return name;
}

// The font of the menus does not have all the signs of a keyboard.
static bool CanDrawKeyName(const FString &name)
{
	const uint8_t *text = (const uint8_t *)name.GetChars();
	while (const int code = GetCharFromString(text))
	{
		if (code > ' ' && BigFont != nullptr && BigFont->GetCharCode(code, true) != code) return false;
	}
	return true;
}

DEFINE_ACTION_FUNCTION(_Doom64Menus, GetKeyName)
{
	PARAM_PROLOGUE;
	PARAM_INT(key);
	const FString name = D64_KeyName(key);
	if (numret > 0) ret[0].SetString(name);
	if (numret > 1) ret[1].SetInt(CanDrawKeyName(name));
	return min(numret, 2);
}

DEFINE_ACTION_FUNCTION(_Doom64Menus, ResetBindings)
{
	PARAM_PROLOGUE;
	C_SetDefaultBindings();
	return 0;
}

//==========================================================================
//
// The Kex engine asks its console before its menus (140059420, 140053530;
// kex-notes.md, "Étape 6.7a"): a key opens it over them, and the same one
// closes it. UZDoom only hears that key in a game, and then closes the
// console with the key that writes ` only, which not all keyboards have.
//
//==========================================================================

static bool IsConsoleSign(int sign)
{
	if (sign >= 'A' && sign <= 'Z') sign += 'a' - 'A';
	for (int key = 1; key <= 0x56; key++)
	{
		const char *command = Bindings.GetBind(key);
		if (command != nullptr && !stricmp(command, "toggleconsole") && KeySign(key) == sign) return true;
	}
	return false;
}

bool D64_ConsoleKey(const event_t *ev)
{
	static int held;	// its repeats and its character are for nobody

	if (!C_OverMenus || ev->type != EV_GUI_Event) return false;
	if (ev->subtype == EV_GUI_KeyRepeat || ev->subtype == EV_GUI_Char) return held != 0 && ev->data1 == held;
	if (ev->subtype == EV_GUI_KeyUp && ev->data1 == held) held = 0;
	if (ev->subtype != EV_GUI_KeyDown) return false;

	held = 0;
	const bool open = ConsoleState == c_down || ConsoleState == c_falling;
	const bool menu = (menuactive == MENU_On || menuactive == MENU_OnNoPause) && CurrentMenu != nullptr && CurrentMenu->TranslateKeyboardEvents();
	if (gamestate == GS_FULLCONSOLE || !(open || menu) || ev->data3 != 0 || !IsConsoleSign(ev->data1)) return false;

	held = ev->data1;
	C_ToggleConsole();
	return true;
}

//==========================================================================
//
// UZDoom tells what "toggle" did with these texts.
//
//==========================================================================

void D64_NameAutorun(FBaseCVar &run)
{
	if (!(gameinfo.flags & GI_DOOM64)) return;

	const char *text = GStrings.CheckString("M_AUTORUN");
	if (text == nullptr) return;
	FString on = text, off = text;
	on.Substitute("${0}", GStrings.GetString("M_ON"));
	off.Substitute("${0}", GStrings.GetString("M_OFF"));
	run.SetToggleMessages(on.GetChars(), off.GetChars());
}
