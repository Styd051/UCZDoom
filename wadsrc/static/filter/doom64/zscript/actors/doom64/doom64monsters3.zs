/*
** doom64monsters3.zs
**
** [UCZDoom] DOOM 64 monsters (3): the Hell Knight, the Baron of Hell, the
** Arachnotron, the Mancubus and their missiles.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (thing and state tables 1403e9540 / 1403e31a0,
** sounds in its own numbering, A_BruisAttack 14015b900, A_BabyMetal
** 14015c9c0, A_BspiFaceTarget 14015b5e0, A_BspiAttack 14015b610, A_SpidRefire
** 14015b650, A_FatRaise 14015c150, A_FatAttack1-3 14015c180 / 14015c210 /
** 14015c2a0, the missile attack 14015ab10, the fade of the explosions
** 14015ca30), DOOM64-RE (doominfo.c, p_enemy.c), Doom64EX and DZDoom
** (docs/doom64/kex/kex-notes.md, "Hell Knight, Baron, Arachnotron et
** Mancubus"). The Baron's palette 1 frames are the sprite BOS1 made at startup
** (src/gamedata/textures/d64_sprites.cpp).
**
*/

// 69, MT_BRUISER2: 500 health, radius 24, height 100, speed 8, pain 50 in 256,
// mass 1000. Claw (11 to 88, the claw sound) in melee range, else its ball
// from 48 units above its feet; the attack itself does not turn it.
class Doom64HellKnight : Doom64Monster
{
	Default
	{
		Health 500;
		Radius 24;
		Height 100;
		Mass 1000;
		Speed 8;
		PainChance 50;
		SeeSound "doom64/knight/sight";
		PainSound "doom64/monster/pain2";
		DeathSound "doom64/knight/death";
		ActiveSound "doom64/monster/active";
		Obituary "$OB_KNIGHT";
		HitObituary "$OB_KNIGHTHIT";
		Tag "$FN_HELL";
	}
	States
	{
	Spawn:
		BOSS AB 10 A_D64Look;
		Loop;
	See:
		BOSS AABBCCDD 3 A_D64Chase;
		Loop;
	Melee:
	Missile:
		BOSS EF 8 A_D64FaceTarget;
		BOSS G 8 A_D64ComboAttack("Doom64KnightBall", 11, 48, "doom64/imp/melee", false);
		Goto See;
	Pain:
		BOSS H 2;
		BOSS H 2 A_Pain;
		Goto See;
	Death:
		BOSS I 8;
		BOSS J 8 A_D64Scream;
		BOSS K 8;
		BOSS L 8 A_D64Fall;
		BOSS M 8 A_D64OnDeathTrigger;
		BOSS N -1;
		Stop;
	}
}

// 3003, MT_BRUISER1: the Hell Knight with 1000 health, its own sounds and ball,
// and the palette 1 (BOS1).
class Doom64BaronOfHell : Doom64HellKnight
{
	Default
	{
		Health 1000;
		SeeSound "doom64/baron/sight";
		DeathSound "doom64/baron/death";
		Obituary "$OB_BARON";
		HitObituary "$OB_BARONHIT";
		Tag "$FN_BARON";
	}
	States
	{
	Spawn:
		BOS1 AB 10 A_D64Look;
		Loop;
	See:
		BOS1 AABBCCDD 3 A_D64Chase;
		Loop;
	Melee:
	Missile:
		BOS1 EF 8 A_D64FaceTarget;
		BOS1 G 8 A_D64ComboAttack("Doom64BaronBall", 11, 48, "doom64/imp/melee", false);
		Goto See;
	Pain:
		BOS1 H 2;
		BOS1 H 2 A_Pain;
		Goto See;
	Death:
		BOS1 I 8;
		BOS1 J 8 A_D64Scream;
		BOS1 K 8;
		BOS1 L 8 A_D64Fall;
		BOS1 M 8 A_D64OnDeathTrigger;
		BOS1 N -1;
		Stop;
	}
}

// MT_PROJ_BRUISER2: radius 6, height 8, speed 15 (20 with -fast), damage (1 to 8)
// x 8; full bright; its explosion fades to three quarters twice (14015ca30).
class Doom64KnightBall : Doom64Missile
{
	Default
	{
		Radius 6;
		Height 8;
		Speed 15;
		FastSpeed 20;
		Damage 8;
		RenderStyle "Translucent";
		Alpha 1;
		SeeSound "doom64/imp/fireball";
		DeathSound "doom64/imp/impact";
	}
	States
	{
	Spawn:
		BAL7 AB 4 Bright;
		Loop;
	Death:
		BAL7 C 3 Bright;
		BAL7 DE 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		BAL7 FGH 2 Bright;
		Stop;
	}
}

// MT_PROJ_BRUISER1: the Hell Knight's ball, with the images BAL8.
class Doom64BaronBall : Doom64KnightBall
{
	States
	{
	Spawn:
		BAL8 AB 4 Bright;
		Loop;
	Death:
		BAL8 C 3 Bright;
		BAL8 DE 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		BAL8 FGH 2 Bright;
		Stop;
	}
}

// 68, MT_BABY: 500 health, radius 64, height 80, speed 12, pain 128 in 256,
// mass 600. It stands still 20 tics when it sees its target, and its steps
// sound once a walk cycle (A_BabyMetal). Its attack aims 15 tics, then fires
// two plasma bolts straight ahead from 20 units at 45 degrees to each side,
// 28 units above its feet, again every 7 tics until it no longer sees its
// target or after 5 shots, when it aims again (A_D64SpidRefire, special1).
class Doom64Arachnotron : Doom64Monster
{
	Default
	{
		Health 500;
		Radius 64;
		Height 80;
		Mass 600;
		Speed 12;
		PainChance 128;
		SeeSound "doom64/baby/sight";
		PainSound "doom64/monster/pain2";
		DeathSound "doom64/baby/death";
		ActiveSound "doom64/baby/active";
		Obituary "$OB_BABY";
		Tag "$FN_ARACH";
	}
	States
	{
	Spawn:
		BSPI AB 10 A_D64Look;
		Loop;
	See:
		BSPI A 20;
	Chase:
		BSPI A 3
		{
			A_StartSound("doom64/baby/walk", CHAN_BODY);
			A_D64Chase();
		}
		BSPI ABBCCDD 3 A_D64Chase;
		Loop;
	Missile:
		BSPI A 15
		{
			if (target != null)
			{
				A_D64FaceTarget();
				special1 = 5;
			}
		}
	Fire:
		BSPI E 6 Bright
		{
			if (target != null)
			{
				A_D64FaceTarget();
				A_D64MissileAttack("Doom64ArachnotronPlasma", 28, 20, 45, false);
				A_D64MissileAttack("Doom64ArachnotronPlasma", 28, 20, -45, false);
			}
		}
		BSPI E 1 Bright A_D64SpidRefire;
		Goto Fire;
	Pain:
		BSPI F 3;
		BSPI F 3 A_Pain;
		Goto Chase;
	Death:
		BSPI G 20 A_D64Scream;
		BSPI H 7 A_D64Fall;
		BSPI IJ 7;
		BSPI K 7 A_D64OnDeathTrigger;
		BSPI L -1;
		Stop;
	}
}

// MT_PROJ_BABY: radius 13, height 8, speed 25, damage (1 to 8) x 3; the sound of
// the plasma gun; full bright.
class Doom64ArachnotronPlasma : Doom64Missile
{
	Default
	{
		Radius 13;
		Height 8;
		Speed 25;
		Damage 3;
		SeeSound "doom64/baby/attack";
		DeathSound "doom64/imp/impact";
	}
	States
	{
	Spawn:
		APLS AB 2 Bright;
		Loop;
	Death:
		APLS CDEFGH 3 Bright;
		Stop;
	}
}

// 67, MT_MANCUBUS: 600 health, radius 60, height 108, speed 8, pain 80 in 256,
// mass 1000. Its attack raises its arms 20 tics (sound), then fires three pairs
// of balls from 50 units at 45 degrees to each side, 69 units above its feet,
// towards its target: the left ball of the first pair and the right ball of
// the second turned 22.5 degrees outwards, both balls of the third 5.625
// degrees outwards.
class Doom64Mancubus : Doom64Monster
{
	Default
	{
		Health 600;
		Radius 60;
		Height 108;
		Mass 1000;
		Speed 8;
		PainChance 80;
		SeeSound "doom64/fatso/sight";
		PainSound "doom64/fatso/pain";
		DeathSound "doom64/fatso/death";
		ActiveSound "doom64/possessed/active";
		Obituary "$OB_FATSO";
		Tag "$FN_MANCU";
	}
	States
	{
	Spawn:
		FATT AB 15 A_D64Look;
		Loop;
	See:
		FATT AABBCCDDEEFF 4 A_D64Chase;
		Loop;
	Missile:
		FATT H 20
		{
			if (target != null)
			{
				A_D64FaceTarget();
				A_StartSound("doom64/fatso/raise", CHAN_WEAPON);
			}
		}
		FATT G 10 Bright
		{
			if (target != null)
			{
				A_D64FaceTarget();
				A_D64MissileAttack("Doom64FatShot", 69, 50, -45);
				A_D64MissileAttack("Doom64FatShot", 69, 50, 45, true, 22.5);
			}
		}
		FATT H 10 A_D64FaceTarget;
		FATT G 10 Bright
		{
			if (target != null)
			{
				A_D64FaceTarget();
				A_D64MissileAttack("Doom64FatShot", 69, 50, 45);
				A_D64MissileAttack("Doom64FatShot", 69, 50, -45, true, -22.5);
			}
		}
		FATT H 10 A_D64FaceTarget;
		FATT G 10 Bright
		{
			if (target != null)
			{
				A_D64FaceTarget();
				A_D64MissileAttack("Doom64FatShot", 69, 50, -45, true, -5.625);
				A_D64MissileAttack("Doom64FatShot", 69, 50, 45, true, 5.625);
			}
		}
		FATT H 10 A_D64FaceTarget;
		Goto See;
	Pain:
		FATT I 3;
		FATT I 3 A_Pain;
		Goto See;
	Death:
		FATT J 6;
		FATT K 6 A_D64Scream;
		FATT L 6 A_D64Fall;
		FATT M 6;
		FATT N 6 A_D64OnDeathTrigger;
		FATT O -1;
		Stop;
	}
}

// MT_PROJ_FATSO: radius 6, height 8, speed 20, damage (1 to 8) x 8; full bright;
// its explosion fades to three quarters three times (14015ca30).
class Doom64FatShot : Doom64Missile
{
	Default
	{
		Radius 6;
		Height 8;
		Speed 20;
		Damage 8;
		RenderStyle "Translucent";
		Alpha 1;
		SeeSound "doom64/imp/fireball";
		DeathSound "doom64/imp/impact";
	}
	States
	{
	Spawn:
		MANF ABC 2 Bright;
		Loop;
	Death:
		MANF D 6 Bright;
		MANF E 4 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		MANF F 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		MANF G 2 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		MANF HI 2 Bright;
		Stop;
	}
}
