/*
** doom64_story.zs
**
** [UZDoom-64] The story texts of DOOM 64, between two clusters and at the end.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (start 14013e5c0, tic 14013eb40, end 14013eaf0,
** drawing 14013ed80), checked on a video of it, and compared with DOOM64-RE
** (f_main.c), Doom64EX (in_stuff.cc) and DZDoom (docs/doom64/kex/kex-notes.md,
** "Étape 6.5a"). Written for UZDoom: no code is copied. On a screen of 320x240:
** - the picture of the cluster, as high as the screen; with 'scrolltextend' it
**   comes out of the dark, by 8 a tic. Nothing else for 32 tics;
** - then the lines, white, centered, 14 apart, all of them centered around y 120.
**   Each one appears by 6 of its alpha (255) a tic, 43 tics in all, then the next
**   one. Fire or use makes it 18: 15 tics;
** - once all is written, fire or use leaves. With 'scrolltextend', the text first
**   goes up by one a tic, for 240 tics;
** - the music of the cluster; without one, silence. The menu cannot be opened.
**
** d64_storyscreen 0 gives the text screen of UZDoom instead.
**
*/

class Doom64StoryScreen : ScreenJob
{
	const LINE_HEIGHT = 14;
	const LIGHT_STEP = 8;
	const ALPHA_STEP = 6;
	const ALPHA_STEP_FAST = 18;
	const SCROLL_TICS = 240;

	protected TextureID mPicture;
	protected String mMusic;
	protected int mMusicOrder;
	protected bool mScrollEnd;		// 'scrolltextend'
	protected Array<String> mLines;

	protected bool mShown;			// drawn once: the fade from the screen before is over
	protected int mLight;			// of the picture
	protected int mLine;			// the line that appears
	protected int mAlpha;			// its alpha
	protected int mAlphaStep;
	protected bool mWritten;		// all the lines are there
	protected bool mScrolling;
	protected int mOffset;			// lines the text went up
	protected int mPresses;			// of fire and use, since the last tic

	// Called by the engine (d64_story.cpp).
	static void Append(ScreenJobRunner runner, String text, String picture, String music, int order, bool scrollend, bool fromscreen)
	{
		let story = new("Doom64StoryScreen");
		story.InitStory(text, picture, music, order, scrollend);
		// Shows a transition from the screen before: that of the Kex engine, or that of UZDoom.
		if (fromscreen && (d64_wipe || wipetype != 0)) story.flags |= wipetype != 0 ? wipetype << transition_shift : transition_crossfade;
		runner.Append(story);
	}

	protected void InitStory(String text, String picture, String music, int order, bool scrollend)
	{
		Init();
		mPicture = TexMan.CheckForTexture(picture);
		mMusic = music;
		mMusicOrder = order;
		mScrollEnd = scrollend;
		mAlphaStep = ALPHA_STEP;

		// As the Kex engine: an empty line is a blank one, and the text ends before an empty last line.
		text.Split(mLines, "\n");
		int last = mLines.Size() - 1;
		for (int i = 0; i < last; i++)
		{
			if (mLines[i].Length() == 0) mLines[i] = " ";
		}
		if (last >= 0 && mLines[last].Length() == 0) mLines.Pop();
	}

	override void Start()
	{
		System.StopMusic();
	}

	override bool D64BlocksMenu()
	{
		return true;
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

	override void OnTick()
	{
		int presses = mPresses;
		mPresses = 0;
		if (!mShown) return;

		if (mScrolling)
		{
			if (mOffset++ >= SCROLL_TICS) EndStory();
			return;
		}

		mLight = min(mLight + LIGHT_STEP, 255);
		if (mLight < 255) return;

		for (; presses > 0; presses--)
		{
			if (mWritten) Leave();
			else mAlphaStep = ALPHA_STEP_FAST;
		}
		if (!mWritten) TickLines();
	}

	protected void TickLines()
	{
		mAlpha = min(mAlpha + mAlphaStep, 255);
		if (mAlpha < 255) return;

		if (mLine + 1 >= mLines.Size()) mWritten = true;
		else
		{
			mLine++;
			mAlpha = 0;
		}
	}

	protected void Leave()
	{
		if (mScrollEnd) mScrolling = true;
		else EndStory();
	}

	protected virtual void EndStory()
	{
		jobstate = finished;
	}

	override void Draw(double smoothratio)
	{
		if (!mShown)
		{
			mShown = true;
			if (mMusic.Length() > 0) S_ChangeMusic(mMusic, mMusicOrder);
		}

		Screen.D64DrawBackground(mPicture, mScrollEnd ? mLight : 255);
		if (mLight < 255) return;

		int y = 120 - mLines.Size() * LINE_HEIGHT / 2 - mOffset;
		for (int i = 0; i <= mLine && i < mLines.Size(); i++)
		{
			Screen.DrawText(BigFont, Font.CR_UNTRANSLATED, 160 - BigFont.StringWidth(mLines[i]) / 2, y, mLines[i],
				DTA_VirtualWidth, 320, DTA_VirtualHeight, 240, DTA_FullscreenScale, FSMode_ScaleToFit43, DTA_Alpha, i == mLine ? mAlpha / 255. : 1.);
			y += LINE_HEIGHT;
		}
	}
}
