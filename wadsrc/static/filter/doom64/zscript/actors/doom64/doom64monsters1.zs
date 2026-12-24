/*
** doom64monsters1.zs
**
** [UZDoom-64] DOOM 64 monsters (1): the Zombieman, the Imp and its fireball,
** the Demon, the bullet puff and the blood.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (thing and state tables 1403e9540 / 1403e31a0,
** sounds in its own numbering, A_PosAttack 14015b3a0, A_TroopMelee 14015b6e0,
** A_TroopAttack 14015b750, A_SargAttack 14015b780, P_SpawnPuff and
** P_SpawnBlood of P_LineAttack 1401799d0, A_Pain 14015c890, A_Scream,
** A_XScream, A_Fall), DOOM64-RE (doominfo.c, p_enemy.c, p_mobj.c, same
** values), Doom64EX and DZDoom (docs/doom64/kex/kex-notes.md, "IA des
** monstres"). The AI is that of the Kex engine (A_D64Look, A_D64Chase,
** d64_enemy.cpp).
**
*/

// 3004, MT_POSSESSED1: 20 health, radius 32, height 87, speed 8, pain 200 in
// 256; drops a clip at its death.
class Doom64ZombieMan : Doom64Monster
{
	Default
	{
		Health 20;
		Radius 32;
		Height 87;
		Mass 100;
		Speed 8;
		PainChance 200;
		SeeSound "doom64/possessed/sight";
		AttackSound "doom64/possessed/attack";
		PainSound "doom64/monster/pain";
		DeathSound "doom64/possessed/death";
		ActiveSound "doom64/possessed/active";
		Obituary "$OB_ZOMBIE";
		Tag "$FN_ZOMBIE";
		DropItem "Doom64Clip";
	}
	States
	{
	Spawn:
		POSS AB 10 A_D64Look;
		Loop;
	See:
		POSS AABBCCDD 4 A_D64Chase;
		Loop;
	Missile:
		POSS E 10 A_D64FaceTarget;
		POSS F 8 A_D64PosAttack("Doom64BulletPuff");
		POSS E 8;
		Goto See;
	Pain:
		POSS G 3;
		POSS G 3 A_Pain;
		Goto See;
	Death:
		POSS H 5;
		POSS I 5 A_D64Scream;
		POSS J 5 A_D64Fall;
		POSS K 5 A_D64OnDeathTrigger;
		POSS L -1;
		Stop;
	XDeath:
		POSS M 5;
		POSS N 5 A_XScream;
		POSS O 5 A_D64Fall;
		POSS PQRS 5;
		POSS T 5 A_D64OnDeathTrigger;
		POSS U -1;
		Stop;
	}
}

// 3001, MT_IMP1: 60 health, radius 42, height 94, speed 8, pain 200 in 256;
// claw (3 to 24) and fireball (from 64 units above its feet). Kex engine
// A_TroopMelee 14015b6e0, A_TroopAttack 14015b750.
class Doom64Imp : Doom64Monster
{
	Default
	{
		Health 60;
		Radius 42;
		Height 94;
		Mass 100;
		Speed 8;
		PainChance 200;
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
		TROO AB 10 A_D64Look;
		Loop;
	See:
		TROO AABBCCDD 3 A_D64Chase;
		Loop;
	Melee:
		TROO EF 8 A_D64FaceTarget;
		TROO G 6 A_D64MeleeAttack(3, "doom64/imp/melee");
		Goto See;
	Missile:
		TROO IJ 8 A_D64FaceTarget;
		TROO K 6
		{
			A_D64FaceTarget();
			A_D64MissileAttack("Doom64ImpBall", 64);
		}
		Goto See;
	Pain:
		TROO H 2;
		TROO H 2 A_Pain;
		Goto See;
	Death:
		TROO L 8;
		TROO M 8 A_D64Scream;
		TROO N 6 A_D64Fall;
		TROO O 6 A_D64OnDeathTrigger;
		TROO P -1;
		Stop;
	XDeath:
		TROO Q 5;
		TROO R 5 A_XScream;
		TROO S 5;
		TROO T 5 A_D64Fall;
		TROO UV 5;
		TROO W 5 A_D64OnDeathTrigger;
		TROO X -1;
		Stop;
	}
}

// 3002, MT_DEMON1: 150 health, radius 44, height 100, speed 12, pain 180 in
// 256, mass 400; bite (4 to 32, Kex engine A_SargAttack 14015b780), the sound
// 37 played when it starts the attack (A_D64Chase). It waits on the images B and
// D. With -fast, the Kex engine halves the tics of its states 46 to 58 (run,
// bite and pain; at least 1 tic, P_SetMobjState 140162af0), which is what the
// Fast states do in UZDoom for these even durations.
class Doom64Demon : Doom64Monster
{
	Default
	{
		Health 150;
		Radius 44;
		Height 100;
		Mass 400;
		Speed 12;
		PainChance 180;
		SeeSound "doom64/demon/sight";
		AttackSound "doom64/demon/melee";
		PainSound "doom64/monster/pain2";
		DeathSound "doom64/demon/death";
		ActiveSound "doom64/monster/active";
		Obituary "$OB_DEMONHIT";
		Tag "$FN_DEMON";
	}
	States
	{
	Spawn:
		SARG BD 8 A_D64Look;
		Loop;
	See:
		SARG AABBCCDD 2 Fast A_D64Chase;
		Loop;
	Melee:
		SARG EF 8 Fast A_D64FaceTarget;
		SARG G 8 Fast A_D64MeleeAttack(4);
		Goto See;
	Pain:
		SARG H 2 Fast;
		SARG H 2 Fast A_Pain;
		Goto See;
	Death:
		SARG I 8;
		SARG J 8 A_D64Scream;
		SARG K 4;
		SARG L 4 A_D64Fall;
		SARG M 4 A_D64OnDeathTrigger;
		SARG N -1;
		Stop;
	}
}

// MT_PROJ_IMP1: radius 6, height 8, speed 10 (20 with fast monsters), damage
// (1 to 8) x 3; full bright.
class Doom64ImpBall : Doom64Missile
{
	Default
	{
		Radius 6;
		Height 8;
		Speed 10;
		FastSpeed 20;
		Damage 3;
		SeeSound "doom64/imp/fireball";
		DeathSound "doom64/imp/impact";
	}
	States
	{
	Spawn:
		BAL1 ABC 4 Bright;
		Loop;
	Death:
		BAL1 DEFGHI 1 Bright;
		Stop;
	}
}

// MT_SMOKE_SMALL: the puff of the bullets on walls and on things that do not
// bleed; it rises by 1 unit per tic. The fist starts it later (Melee, Kex
// engine S_490, for a range of exactly 80: the chainsaw reaches 1/65536
// farther and gets the whole puff).
class Doom64BulletPuff : Actor
{
	Default
	{
		+NOBLOCKMAP
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		VSpeed 1;
		Mass 5;
	}
	States
	{
	Spawn:
		PUFF A 4 Bright;
		PUFF B 3 Bright;
	Melee:
		PUFF CDEF 3;
		Stop;
	}
}

// MT_BLOOD: the hitscan of the Kex engine (D64_LineAttack, d64_enemy.cpp)
// spawns three drops where a thing bleeds, each one moved a little from the one
// before, rising by 2 units per tic and then falling; small drops (image C)
// under 9 damage, falling like the monsters (Gravity 0.75). UZDoom's attacks
// (P_SpawnBlood) spawn only one.
class Doom64Blood : Actor
{
	Default
	{
		+NOBLOCKMAP
		+D64PHYSICS
		+D64LATECALL
		Gravity 0.75;
		Mass 5;
	}
	States
	{
	Spawn:
		BLUD ABCD 6;
		Stop;
	Green:
		// Never entered: loads the images that d64_greenblood shows instead.
		GBLD ABCD 6;
		Stop;
	}
}
