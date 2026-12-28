/*
** doom64monsters4.zs
**
** [UCZDoom] DOOM 64 monsters (4): the bosses. The Cyberdemon, the Cyberdemon
** of the title map, the Mother Demon, their missiles, smokes and explosions.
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
** sounds in its own numbering, A_Hoof 14015c960, A_Metal 14015c990,
** A_CyberAttack 14015b870, the missile attack 14015ab10, A_CyberDeathEvent
** 14015b8a0, A_RectDeathEvent 14015c0a0, the explosions 1401645c0 / 140164480,
** A_TargetCamera 14015ca50, A_RectChase 14015b980, A_RectGroundFire 14015be60,
** A_MoveGroundFire 14015c050, A_RectMissile 14015ba20, A_RectTracer 14015be40,
** A_Tracer 14015b0f0, A_SpawnSmoke 14015c9f0, A_Explode 14015c8f0, the missile
** impact 140162d00, P_ZMovement 140153bb0, A_Look 14015ac70 and A_Pain
** 14015c890), DOOM64-RE (doominfo.c, p_enemy.c, p_misc.c, p_base.c,
** p_move.c), Doom64EX and DZDoom (docs/doom64/kex/kex-notes.md, "Cyberdemon et
** Mother Demon"). The actions are in zscript/actors/doom64/doom64shared.zs and
** src/playsim/doom64/d64_enemy.cpp.
**
*/

// 16, MT_CYBORG: 4000 health, radius 70, height 170, speed 16, pain 20 in 256,
// mass 1000. Explosions spare it (NORADIUSDMG; the Kex engine spares this type
// only), its sight sound is heard everywhere (FULLVOLSEE). Its hooves and its
// metal sound in its walk; three rockets, 88 units above its feet, from 45
// units ahead at 45 degrees to its left. At its death, its death sound
// everywhere and 12 explosions, one every 4 tics.
class Doom64Cyberdemon : Doom64Monster
{
	Default
	{
		Health 4000;
		Radius 70;
		Height 170;
		Mass 1000;
		Speed 16;
		PainChance 20;
		+NORADIUSDMG
		+FULLVOLSEE
		SeeSound "doom64/cyber/sight";
		PainSound "doom64/monster/pain2";
		DeathSound "doom64/cyber/death";
		ActiveSound "doom64/monster/active";
		Obituary "$OB_CYBORG";
		Tag "$FN_CYBER";
	}

	// A_CyberAttack: with a target, turns to it, then the rocket of the missile
	// attack (direction 1 of 14015ab10: 45 degrees to the left).
	void A_D64CyberAttack()
	{
		if (target != null)
		{
			A_D64FaceTarget();
			A_D64MissileAttack("Doom64Rocket", 88, 45, 45);
		}
	}

	States
	{
	Spawn:
		CYBR F 10 A_D64Look;
		Loop;
	See:
		CYBR A 4
		{
			A_StartSound("doom64/cyber/hoof", CHAN_BODY);
			A_D64Chase();
		}
		CYBR ABBCC 4 A_D64Chase;
		CYBR D 4
		{
			A_StartSound("doom64/cyber/metal", CHAN_BODY);
			A_D64Chase();
		}
		CYBR D 4 A_D64Chase;
		Loop;
	Missile:
		CYBR E 6 Bright A_D64FaceTarget;
		CYBR F 12 A_D64CyberAttack;
		CYBR E 12 Bright A_D64FaceTarget;
		CYBR F 12 A_D64CyberAttack;
		CYBR E 12 Bright A_D64FaceTarget;
		CYBR F 12 A_D64CyberAttack;
		Goto See;
	Pain:
		CYBR F 10 A_Pain;
		Goto See;
	Death:
		CYBR G 30 A_D64BossExplode("Doom64BossExplosion", 4, 12);
		CYBR H 8;
		CYBR I 7;
		CYBR J 6;
		CYBR K 5;
		CYBR L 4 A_D64Fall;
		CYBR M 4;
		CYBR N 4 A_D64OnDeathTrigger;
		CYBR O -1;
		Stop;
	}
}

// 3014, MT_CYBORG_TITLE: the Cyberdemon of the title map (MAP33): 4000 health,
// radius 40, height 110, mass 1000; it does not move, feels no pain and has no
// death (killed, it is removed). It waits for the thing whose tid is its own
// plus 1 (A_D64TargetCamera: in MAP33, a camera), then fires a rocket at it
// every 36 tics, for good.
class Doom64TitleCyberdemon : Doom64Monster
{
	Default
	{
		Health 4000;
		Radius 40;
		Height 110;
		Mass 1000;
		Speed 0;
		PainChance 0;
		ActiveSound "doom64/monster/active";
		Obituary "$OB_CYBORG";
		Tag "$FN_CYBER";
	}
	States
	{
	Spawn:
		CYBR F 1 A_D64TargetCamera;
		Loop;
	Missile:
		CYBR E 18 Bright
		{
			if (target != null)
			{
				A_D64FaceTarget();
				A_D64MissileAttack("Doom64Rocket", 88, 45, 45);
			}
		}
		CYBR F 18 A_D64FaceTarget;
		Loop;
	}
}

// 3013, MT_RESURRECTOR: the Mother Demon: 5000 health, radius 80, height 150,
// speed 30, pain 50 in 256, mass 1000. Her sight, her pain and her death are
// heard everywhere. Less than 600 units from her target, she attacks
// (A_D64RectChase): her attack sound, her fire on the floor, then the four
// homing missiles of her arms; after her pain comes the same attack. At her
// death, her death sound everywhere and 32 explosions, one every 3 tics; she
// blocks until she vanishes, 90 tics after.
class Doom64MotherDemon : Doom64Monster
{
	Default
	{
		Health 5000;
		Radius 80;
		Height 150;
		Mass 1000;
		Speed 30;
		PainChance 50;
		+DROPOFF
		+FULLVOLSEE
		SeeSound "doom64/mother/sight";
		AttackSound "doom64/mother/attack";
		PainSound "doom64/mother/pain";
		DeathSound "doom64/mother/death";
		ActiveSound "doom64/mother/active";
		Tag "Mother Demon";
	}
	States
	{
	Spawn:
		RECT ABCD 8 A_D64Look;
		Loop;
	See:
		RECT AAABBBCCCDDD 3 A_D64RectChase;
		Loop;
	Melee:
		RECT G 12 Bright A_D64RectGroundFire("Doom64MotherFire");
		RECT E 12;
		RECT F 12 Bright A_D64RectMissile("Doom64MotherBall");
		RECT E 8;
		Goto See;
	Pain:
		RECT H 18 A_StartSound(PainSound, CHAN_VOICE, CHANF_DEFAULT, 1, ATTN_NONE);
		Goto Melee;
	Death:
		RECT I 60 A_D64BossExplode("Doom64BossExplosion", 3, 32);
		RECT JK 8;
		RECT L 5;
		RECT M 4;
		RECT N 3 A_D64OnDeathTrigger;
		RECT O 2;
		Stop;
	}
}

// MT_PROJ_ROCKET: radius 11, height 8, speed 30, damage (1 to 8) x 20; grey
// smoke every 2 tics; it explodes (128), then fades to three quarters four times
// (14015ca30). Also the rocket of the rocket launcher (step 3.14).
class Doom64Rocket : Doom64Missile
{
	Default
	{
		Radius 11;
		Height 8;
		Speed 30;
		Damage 20;
		RenderStyle "Translucent";
		Alpha 1;
		SeeSound "doom64/weapons/rocklf";
		DeathSound "world/barrelx";
	}
	States
	{
	Spawn:
		MISL A 2 Bright A_D64SpawnSmoke("Doom64RocketSmoke");
		Loop;
	Death:
		MISL B 3 Bright A_D64Explode;
		MISL B 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		MISL CC 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		MISL D 2 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		MISL EF 2 Bright;
		Stop;
	}
}

// MT_SMOKE_GRAY: the smoke of the rocket, 120 out of 255 opaque, rising 0.5
// unit a tic (A_D64SpawnSmoke).
class Doom64RocketSmoke : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		RenderStyle "Translucent";
		Alpha 0.470588;
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		PUF2 ABCDE 2 Bright;
		Stop;
	}
}

// MT_SMOKE_RED: the smoke of the homing missiles, rising 1 unit a tic
// (A_D64Tracer).
class Doom64TracerSmoke : Doom64RocketSmoke
{
	States
	{
	Spawn:
		PUF3 ABCDE 2 Bright;
		Stop;
	}
}

// MT_EXPLOSION2: the explosions of the bosses' death (Doom64MobjExplode), 80 out
// of 255 opaque; the sound of one in two is its death sound.
class Doom64BossExplosion : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		RenderStyle "Translucent";
		Alpha 0.313725;
		+NOBLOCKMAP
		DeathSound "world/barrelx";
	}
	States
	{
	Spawn:
		MISL BCDEF 2 Bright;
		Stop;
	}
}

// MT_PROJ_RECTFIRE: the Mother Demon's fire, radius 16, height 64, speed 20,
// damage (1 to 8) x 5, 180 out of 255 opaque. It falls (Gravity 0.75), does not
// explode on the floor (P_ZMovement 140153bb0) and climbs steps as the things
// do; it explodes against walls, things and the ceiling. Every 3 tics it
// leaves a fire on the floor that fades out (A_D64MoveGroundFire).
class Doom64MotherFire : Doom64Missile
{
	Default
	{
		Radius 16;
		Height 64;
		Speed 20;
		Damage 5;
		RenderStyle "Translucent";
		Alpha 0.705882;
		-NOGRAVITY
		+NOEXPLODEFLOOR
		+STEPMISSILE
		SeeSound "doom64/mother/fire";
	}
	States
	{
	Spawn:
		FIRE ABCD 3 Bright A_D64MoveGroundFire("Doom64BigFire");
		Loop;
	}

	// It vanishes where it hits (no Death state, as in the Kex engine). A player it
	// hit is thrown up: 1500 / mass more vertical speed, 15 for the player (Kex
	// engine 140162d00; DOOM64-RE: set to it).
	override void D64MissileHit(Actor victim, int damage)
	{
		if (victim != null && victim.player != null && victim.Mass > 0)
		{
			victim.Vel.Z += 1500 / victim.Mass;
		}
	}
}

// MT_PROJ_RECT: the homing missiles of the Mother Demon, radius 11, height 8,
// speed 18, damage (1 to 8) x 10. A red smoke every 2 tics once they home
// (A_D64RectTracer); their explosion fades to half (14015ca20).
class Doom64MotherBall : Doom64Missile
{
	Default
	{
		Radius 11;
		Height 8;
		Speed 18;
		Damage 10;
		RenderStyle "Translucent";
		Alpha 1;
		SeeSound "doom64/mother/fire";	// in the data, but never played
		DeathSound "world/barrelx";
	}
	States
	{
	Spawn:
		RBAL AB 2 A_D64RectTracer("Doom64TracerSmoke");
		Loop;
	Death:
		RBAL C 4 Bright;
		RBAL D 3 Bright { Alpha = (int(round(Alpha * 255)) >> 1) / 255.; }
		RBAL EFGH 2 Bright;
		Stop;
	}
}
