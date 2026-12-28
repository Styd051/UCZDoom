/*
** doom64_sbar.zs
**
** [UCZDoom] The in-game display of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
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
** Messages (Kex 140197350 and 140198290, text 140196980), at (20, 20) with the
** small font, over the automap too, but not under a menu:
** - three lines, one for each kind of message, drawn from the last to the first:
**   artifacts in red, secrets in yellow, all the others (pickups, key needed,
**   phrases to the dead player) in white. A kind without a message takes no room;
** - a new message replaces the one of its kind. It stays 120 tics, then loses 8
**   of its alpha (255) each tic, and is gone at the 150th. No fade over the automap;
** - a text that would pass x = 300 is broken at its spaces.
** The messages that only UZDoom has (deaths, cheats, saved games, chat, console)
** come below, in the same way, at most con_notifylines of them.
**
** Automap (Kex 140136ed0), unless it is UZDoom's (d64_automap 0):
** - its title, "Level 1: Staging Area", in white at (20, 20) while the game has
**   no message of its own to show there;
** - the artifacts of the Unmaker, half transparent, at the bottom: from the
**   third to the first, at x 280 then 40 further to the left each, y 255.
** Neither the time, the monsters nor the secrets.
**
** During a demo (Kex 140141120): only "Demo", in red, at y 10; no message either.
**
*/

class Doom64StatusBar : BaseStatusBar
{
	const KEY_FLASHTIME = 8;	// tics of each half of a flash
	const KEY_FLASHHALVES = 6;	// off, on, off, on, off, on

	enum EMessageKind
	{
		MSGKIND_NORMAL,
		MSGKIND_SECRET,
		MSGKIND_ARTIFACT,
		NUM_MSGKINDS
	};
	const MESSAGE_X = 20;
	const MESSAGE_Y = 20;
	const MESSAGE_RIGHT = 300;
	const MESSAGE_FADETIME = 120;	// tics before the fade
	const MESSAGE_TIME = 150;		// tics in all

	protected String mMessages[NUM_MSGKINDS];
	protected int mMessageTics[NUM_MSGKINDS];	// tics since each message
	protected Array<String> mOtherMessages;		// those of UZDoom, one per line
	protected Array<int> mOtherMessageTics;

	private HUDFont mSmallFont;
	private HUDFont mBigFont;
	private int mNumberColor;
	private InventoryBarState mInventoryBar;
	private int mLastTime;
	private bool mAltHud;	// with UZDoom's alternative display, which has its own automap texts

	override void Init()
	{
		Super.Init();
		SetSize(0, 320, 240);
		mBigFont = HUDFont.Create(BigFont);
		mSmallFont = HUDFont.Create(SmallFont);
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

		// Not while the game is paused: the Kex engine stops everything here when a menu is open.
		if (CPlayer == null || CPlayer.mo == null || Level.totaltime == mLastTime) return;
		mLastTime = Level.totaltime;
		TickMessages();

		// Sound of the keys that appear.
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
		if (Doom64Title.InDemo())
		{
			if (!Doom64Title.IsDemoShown()) return;
			BeginStatusBar();
			DrawString(mBigFont, StringTable.Localize("$g_demo_mode"), (159, 10), DI_TEXT_ALIGN_CENTER | DI_NOSHADOW, Font.FindFontColor("Doom64Red"));
			return;
		}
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
		mAltHud = state == HUD_AltHud;
		if (menuactive == Menu.Off)
		{
			BeginStatusBar();
			DrawMessages();
			if (automapactive && !viewactive && !mAltHud && Level.D64AutomapTitle().Length() > 0) DrawArtifacts();
		}
	}

	override void DrawAutomapHUD(double ticFrac)
	{
		if (Level.D64AutomapTitle().Length() == 0) Super.DrawAutomapHUD(ticFrac);	// UZDoom's
	}

	protected virtual void DrawArtifacts()
	{
		static const Name artifacts[] = { "Doom64Artifact3", "Doom64Artifact2", "Doom64Artifact1" };
		static const String images[] = { "ART3A0", "ART2A0", "ART1A0" };

		if (CPlayer == null || CPlayer.mo == null) return;
		int x = 280;
		for (int i = 0; i < 3; i++)
		{
			if (CPlayer.mo.CountInv(artifacts[i]) > 0)
			{
				DrawImage(images[i], (x, 255), DI_ITEM_OFFSETS, 128 / 255.);
				x -= 40;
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

	// All the messages of the game, before UZDoom shows them its way.
	override bool ProcessNotify(EPrintLevel printlevel, String outline)
	{
		if (gamestate != GS_LEVEL) return false;
		if (Doom64Title.InDemo()) return true;

		outline.StripRight();
		outline = BreakMessage(outline);
		if (printlevel & PRINT_D64ARTIFACT) SetMessage(MSGKIND_ARTIFACT, outline);
		else if (printlevel & PRINT_D64SECRET) SetMessage(MSGKIND_SECRET, outline);
		else if ((printlevel & PRINT_TYPES) == PRINT_LOW) SetMessage(MSGKIND_NORMAL, outline);
		else
		{
			Array<String> lines;
			outline.Split(lines, "\n");
			for (int i = 0; i < lines.Size(); i++)
			{
				mOtherMessages.Push(lines[i]);
				mOtherMessageTics.Push(0);
			}
			int extra = mOtherMessages.Size() - max(con_notifylines, 0);
			if (extra > 0) DeleteOtherMessages(extra);
		}
		return true;
	}

	override void FlushNotify()
	{
		for (int kind = 0; kind < NUM_MSGKINDS; kind++)
		{
			SetMessage(kind, "");
		}
		DeleteOtherMessages(mOtherMessages.Size());
	}

	protected void SetMessage(int kind, String text)
	{
		mMessages[kind] = text;
		mMessageTics[kind] = 0;
	}

	private void DeleteOtherMessages(int count)
	{
		mOtherMessages.Delete(0, count);
		mOtherMessageTics.Delete(0, count);
	}

	// The Kex engine leaves the text as it is if it ends at x = 300 or before. Else no line reaches it.
	protected String BreakMessage(String text)
	{
		if (MESSAGE_X + SmallFont.StringWidth(text) <= MESSAGE_RIGHT) return text;

		let lines = SmallFont.BreakLines(text, MESSAGE_RIGHT - 1 - MESSAGE_X);
		String broken;
		for (int i = 0; i < lines.Count(); i++)
		{
			if (i > 0) broken.AppendFormat("\n");
			broken = broken .. lines.StringAt(i);
		}
		return broken;
	}

	protected virtual void TickMessages()
	{
		for (int kind = 0; kind < NUM_MSGKINDS; kind++)
		{
			if (mMessages[kind].Length() > 0 && ++mMessageTics[kind] >= MESSAGE_TIME) SetMessage(kind, "");
		}
		int gone = 0;
		for (int i = 0; i < mOtherMessages.Size(); i++)
		{
			if (++mOtherMessageTics[i] >= MESSAGE_TIME) gone++;
		}
		if (gone > 0) DeleteOtherMessages(gone);	// the oldest ones come first
	}

	protected virtual void DrawMessages()
	{
		static const Name colors[] = { "Untranslated", "Doom64Yellow", "Doom64BrightRed" };

		int y = MESSAGE_Y;
		for (int kind = NUM_MSGKINDS - 1; kind >= 0; kind--)
		{
			if (mMessages[kind].Length() > 0) y = DrawMessage(mMessages[kind], mMessageTics[kind], y, Font.FindFontColor(colors[kind]));
		}
		if (y == MESSAGE_Y && automapactive && !viewactive && !mAltHud && am_showlevelname)
		{
			String title = Level.D64AutomapTitle();
			if (title.Length() > 0) y = DrawMessage(title, 0, y, Font.CR_UNTRANSLATED);
		}
		for (int i = 0; i < mOtherMessages.Size(); i++)
		{
			y = DrawMessage(mOtherMessages[i], mOtherMessageTics[i], y, Font.CR_UNTRANSLATED);
		}
	}

	// Returns the place of the next line.
	protected int DrawMessage(String text, int tics, int y, int translation)
	{
		int alpha = 255;
		if (tics >= MESSAGE_FADETIME && (!automapactive || viewactive))
		{
			alpha -= 8 * (tics - MESSAGE_FADETIME + 1);
		}

		// DrawString begins its texts one pixel to the right.
		int flags = DI_NOSHADOW | (con_centernotify ? DI_TEXT_ALIGN_CENTER : DI_TEXT_ALIGN_LEFT);
		int x = (con_centernotify ? 160 : MESSAGE_X) - 1;
		Array<String> lines;
		text.Split(lines, "\n");
		for (int i = 0; i < lines.Size(); i++)
		{
			DrawString(mSmallFont, lines[i], (x, y), flags, translation, alpha / 255.);
			y += SmallFont.GetHeight();
		}
		return y;
	}
}
