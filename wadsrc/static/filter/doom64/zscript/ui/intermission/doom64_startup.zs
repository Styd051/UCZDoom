/*
** doom64_startup.zs
**
** [UCZDoom] The two warnings DOOM 64 starts with.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (14013c770, 14013cc20), checked on a video of it
** (docs/doom64/kex/kex-notes.md, "Étape 6.8a"): two pictures of Doom64.kpf, 150 tics
** each, as large as the screen, without music. No key skips them. What comes next is in
** d64_title.cpp. cl_nointros 1 or -nointro goes to the title at once.
**
*/

class Doom64WarningScreen : ScreenJob
{
	const SHOWN_TICS = 150;

	protected TextureID mPicture;

	// 'intro' of mapinfo/doom64.txt.
	static void Show(ScreenJobRunner runner)
	{
		Append(runner, "gfx/legals.png");
		Append(runner, "gfx/PhotosensitivityWarning.png");
		Screen.D64PreparePicture(TexMan.CheckForTexture("gfx/Doom64_HiRes.png"));	// of the title
	}

	protected static void Append(ScreenJobRunner runner, String picture)
	{
		let tex = TexMan.CheckForTexture(picture);
		if (!tex.IsValid()) return;
		Screen.D64PreparePicture(tex);

		let warning = new("Doom64WarningScreen");
		warning.Init();
		warning.mPicture = tex;
		warning.nowipe = true;
		runner.Append(warning);
	}

	override void OnTick()
	{
		if (ticks >= SHOWN_TICS) jobstate = finished;
	}

	override void Draw(double smoothratio)
	{
		Screen.D64DrawBackground(mPicture, 255);
	}
}
