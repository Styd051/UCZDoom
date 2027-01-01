/*
** doom64_settings.zs
**
** [UCZDoom] The menus of DOOM 64 that change settings.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (tic 1401472c0, drawing 140144d60, mouse 1401460f0,
** scale 140144b30, reset 140149430), checked on videos of it, and compared with
** DOOM64-RE (m_main.c), Doom64EX (m_menu.cc) and DZDoom
** (docs/doom64/kex/kex-notes.md, "Étape 6.6c"). Written for UZDoom: no code is
** copied.
** - A choice: its value is on the right. Enter and right give the next one, left
**   the one before, without an end.
** - A slider: under its text, 108 wide, for a line twice as high. Left and right
**   move it by a step on each tic, as long as they are held; the mouse, by its
**   button, anywhere on the line or on the slider.
** - "Reset to Defaults" asks first, and only changes the settings of its menu.
**
** The lines are in filter/doom64/menudef.txt, with the items below. The settings
** are those of UZDoom wherever it has them, so that its own menus show the same.
**
*/

//===========================================================================
//
// Items for menudef.txt. A mod can use them in its lists of the class
// Doom64SettingsMenu:
//   Doom64Option "text", "key", "cvar", "values" (OptionValue)
//   Doom64Slider "text", "key", "cvar", first, last, step
//   Doom64StatusBar, Doom64FieldOfView: settings of UZDoom that do not have the
//     values of the Kex engine
//   Doom64Language "text", "key", "code"
//
//===========================================================================

class ListMenuItemDoom64Setting : ListMenuItemTextItem abstract
{
	protected CVar GetSetting()
	{
		return CVar.FindCVar(mAction);
	}

	virtual double GetNumber()
	{
		let setting = GetSetting();
		return setting != null ? setting.GetFloat() : 0;
	}

	virtual void SetNumber(double value)
	{
		let setting = GetSetting();
		if (setting == null) return;
		if (setting.GetRealType() == CVar.CVAR_Float) setting.SetFloat(value);
		else setting.SetInt(int(round(value)));
	}

	void ResetNumber()
	{
		let setting = GetSetting();
		if (setting != null) setting.ResetToDefault();
	}
}

class ListMenuItemDoom64Option : ListMenuItemDoom64Setting
{
	protected Name mValues;

	void Init(ListMenuDescriptor desc, String text, String hotkey, Name setting, Name values)
	{
		Super.Init(desc, text, hotkey, setting);
		mValues = values;
	}

	protected int FindValue()
	{
		double value = GetNumber();
		for (int i = 0; i < OptionValues.GetCount(mValues); i++)
		{
			if (value ~== OptionValues.GetValue(mValues, i)) return i;
		}
		return -1;
	}

	void Move(int step)
	{
		int count = OptionValues.GetCount(mValues), now = FindValue();
		if (count == 0) return;
		if (now == -1 && step < 0) now = 0;
		SetNumber(OptionValues.GetValue(mValues, (now + step + count) % count));
	}

	// A value that is not in the list, chosen in the menus of UZDoom, is shown as it is.
	String GetValueText()
	{
		int now = FindValue();
		return now != -1 ? StringTable.Localize(OptionValues.GetText(mValues, now)) : String.Format("%g", GetNumber());
	}
}

class ListMenuItemDoom64Slider : ListMenuItemDoom64Setting
{
	double mFirst, mLast, mStep;

	void Init(ListMenuDescriptor desc, String text, String hotkey, Name setting, double first, double last, double step)
	{
		Super.Init(desc, text, hotkey, setting);
		mFirst = first;
		mLast = last;
		mStep = step;
	}

	// 0 to 1.
	double GetPlace()
	{
		return clamp((GetNumber() - mFirst) / (mLast - mFirst), 0, 1);
	}

	// The mouse stops on the steps, counted from 0 (Kex engine). True if the value is another one.
	bool SetPlace(double place)
	{
		double steps = mLast / mStep;
		place = clamp(int(place * steps + 0.5) / steps, 0, 1);
		if (abs(place - GetPlace()) * (mLast - mFirst) < 0.0001) return false;
		SetNumber(mFirst + (mLast - mFirst) * place);
		return true;
	}

	// True if the value moved by a whole step.
	bool Move(int step)
	{
		double value = GetNumber() + step * mStep;
		bool whole = value >= mFirst && value <= mLast;
		SetNumber(clamp(value, mFirst, mLast));
		return whole;
	}
}

// The in-game display: UZDoom hides it with the last size of its screen.
class ListMenuItemDoom64StatusBar : ListMenuItemDoom64Option
{
	const HIDDEN = 12;
	const SHOWN = 10;

	override double GetNumber()
	{
		return Super.GetNumber() < HIDDEN;
	}

	override void SetNumber(double value)
	{
		Super.SetNumber(value != 0 ? SHOWN : HIDDEN);
	}
}

// The Kex engine counts it from the top to the bottom of the screen: 74 at first. That of UZDoom is
// the width of a 4:3 screen, and its 90 stands for these 74 in DOOM 64 (D64_FieldOfView, d64_view.cpp).
class ListMenuItemDoom64FieldOfView : ListMenuItemDoom64Slider
{
	const KEX_FOV = 74;

	override double GetNumber()
	{
		return 2 * atan(tan(Super.GetNumber() / 2) * tan(KEX_FOV / 2));
	}

	override void SetNumber(double value)
	{
		Super.SetNumber(value == KEX_FOV ? 90 : 2 * atan(tan(value / 2) / tan(KEX_FOV / 2)));
	}
}

class ListMenuItemDoom64Language : ListMenuItemTextItem
{
	String mCode;

	void Init(ListMenuDescriptor desc, String text, String hotkey, String code)
	{
		Super.Init(desc, text, hotkey, 'language');
		mCode = code;
	}
}

//===========================================================================
//
//
//
//===========================================================================

class Doom64SettingsMenu : Doom64ListMenu
{
	const VALUES_X = 144;
	const SLIDER_Y = 20;			// under the text
	const SLIDER_WIDTH = 108;
	const SLIDER_HEIGHT = 11;
	const SLIDER_ENDS = 4;			// where its button does not go
	const SLIDER_RANGE = 100;

	protected bool mDragged;		// the chosen slider, by the mouse
	protected int mPushed;			// left or right was pressed since the last tic
	protected int mSoundTime;

	protected ListMenuItemDoom64Option GetOption(int line)
	{
		return ListMenuItemDoom64Option(mDesc.mItems[mRows[line]]);
	}

	protected ListMenuItemDoom64Slider GetSlider(int line)
	{
		return ListMenuItemDoom64Slider(mDesc.mItems[mRows[line]]);
	}

	void ResetSettings()
	{
		for (int i = 0; i < mRows.Size(); i++)
		{
			let setting = ListMenuItemDoom64Setting(mDesc.mItems[mRows[i]]);
			if (setting != null) setting.ResetNumber();
		}
	}

	//===========================================================================
	//
	// Place of the lines
	//
	//===========================================================================

	// The values must have enough place on the right of the texts.
	override double LineFit(int line)
	{
		if (GetOption(line) == null) return Super.LineFit(line);
		int width = LineWidth(line);
		return width >= VALUES_X ? double(VALUES_X - 20) / width : 1;
	}

	protected int ValuesX(double scale)
	{
		return int(((scale - 1) * scale + 1) * VALUES_X);
	}

	override int RowHeight(int line)
	{
		return GetSlider(line) != null ? LineHeight() + SLIDER_Y : LineHeight();
	}

	override bool IsOnRow(int line, double x, double y, double scale)
	{
		let option = GetOption(line);
		if (option != null)
		{
			String value = option.GetValueText();
			return y < LineHeight() && x <= ValuesX(scale) + TextFont(value).StringWidth(value) + TEXT_END;
		}
		if (GetSlider(line) != null) return y <= SLIDER_Y + SLIDER_HEIGHT && GetLeft() + x <= 320 * scale;
		return Super.IsOnRow(line, x, y, scale);
	}

	//===========================================================================
	//
	// Input
	//
	//===========================================================================

	protected void SliderSound()
	{
		if (mSoundTime == MenuTime()) return;
		mSoundTime = MenuTime();
		MenuSound("menu/slider");
	}

	protected void MoveSlider(int step)
	{
		let slider = GetSlider(mChosen);
		if (slider != null && slider.Move(step)) SliderSound();
	}

	protected void DragSlider(int mousex)
	{
		let [left, top, width, height] = Screen.GetFullscreenRect(320, 240, FSMode_ScaleToFit43);
		double scale = GetScale();
		double start = GetLeft() / scale + SLIDER_ENDS, end = (GetLeft() + SLIDER_WIDTH) / scale - SLIDER_ENDS;
		if (GetSlider(mChosen).SetPlace(((mousex - left) * 320. / width - start) / (end - start))) SliderSound();
	}

	override bool MenuEvent(int mkey, bool fromcontroller)
	{
		if (mKex && (mkey == MKEY_Left || mkey == MKEY_Right))
		{
			int step = mkey == MKEY_Left ? -1 : 1;
			if (mLeave != LEAVE_No || mAlpha < 255) return true;
			mDragged = false;
			let option = GetOption(mChosen);
			if (option != null)
			{
				option.Move(step);
				MenuSound("menu/change");
			}
			else mPushed = step;
			return true;
		}
		return Super.MenuEvent(mkey, fromcontroller);
	}

	override bool OnUIEvent(UIEvent ev)
	{
		if (!mKex || mLeave != LEAVE_No || mAlpha < 255) mDragged = false;
		else if (ev.Type == UIEvent.Type_LButtonUp) mDragged = false;
		else if (ev.Type == UIEvent.Type_LButtonDown)
		{
			PutMouse(ev.MouseX, ev.MouseY);
			PointAt(ev.MouseX, ev.MouseY);
			mDragged = LineAt(ev.MouseX, ev.MouseY) == mChosen && GetSlider(mChosen) != null;
			if (mDragged) DragSlider(ev.MouseX);
			else Choose();
			return false;
		}
		else if (ev.Type == UIEvent.Type_MouseMove && mDragged)
		{
			PutMouse(ev.MouseX, ev.MouseY);
			mDragged = LineAt(ev.MouseX, ev.MouseY) == mChosen;
			if (mDragged)
			{
				DragSlider(ev.MouseX);
				return false;
			}
		}
		return Super.OnUIEvent(ev);
	}

	override void Ticker()
	{
		Super.Ticker();
		if (mKex && mLeave == LEAVE_No && mAlpha == 255)
		{
			if (mPushed < 0 || Doom64Menus.IsKeyHeld(MKEY_Left)) MoveSlider(-1);
			if (mPushed > 0 || Doom64Menus.IsKeyHeld(MKEY_Right)) MoveSlider(1);
		}
		mPushed = 0;
	}

	override void Choose()
	{
		let item = mDesc.mItems[mRows[mChosen]];
		let option = ListMenuItemDoom64Option(item);
		let language = ListMenuItemDoom64Language(item);
		if (option != null)
		{
			option.Move(1);
			MenuSound("menu/change");
		}
		else if (language != null) CVar.FindCVar('language').SetString(language.mCode);
		else if (!(item is "ListMenuItemDoom64Setting")) Super.Choose();
	}

	//===========================================================================
	//
	//
	//
	//===========================================================================

	override void DrawSetting(int line, double x, double y, double scale, int red)
	{
		let option = GetOption(line);
		let slider = GetSlider(line);
		if (option != null) DrawLine(option.GetValueText(), x + ValuesX(scale), y, scale, red);
		else if (slider != null)
		{
			DrawPicture("D64SLIDE", x, y + SLIDER_Y, scale);
			DrawPicture("D64SLIDB", x + SLIDER_ENDS - int(3 - SLIDER_RANGE * slider.GetPlace()), y + SLIDER_Y, scale);
		}
	}
}

//===========================================================================
//
// "Reset to Defaults". "Cancel" is always the first choice.
//
//===========================================================================

class Doom64ResetMenu : Doom64ConfirmMenu
{
	override void Choose()
	{
		if (mDesc.mItems[mRows[mChosen]].GetAction() == 'Doom64Reset')
		{
			let settings = Doom64SettingsMenu(mParentMenu);
			if (settings != null) settings.ResetSettings();
			GoBack();
		}
		else Super.Choose();
	}
}
