/*
** doom64monsters2.zs
**
** [UCZDoom] DOOM 64 monsters (2): the shotgun guy, the Nightmare Imp and its
** fireball, the Spectre, the Cacodemon and its ball, the Lost Soul, the Pain
** Elemental.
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
** sounds in its own numbering, A_SPosAttack 14015b430, the missile attack
** 14015ab10, P_SpawnMissile 1401639d0, the Spectre's fades 14015c7d0 and
** 14015c7e0 with the fade 140164140 / 140164040, the drops of P_KillMobj
** 14015ea20; A_HeadAttack 14015b7f0, A_SkullAttack 14015c3a0 and the bash
** 140162df0, A_PainShootSkull 14015c4c0, A_PainAttack 14015c720, A_PainDie
** 14015c770, P_ZMovement 140153bb0), DOOM64-RE (doominfo.c, p_enemy.c,
** p_misc.c, p_base.c), Doom64EX and DZDoom (docs/doom64/kex/kex-notes.md,
** "Sergent, Nightmare Imp et Spectre", "Cacodemon, Lost Soul et Pain
** Elemental").
** Their palette 1 frames are the sprites POS1, TRO1 and SAR1 made at startup
** (src/gamedata/textures/d64_sprites.cpp).
**
*/

// 9, MT_POSSESSED2: 30 health, radius 32, height 87, speed 8, pain 170 in 256;
// three pellets (A_D64SPosAttack), the shotgun sound played by the attack (Kex
// sound 2); drops a shotgun at its death. Sight, death and active sounds are
// those of the Zombieman.
class Doom64ShotgunGuy : Doom64Monster
{
	Default
	{
		Health 30;
		Radius 32;
		Height 87;
		Mass 100;
		Speed 8;
		PainChance 170;
		SeeSound "doom64/possessed/sight";
		AttackSound "doom64/shotguy/attack";
		PainSound "doom64/monster/pain";
		DeathSound "doom64/possessed/death";
		ActiveSound "doom64/possessed/active";
		Obituary "$OB_SHOTGUY";
		Tag "$FN_SHOTGUN";
		DropItem "Doom64Shotgun";
	}
	States
	{
	Spawn:
		POS1 AB 10 A_D64Look;
		Loop;
	See:
		POS1 AABBCCDD 3 A_D64Chase;
		Loop;
	Missile:
		POS1 E 10 A_D64FaceTarget;
		POS1 F 10 A_D64SPosAttack("Doom64BulletPuff");
		POS1 E 10;
		Goto See;
	Pain:
		POS1 G 3;
		POS1 G 3 A_Pain;
		Goto See;
	Death:
		POS1 H 5;
		POS1 I 5 A_D64Scream;
		POS1 J 5 A_D64Fall;
		POS1 K 5 A_D64OnDeathTrigger;
		POS1 L -1;
		Stop;
	XDeath:
		POS1 M 5;
		POS1 N 5 A_XScream;
		POS1 O 5 A_D64Fall;
		POS1 PQRS 5;
		POS1 T 5 A_D64OnDeathTrigger;
		POS1 U -1;
		Stop;
	}
}

// 3007, MT_IMP2: the Imp (claw, fireball from 64 units above its feet) with 60
// health, speed 16, pain 128 in 256, opacity 180 of 255 and SHADOW (the
// monsters aim badly at it), and its own fireball.
class Doom64NightmareImp : Doom64Monster
{
	Default
	{
		Health 60;
		Radius 42;
		Height 94;
		Mass 100;
		Speed 16;
		PainChance 128;
		RenderStyle "Translucent";
		Alpha 180. / 255.;
		+SHADOW
		SeeSound "doom64/imp/sight";
		PainSound "doom64/monster/pain";
		DeathSound "doom64/imp/death";
		ActiveSound "doom64/imp/active";
		Obituary "$OB_IMP";
		HitObituary "$OB_IMPHIT";
		Tag "$FN_IMP";
	}
	States
	{
	Spawn:
		TRO1 AB 10 A_D64Look;
		Loop;
	See:
		TRO1 AABBCCDD 3 A_D64Chase;
		Loop;
	Melee:
		TRO1 EF 8 A_D64FaceTarget;
		TRO1 G 6 A_D64MeleeAttack(3, "doom64/imp/melee");
		Goto See;
	Missile:
		TRO1 IJ 8 A_D64FaceTarget;
		TRO1 K 6
		{
			A_D64FaceTarget();
			A_D64MissileAttack("Doom64NightmareImpBall", 64);
		}
		Goto See;
	Pain:
		TRO1 H 2;
		TRO1 H 2 A_Pain;
		Goto See;
	Death:
		TRO1 L 8;
		TRO1 M 8 A_D64Scream;
		TRO1 N 6 A_D64Fall;
		TRO1 O 6 A_D64OnDeathTrigger;
		TRO1 P -1;
		Stop;
	XDeath:
		TRO1 Q 5;
		TRO1 R 5 A_XScream;
		TRO1 S 5;
		TRO1 T 5 A_D64Fall;
		TRO1 UV 5;
		TRO1 W 5 A_D64OnDeathTrigger;
		TRO1 X -1;
		Stop;
	}
}

// MT_PROJ_IMP2: radius 6, height 8, speed 20 (-fast does not change it in the
// Kex engine), damage (1 to 8) x 3, opacity 100 of 255; full bright, explosion
// of 2 tics per image.
class Doom64NightmareImpBall : Doom64Missile
{
	Default
	{
		Radius 6;
		Height 8;
		Speed 20;
		Damage 3;
		RenderStyle "Translucent";
		Alpha 100. / 255.;
		SeeSound "doom64/imp/fireball";
		DeathSound "doom64/imp/impact";
	}
	States
	{
	Spawn:
		BAL3 ABC 4 Bright;
		Loop;
	Death:
		BAL3 DEFGHI 2 Bright;
		Stop;
	}
}

// 58, MT_DEMON2: the Demon (bite 4 to 32, Fast states with -fast) with a radius
// of 50. It is opaque while it waits; seeing a target, starting a bite and
// feeling pain each fade it out to 48 of 255, by 8 a tic, and its death fades
// it back in (Kex engine A_FadeOut 14015c7d0, A_FadeIn 14015c7e0, which are
// those of Doom64EX; DOOM64-RE fades out only an opaque Spectre and also sets
// SHADOW, which the Kex engine does not).
class Doom64Spectre : Doom64Demon
{
	Default
	{
		Radius 50;
		RenderStyle "Translucent";
		Alpha 1;
		Obituary "$OB_SPECTREHIT";
		Tag "$FN_SPECTRE";
	}
	States
	{
	Spawn:
		SAR1 BD 8 A_D64Look;
		Loop;
	See:
		SAR1 A 1 A_D64Fade(-8, 48);
	Chase:
		SAR1 AABBCCDD 2 Fast A_D64Chase;
		Loop;
	Melee:
		SAR1 E 1 A_D64Fade(-8, 48);
		SAR1 E 8 Fast A_D64FaceTarget;
		SAR1 F 8 Fast A_D64FaceTarget;
		SAR1 G 8 Fast A_D64MeleeAttack(4);
		Goto Chase;
	Pain:
		SAR1 H 1 A_D64Fade(-8, 48);
		SAR1 H 2 Fast;
		SAR1 H 2 Fast A_Pain;
		Goto Chase;
	Death:
		SAR1 I 1 A_D64Fade(8, 255);
		SAR1 I 8;
		SAR1 J 8 A_D64Scream;
		SAR1 K 4;
		SAR1 L 4 A_D64Fall;
		SAR1 M 4 A_D64OnDeathTrigger;
		SAR1 N -1;
		Stop;
	}
}

// 3005, MT_HEAD: 400 health, radius 55, height 90, speed 8, pain 128 in 256,
// mass 400; flies (FLOAT, no gravity until its death). Its attack bites
// (8 to 64) in melee range, else throws its ball from 46 units above its feet
// (Kex engine A_HeadAttack 14015b7f0). It waits on four images.
class Doom64Cacodemon : Doom64Monster
{
	Default
	{
		Health 400;
		Radius 55;
		Height 90;
		Mass 400;
		Speed 8;
		PainChance 128;
		+FLOAT
		+NOGRAVITY
		SeeSound "doom64/caco/sight";
		PainSound "doom64/monster/pain2";
		DeathSound "doom64/caco/death";
		ActiveSound "doom64/monster/active";
		Obituary "$OB_CACO";
		HitObituary "$OB_CACOHIT";
		Tag "$FN_CACO";
	}
	States
	{
	Spawn:
		HEAD ABCD 15 A_D64Look;
		Loop;
	See:
		HEAD AABBCCDD 3 A_D64Chase;
		Loop;
	Missile:
		HEAD EFG 5 A_D64FaceTarget;
		HEAD G 0 A_D64ComboAttack("Doom64CacodemonBall", 8, 46);
		Goto See;
	Pain:
		HEAD B 3;
		HEAD B 3 A_Pain;
		HEAD B 6;
		Goto See;
	Death:
		HEAD H 8;
		HEAD I 8 A_D64Scream;
		HEAD J 8;
		HEAD K 8 A_D64Fall;
		HEAD L 8 A_D64OnDeathTrigger;
		HEAD M -1;
		Stop;
	}
}

// MT_PROJ_HEAD: radius 6, height 8, speed 20 (25 with -fast), damage (1 to 8)
// x 5; full bright; its explosion halves its opacity on its first image (Kex
// engine 14015ca20).
class Doom64CacodemonBall : Doom64Missile
{
	Default
	{
		Radius 6;
		Height 8;
		Speed 20;
		FastSpeed 25;
		Damage 5;
		RenderStyle "Translucent";
		Alpha 1;
		SeeSound "doom64/imp/fireball";
		DeathSound "doom64/imp/impact";
	}
	States
	{
	Spawn:
		BAL2 ABC 4 Bright;
		Loop;
	Death:
		BAL2 D 6 Bright { Alpha = (int(round(Alpha * 255)) >> 1) / 255.; }
		BAL2 E 5 Bright;
		BAL2 FGH 2 Bright;
		Stop;
	}
}

// 3006, MT_SKULL: 60 health, radius 28, height 64, speed 8, always in pain,
// mass 50, opacity 192 of 255; flies (its corpse too), counts as a kill. Its
// attack charges at 40 (A_D64SkullAttack); blocked by a wall or a solid thing
// (not by the items: P_XYMovement's test 140153430 only sees solid things), it
// bashes (3 to 24) at the end of the tic and waits again; hurt while
// charging, it stops in the air and
// stays there (Kex engine, which only moves things with a speed). Half as
// eager to attack from afar (missile chance on half the distance). Its death
// explodes, full bright, its opacity divided by 4 (14015c4a0), then it is gone.
class Doom64LostSoul : Doom64Monster
{
	Default
	{
		Health 60;
		Radius 28;
		Height 64;
		Mass 50;
		Speed 8;
		PainChance 256;
		Damage 3;
		MissileChanceMult 0.5;
		RenderStyle "Translucent";
		Alpha 192. / 255.;
		+FLOAT
		+NOGRAVITY
		+DONTFALL
		+NOAUTOOFFSKULLFLY
		AttackSound "doom64/skull/attack";
		PainSound "doom64/monster/pain2";
		DeathSound "doom64/skull/death";
		ActiveSound "doom64/monster/active";
		Obituary "$OB_SKULL";
		Tag "$FN_LOST";
	}
	States
	{
	Spawn:
		SKUL ABC 5 A_D64Look;
		Loop;
	See:
		SKUL ABC 3 A_D64Chase;
		Loop;
	Missile:
		SKUL D 6 A_D64FaceTarget;
		SKUL E 4 A_D64SkullAttack;
	Charge:
		SKUL DE 4;
		Loop;
	Pain:
		SKUL F 3;
		SKUL F 3 A_Pain;
		Goto See;
	Death:
		SKUL G 5 Bright;
		SKUL H 5 Bright A_D64Scream;
		SKUL I 5 Bright A_D64Fall;
		SKUL J 5 Bright A_D64OnDeathTrigger;
		SKUL K 4 Bright { Alpha = (int(round(Alpha * 255)) >> 2) / 255.; }
		SKUL L 3 Bright;
		SKUL MN 2 Bright;
		SKUL OP 1 Bright;
		Stop;
	}
}

// 71, MT_PAIN: 400 health, radius 60, height 112, speed 8, pain 128 in 256,
// mass 400; flies. It throws two Lost Souls 30 degrees to each side, and three
// at its death, when it fades out by 63 of 255 on three images before it is
// gone (Kex engine A_PainAttack 14015c720, A_PainDie 14015c770, 14015c7c0).
class Doom64PainElemental : Doom64Monster
{
	Default
	{
		Health 400;
		Radius 60;
		Height 112;
		Mass 400;
		Speed 8;
		PainChance 128;
		RenderStyle "Translucent";
		Alpha 1;
		+FLOAT
		+NOGRAVITY
		SeeSound "doom64/pain/sight";
		PainSound "doom64/pain/pain";
		DeathSound "doom64/pain/death";
		ActiveSound "doom64/monster/active";
		Tag "$FN_PAIN";
	}
	States
	{
	Spawn:
		PAIN A 5 A_D64Look;
		Loop;
	See:
		PAIN A 3 A_D64Chase;
		Loop;
	Missile:
		PAIN BB 5 Bright A_D64FaceTarget;
		PAIN C 5 Bright A_D64FaceTarget;
		PAIN C 0 Bright A_D64PainAttack("Doom64LostSoul");
		Goto See;
	Pain:
		PAIN D 6;
		PAIN D 6 A_Pain;
		Goto See;
	Death:
		PAIN E 8 Bright;
		PAIN F 8 Bright A_D64Scream;
		PAIN G 8 Bright A_D64PainDie("Doom64LostSoul");
		PAIN H 8 Bright { Alpha = (int(round(Alpha * 255)) - 63) / 255.; }
		PAIN IJ 5 Bright { Alpha = (int(round(Alpha * 255)) - 63) / 255.; }
		PAIN KL 5 Bright;
		Stop;
	}
}
