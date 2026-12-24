/*
** doom64_bindings.zs
**
** [UZDoom-64] The keys of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (drawing 140144d60 and 140144630, tic 1401472c0,
** keys 140148400, mouse 1401460f0, "Reset Bindings" 14014d680), checked on a video
** of it, and compared with DOOM64-RE (m_main.c), Doom64EX (m_menu.cc) and DZDoom
** (docs/doom64/kex/kex-notes.md, "Étape 6.6d"). Written for UZDoom: no code is
** copied.
** - A line has a command, and on its right, in white, its keys: one after the
**   other, for 50 tics each.
** - Its choice asks for a key: the screen is four times darker, and does not listen
**   for 5 tics. A key of the command leaves it, another one is added. Escape and
**   the start button of a gamepad change nothing. Then nothing is read for 10 tics.
** The names of the keys are in src/playsim/doom64/d64_keys.cpp.
**
** A key has a single command in UZDoom: it leaves the one it had. It may have
** another one while the automap is open, for the zoom.
**
*/

//===========================================================================
//
// Items for menudef.txt, for lists of the class Doom64BindingsMenu:
//   Doom64Key "text", "key", "console command"
//   Doom64MapKey "text", "key", "console command", while the automap is open
//
//===========================================================================

class ListMenuItemDoom64Key : ListMenuItemTextItem
{
	String mCommand;
	KeyBindings mKeys;

	void Init(ListMenuDescriptor desc, String text, String hotkey, String command)
	{
		Super.Init(desc, text, hotkey, 'Doom64Key');
		mCommand = command;
		mKeys = Bindings;
	}

	// Takes the key back if it already had this command.
	void Change(int key)
	{
		mKeys.SetBind(key, mKeys.GetBinding(key) ~== mCommand ? "" : mCommand);
	}

	void Clear()
	{
		mKeys.UnbindACommand(mCommand);
	}

	// The sticks are not keys for the Kex engine: only shown for a command that has nothing else.
	void GetKeys(out Array<int> keys)
	{
		Array<int> all;
		mKeys.GetAllKeysForCommand(all, mCommand);
		for (int i = 0; i < all.Size(); i++)
		{
			if (all[i] < InputEvent.Key_JoyAxis1Plus || all[i] > InputEvent.Key_Pad_RThumb_Up) keys.Push(all[i]);
		}
		if (keys.Size() == 0) keys.Copy(all);
	}
}

class ListMenuItemDoom64MapKey : ListMenuItemDoom64Key
{
	void Init(ListMenuDescriptor desc, String text, String hotkey, String command)
	{
		Super.Init(desc, text, hotkey, command);
		mKeys = AutomapBindings;
	}
}

//===========================================================================
//
//
//
//===========================================================================

class Doom64BindingsMenu : Doom64ListMenu
{
	const BASE_SCALE = 1.5;
	const KEYS_X = 176;
	const KEY_TIME = 50;
	const DEAF_TIME = 5;		// before the key is read
	const REST_TIME = 10;		// after it
	const ASK_Y = 96;
	const ASK_Y2 = 116;

	protected bool mAsking;
	protected int mTics;		// before the menu listens again

	protected ListMenuItemDoom64Key GetKeyItem(int line)
	{
		return ListMenuItemDoom64Key(mDesc.mItems[mRows[line]]);
	}

	override double BaseScale()
	{
		return BASE_SCALE;
	}

	// The keys must have enough place on the right of the texts.
	override double LineFit(int line)
	{
		if (GetKeyItem(line) == null) return Super.LineFit(line);
		int width = LineWidth(line);
		return width >= KEYS_X ? double(KEYS_X - 20) / width : 1;
	}

	protected int KeysX(double scale)
	{
		return int(((scale - BASE_SCALE) * scale + 1) * KEYS_X);
	}

	override bool IsOnRow(int line, double x, double y, double scale)
	{
		if (GetKeyItem(line) == null) return Super.IsOnRow(line, x, y, scale);
		return y < LineHeight() && x <= max(320 - GetLeft(), LineWidth(line));
	}

	//===========================================================================
	//
	// Input. The key to read must come as it is, not as for a menu.
	//
	//===========================================================================

	override void Choose()
	{
		if (GetKeyItem(mChosen) == null)
		{
			Super.Choose();
			return;
		}
		MenuSound("menu/choose");
		mAsking = true;
		mTics = DEAF_TIME;
		menuactive = Menu.WaitKey;
	}

	protected void StopAsking(int rest)
	{
		mAsking = false;
		mTics = rest;
		menuactive = Menu.On;
	}

	override bool OnInputEvent(InputEvent ev)
	{
		if (!mAsking) return Super.OnInputEvent(ev);
		if (ev.Type == InputEvent.Type_KeyDown) TakeKey(ev.KeyScan);
		return true;
	}

	protected void TakeKey(int key)
	{
		if (mTics > 0) return;
		if (key == InputEvent.Key_Escape || key == InputEvent.Key_Pad_Start)
		{
			StopAsking(0);
			return;
		}
		GetKeyItem(mChosen).Change(key);
		StopAsking(REST_TIME);
	}

	override bool OnUIEvent(UIEvent ev)
	{
		if (mKex && mTics > 0)
		{
			if (ev.Type == UIEvent.Type_MouseMove) PutMouse(ev.MouseX, ev.MouseY);
			return true;
		}
		return Super.OnUIEvent(ev);
	}

	override bool MenuEvent(int mkey, bool fromcontroller)
	{
		if (mKex && (mAsking || mTics > 0)) return true;

		// Not in the Kex engine: a command without a key.
		if (mKex && mkey == MKEY_Clear && mLeave == LEAVE_No && mAlpha == 255 && GetKeyItem(mChosen) != null)
		{
			GetKeyItem(mChosen).Clear();
			MenuSound("menu/change");
			return true;
		}
		return Super.MenuEvent(mkey, fromcontroller);
	}

	override void Ticker()
	{
		Super.Ticker();
		if (mTics > 0) mTics--;
	}

	//===========================================================================
	//
	//
	//
	//===========================================================================

	override void DrawSetting(int line, double x, double y, double scale, int red)
	{
		let item = GetKeyItem(line);
		if (item == null) return;

		Array<int> keys;
		item.GetKeys(keys);
		String text = StringTable.Localize("$M_UNBOUND_PC");
		bool big = true;
		if (keys.Size() > 0) [text, big] = Doom64Menus.GetKeyName(keys[MenuTime() / KEY_TIME % keys.Size()]);
		if (big) DrawLine(text, x + KeysX(scale), y, scale, Font.CR_UNTRANSLATED);
		else DrawLine(text, x + KeysX(scale), y - 1, scale, Font.CR_WHITE, NewSmallFont);
	}

	protected void DrawAsked(String text, int y)
	{
		let fnt = TextFont(text);
		Screen.DrawText(fnt, Font.CR_UNTRANSLATED, 160 - fnt.StringWidth(text) / 2, y, text, DTA_VirtualWidth, 320, DTA_VirtualHeight, 240,
			DTA_FullscreenScale, FSMode_ScaleToFit43, DTA_Color, 0xffc0c0c0);
	}

	override void Drawer()
	{
		Super.Drawer();
		if (!mAsking) return;

		Screen.Dim("00 00 00", 1 - 0x40 / 255., 0, 0, Screen.GetWidth(), Screen.GetHeight());
		DrawAsked(StringTable.Localize("$M_ENTER_INPUT_FOR"), ASK_Y);
		DrawAsked(LineText(mChosen), ASK_Y2);
	}
}

//===========================================================================
//
// "Reset Binds": all keys, those of the automap too, get their first command
// again. "Cancel" is always the first choice.
//
//===========================================================================

class Doom64ResetBindsMenu : Doom64ConfirmMenu
{
	override void Choose()
	{
		if (mDesc.mItems[mRows[mChosen]].GetAction() == 'Doom64ResetBinds')
		{
			Doom64Menus.ResetBindings();
			GoBack();
		}
		else Super.Choose();
	}
}
