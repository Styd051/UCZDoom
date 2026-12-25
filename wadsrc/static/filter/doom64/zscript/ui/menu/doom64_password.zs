/*
** doom64_password.zs
**
** [UZDoom-64] The menu "Password" of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (drawing 140144d60, tic 1401472c0, a sign 140143dc0,
** keys 140148400 and 1401470e0, mouse 1401460f0), checked on a video of it, and
** compared with DOOM64-RE (m_password.c) and Doom64EX (m_menu.cc)
** (docs/doom64/kex/kex-notes.md, "Étape 6.7a"). Written for UZDoom: no code is
** copied.
** - The 32 signs are in four rows of eight, with a white frame around the chosen
**   one, and the 16 of the password below, a dot for each that is missing. The
**   chosen sign and the place of the next one blink: 4 tics out of 8.
** - Left and right move by one sign, up and down by a row, from an end to the other.
**   The mouse chooses the sign it is on, without a sound.
** - Enter and the mouse button type the chosen sign, a letter or a digit that one.
**   Backspace, Delete and the X button of a gamepad take a sign off.
** - "Invalid Password" comes twice, for 8 tics, in the place of a wrong one.
** What is typed, and what comes of it, is in src/playsim/doom64/d64_password.cpp.
**
** Not in the Kex engine: the digits of a French keyboard, without Shift.
**
*/

class Doom64PasswordMenu : Doom64ListMenu
{
	const COLUMNS = 8;
	const SIGN_STEP = 20;
	const SIGN_MARGIN = 2;		// for the mouse
	const TYPED_X = 53;
	const TYPED_Y = 160;
	const TYPED_STEP = 13;
	const TYPED_GROUP = 4;		// a space after so many signs
	const TYPED_SPACE = 6;
	const WRONG_TIME = 32;

	protected int mWrong;		// tics left
	protected int mHeld;		// key held down, which only types one sign
	protected bool mHeldTyped;

	override void Init(Menu parent, ListMenuDescriptor desc)
	{
		bool ready = false;
		for (int i = 0; i < desc.mItems.Size(); i++)
		{
			if (desc.mItems[i].GetAction() == 'Doom64Sign') ready = true;
		}
		String signs = Doom64Password.GetSigns();
		for (int i = 0; !ready && i < signs.Length(); i++)
		{
			String sign = signs.Mid(i, 1);
			let item = new("ListMenuItemTextItem");
			item.Init(desc, sign, sign, 'Doom64Sign');
			desc.mItems.Push(item);
		}
		Super.Init(parent, desc);
	}

	// All the signs are always there.
	override int RowHeight(int line)
	{
		return 0;
	}

	//===========================================================================
	//
	// Input
	//
	//===========================================================================

	override bool MenuEvent(int mkey, bool fromcontroller)
	{
		if (!mKex || mLeave != LEAVE_No) return Super.MenuEvent(mkey, fromcontroller);

		int count = mRows.Size();
		switch (mkey)
		{
		case MKEY_Up:
			MoveTo((mChosen + count - COLUMNS) % count);
			return true;

		case MKEY_Down:
			MoveTo((mChosen + COLUMNS) % count);
			return true;

		case MKEY_Left:
			if (mAlpha == 255) MoveTo(mChosen - 1);
			return true;

		case MKEY_Right:
			if (mAlpha == 255) MoveTo(mChosen + 1);
			return true;

		case MKEY_Clear:
			Erase();
			return true;
		}
		return Super.MenuEvent(mkey, fromcontroller);
	}

	override bool OnUIEvent(UIEvent ev)
	{
		if (!mKex) return Super.OnUIEvent(ev);

		switch (ev.Type)
		{
		case UIEvent.Type_KeyDown:
			mHeld = ev.KeyChar;
			mHeldTyped = false;
			if (mHeld == UIEvent.Key_Del) Erase();
			return true;

		case UIEvent.Type_KeyUp:
			if (ev.KeyChar == mHeld) mHeld = 0;
			return false;

		case UIEvent.Type_Char:
			if (mHeld == 0 || !mHeldTyped) TypeKey(ev.KeyChar);
			mHeldTyped = true;
			return true;
		}
		return Super.OnUIEvent(ev);
	}

	// The signs overlap a little: the last one counts.
	override int LineAt(int mousex, int mousey)
	{
		let [x, y] = FromFirstLine(mousex, mousey, GetScale());
		int found = -1;
		for (int i = 0; i < mRows.Size(); i++)
		{
			double left = x - i % COLUMNS * SIGN_STEP, top = y - i / COLUMNS * SIGN_STEP;
			if (left >= -SIGN_MARGIN && left <= LineWidth(i) + SIGN_MARGIN && top >= -SIGN_MARGIN && top <= SIGN_STEP + SIGN_MARGIN) found = i;
		}
		return found;
	}

	protected void TypeKey(int letter)
	{
		if (mLeave != LEAVE_No || mAlpha < 255) return;

		letter = String.CharLower(letter);
		if (letter == 0x2f) letter = 0x3f;		// "/" and "?" are on the same key of many keyboards

		// The keys of 0 to 9 on the keyboards of France and Belgium, where only two are not the same.
		static const int digits[] = { 0xe0, 0x26, 0xe9, 0x22, 0x27, 0x28, 0x2d, 0xe8, 0x5f, 0xe7 };
		for (int i = 0; i < digits.Size(); i++)
		{
			if (letter == digits[i]) letter = 0x30 + i;
		}
		if (letter == 0xa7) letter = 0x36;
		if (letter == 0x21) letter = 0x38;

		for (int i = 0; i < mRows.Size(); i++)
		{
			if (LineText(i).GetNextCodePoint(0) != letter) continue;
			MoveTo(i);
			Choose();
			return;
		}
	}

	// A sound does not stop the one before.
	protected void PlayWith(Sound snd)
	{
		S_StartSound(snd, CHAN_VOICE, CHANF_UI | CHANF_OVERLAP, snd_menuvolume);
	}

	override void Choose()
	{
		PlayWith("menu/change");
		switch (Doom64Password.Type(mChosen))
		{
		case Doom64Password.TYPED_Wrong:
			mWrong = WRONG_TIME;
			break;

		case Doom64Password.TYPED_Game:
			PlayWith("menu/choose");
			break;

		case Doom64Password.TYPED_Demo:
			PlayWith("menu/backup");
			Leave(LEAVE_Back);
			break;

		case Doom64Password.TYPED_All:
			PlayWith("menu/secret");
			mNext = 'Doom64DevelopmentMenu';
			Leave(LEAVE_Back);
			break;
		}
	}

	protected void Erase()
	{
		if (mLeave == LEAVE_No && mAlpha == 255 && Doom64Password.Erase()) PlayWith("menu/change");
	}

	//===========================================================================
	//
	//
	//
	//===========================================================================

	protected static bool IsWrongShown(int tics)
	{
		return tics & 8;
	}

	override void Ticker()
	{
		Super.Ticker();
		if (mWrong == 0) return;
		if (!IsWrongShown(mWrong) && IsWrongShown(mWrong - 1)) PlayWith("menu/wrong");
		mWrong--;
	}

	override void DrawLines(double scale, int red)
	{
		bool lit = MenuTime() & 4;
		for (int i = 0; i < mRows.Size(); i++)
		{
			int x = GetLeft() + i % COLUMNS * SIGN_STEP, y = GetTop() + i / COLUMNS * SIGN_STEP;
			if (i == mChosen) DrawPicture("D64FRAME", x - 4, y, scale);
			if (i != mChosen || lit) DrawLine(LineText(i), x, y, scale, red);
		}

		if (IsWrongShown(mWrong))
		{
			String text = StringTable.Localize("$M_INVALID_PASSWORD");
			DrawLine(text, 160 - TextFont(text).StringWidth(text) / 2, TYPED_Y, scale, Font.CR_UNTRANSLATED);
			return;
		}
		for (int i = 0; i < Doom64Password.LENGTH; i++)
		{
			if (i == Doom64Password.GetPlace() && !lit) continue;
			String sign = Doom64Password.GetTyped(i);
			DrawLine(sign.Length() > 0 ? sign : ".", TYPED_X + i * TYPED_STEP + i / TYPED_GROUP * TYPED_SPACE, TYPED_Y, scale, red);
		}
	}
}
