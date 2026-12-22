/*
** doom64_sbar.zs
**
** [UZDoom-64] The in-game display of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (numbers 140198290 and 1401966d0, labels and keys
** 140197a00, flashing keys 140197350), DOOM64-RE (st_main.c), Doom64EX
** (st_stuff.cc) and DZDoom (docs/doom64/kex/kex-notes.md, "Étape 6.2a"). Drawn
** on a screen of 320x240, over the view:
** - health, ammo and armor in red with the big font, centered at x 49, 160 and
**   271, y 215; the ammo is that of the weapon asked for, else of the weapon in
**   hand, and nothing for a weapon without ammo;
** - "Health" and "Armor" in grey, centered over their number, y 203. Images of
**   the WAD, in the language of the game (language.txt, textures.txt);
** - the keys, 9x10, at y 216: blue x 78, yellow 88, red 98, the skulls at the
**   place of the cards;
** - a key that a door just refused flashes: 8 tics off, 8 tics on, three times,
**   with sound 24 each time it appears.
**
** Not shown over the automap, as in the Kex engine; it is with the automap
** drawn over the view, an option of UZDoom.
**
*/

class Doom64StatusBar : BaseStatusBar
{
	const KEY_FLASHTIME = 8;	// tics of each half of a flash
	const KEY_FLASHHALVES = 6;	// off, on, off, on, off, on

	private HUDFont mBigFont;
	private int mNumberColor;
	private InventoryBarState mInventoryBar;
	private int mLastTime;

	override void Init()
	{
		Super.Init();
		SetSize(0, 320, 240);
		mBigFont = HUDFont.Create(BigFont);
		mNumberColor = Font.FindFontColor("Doom64BrightRed");
		mInventoryBar = InventoryBarState.Create();
	}

	// Is this key, just refused by a door, in the visible half of a flash?
	private bool KeyFlashes(int key)
	{
		int half = CPlayer.mo.D64KeyRefusedTics(key) / KEY_FLASHTIME;
		return half < KEY_FLASHHALVES && (half & 1);
	}

	override void Tick()
	{
		Super.Tick();

		// Sound of the keys that appear (not again while the game is paused).
		if (CPlayer == null || CPlayer.mo == null || Level.totaltime == mLastTime) return;
		mLastTime = Level.totaltime;
		for (int key = 0; key < 6; key++)
		{
			if (KeyFlashes(key) && CPlayer.mo.D64KeyRefusedTics(key) % KEY_FLASHTIME == 0)
			{
				S_StartSound("misc/k_pkup", CHAN_AUTO, CHANF_UI, 1, ATTN_NONE);
			}
		}
	}

	override void Draw(int state, double TicFrac)
	{
		// This display takes no room from the view, so there is no background to draw next to it
		// (DOOM64.WAD does not have the images of the border of Doom).
		Super.Draw(state == HUD_StatusBar ? HUD_Fullscreen : state, TicFrac);
		if ((state == HUD_StatusBar || state == HUD_Fullscreen) && CPlayer != null && CPlayer.mo != null)
		{
			if (!automapactive || viewactive)
			{
				BeginStatusBar();
				DrawLabels();
				DrawKeys();
				DrawNumbers();
			}

			// For mods: DOOM 64 has no inventory.
			if (isInventoryBarVisible())
			{
				BeginHUD();
				DrawInventoryBar(mInventoryBar, (0, 0), 7, DI_SCREEN_CENTER_BOTTOM, HX_SHADOW);
			}
		}
	}

	protected virtual void DrawLabels()
	{
		static const Name labels[] = { "D64HUD_HEALTH", "D64HUD_ARMOR" };
		static const int places[] = { 49, 271 };
		for (int i = 0; i < 2; i++)
		{
			DrawImage(StringTable.Localize(labels[i], false), (places[i], 203), DI_ITEM_TOP | DI_ITEM_HCENTER, 180 / 255.,
				col: Color(255, 104, 104, 104));
		}
	}

	protected virtual void DrawKeys()
	{
		static const Name keys[] = { "BlueCard", "YellowCard", "RedCard", "BlueSkull", "YellowSkull", "RedSkull" };
		static const String images[] = { "D64KEYBC", "D64KEYYC", "D64KEYRC", "D64KEYBS", "D64KEYYS", "D64KEYRS" };

		// A key is known by its class or its Species, as for the doors (d64_specials.cpp).
		int owned = 0;
		for (let item = CPlayer.mo.Inv; item != null; item = item.Inv)
		{
			for (int key = 0; key < 6; key++)
			{
				if (item is keys[key] || item.Species == keys[key]) owned |= 1 << key;
			}
		}
		for (int key = 0; key < 6; key++)
		{
			if ((owned & (1 << key)) || KeyFlashes(key))
			{
				DrawImage(images[key], (78 + key % 3 * 10, 216), DI_ITEM_OFFSETS, 160 / 255.);
			}
		}
	}

	protected virtual void DrawNumbers()
	{
		DrawNumber(CPlayer.health, 49);
		DrawNumber(GetArmorAmount(), 271);

		let weap = CPlayer.PendingWeapon != WP_NOCHANGE ? CPlayer.PendingWeapon : CPlayer.ReadyWeapon;
		if (weap != null && weap.Ammo1 != null)
		{
			DrawNumber(weap.Ammo1.Amount, 160);
		}
	}

	protected void DrawNumber(int number, int x)
	{
		// DrawString begins its texts one pixel to the right.
		DrawString(mBigFont, FormatNumber(max(number, 0)), (x - 1, 215), DI_TEXT_ALIGN_CENTER | DI_NOSHADOW, mNumberColor, 160 / 255.);
	}
}
