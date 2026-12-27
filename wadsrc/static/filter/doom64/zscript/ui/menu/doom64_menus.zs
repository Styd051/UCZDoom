/*
** doom64_menus.zs
**
** [UCZDoom] The menus of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (tic 1401472c0, drawing 140144d60, scale 140144b30,
** background 140145db0, list 140143a20, 140143af0 and 140143bc0, back 140143d00,
** mouse 1401460f0, wheel 140148400, letters 1401470e0), checked on videos of it, and compared with
** DOOM64-RE (m_main.c), Doom64EX (m_menu.cc) and DZDoom
** (docs/doom64/kex/kex-notes.md, "Étape 6.6a"). Written for UZDoom: no code is
** copied. On a screen of 320x240:
** - the title, centered, at y 20; a line every 20, in dark red; an animated skull
**   on the left of the chosen one. The game behind is half as bright;
** - a list stops at y 180: "More..." tells that lines are hidden, below or above,
**   and the list follows the choice;
** - a text of more than 200 makes the whole menu smaller, as much as it needs. The
**   Kex engine counts 6 more for each text: its end, as for a sign that it has not;
** - from a menu to another, the text fades out for 13 tics, then in for 13. The
**   first menu comes at once;
** - the mouse chooses the line it moves to, a letter the next line that starts
**   with it. The line chosen when leaving for another menu is remembered;
** - the wheel moves a long list by a line, without a sound. Then the line under
**   the pointer is chosen, or else the nearest one that is still visible.
** "Features" is another kind of list, in the small font, with values. The menus of
** settings are in doom64_settings.zs, that of the keys in doom64_bindings.zs, that
** of the passwords in doom64_password.zs, that of the tests in doom64_development.zs.
**
** What the menus hold is in filter/doom64/menudef.txt, which one is opened in
** d64_menus.cpp. d64_menus 0 gives those of UZDoom instead.
**
*/

class Doom64ListMenu : ListMenu
{
	const LIST_END = 181;
	const TEXT_WIDTH = 200;
	const TEXT_END = 6;				// more than what is seen, for each text
	const FADE_STEP = 20;

	enum ELeave
	{
		LEAVE_No,
		LEAVE_Forward,		// for what the chosen line opens
		LEAVE_Back,
	}

	protected bool mKex;			// else drawn by UZDoom
	protected String mTitle;
	protected double mTitleY;
	protected Array<int> mRows;		// items of the lines shown
	protected int mChosen;			// line
	protected int mFirst;			// first visible one
	protected int mAlpha;
	protected ELeave mLeave;		// fading out
	protected Name mNext;			// menu that comes instead of the one before, when leaving for it
	protected bool mPointed;		// the place of the mouse is known
	protected int mMouseX, mMouseY;

	override void Init(Menu parent, ListMenuDescriptor desc)
	{
		Super.Init(parent, desc);
		mKex = d64_menus;
		for (int i = 0; i < mDesc.mItems.Size(); i++)
		{
			let item = mDesc.mItems[i];
			let title = ListMenuItemStaticText(item);
			if (title != null)
			{
				mTitle = title.mText;
				mTitleY = title.GetY();
			}
			if (!item.Selectable()) continue;
			// Images, added by a mod: those of UZDoom know how to draw them.
			if (!(item is "ListMenuItemTextItem")) mKex = false;
			if (IsShown(item)) mRows.Push(i);
		}
		if (mRows.Size() == 0) mKex = false;
		if (!mKex) return;

		DontDim = true;
		mAlpha = parent != null ? 0 : 255;
		let from = Doom64ListMenu(parent);
		if (from != null && from.mPointed) PutMouse(from.mMouseX, from.mMouseY);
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
		if (item.GetAction() == 'Doom64Credits') return gamestate == GS_DEMOSCREEN || gamestate == GS_TITLELEVEL;
		return item.GetAction() != 'Doom64PasswordMenu' || !netgame;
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

	protected virtual int LineHeight()
	{
		return 20;
	}

	protected virtual Font LineFont(String text)
	{
		return TextFont(text);
	}

	protected static Font TextFont(String text)
	{
		return generic_ui && !BigFont.CanPrint(text) ? NewSmallFont : BigFont;
	}

	protected int LineWidth(int line)
	{
		String text = LineText(line);
		return LineFont(text).StringWidth(text) + TEXT_END;
	}

	// How much smaller a line must be to have enough place.
	protected virtual double LineFit(int line)
	{
		int width = LineWidth(line);
		double place = TEXT_WIDTH * BaseScale();
		return width >= place ? place / width : 1;
	}

	// Of a menu whose texts are short: 1.5 for some of the Kex engine, with smaller letters.
	protected virtual double BaseScale()
	{
		return 1;
	}

	protected double GetScale()
	{
		double fit = 1;
		for (int i = 0; i < mRows.Size(); i++) fit = min(fit, LineFit(i));
		return BaseScale() + 1 - fit;
	}

	// Of one line, with all that it shows.
	protected virtual int RowHeight(int line)
	{
		return LineHeight();
	}

	protected virtual bool IsOnRow(int line, double x, double y, double scale)
	{
		return y < LineHeight() && x <= LineWidth(line);
	}

	protected virtual int GetLeft()
	{
		return int(mDesc.mXpos);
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
			y += RowHeight(i);
			if (y >= end) return i + 1 < mRows.Size() ? i + 1 : -1;
		}
		return -1;
	}

	protected void FollowChoice()
	{
		if (mFirst > mChosen) mFirst = mChosen;
		for (int hidden = FirstHidden(); hidden != -1 && hidden <= mChosen; hidden = FirstHidden()) mFirst++;
	}

	protected void Scroll(int step)
	{
		if (step < 0 ? mFirst == 0 : FirstHidden() == -1) return;
		mFirst += step;

		int hidden = FirstHidden();
		mChosen = clamp(mChosen, mFirst, (hidden != -1 ? hidden : mRows.Size()) - 1);
		if (mPointed) PointAt(mMouseX, mMouseY);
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

		// UZDoom does not tell where the mouse is when its wheel turns.
		if (ev.Type == UIEvent.Type_MouseMove || ev.Type == UIEvent.Type_LButtonDown) PutMouse(ev.MouseX, ev.MouseY);

		if (mLeave != LEAVE_No) return false;
		if (ev.Type == UIEvent.Type_WheelUp || ev.Type == UIEvent.Type_WheelDown)
		{
			Scroll(ev.Type == UIEvent.Type_WheelUp ? -1 : 1);
			return true;
		}
		if (mAlpha < 255) return false;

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

	protected void PutMouse(int mousex, int mousey)
	{
		mPointed = true;
		mMouseX = mousex;
		mMouseY = mousey;
	}

	// Place of the mouse, from the start of the first line.
	protected double, double FromFirstLine(int mousex, int mousey, double scale)
	{
		let [left, top, width, height] = Screen.GetFullscreenRect(320, 240, FSMode_ScaleToFit43);
		return (mousex - left) * 320 * scale / width - GetLeft(), (mousey - top) * 240 * scale / height - GetTop();
	}

	// Line under the mouse, or -1.
	protected virtual int LineAt(int mousex, int mousey)
	{
		double scale = GetScale();
		let [x, y] = FromFirstLine(mousex, mousey, scale);
		if (x < 0 || y < 0) return -1;

		int hidden = FirstHidden();
		for (int i = mFirst; i < (hidden != -1 ? hidden : mRows.Size()); i++)
		{
			if (y < RowHeight(i)) return IsOnRow(i, x, y, scale) ? i : -1;
			y -= RowHeight(i);
		}
		return -1;
	}

	protected void PointAt(int mousex, int mousey)
	{
		int line = LineAt(mousex, mousey);
		if (line != -1) mChosen = line;
	}

	protected virtual void Choose()
	{
		let item = mDesc.mItems[mRows[mChosen]];
		if (item.GetAction() == 'Doom64Back')
		{
			GoBack();
			return;
		}
		MenuSound("menu/choose");
		if (ActsAtOnce(item.GetAction())) item.Activate();
		else Leave(LEAVE_Forward);
	}

	// What closes the menus does not wait for the text to fade.
	protected static bool ActsAtOnce(Name order)
	{
		return order == 'Startgame' || order == 'Doom64Quit' || order == 'Doom64EndGame' || order == 'Doom64Restart' || order == 'Doom64Credits';
	}

	protected virtual void GoBack()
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
		if (!back)
		{
			mDesc.mItems[mRows[mChosen]].Activate();
			return;
		}
		Name next = mNext;
		let parent = Doom64ListMenu(mParentMenu);
		if (parent != null && mPointed) parent.PutMouse(mMouseX, mMouseY);
		Close();
		if (next != 'None') Menu.SetMenu(next);
	}

	override void OnReturn()
	{
		mAlpha = 0;
	}

	protected void DrawLine(String text, double x, double y, double scale, int color, Font fnt = null)
	{
		Screen.DrawText(fnt ? fnt : TextFont(text), color, x, y, text, DTA_VirtualWidthF, 320 * scale, DTA_VirtualHeightF, 240 * scale,
			DTA_FullscreenScale, FSMode_ScaleToFit43, DTA_Alpha, mAlpha / 255.);
	}

	// The Kex engine reads these pictures a little further than where they start in SYMBOLS, 260x155
	// (1401962e0: 0.001 of its width, 0.005 of its height), and draws that at their full size.
	const PICTURE_LEFT = 0.001 * 260;
	const PICTURE_TOP = 0.005 * 155;

	protected void DrawPicture(String name, double x, double y, double scale)
	{
		let tex = TexMan.CheckForTexture(name);
		let [width, height] = TexMan.GetSize(tex);
		Screen.DrawTexture(tex, false, x, y, DTA_VirtualWidthF, 320 * scale, DTA_VirtualHeightF, 240 * scale, DTA_FullscreenScale, FSMode_ScaleToFit43,
			DTA_SrcX, PICTURE_LEFT, DTA_SrcY, PICTURE_TOP, DTA_SrcWidth, width - 2 * PICTURE_LEFT, DTA_SrcHeight, height - PICTURE_TOP,
			DTA_DestWidth, width, DTA_DestHeight, height, DTA_Alpha, mAlpha / 255.);
	}

	// The screen behind is half as bright.
	protected virtual bool IsOverDark()
	{
		return true;
	}

	override void Drawer()
	{
		if (!mKex)
		{
			Super.Drawer();
			return;
		}

		if (IsOverDark()) Screen.Dim("00 00 00", 0.5, 0, 0, Screen.GetWidth(), Screen.GetHeight());

		double scale = GetScale();
		int red = Font.FindFontColor("Doom64Red");
		String title = StringTable.Localize(mTitle);
		int lineend = title.IndexOf("\n");	// The first line is centered, and the next one starts under it.
		int width = TextFont(title).StringWidth(lineend >= 0 ? title.Left(lineend) : title);
		DrawLine(title, scale == 1 ? 160 - width / 2 : int(160 * scale - (width + TEXT_END) * 0.5), mTitleY, scale, red);
		DrawLines(scale, red);
	}

	protected virtual void DrawLines(double scale, int red)
	{
		int x = GetLeft(), y = GetTop(), hidden = FirstHidden();
		if (mFirst > 0) DrawLine(StringTable.Localize("$M_MORE_UP"), x, y - LineHeight(), scale, Font.CR_UNTRANSLATED);
		for (int i = mFirst; i < (hidden != -1 ? hidden : mRows.Size()); i++)
		{
			DrawLine(LineText(i), x, y, scale, red);
			DrawSetting(i, x, y, scale, red);
			if (i == mChosen) DrawPicture(String.Format("D64SKUL%d", (MenuTime() / 4) % 8 + 1), x - 37, y - 9, scale);
			y += RowHeight(i);
		}
		if (hidden != -1) DrawLine(StringTable.Localize("$M_MORE_DOWN"), x, y, scale, Font.CR_UNTRANSLATED);
	}

	protected virtual void DrawSetting(int line, double x, double y, double scale, int red)
	{
	}
}

//===========================================================================
//
// "Start", on the title screen (Kex engine 140148b90, record 140541480). It
// is always there: d64_menus.cpp opens it, and nothing closes it.
//
//===========================================================================

class Doom64StartMenu : Doom64ListMenu
{
	override void Init(Menu parent, ListMenuDescriptor desc)
	{
		Super.Init(parent, desc);
		mAlpha = 0;
	}

	override bool IsOverDark()
	{
		return false;
	}

	override void GoBack()
	{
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
		if (opens == 'Doom64FeaturesMenu') return d64_unlockfeatures && !netgame;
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
}

//===========================================================================
//
// "Features", the cheats (Kex engine 14014f3a0, 14014f8c0). What they do is
// in d64_features.cpp. A line every 10, in the small font, with its value;
// a small arrow on the left of the chosen one.
// - Left and right choose the level, without going from the last to the first.
// - What was given shows "100%" until the menu is closed.
// - The values are at 144, or further if the texts are long. In Spanish, the
//   Kex engine puts them at 180.
// Not there: the warning about the achievements. The Kex engine only shows it
// when it has some.
//
//===========================================================================

class Doom64FeaturesMenu : Doom64ListMenu
{
	const VALUES_X = 144;

	protected bool mGiven[Doom64Features.CHEAT_LockMonsters + 1];

	override void Init(Menu parent, ListMenuDescriptor desc)
	{
		Super.Init(parent, desc);
		Doom64Features.FindLevels(IsDevelopment());
	}

	protected virtual bool IsDevelopment()
	{
		return false;
	}

	override int LineHeight()
	{
		return 10;
	}

	override Font LineFont(String text)
	{
		return generic_ui && !SmallFont.CanPrint(text) ? NewSmallFont : SmallFont;
	}

	protected Name LineOrder(int line)
	{
		return mDesc.mItems[mRows[line]].GetAction();
	}

	protected static int FindCheat(Name order)
	{
		static const Name orders[] =
		{
			'Doom64Invulnerable', 'Doom64Health', 'Doom64Keys', 'Doom64Weapons', 'Doom64Map',
			'Doom64Demigod', 'Doom64NoClip', 'Doom64Freeze', 'Doom64LockMonsters'
		};
		for (int i = 0; i < orders.Size(); i++)
		{
			if (orders[i] == order) return i;
		}
		return -1;
	}

	protected virtual int ValuesX()
	{
		int width = 0;
		for (int i = 0; i < mRows.Size(); i++)
		{
			String text = LineText(i);
			width = max(width, LineFont(text).StringWidth(text)) + 4;
		}
		return max(width, StringTable.Localize("$D64FEATURES_VALUES").ToInt());
	}

	override int GetLeft()
	{
		String place = StringTable.Localize("$D64FEATURES_LEFT");
		int moved = place.ToInt();
		return moved > 0 ? moved : Super.GetLeft() - (ValuesX() - VALUES_X) / 2;
	}

	override bool MenuEvent(int mkey, bool fromcontroller)
	{
		if (mKex && mLeave == LEAVE_No && mAlpha == 255 && LineOrder(mChosen) == 'Doom64Warp' && (mkey == MKEY_Left || mkey == MKEY_Right))
		{
			if (Doom64Features.MoveLevel(mkey == MKEY_Left ? -1 : 1)) MenuSound("menu/change");
			return true;
		}
		return Super.MenuEvent(mkey, fromcontroller);
	}

	override void Choose()
	{
		Name order = LineOrder(mChosen);
		int cheat = FindCheat(order);
		if (order == 'Doom64Warp')
		{
			MenuSound("menu/choose");
			Doom64Features.Warp();
		}
		else if (cheat >= 0)
		{
			MenuSound("menu/change");
			mGiven[cheat] = true;
			Doom64Features.Cheat(cheat);
		}
		else Super.Choose();
	}

	// What a line shows: its text and its value.
	protected virtual String, String LineTexts(int line)
	{
		if (LineOrder(line) == 'Doom64Warp')
		{
			let [text, level] = Doom64Features.GetLevel();
			return StringTable.Localize(text), level;
		}
		return LineText(line), LineValue(line);
	}

	protected String LineValue(int line)
	{
		int cheats = players[consoleplayer].cheats, cheat = FindCheat(LineOrder(line));
		switch (cheat)
		{
		case Doom64Features.CHEAT_Invulnerable:
			return StringTable.Localize(cheats & (CF_GODMODE | CF_GODMODE2) ? "$M_ON" : "$M_OFF");

		case Doom64Features.CHEAT_Map:
			return StringTable.Localize(cheats & CF_D64ALLMAP ? "$M_ON" : "$M_OFF");

		case -1:
			return "";
		}
		return mGiven[cheat] ? "100%" : "-";
	}

	override void DrawLines(double scale, int red)
	{
		int x = GetLeft(), y = GetTop(), values = x + ValuesX(), hidden = FirstHidden();
		if (mFirst > 0) DrawLine(StringTable.Localize("$M_MORE_UP"), x, y - Super.LineHeight(), scale, Font.CR_UNTRANSLATED);
		for (int i = mFirst; i < (hidden != -1 ? hidden : mRows.Size()); i++)
		{
			let [text, value] = LineTexts(i);
			DrawLine(text, x, y, scale, Font.CR_UNTRANSLATED, LineFont(text));
			DrawLine(value, values, y, scale, Font.CR_UNTRANSLATED, LineFont(value));
			if (i == mChosen) DrawPicture("D64ARROW", x - 16, y - 2, scale);
			y += LineHeight();
		}
		if (hidden != -1) DrawLine(StringTable.Localize("$M_MORE_DOWN"), x, y, scale, Font.CR_UNTRANSLATED);
	}
}
