/*
** doom64_cast.zs
**
** [UZDoom-64] The cast of DOOM 64, after its last text.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (start 14013f130, tic 14013f2b0, drawing 1401404b0
** and 14013fbb0, characters 1403e30a0), checked on a video of it, and compared
** with DOOM64-RE (f_main.c), Doom64EX (f_finale.cc) and DZDoom
** (docs/doom64/kex/kex-notes.md, "Étape 6.5b"). Written for UZDoom: no code is
** copied. On a screen of 320x240:
** - 14 monsters, then the player, over and over. Each one comes out of the dark, by
**   2 a tic up to 250 (of 255), with its sight sound;
** - it walks for 12 images, attacks (missile and melee in turn), and starts again;
** - the keys that turn the player, and the arrows, turn it by an eighth of a turn. Any other game key,
**   if none is held, kills it, with the shotgun: then comes the next one;
** - a menu can be opened, and stops everything, with the music.
** The images are those of the states of the classes, so a mod that replaces a
** monster has its own here.
**
*/

class Doom64CastScreen : ScreenJob
{
	const ATTACK_IMAGE = 12;
	const ATTACK_LAST = 24;
	const LIGHT_STEP = 2;
	const LIGHT_MAX = 250;
	const STAY_TICS = 30;			// of an image without end, that of a corpse
	const SPECTRE_ALPHA = 48. / 255.;	// in the game it fades to this one

	static const String NAMES[] =
	{
		"$F_ZOMBIEMAN", "$F_SHOTGUNGUY", "$F_IMP", "$F_NIGHTMAREIMP", "$F_DEMON", "$F_SPECTRE", "$F_LOSTSOUL", "$F_CACODEMON",
		"$F_HELLKNIGHT", "$F_BARONOFHELL", "$F_ARACHNOTRON", "$F_PAINELEMENTAL", "$F_MANCUBUS", "$F_CYBERDEMON", "$F_OURHERO"
	};
	static const String CLASSES[] =
	{
		"Doom64ZombieMan", "Doom64ShotgunGuy", "Doom64Imp", "Doom64NightmareImp", "Doom64Demon", "Doom64Spectre", "Doom64LostSoul", "Doom64Cacodemon",
		"Doom64HellKnight", "Doom64BaronOfHell", "Doom64Arachnotron", "Doom64PainElemental", "Doom64Mancubus", "Doom64Cyberdemon", "Doom64Player"
	};

	// The Kex engine plays the sounds of its tables, where the actors pick one of two at random.
	static const String SIGHT_SOUNDS[] =
	{
		"doom64/possessed/sight1", "doom64/possessed/sight2", "doom64/imp/sight1", "doom64/imp/sight1", "doom64/demon/sight", "doom64/demon/sight", "", "doom64/caco/sight",
		"doom64/knight/sight", "doom64/baron/sight", "doom64/baby/sight", "doom64/pain/sight", "doom64/fatso/sight", "doom64/cyber/sight", ""
	};
	static const String DEATH_SOUNDS[] =
	{
		"doom64/possessed/death1", "doom64/possessed/death2", "doom64/imp/death1", "doom64/imp/death1", "doom64/demon/death", "doom64/demon/death", "doom64/skull/death", "doom64/caco/death",
		"doom64/knight/death", "doom64/baron/death", "doom64/baby/death", "doom64/pain/death", "doom64/fatso/death", "doom64/cyber/death", "doom64/player/death"
	};
	// Of the attacks, and with which of their images: bit n for the image n (from 0).
	static const String MISSILE_SOUNDS[] =
	{
		"doom64/possessed/attack", "doom64/shotguy/attack", "doom64/imp/fireball", "doom64/imp/fireball", "", "", "doom64/skull/attack", "doom64/imp/fireball",
		"doom64/imp/fireball", "doom64/imp/fireball", "doom64/baby/attack", "doom64/skull/attack", "doom64/imp/fireball", "doom64/weapons/rocklf", "doom64/weapons/sshotf"
	};
	static const int MISSILE_IMAGES[] = { 2, 2, 2, 2, 0, 0, 2, 4, 4, 4, 0xAAA, 8, 0x2A, 0x2A, 2 };
	static const String MELEE_SOUNDS[] =
	{
		"", "", "doom64/imp/melee", "doom64/imp/melee", "doom64/demon/melee", "doom64/demon/melee", "", "",
		"doom64/imp/fireball", "doom64/imp/fireball", "", "", "", "", ""
	};
	static const int MELEE_IMAGES[] = { 0, 0, 4, 4, 2, 4, 0, 0, 4, 4, 0, 0, 0, 0, 0 };

	protected TextureID mPicture;
	protected String mMusic;		// empty: the one of the text goes on
	protected bool mShown;			// drawn once: a transition to this screen is over

	protected int mCharacter;
	protected bool mReplaced;		// a mod has its own class for it
	protected double mAlpha;
	protected Vector2 mScale;
	protected State mSee;
	protected State mMissile;
	protected State mMelee;
	protected State mDeath;
	protected State mBack;			// after it, the player walks again

	protected State mState;
	protected int mTics;
	protected int mImages;			// since it walks
	protected bool mAttacking;
	protected bool mMeleeNow;		// this attack
	protected bool mMeleeNext;		// the next one, whatever the character
	protected bool mDead;
	protected int mRotation;		// in eighths of a turn
	protected int mLight;

	protected bool mPaused;			// by a menu

	protected Array<int> mHeld;		// game keys
	protected int mTurn;			// asked since the last tic
	protected bool mKill;

	// Called by the engine (d64_story.cpp): after a text, or d64_cast.
	static void Append(ScreenJobRunner runner)
	{
		let cast = new("Doom64CastScreen");
		cast.InitCast("");
		runner.Append(cast);
	}

	static void Show(ScreenJobRunner runner)
	{
		let cast = new("Doom64CastScreen");
		cast.InitCast("MUSFINAL");
		runner.Append(cast);
	}

	protected void InitCast(String music)
	{
		Init();
		mMusic = music;
		mPicture = TexMan.CheckForTexture("EVIL");
		SetCharacter(0);
	}

	//===========================================================================
	//
	// The characters
	//
	//===========================================================================

	// Its first state with a duration: some of UZDoom's last no time at all.
	protected static State FirstImage(State st)
	{
		for (int i = 0; i < 100 && st != null && st.Tics == 0 && st.NextState != null; i++) st = st.NextState;
		return st;
	}

	protected void SetCharacter(int character)
	{
		mCharacter = character;
		mSee = mMissile = mMelee = mDeath = mBack = null;

		class<Actor> cls = CLASSES[character];
		class<Actor> shown = Actor.GetReplacement(cls);
		if (shown == null) shown = cls;
		mReplaced = shown != cls;

		let def = GetDefaultByType(shown);
		mSee = FirstImage(def.SeeState != null ? def.SeeState : def.SpawnState);
		mMissile = FirstImage(def.MissileState);
		if (shown is "PlayerPawn") mBack = def.MeleeState;	// the flash of its weapon
		else mMelee = FirstImage(def.MeleeState);
		mDeath = FirstImage(def.FindState("Death"));

		mAlpha = shown is "Doom64Spectre" ? SPECTRE_ALPHA : def.Alpha;
		mScale = def.Scale;

		mDead = false;
		mRotation = 0;
		mLight = 0;
		Walk();
	}

	protected void Walk()
	{
		mAttacking = false;
		mImages = 0;
		SetImage(mSee);
	}

	protected void SetImage(State st)
	{
		mState = st;
		mTics = st == null || st.Tics == -1 ? STAY_TICS : st.Tics;
	}

	protected virtual void PlayCastSound(Sound snd)
	{
		if (snd != 0) S_StartSound(snd, CHAN_AUTO, CHANF_MAYBE_LOCAL | CHANF_UI | (CVar.GetCVar('haptics_do_menus').GetBool() ? CHANF_RUMBLE : CHANF_NORUMBLE), 1, ATTN_NONE);
	}

	protected void PlaySightSound()
	{
		PlayCastSound(mReplaced ? ShownDefault().SeeSound : Sound(SIGHT_SOUNDS[mCharacter]));
	}

	protected void PlayAttackSound()
	{
		int image = mImages - ATTACK_IMAGE;
		if (mReplaced)
		{
			if (image == 1) PlayCastSound(ShownDefault().AttackSound);
		}
		else if ((mMeleeNow ? MELEE_IMAGES[mCharacter] : MISSILE_IMAGES[mCharacter]) & (1 << image))
		{
			PlayCastSound(mMeleeNow ? MELEE_SOUNDS[mCharacter] : MISSILE_SOUNDS[mCharacter]);
		}
	}

	protected readonly<Actor> ShownDefault()
	{
		class<Actor> cls = CLASSES[mCharacter];
		return GetDefaultByType(Actor.GetReplacement(cls));
	}

	//===========================================================================
	//
	// The keys
	//
	//===========================================================================

	// The Kex engine reads the buttons of the player: whatever is bound to them.
	override bool OnEvent(InputEvent evt)
	{
		if (evt.type != InputEvent.Type_KeyDown && evt.type != InputEvent.Type_KeyUp) return false;

		int held = mHeld.Find(evt.KeyScan);
		if (held < mHeld.Size()) mHeld.Delete(held);
		if (evt.type == InputEvent.Type_KeyUp) return false;

		String command = Bindings.GetBinding(evt.KeyScan).MakeLower();
		bool left = command.IndexOf("+left") >= 0, right = command.IndexOf("+right") >= 0;
		// Its default configuration has the arrows and the directional pad turn the player. UZDoom binds
		// them to something else, or to nothing: here they turn the character whatever they are bound to.
		if (evt.KeyScan == InputEvent.Key_LeftArrow || evt.KeyScan == InputEvent.Key_Pad_DPad_Left)
		{
			left = true;
			right = false;
		}
		else if (evt.KeyScan == InputEvent.Key_RightArrow || evt.KeyScan == InputEvent.Key_Pad_DPad_Right)
		{
			left = false;
			right = true;
		}

		if (left) mTurn++;
		else if (right) mTurn--;
		else if (command.IndexOf("+") < 0 && command.IndexOf("slot ") != 0 && command.IndexOf("weap") != 0) return false;
		else if (mHeld.Size() == 0) mKill = true;
		mHeld.Push(evt.KeyScan);
		return true;
	}

	//===========================================================================
	//
	// One tic
	//
	//===========================================================================

	override void OnTick()
	{
		if (menuactive != Menu.Off)
		{
			// The menu gets the keys, and may not tell when they are released.
			mHeld.Clear();
			mTurn = 0;
			mKill = false;
			if (!mPaused) S_PauseSound(false, false);
			mPaused = true;
			return;
		}
		if (mPaused) S_ResumeSound(false);
		mPaused = false;

		int turn = mTurn;
		bool kill = mKill;
		mTurn = 0;
		mKill = false;
		if (!mShown) return;

		mLight = min(mLight + LIGHT_STEP, LIGHT_MAX);
		if (!mDead)
		{
			if (turn != 0) mRotation = (mRotation + turn) & 7;
			else if (kill) Die();
		}

		if (--mTics > 0) return;

		if (mState == null || mState.Tics == -1 || mState.NextState == null)
		{
			SetCharacter((mCharacter + 1) % CLASSES.Size());
			PlaySightSound();
		}
		else if (mDead)
		{
			SetImage(mState.NextState);
		}
		else if (mBack != null && mState == mBack)
		{
			Walk();
		}
		else
		{
			mImages++;
			SetImage(mState.NextState);
			if (mAttacking) PlayAttackSound();
			if (mImages == ATTACK_IMAGE) Attack();
			if (mAttacking && (mImages == ATTACK_LAST || mState == mSee)) Walk();
		}
	}

	protected void Attack()
	{
		mMeleeNow = mMeleeNext;
		mMeleeNext = !mMeleeNext;
		if ((mMeleeNow ? mMelee : mMissile) == null) mMeleeNow = !mMeleeNow;

		State attack = mMeleeNow ? mMelee : mMissile;
		if (attack == null)
		{
			Walk();
			return;
		}
		mAttacking = true;
		SetImage(attack);
	}

	protected void Die()
	{
		PlayCastSound("doom64/weapons/shotgun");
		PlayCastSound(mReplaced ? ShownDefault().DeathSound : Sound(DEATH_SOUNDS[mCharacter]));
		mDead = true;
		mAttacking = false;
		mImages = 0;
		SetImage(mDeath);
	}

	//===========================================================================
	//
	//
	//
	//===========================================================================

	override void Draw(double smoothratio)
	{
		if (!mShown)
		{
			mShown = true;
			if (mMusic.Length() > 0) S_ChangeMusic(mMusic);
			PlaySightSound();
		}

		Screen.D64DrawBackground(mPicture);

		String text = StringTable.Localize(NAMES[mCharacter]);
		Screen.DrawText(BigFont, Font.FindFontColor("Doom64BrightRed"), 160 - BigFont.StringWidth(text) / 2, 208, text,
			DTA_VirtualWidth, 320, DTA_VirtualHeight, 240, DTA_FullscreenScale, FSMode_ScaleToFit43);

		if (mState == null) return;
		let [tex, flip] = mState.GetSpriteTexture(mRotation * 2);
		Screen.D64DrawSprite(tex, (160, 180), flip, mLight, mAlpha, mScale);
	}
}
