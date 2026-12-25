/*
** doom64bots.zs
**
** [UCZDoom] DOOM 64 marine bots: the three marines that fight the monsters
** (the battle of the title map, MAP33).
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
** sounds in its own numbering, P_LookForPlayers 14015a910, A_PosAttack
** 14015b3a0, A_PlayAttack 14015b510, P_AimLineAttack 140179540, P_DamageMobj
** 14015ec10, P_KillMobj 14015ea20), DOOM64-RE (doominfo.c, p_enemy.c,
** p_inter.c, p_shoot.c, same behaviour), Doom64EX and DZDoom
** (docs/doom64/kex/kex-notes.md, "Bots"). The AI is that of the monsters
** (A_D64Look, A_D64Chase, d64_enemy.cpp), with D64BOT: a bot without a living
** target seen takes the nearest living monster (a thing counted as a kill
** that is not a bot), never the player. The bots count as kills, bleed and
** drop nothing; the monsters turn to a bot that hurts them, unless the map
** option 0x200 is set.
**
*/

// What the three marines share (MT_PLAYERBOT1-3): 100 health, radius 32,
// height 87, speed 16, pain 255 in 256, no reaction time, they may step down
// any ledge (DROPOFF), the pistol sound for their shots, the player's pain and
// death sounds. They are not spawned in deathmatch. They die with the frames
// of the player, which have no trigger on death (A_D64OnDeathTrigger), in the
// Kex engine as in DOOM64-RE and Doom64EX.
class Doom64PlayerBot : Doom64Monster abstract
{
	Default
	{
		Health 100;
		Radius 32;
		Height 87;
		Mass 100;
		Speed 16;
		PainChance 255;
		ReactionTime 0;
		+D64BOT
		+DROPOFF
		+NOTDMATCH
		AttackSound "doom64/possessed/attack";
		PainSound "doom64/player/pain";
		DeathSound "doom64/player/death";
	}
}

// 3008, MT_PLAYERBOT1 (palette 1, PLA1 made from PALPLAY1): six pistol shots
// (A_PosAttack, 3 to 24 damage each, not aimed up or down); always torn apart
// at its death.
class Doom64PlayerBot1 : Doom64PlayerBot
{
	States
	{
	Spawn:
		PLA1 E 10 A_D64Look;
		Loop;
	See:
		PLA1 ABCD 4 A_D64Chase;
		Loop;
	Missile:
		PLA1 E 4 A_D64PosAttack("Doom64BulletPuff");
		PLA1 F 4 Bright A_D64PosAttack("Doom64BulletPuff");
		PLA1 E 4 A_D64PosAttack("Doom64BulletPuff");
		PLA1 F 4 Bright A_D64PosAttack("Doom64BulletPuff");
		PLA1 E 4 A_D64PosAttack("Doom64BulletPuff");
		PLA1 F 4 Bright A_D64PosAttack("Doom64BulletPuff");
		Goto See;
	Pain:
		PLA1 G 4;
		PLA1 G 4 A_Pain;
		Goto See;
	Death:
		PLA1 N 5;
		PLA1 O 5 A_XScream;
		PLA1 P 5 A_D64Fall;
		PLA1 QRSTU 5;
		PLA1 V -1;
		Stop;
	}
}

// 3009, MT_PLAYERBOT2 (palette 2, PLA2 made from PALPLAY2): six aimed shots
// (A_PlayAttack, 3 to 15 damage each); falls like the player, torn apart only
// below -100 health.
class Doom64PlayerBot2 : Doom64PlayerBot
{
	States
	{
	Spawn:
		PLA2 E 10 A_D64Look;
		Loop;
	See:
		PLA2 ABCD 4 A_D64Chase;
		Loop;
	Missile:
		PLA2 E 4 A_D64PlayAttack("Doom64BulletPuff");
		PLA2 F 4 Bright A_D64PlayAttack("Doom64BulletPuff");
		PLA2 E 4 A_D64PlayAttack("Doom64BulletPuff");
		PLA2 F 4 Bright A_D64PlayAttack("Doom64BulletPuff");
		PLA2 E 4 A_D64PlayAttack("Doom64BulletPuff");
		PLA2 F 4 Bright A_D64PlayAttack("Doom64BulletPuff");
		Goto See;
	Pain:
		PLA2 G 4;
		PLA2 G 4 A_Pain;
		Goto See;
	Death:
		PLA2 H 10;
		PLA2 I 10 A_D64Scream;
		PLA2 J 10 A_D64Fall;
		PLA2 K 10;
		PLA2 L 10;
		PLA2 M -1;
		Stop;
	XDeath:
		PLA2 N 5;
		PLA2 O 5 A_XScream;
		PLA2 P 5 A_D64Fall;
		PLA2 QRSTU 5;
		PLA2 V -1;
		Stop;
	}
}

// 3010, MT_PLAYERBOT3 (palette 0, the player's colours): the first marine,
// but standing in place (speed 0, it only turns). Not in DOOM64.WAD; used by
// mods.
class Doom64PlayerBot3 : Doom64PlayerBot
{
	Default
	{
		Speed 0;
	}
	States
	{
	Spawn:
		PLAY E 10 A_D64Look;
		Loop;
	See:
		PLAY ABCD 4 A_D64Chase;
		Loop;
	Missile:
		PLAY E 4 A_D64PosAttack("Doom64BulletPuff");
		PLAY F 4 Bright A_D64PosAttack("Doom64BulletPuff");
		PLAY E 4 A_D64PosAttack("Doom64BulletPuff");
		PLAY F 4 Bright A_D64PosAttack("Doom64BulletPuff");
		PLAY E 4 A_D64PosAttack("Doom64BulletPuff");
		PLAY F 4 Bright A_D64PosAttack("Doom64BulletPuff");
		Goto See;
	Pain:
		PLAY G 4;
		PLAY G 4 A_Pain;
		Goto See;
	Death:
		PLAY N 5;
		PLAY O 5 A_XScream;
		PLAY P 5 A_D64Fall;
		PLAY QRSTU 5;
		PLAY V -1;
		Stop;
	}
}
