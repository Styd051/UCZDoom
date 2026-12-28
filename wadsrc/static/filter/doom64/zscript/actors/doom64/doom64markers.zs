/*
** doom64markers.zs
**
** [UCZDoom] DOOM 64 map markers.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (thing table 1403e9540, identical to DOOM64-RE
** doominfo.c), DOOM64-RE (p_misc.c), Doom64EX and DZDoom. Invisible things
** that the specials find by their type and thing id:
** - camera (thing type 0): specials 200, 201 and 243 (phase 4);
** - dart launcher (2050): special 202 fires darts or tracers from every
**   launcher whose thing id is the tag of the line (phase 4);
** - trigger item (89): touched by the player, it runs the line whose tag is
**   its thing id (step 3.15).
** The actions of the first two come with phase 4; here they get their DOOM 64
** size and flags. The teleport destination (14) is UZDoom's TeleportDest, at
** the height the map gives it, and the laser marker (90) comes with the Unmaker
** (doom64weapons.zs).
**
*/

// 14, MT_DEST: has no gravity (step D.3).
class Doom64TeleportDest : TeleportDest
{
	Default
	{
		+NOGRAVITY
	}
}

// 0, MT_CAMERA
class Doom64Camera : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		CameraHeight 0;	// the Kex engine's view of a camera is at the camera's own height (step 4.6b)
		+NOSECTOR
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	}
}

// 2050, MT_DEST_PROJECTILE: specials 202 and 231 fire from it (D64_SpawnTrapMissile).
class Doom64DartLauncher : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		+NOSECTOR
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	}
}

// MT_PROJ_DART (special 202): radius 13, height 8, speed 16, damage (1 to 8)
// x 4; it vanishes where it hits (no Death state, as in the Kex engine), with
// the blood of what it hit, or a puff and a sound (140162d00).
class Doom64Dart : Doom64Missile
{
	Default
	{
		Radius 13;
		Height 8;
		Speed 16;
		Damage 4;
		SeeSound "doom64/dart/launch";
	}
	States
	{
	Spawn:
		DART A -1 Bright;
		Stop;
	}

	override void D64MissileHit(Actor victim, int damage)
	{
		if (victim != null && !victim.bNoBlood)
		{
			victim.D64SpawnBlood(Pos, damage);
			return;
		}
		A_StartSound("doom64/dart/hit", CHAN_BODY);
		D64SpawnPuff("Doom64BulletPuff", Pos);
	}
}

// MT_PROJ_TRACER (special 231): radius 11, height 8, speed 10, damage (1 to 8)
// x 10; it homes on the activator (A_D64Tracer, red smoke), then fades to
// three quarters four times where it hits (14015ca30).
class Doom64TracerMissile : Doom64Missile
{
	Default
	{
		Radius 11;
		Height 8;
		Speed 10;
		Damage 10;
		RenderStyle "Translucent";
		Alpha 1;
		SeeSound "doom64/tracer/launch";
		DeathSound "world/barrelx";
	}
	States
	{
	Spawn:
		TRCR AB 3 Bright A_D64Tracer("Doom64TracerSmoke");
		Loop;
	Death:
		TRCR C 4 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		TRCR D 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		TRCR EF 2 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		TRCR GHI 2 Bright;
		Stop;
	}
}

// 89, MT_FAKEITEM: touched by the player like an item (same reach), it runs
// the line whose tag is its thing id (none for thing id 0) each time, with or
// without the option 0x40, and stays: no message, sound, flash or count (Kex
// engine 14015de30, Doom64EX; DOOM64-RE also for thing id 0).
class Doom64TriggerItem : Doom64Decoration
{
	Default
	{
		Radius 32;
		Height 16;
		+NOSECTOR
		+SPECIAL
	}

	override void Touch(Actor toucher)
	{
		D64TouchTrigger(tid, toucher);
	}

	States
	{
	Spawn:
		TNT1 A -1;
		Stop;
	}
}
