/*
** doom64_credits.zs
**
** [UCZDoom] The credits of DOOM 64, from its menu "Options" on the title screen.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (start 14013d550, tic 14013e200, drawing 14013d9e0 and
** 14013dd50, menu 14014ada0), checked on a video of it (docs/doom64/kex/kex-notes.md,
** "Étape 6.8b"):
** - on a screen of 640x480, a line every 16, centered, in the big font. The first one
**   starts under the screen, and all go up by 1 a tic. Titles are red, roles yellow, names
**   white;
** - behind them a picture with a light of 80 out of 255. The next one comes in 60 tics,
**   while the one before goes, when a new part of the text is on the screen: in the Kex
**   engine, once its first line is between y 336 and 144; here at 240;
** - it all comes out of the black in 15 tics;
** - when the last line has left, the screen fades out, and the title map comes. A key, but
**   for Ctrl and Alt, or a button goes back to the title, with the same fade.
**
** The text is ours, not that of the Kex engine: filter/doom64/d64creds.txt, where its marks
** are explained. A mod may have its own D64CREDS.
**
*/

class Doom64CreditsPicture : Object ui
{
	TextureID Tex;
	int Left, Top;
	int Width, Height;	// on a screen of 320x240; 0: as large as the screen
	int Line;			// it comes with this one; -1: it is there from the start
}

class Doom64CreditsScreen : ScreenJob
{
	const SCREEN_WIDTH = 640;
	const SCREEN_HEIGHT = 480;
	const LINE_HEIGHT = 16;
	const FADEIN_TICS = 15;
	const CHANGE_TICS = 60;			// from a picture to the next one
	const PICTURE_LIGHT = 80;
	const DTA_SMOOTHED = DTA_Internal1;	// DTA_BilinearFilter of the engine, without a name of its own for the scripts

	protected Array<String> mLines;
	protected Array<int> mColors;
	protected Array<Doom64CreditsPicture> mPictures;

	// Called by the engine (d64_title.cpp).
	static void Show(ScreenJobRunner runner)
	{
		let credits = new("Doom64CreditsScreen");
		credits.InitCredits();
		runner.Append(credits);
	}

	protected void InitCredits()
	{
		Init();
		int lump = Wads.CheckNumForName("D64CREDS", Wads.GlobalNamespace);
		if (lump < 0) return;

		Array<String> text;
		Wads.ReadLump(lump).Split(text, "\n");
		for (int i = 0; i < text.Size(); i++)
		{
			String line = text[i];
			line.StripRight();
			if (i == text.Size() - 1 && line.Length() == 0) break;	// the end of the last one
			if (line.Left(2) == "//") continue;

			if (line.Left(1) == "@") AddPicture(line.Mid(1));
			else if (line.Left(2) == "##") AddLine(line.Mid(2), Color(255, 192, 192, 0));
			else if (line.Left(1) == "#") AddLine(line.Mid(1), Color(255, 255, 0, 0));
			else AddLine(line, Color(255, 255, 255, 255));
		}
	}

	protected void AddLine(String text, Color shade)
	{
		text.StripLeft();
		mLines.Push(text);
		mColors.Push(shade);
	}

	protected void AddPicture(String text)
	{
		Array<String> words;
		text.Split(words, " ", TOK_SKIPEMPTY);

		let picture = new("Doom64CreditsPicture");
		if (words.Size() > 0) picture.Tex = TexMan.CheckForTexture(words[0]);
		if (picture.Tex.IsValid()) Screen.D64PreparePicture(picture.Tex);
		if (words.Size() > 2)
		{
			picture.Left = words[1].ToInt(10);
			picture.Top = words[2].ToInt(10);
			[picture.Width, picture.Height] = TexMan.GetSize(picture.Tex);
		}
		if (words.Size() > 4)
		{
			picture.Width = words[3].ToInt(10);
			picture.Height = words[4].ToInt(10);
		}
		picture.Line = mPictures.Size() == 0 ? -1 : mLines.Size();
		mPictures.Push(picture);
	}

	override void Start()
	{
		S_ChangeMusic("MUSAMB01");
	}

	override bool D64BlocksMenu()
	{
		return true;
	}

	override bool OnEvent(InputEvent evt)
	{
		if (evt.type != InputEvent.Type_KeyDown) return false;
		Doom64Title.KeyInCredits(evt.KeyScan);
		return true;
	}

	protected int LineTop(int line)
	{
		return SCREEN_HEIGHT + LINE_HEIGHT * line - ticks;
	}

	override void OnTick()
	{
		if (LineTop(mLines.Size() - 1) < -LINE_HEIGHT) Doom64Title.EndCredits();
	}

	override void Draw(double smoothratio)
	{
		for (int i = 0; i < mPictures.Size(); i++)
		{
			double alpha = HowFar(mPictures[i]);
			if (i + 1 < mPictures.Size()) alpha -= HowFar(mPictures[i + 1]);
			if (alpha > 0) DrawPicture(mPictures[i], alpha);
		}

		for (int i = 0; i < mLines.Size(); i++)
		{
			int y = LineTop(i);
			if (y <= -LINE_HEIGHT) continue;
			if (y >= SCREEN_HEIGHT) break;
			Screen.DrawText(BigFont, Font.CR_UNTRANSLATED, SCREEN_WIDTH / 2 - BigFont.StringWidth(mLines[i]) / 2, y, mLines[i],
				DTA_VirtualWidth, SCREEN_WIDTH, DTA_VirtualHeight, SCREEN_HEIGHT, DTA_FullscreenScale, FSMode_ScaleToFit43, DTA_Color, mColors[i]);
		}

		if (ticks < FADEIN_TICS) Screen.Dim(0, 1 - double(ticks) / FADEIN_TICS, 0, 0, Screen.GetWidth(), Screen.GetHeight());
	}

	// From 0, before a picture, to 1 once it is there.
	protected double HowFar(Doom64CreditsPicture picture)
	{
		return picture.Line < 0 ? 1 : clamp(double(SCREEN_HEIGHT / 2 - LineTop(picture.Line)) / CHANGE_TICS, 0., 1.);
	}

	protected void DrawPicture(Doom64CreditsPicture picture, double alpha)
	{
		if (!picture.Tex.IsValid()) return;

		if (picture.Width <= 0) Screen.D64DrawBackground(picture.Tex, PICTURE_LIGHT, alpha);
		else Screen.DrawTexture(picture.Tex, false, picture.Left, picture.Top, DTA_VirtualWidth, 320, DTA_VirtualHeight, 240,
			DTA_FullscreenScale, FSMode_ScaleToFit43, DTA_TopLeft, true, DTA_DestWidth, picture.Width, DTA_DestHeight, picture.Height,
			DTA_Color, Color(255, PICTURE_LIGHT, PICTURE_LIGHT, PICTURE_LIGHT), DTA_Alpha, alpha, DTA_SMOOTHED, true);
	}
}
