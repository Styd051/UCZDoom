/*
** doom64_development.zs
**
** [UCZDoom] The hidden menu "Development" of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (menu 14002ec50, values 14014e790, levels
** 14014ec70, scale 140144b30, mouse 1401460f0), checked on a video of it
** (docs/doom64/kex/kex-notes.md, "Étape 6.7b"). No other engine compared has this
** menu. Written for UZDoom: no code is copied.
** - Two secret words of the menu "Password" open it, and it goes back to "Options".
** - It is a list in the small font, as "Features", but a little smaller: the longest
**   text tells how much. The values are ": On" and ": Off", in English only.
** - "Freeze Playloop" does not show if it is on: the console does.
** What the lines do is in src/playsim/doom64/d64_features.cpp.
**
*/

class Doom64DevelopmentMenu : Doom64FeaturesMenu
{
	const VALUES_X = 112;
	const VALUES_MARGIN = 16;

	override bool IsDevelopment()
	{
		return true;
	}

	//===========================================================================
	//
	// Place of the lines
	//
	//===========================================================================

	override double BaseScale()
	{
		return 0.7727;
	}

	override double LineFit(int line)
	{
		String text = LineText(line);
		int width = LineFont(text).StringWidth(text);
		return width >= VALUES_X ? double(VALUES_X - VALUES_MARGIN) / width : 1;
	}

	override int ValuesX()
	{
		double scale = GetScale();
		return int(((scale - BaseScale()) * scale + 1) * VALUES_X);
	}

	override int GetLeft()
	{
		return int(mDesc.mXpos);
	}

	// As wide as in the large font.
	override bool IsOnRow(int line, double x, double y, double scale)
	{
		String text = LineText(line);
		return y < LineHeight() && x <= TextFont(text).StringWidth(text) + TEXT_END;
	}

	//===========================================================================
	//
	// What the lines do and show
	//
	//===========================================================================

	protected static String GetSetting(Name order)
	{
		if (order == 'Doom64ShowFps') return "vid_fps";
		if (order == 'Doom64UnlockFeatures') return "d64_unlockfeatures";
		if (order == 'Doom64UnlockLostLevels') return "d64_unlocklostlevels";
		if (order == 'Doom64UnlockHecticDemo') return "d64_unlockhecticdemo";
		return "";
	}

	override void Choose()
	{
		Name order = LineOrder(mChosen);
		String setting = GetSetting(order);
		if (setting != "")
		{
			let value = CVar.FindCVar(setting);
			value.SetInt(!value.GetInt());
			MenuSound("menu/change");
		}
		else if (order == 'Doom64Finale')
		{
			MenuSound("menu/choose");
			Doom64Features.ShowCast();
		}
		else if (order == 'Doom64TestDemos')
		{
			if (Doom64Features.TestDemos()) MenuSound("menu/choose");
		}
		else Super.Choose();
	}

	override String, String LineTexts(int line)
	{
		Name order = LineOrder(line);
		if (order == 'Doom64Warp')
		{
			let [text, level] = Doom64Features.GetLevel();
			return LineText(line), ": " .. level;
		}

		bool on;
		String setting = GetSetting(order);
		int cheats = players[consoleplayer].cheats;
		if (setting != "") on = CVar.FindCVar(setting).GetInt();
		else if (order == 'Doom64Invulnerable') on = cheats & (CF_GODMODE | CF_GODMODE2);
		else if (order == 'Doom64Demigod') on = cheats & CF_D64DEMIGOD;
		else if (order == 'Doom64NoClip') on = cheats & CF_NOCLIP;
		else if (order == 'Doom64LockMonsters') on = Doom64Features.AreMonstersLocked();
		else return LineText(line), "";
		return LineText(line), on ? ": On" : ": Off";
	}
}
