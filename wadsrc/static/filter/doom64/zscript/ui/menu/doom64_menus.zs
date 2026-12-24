/*
** doom64_menus.zs
**
** [UZDoom-64] The menus of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (tic 1401472c0, drawing 140144d60, scale 140144b30,
** background 140145db0, list 140143a20, 140143af0 and 140143bc0, back 140143d00,
** mouse 1401460f0, letters 1401470e0), checked on videos of it, and compared with
** DOOM64-RE (m_main.c), Doom64EX (m_menu.cc) and DZDoom
** (docs/doom64/kex/kex-notes.md, "Étape 6.6a"). Written for UZDoom: no code is
** copied. On a screen of 320x240:
** - the title, centered, at y 20; a line every 20, in dark red; an animated skull
**   on the left of the chosen one. The game behind is half as bright;
** - a list stops at y 180: "More..." tells that lines are hidden, below or above,
**   and the list follows the choice;
** - a text of more than 200 makes the whole menu smaller, as much as it needs;
** - from a menu to another, the text fades out for 13 tics, then in for 13. The
**   first menu comes at once;
** - the mouse chooses the line it moves to, a letter the next line that starts
**   with it. The line chosen when leaving for another menu is remembered.
**
** What the menus hold is in filter/doom64/menudef.txt, which one is opened in
** d64_menus.cpp. d64_menus 0 gives those of UZDoom instead.
**
*/

class Doom64ListMenu : ListMenu
{
	const LINE_HEIGHT = 20;
	const LIST_END = 181;
	const TEXT_WIDTH = 200;
	const FADE_STEP = 20;

	enum ELeave
	{
		LEAVE_No,
		LEAVE_Forward,		// for what the chosen line opens
		LEAVE_Back,
	}

	protected bool mKex;			// else drawn by UZDoom
	protected String mTitle;
	protected Array<int> mRows;		// items of the lines shown
	protected int mChosen;			// line
	protected int mFirst;			// first visible one
	protected int mAlpha;
	protected ELeave mLeave;		// fading out

	override void Init(Menu parent, ListMenuDescriptor desc)
	{
		Super.Init(parent, desc);
		mKex = d64_menus;
		for (int i = 0; i < mDesc.mItems.Size(); i++)
		{
			let item = mDesc.mItems[i];
			let title = ListMenuItemStaticText(item);
			if (title != null) mTitle = title.mText;
			if (!item.Selectable()) continue;
			// Images, added by a mod: those of UZDoom know how to draw them.
			if (!(item is "ListMenuItemTextItem")) mKex = false;
			if (IsShown(item)) mRows.Push(i);
		}
		if (mRows.Size() == 0) mKex = false;
		if (!mKex) return;

		DontDim = true;
		mAlpha = parent != null ? 0 : 255;
		mChosen = 0;
		for (int i = 0; i < mRows.Size(); i++)
		{
			if (mRows[i] == mDesc.mSelectedItem) mChosen = i;
		}
		FollowChoice();
	}

	// Lines that make no sense now are left out.
	protected virtual bool IsShown(ListMenuItem item)
	{
		return true;
	}

	//===========================================================================
	//
	// The list
	//
	//===========================================================================

	protected String LineText(int line)
	{
		return StringTable.Localize(ListMenuItemTextItem(mDesc.mItems[mRows[line]]).mText);
	}

	protected static Font TextFont(String text)
	{
		return generic_ui && !BigFont.CanPrint(text) ? NewSmallFont : BigFont;
	}

	protected double GetScale()
	{
		double fit = 1;
		for (int i = 0; i < mRows.Size(); i++)
		{
			String text = LineText(i);
			int width = TextFont(text).StringWidth(text);
			if (width >= TEXT_WIDTH) fit = min(fit, double(TEXT_WIDTH) / width);
		}
		return 2 - fit;
	}

	protected int GetTop()
	{
		return int(mDesc.mItems[mRows[0]].GetY());
	}

	// First line hidden below, or -1. When only the last line is too low, it is drawn all the same.
	protected int FirstHidden()
	{
		int end = int(GetScale() * LIST_END), y = GetTop();
		for (int i = mFirst; i < mRows.Size(); i++)
		{
			y += LINE_HEIGHT;
			if (y >= end) return i + 1 < mRows.Size() ? i + 1 : -1;
		}
		return -1;
	}

	protected void FollowChoice()
	{
		if (mFirst > mChosen) mFirst = mChosen;
		for (int hidden = FirstHidden(); hidden != -1 && hidden <= mChosen; hidden = FirstHidden()) mFirst++;
	}

	protected void MoveTo(int line)
	{
		if (line < 0) line = mRows.Size() - 1;
		else if (line >= mRows.Size()) line = 0;
		mChosen = line;
		FollowChoice();
		MenuSound("menu/cursor");
	}

	//===========================================================================
	//
	// Input
	//
	//===========================================================================

	override bool MenuEvent(int mkey, bool fromcontroller)
	{
		if (!mKex) return Super.MenuEvent(mkey, fromcontroller);
		if (mLeave != LEAVE_No) return true;

		switch (mkey)
		{
		case MKEY_Up:
			MoveTo(mChosen - 1);
			return true;

		case MKEY_Down:
			MoveTo(mChosen + 1);
			return true;

		case MKEY_Enter:
			if (mAlpha == 255) Choose();
			return true;

		case MKEY_Back:
			if (mAlpha == 255) GoBack();
			return true;
		}
		return false;
	}

	override bool OnUIEvent(UIEvent ev)
	{
		if (!mKex) return Super.OnUIEvent(ev);
		if (mLeave != LEAVE_No || mAlpha < 255) return false;

		if (ev.Type == UIEvent.Type_KeyDown && ev.KeyChar > 0)
		{
			int letter = String.CharLower(ev.KeyChar);
			for (int i = 1; i < mRows.Size(); i++)
			{
				int line = (mChosen + i) % mRows.Size();
				if (String.CharLower(LineText(line).GetNextCodePoint(0)) == letter)
				{
					MoveTo(line);
					break;
				}
			}
		}
		else if (ev.Type == UIEvent.Type_MouseMove)
		{
			PointAt(ev.MouseX, ev.MouseY);
		}
		else if (ev.Type == UIEvent.Type_LButtonDown)
		{
			PointAt(ev.MouseX, ev.MouseY);
			Choose();
		}
		return false;
	}

	protected void PointAt(int mousex, int mousey)
	{
		double scale = GetScale();
		let [left, top, width, height] = Screen.GetFullscreenRect(320, 240, FSMode_ScaleToFit43);
		double x = (mousex - left) * 320 * scale / width - mDesc.mXpos;
		double y = (mousey - top) * 240 * scale / height - GetTop();
		if (x < 0 || y < 0) return;

		int line = mFirst + int(y / LINE_HEIGHT), hidden = FirstHidden();
		if (line >= mRows.Size() || (hidden != -1 && line >= hidden)) return;
		String text = LineText(line);
		if (x <= TextFont(text).StringWidth(text)) mChosen = line;
	}

	protected virtual void Choose()
	{
		MenuSound("menu/choose");
		let item = mDesc.mItems[mRows[mChosen]];
		if (ActsAtOnce(item.GetAction())) item.Activate();
		else Leave(LEAVE_Forward);
	}

	// What closes the menus does not wait for the text to fade.
	protected static bool ActsAtOnce(Name order)
	{
		return order == 'Startgame' || order == 'Doom64Quit' || order == 'Doom64EndGame' || order == 'Doom64Restart';
	}

	protected void GoBack()
	{
		if (mParentMenu == null)
		{
			Close();
			menuDelegate.MenuDismissed();
			return;
		}
		MenuSound("menu/backup");
		Leave(LEAVE_Back);
	}

	protected void Leave(ELeave how)
	{
		mDesc.mSelectedItem = mRows[mChosen];
		mLeave = how;
	}

	//===========================================================================
	//
	//
	//
	//===========================================================================

	override void Ticker()
	{
		Super.Ticker();
		if (!mKex) return;

		if (mLeave == LEAVE_No)
		{
			mAlpha = min(mAlpha + FADE_STEP, 255);
			return;
		}
		mAlpha = max(mAlpha - FADE_STEP, 0);
		if (mAlpha > 0) return;

		bool back = mLeave == LEAVE_Back;
		mLeave = LEAVE_No;
		if (back) Close();
		else mDesc.mItems[mRows[mChosen]].Activate();
	}

	override void OnReturn()
	{
		mAlpha = 0;
	}

	protected void DrawLine(String text, double x, double y, double scale, int color)
	{
		Screen.DrawText(TextFont(text), color, x, y, text, DTA_VirtualWidthF, 320 * scale, DTA_VirtualHeightF, 240 * scale,
			DTA_FullscreenScale, FSMode_ScaleToFit43, DTA_Alpha, mAlpha / 255.);
	}

	override void Drawer()
	{
		if (!mKex)
		{
			Super.Drawer();
			return;
		}

		Screen.Dim("00 00 00", 0.5, 0, 0, Screen.GetWidth(), Screen.GetHeight());

		double scale = GetScale();
		int red = Font.FindFontColor("Doom64Red");
		String title = StringTable.Localize(mTitle);
		int lineend = title.IndexOf("\n");	// The first line is centered, and the next one starts under it.
		int width = TextFont(title).StringWidth(lineend >= 0 ? title.Left(lineend) : title);
		DrawLine(title, scale == 1 ? 160 - width / 2 : int(160 * scale - width * 0.5), 20, scale, red);

		int x = int(mDesc.mXpos), y = GetTop(), hidden = FirstHidden();
		if (mFirst > 0) DrawLine(StringTable.Localize("$M_MORE_UP"), x, y - LINE_HEIGHT, scale, Font.CR_UNTRANSLATED);
		for (int i = mFirst; i < (hidden != -1 ? hidden : mRows.Size()); i++)
		{
			DrawLine(LineText(i), x, y, scale, red);
			if (i == mChosen)
			{
				TextureID skull = TexMan.CheckForTexture(String.Format("D64SKUL%d", (MenuTime() / 4) % 8 + 1));
				Screen.DrawTexture(skull, false, x - 37, y - 9, DTA_VirtualWidthF, 320 * scale, DTA_VirtualHeightF, 240 * scale,
					DTA_FullscreenScale, FSMode_ScaleToFit43, DTA_Alpha, mAlpha / 255.);
			}
			y += LINE_HEIGHT;
		}
		if (hidden != -1) DrawLine(StringTable.Localize("$M_MORE_DOWN"), x, y, scale, Font.CR_UNTRANSLATED);
	}
}

//===========================================================================
//
// The menu of a game. The Kex engine has a list for each case.
//
//===========================================================================

class Doom64PauseMenu : Doom64ListMenu
{
	override bool IsShown(ListMenuItem item)
	{
		Name opens = item.GetAction();
		if (opens == 'SaveGameMenu') return gamestate == GS_LEVEL && (players[consoleplayer].health > 0 || multiplayer);
		if (opens == 'Doom64RestartMenu') return gamestate == GS_LEVEL && !netgame;
		if (opens == 'Doom64EndGameMenu') return !netgame;
		return true;
	}
}

//===========================================================================
//
// Yes or no. "No" is always the first choice.
//
//===========================================================================

class Doom64ConfirmMenu : Doom64ListMenu
{
	override void Init(Menu parent, ListMenuDescriptor desc)
	{
		Super.Init(parent, desc);
		for (int i = 0; i < mRows.Size(); i++)
		{
			if (mDesc.mItems[mRows[i]].GetAction() == 'Doom64Back') mChosen = i;
		}
		if (!mKex && mRows.Size() > 0) mDesc.mSelectedItem = mRows[mChosen];
	}

	override void Choose()
	{
		if (mDesc.mItems[mRows[mChosen]].GetAction() == 'Doom64Back') GoBack();
		else Super.Choose();
	}
}
