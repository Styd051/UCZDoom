/*
** doom64_statscreen.zs
**
** [UZDoom-64] The statistics screen of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (start 1401415a0, tic 1401418b0, drawing
** 140141d20), checked tic by tic on a video of it, and compared with
** DOOM64-RE (in_main.c), Doom64EX (wi_stuff.cc) and DZDoom
** (docs/doom64/kex/kex-notes.md, "Étape 6.4b"). Written for UZDoom: no code
** is copied. On a screen of 320x240, over the picture EVIL:
** - from the start, the name of the map and "Finished" in white, "Kills",
**   "Items", "Secrets" and their "%" in red;
** - one tic later, sound 52. Then each value goes up from -1, by 4 a tic, with
**   sound 1 every 4 tics, and sound 52 once it is reached. The next one starts
**   61 tics later;
** - the time comes at once with the last value of the secrets;
** - 61 tics later come "Entering", the next map and the password to enter it, in
**   silence, except between two Lost Levels (maps 34 and more): sound 52;
** - fire or use shows everything, then leaves, with sound 52 each time. The
**   other keys do nothing, and the menu cannot be opened;
** - nothing about the next map when there is none.
**
** Not as the Kex engine: no password when the next map cannot be in one (40 and
** more, for mods). The Kex engine then shows the one of an earlier screen.
**
** d64_statscreen 0 gives the screen of UZDoom instead.
**
*/

class Doom64KexStatusScreen : StatusScreen
{
	const COUNT_STEP = 4;
	const LINE_PAUSE = 61;			// tics between two lines
	const FIRST_LOSTLEVEL = 34;

	const LABEL_X = 57;
	const VALUE_X = 210;
	const PERCENT_X = 248;

	enum EStatsLine
	{
		LINE_START,		// only the labels
		LINE_KILLS,		// this value is going up
		LINE_ITEMS,
		LINE_SECRETS,
		LINE_TIME,
		LINE_NEXTMAP,	// everything is shown
	};

	enum EStatsStage
	{
		STAGE_COUNT,
		STAGE_SHOWALL,
		STAGE_WAIT,
		STAGE_LEAVE,
	};

	protected int mLine;
	protected int mStage;
	protected int mPause;		// tics before the next line
	protected int mPresses;		// of fire and use, since the last tic
	protected int mPercents[3];	// kills, items, secrets
	protected int mValues[3];	// shown
	protected String mTime;
	protected String mPassword;
	protected int mNextMap;		// its number, 0 without one
	protected int mLabelColor;
	protected TextureID mBackground;

	override void Start(wbstartstruct wbstartstruct)
	{
		Super.Start(wbstartstruct);

		mPercents[0] = GetPercent(Plrs[me].skills, wbs.maxkills);
		mPercents[1] = GetPercent(Plrs[me].sitems, wbs.maxitems);
		mPercents[2] = GetPercent(Plrs[me].ssecret, wbs.maxsecret);

		int seconds = Plrs[me].stime / GameTicRate;
		mTime = String.Format("%02d:%02d", seconds / 60, seconds % 60);

		let next = wbs.next.Length() > 0 ? LevelInfo.FindLevelInfo(wbs.next) : null;
		mNextMap = next != null ? next.levelnum : 0;
		mPassword = Level.D64EncodePassword(players[me], mNextMap);
		Doom64Password.Keep(mPassword);

		mLabelColor = Font.FindFontColor("Doom64Red");
		mBackground = TexMan.CheckForTexture("EVIL");
	}

	override void initStats()
	{
		CurState = StatCount;
		mLine = LINE_START;
		mStage = STAGE_COUNT;
		mPause = mPresses = 0;
		for (int i = 0; i < 3; i++) mValues[i] = -1;
	}

	protected virtual int GetPercent(int count, int total)
	{
		return total == 0 ? 100 : count * 100 / total;
	}

	// The Kex engine reads the buttons of the player: whatever is bound to them.
	override bool OnEvent(InputEvent evt)
	{
		if (evt.type != InputEvent.Type_KeyDown) return false;

		String command = Bindings.GetBinding(evt.KeyScan).MakeLower();
		if (command.IndexOf("+attack") < 0 && command.IndexOf("+use") < 0) return false;
		mPresses++;
		return true;
	}

	override bool D64BlocksMenu()
	{
		return true;
	}

	protected virtual void PlayStatSound(Sound snd)
	{
		// On a free channel: the Kex engine lets these sounds overlap.
		S_StartSound(snd, CHAN_AUTO, CHANF_MAYBE_LOCAL | CHANF_UI | (CVar.GetCVar('haptics_do_menus').GetBool() ? CHANF_RUMBLE : CHANF_NORUMBLE), 1, ATTN_NONE);
	}

	override void Ticker()
	{
		bcnt++;
		if (bcnt == 1) StartMusic();

		for (; mPresses > 0; mPresses--)
		{
			if (mStage == STAGE_LEAVE) continue;
			PlayStatSound("intermission/nextstage");
			mStage++;
		}
		if (mStage == STAGE_WAIT && mLine == LINE_NEXTMAP && autoSkip()) mStage = STAGE_LEAVE;	// wi_autoadvance, of UZDoom

		if (mStage == STAGE_LEAVE) End();
		else if (mStage == STAGE_COUNT) TickLines();
		else ShowAll();
	}

	protected void ShowAll()
	{
		mStage = STAGE_WAIT;
		mLine = LINE_NEXTMAP;
		for (int i = 0; i < 3; i++) mValues[i] = mPercents[i];
	}

	protected virtual void TickLines()
	{
		if (mPause > 0 && --mPause > 0) return;

		if (mLine == LINE_START)
		{
			PlayStatSound("intermission/nextstage");
			mLine = LINE_KILLS;
		}
		else if (mLine <= LINE_SECRETS)
		{
			int i = mLine - LINE_KILLS;
			mValues[i] += COUNT_STEP;
			if (mValues[i] > mPercents[i])
			{
				mValues[i] = mPercents[i];
				PlayStatSound("intermission/nextstage");
				mLine++;
				mPause = LINE_PAUSE;
			}
			if (!(bcnt & 3)) PlayStatSound("intermission/tick");
		}
		else
		{
			if (Level.levelnum >= FIRST_LOSTLEVEL && mNextMap >= FIRST_LOSTLEVEL) PlayStatSound("intermission/nextstage");
			mLine = LINE_NEXTMAP;
			mStage = STAGE_SHOWALL;
		}
	}

	protected void DrawAt(int x, int y, String text, int translation)
	{
		Screen.DrawText(BigFont, translation, x, y, text, DTA_VirtualWidth, 320, DTA_VirtualHeight, 240, DTA_FullscreenScale, FSMode_ScaleToFit43);
	}

	protected void DrawCentered(int y, String text)
	{
		DrawAt(160 - BigFont.StringWidth(text) / 2, y, text, Font.CR_UNTRANSLATED);
	}

	override void drawStats()
	{
		static const String labels[] = { "$in_kills", "$in_items", "$in_secrets" };
		static const int places[] = { 60, 78, 99 };

		DrawCentered(20, lnametexts[0]);
		DrawCentered(36, StringTable.Localize("$in_finished"));

		for (int i = 0; i < 3; i++)
		{
			DrawAt(LABEL_X, places[i], StringTable.Localize(labels[i]), mLabelColor);
			DrawAt(PERCENT_X, places[i], "%", mLabelColor);
			if (mValues[i] >= 0) DrawAt(VALUE_X, places[i], String.Format("%d", mValues[i]), mLabelColor);
		}

		if (mLine >= LINE_TIME)
		{
			DrawAt(LABEL_X, 120, StringTable.Localize("$in_time"), mLabelColor);
			DrawAt(VALUE_X, 120, mTime, mLabelColor);
		}

		if (mLine == LINE_NEXTMAP && lnametexts[1].Length() > 0)
		{
			DrawCentered(145, StringTable.Localize("$in_entering"));
			DrawCentered(161, lnametexts[1]);
			if (mPassword.Length() > 0)
			{
				DrawCentered(187, StringTable.Localize("$in_password"));
				DrawCentered(203, mPassword);
			}
		}
	}

	override void Drawer()
	{
		Screen.D64DrawBackground(mBackground);
		drawStats();
	}
}
