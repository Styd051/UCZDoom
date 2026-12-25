/*
** doom64weapons.zs
**
** [UCZDoom] DOOM 64 weapons: the fist, the chainsaw, the pistol, the
** shotgun, the super shotgun, the chaingun, the rocket launcher, the plasma
** rifle, the BFG and the Unmaker.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (weapon table 1404af520 and its states in
** 1403e31a0, the weapon functions listed in zscript/actors/doom64/
** doom64shared.zs, the drawing of the weapon 140191220, the pickup 14015de30
** and P_GiveWeapon 14015ddb0, sounds in its own numbering), DOOM64-RE
** (p_pspr.c, doominfo.c, same states), Doom64EX and DZDoom
** (docs/doom64/kex/kex-notes.md, "Armes").
**
*/

// What the DOOM 64 weapons share: drawn in a 320 x 240 screen from the top of
// the view, 1 unit right of the centre at rest (Kex 140191220: top of the
// sprite at y - its top offset, left at x - its left offset - 160 from the
// centre, scaled by height / 240); UZDoom puts them 40 units lower with
// WeaponScaleY 1, hence YAdjust -40. They bob with A_D64WeaponReady only.
// The pickups do not fall and use the DOOM 64 physics; Kex sound 90 when
// picked up, and they become the weapon in hand when new (P_GiveWeapon: two
// clips of ammo, one when dropped).
// Kex P_BringUpWeapon (140166350): the new weapon's up sound (the chainsaw's)
// stops no other sound, as the Kex engine never does; the hum of the plasma
// rifle, which loops on HUMCHANNEL, stops when another weapon comes up.
class Doom64Weapon : DoomWeapon
{
	const HUMCHANNEL = CHAN_7;

	Default
	{
		Radius 20;
		Height 16;
		Weapon.WeaponScaleX 1;
		Weapon.WeaponScaleY 1;
		Weapon.YAdjust -40;
		+WEAPON.DONTBOB
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupSound "misc/w_pkup";
	}

	override void PlayUpSound(Actor origin)
	{
		origin.A_StopSound(HUMCHANNEL);
		if (UpSound)
		{
			origin.A_StartSound(UpSound, CHAN_WEAPON, CHANF_OVERLAP);
		}
	}
}

// Weapon 1 of the Kex engine (wp_fist): 3 to 24 damage up to 80 units, x 10
// with the berserk strength; the punch sound (Kex 53) only on a hit.
class Doom64Fist : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 3700;
		Weapon.SlotNumber 1;
		+WEAPON.WIMPY_WEAPON
		+WEAPON.MELEEWEAPON
		Obituary "$OB_MPFIST";
		Tag "$TAG_FIST";
	}
	States
	{
	Ready:
		PUNG A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		PUNG A 1 A_D64Lower;
		Loop;
	Select:
		PUNG A 1 A_D64Raise;
		Loop;
	Fire:
		PUNG B 4;
		PUNG C 4 A_D64Punch("Doom64BulletPuff", "doom64/weapons/punch");
		PUNG D 5;
		PUNG C 4;
		PUNG B 5 A_D64ReFire;
		Goto Ready;
	}
}

// 2005, weapon 0 of the Kex engine (wp_chainsaw): no ammo; its idle sound
// (Kex 6) every 8 tics while ready, 3 to 24 damage every 2 tics while firing,
// the sound of the miss (7) or of the hit (8); the bring-up sound (5).
class Doom64Chainsaw : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 2200;
		Weapon.SlotNumber 1;
		Weapon.UpSound "doom64/weapons/sawup";
		+WEAPON.MELEEWEAPON
		Inventory.PickupMessage "$p_got_chainsaw";
		Obituary "$OB_MPCHAINSAW";
		Tag "$TAG_CHAINSAW";
	}
	States
	{
	Ready:
		SAWG A 4
		{
			A_StartSound("doom64/weapons/sawidle", CHAN_WEAPON, CHANF_OVERLAP);
			A_D64WeaponReady();
		}
		SAWG B 4 A_D64WeaponReady;
		Loop;
	Deselect:
		SAWG B 1 A_D64Lower;
		Loop;
	Select:
		SAWG B 1 A_D64Raise;
		Loop;
	Fire:
		SAWG C 2 A_D64Saw("doom64/weapons/sawfull", "doom64/weapons/sawhit", "Doom64BulletPuff");
		SAWG D 2 A_D64Saw("doom64/weapons/sawfull", "doom64/weapons/sawhit", "Doom64BulletPuff");
		SAWG D 0 A_D64ReFire;
		Goto Ready;
	Spawn:
		CSAW A -1;
		Stop;
	}
}

// Weapon 2 of the Kex engine (wp_pistol): one bullet of 4 to 16 damage, the
// first one straight; its flash at full opacity; Kex sound 1.
class Doom64Pistol : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 1900;
		Weapon.SlotNumber 2;
		Weapon.AmmoUse 1;
		Weapon.AmmoGive 20;
		Weapon.AmmoType "Clip";
		+WEAPON.WIMPY_WEAPON
		Obituary "$OB_MPPISTOL";
		Tag "$TAG_PISTOL";
	}
	States
	{
	Ready:
		PISG A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		PISG A 1 A_D64Lower;
		Loop;
	Select:
		PISG A 1 A_D64Raise;
		Loop;
	Fire:
		PISG B 1 A_D64FirePistol("Doom64BulletPuff", "doom64/weapons/pistol");
		PISG C 5;
		PISG B 5;
		PISG A 1 A_D64ReFire;
		Goto Ready;
	Flash:
		PISG D 3 Bright;
		Stop;
	}
}

// 2001, weapon 3 of the Kex engine (wp_shotgun): 7 bullets of 4 to 16 damage,
// never straight, every 30 tics while the button is held (A_ReFire fires again
// as soon as its 7-tic frame starts); Kex sound 2; the recoil of the view. Its
// attack starts at its 4-tic shot (the 2-tic frame before it in the state
// table is not used).
class Doom64Shotgun : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 1300;
		Weapon.SlotNumber 3;
		Weapon.AmmoUse 1;
		Weapon.AmmoGive 8;
		Weapon.AmmoType "Shell";
		Inventory.PickupMessage "$p_got_shotgun";
		Obituary "$OB_MPSHOTGUN";
		Tag "$TAG_SHOTGUN";
	}
	States
	{
	Ready:
		SHT1 A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		SHT1 A 1 A_D64Lower;
		Loop;
	Select:
		SHT1 A 1 A_D64Raise;
		Loop;
	Fire:
		SHT1 A 4 A_D64FireShotgun("Doom64BulletPuff", "doom64/weapons/shotgun");
		SHT1 B 18;
		SHT1 C 5;
		SHT1 A 3;
		SHT1 A 7 A_D64ReFire;
		Goto Ready;
	Flash:
		SHT1 D 4 Bright;
		Stop;
	Spawn:
		SHOT A -1;
		Stop;
	}
}

// 82, weapon 4 of the Kex engine (wp_supershotgun): 2 shells for 20 pellets of
// 5 to 15 damage, a push backwards when on the floor, the recoil; Kex sound 56,
// then the check of the ammo (A_CheckReload: P_CheckAmmo, as UZDoom's), the
// loading (57, A_LoadShotgun2) and the closing (58, A_CloseShotgun2; it does
// not fire again by itself, unlike UZDoom's). Chosen alone, when out of ammo,
// only with 3 shells or more (P_CheckAmmo: more than 2).
class Doom64SuperShotgun : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 400;
		Weapon.SlotNumber 3;
		Weapon.AmmoUse 2;
		Weapon.AmmoGive 8;
		Weapon.AmmoType "Shell";
		Weapon.MinSelectionAmmo1 3;
		Inventory.PickupMessage "$p_got_super_shotgun";
		Obituary "$OB_MPSSHOTGUN";
		Tag "$TAG_SUPERSHOTGUN";
	}
	States
	{
	Ready:
		SHT2 A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		SHT2 A 1 A_D64Lower;
		Loop;
	Select:
		SHT2 A 1 A_D64Raise;
		Loop;
	Fire:
		SHT2 A 1;
		SHT2 A 4 A_D64FireShotgun2("Doom64BulletPuff", "doom64/weapons/sshotf");
		SHT2 B 7;
		SHT2 B 5 A_CheckReload;
		SHT2 BBB 5;
		SHT2 B 5 A_StartSound("doom64/weapons/sshotl", CHAN_WEAPON, CHANF_OVERLAP);
		SHT2 C 4 A_StartSound("doom64/weapons/sshotc", CHAN_WEAPON, CHANF_OVERLAP);
		SHT2 A 5 A_D64ReFire;
		Goto Ready;
	Flash:
		SHT2 D 4 Bright;
		Stop;
	Spawn:
		SGN2 A -1;
		Stop;
	}
}

// 2002, weapon 5 of the Kex engine (wp_chaingun): one bullet every 3 tics as
// the pistol (Kex sound 1), the weapon shaking; the flash of each frame (D,
// then C) at opacity 160; the recoil.
class Doom64Chaingun : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 700;
		Weapon.SlotNumber 4;
		Weapon.AmmoUse 1;
		Weapon.AmmoGive 20;
		Weapon.AmmoType "Clip";
		Inventory.PickupMessage "$p_got_chaingun";
		Obituary "$OB_MPCHAINGUN";
		Tag "$TAG_CHAINGUN";
	}
	States
	{
	Ready:
		CHGG A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		CHGG A 1 A_D64Lower;
		Loop;
	Select:
		CHGG A 1 A_D64Raise;
		Loop;
	Fire:
		CHGG A 3 A_D64FireCGun("Doom64BulletPuff", "doom64/weapons/pistol");
		CHGG B 3 A_D64FireCGun("Doom64BulletPuff", "doom64/weapons/pistol");
		CHGG B 0 A_D64ReFire;
		Goto Ready;
	Flash:
		CHGG D 3 Bright;
		Stop;
		CHGG C 3 Bright;
		Stop;
	Spawn:
		MGUN A -1;
		Stop;
	}
}

// 2003, weapon 6 of the Kex engine (wp_missile): its flash at opacity 100
// (A_GunFlash), then one rocket (Doom64Rocket, MT_PROJ_ROCKET, the
// Cyberdemon's too) from 42 units up and 30 ahead, the recoil, and a push of 2
// units a tic backwards when on the floor. It fires again while the button is
// held (no NOAUTOFIRE).
class Doom64RocketLauncher : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 2500;
		Weapon.SlotNumber 5;
		Weapon.AmmoUse 1;
		Weapon.AmmoGive 2;
		Weapon.AmmoType "RocketAmmo";
		Inventory.PickupMessage "$p_got_rocket_launcher";
		Obituary "$OB_MPROCKET";
		Tag "$TAG_ROCKETLAUNCHER";
	}
	States
	{
	Ready:
		ROCK A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		ROCK A 1 A_D64Lower;
		Loop;
	Select:
		ROCK A 1 A_D64Raise;
		Loop;
	Fire:
		ROCK B 8 A_D64GunFlash;
		ROCK B 10 A_D64FireMissile("Doom64Rocket");
		ROCK B 0 A_D64ReFire;
		Goto Ready;
	Flash:
		ROCK C 3 Bright;
		ROCK D 4 Bright;
		ROCK E 4 Bright;
		ROCK F 4 Bright;
		Stop;
	Spawn:
		LAUN A -1;
		Stop;
	}
}

// 2004, weapon 7 of the Kex engine (wp_plasma): one ball (Doom64PlasmaBall)
// every 4 tics while the button is held (A_ReFire fires again as soon as its
// frame starts), from 32 units up and 40 ahead, without recoil. Its flash layer
// is the coil (B, C, D, 2 tics each, looping), started at one of its three
// frames when the rifle comes up and after each shot (A_D64PlasmaAnimate), and
// removed when it fires. Its hum (Kex sound 80) loops from the moment it comes
// up until another weapon comes up.
class Doom64PlasmaRifle : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 100;
		Weapon.SlotNumber 6;
		Weapon.AmmoUse 1;
		Weapon.AmmoGive 40;
		Weapon.AmmoType "Cell";
		Weapon.UpSound "doom64/weapons/plasmahum";
		Inventory.PickupMessage "$p_got_plasma_gun";
		Obituary "$OB_MPPLASMARIFLE";
		Tag "$TAG_PLASMARIFLE";
	}

	override void PlayUpSound(Actor origin)
	{
		if (UpSound)
		{
			origin.A_StartSound(UpSound, HUMCHANNEL, CHANF_LOOPING);
		}
	}

	States
	{
	Ready:
		PLAS A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		PLAS A 1 A_D64Lower;
		Loop;
	Select:
		PLAS A 0 A_D64PlasmaAnimate;
	SelectLoop:
		PLAS A 1 A_D64Raise;
		Loop;
	Fire:
		PLAS E 2 Bright A_D64FirePlasma("Doom64PlasmaBall");
		PLAS A 2 A_D64PlasmaAnimate;
		PLAS A 1 A_D64ReFire;
		Goto Ready;
	Flash:
		PLAS B 2;
		PLAS C 2;
		PLAS D 2;
		Loop;
	Spawn:
		PLSM A -1;
		Stop;
	}
}

// MT_PROJ_PLASMA: the plasma rifle's ball, radius 13, height 8, speed 40,
// (1 to 8) x 5 damage; Kex sound 3 when fired, 12 when it explodes. Its
// explosion's first image fades to 3/4 of its opacity (14015ca30).
class Doom64PlasmaBall : Doom64Missile
{
	Default
	{
		Radius 13;
		Height 8;
		Speed 40;
		Damage 5;
		RenderStyle "Translucent";
		Alpha 1;
		SeeSound "doom64/weapons/plasmaf";
		DeathSound "doom64/weapons/plasmax";
	}
	States
	{
	Spawn:
		PLSS AB 3 Bright;
		Loop;
	Death:
		PLSS C 2 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		PLSS DEFGH 2 Bright;
		Stop;
	}
}

// 2006, weapon 8 of the Kex engine (wp_bfg): its sound (Kex 4, A_BFGsound),
// 20 tics later its flash (A_GunFlash, which leaves the BFG's opaque), 10 tics
// later 40 cells for one ball (Doom64BFGBall) from 32 units up and 30 ahead,
// without recoil; 20 more tics before it may fire again. Chosen alone, when out
// of ammo, only with more than 40 cells (P_CheckAmmo).
class Doom64BFG9000 : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 2800;
		Weapon.SlotNumber 7;
		Weapon.AmmoUse 40;
		Weapon.AmmoGive 40;
		Weapon.AmmoType "Cell";
		Weapon.MinSelectionAmmo1 41;
		Inventory.PickupMessage "$p_got_bfg";
		Obituary "$OB_MPBFG_BOOM";
		Tag "$TAG_BFG9000";
	}
	States
	{
	Ready:
		BFGG A 1 A_D64WeaponReady;
		Loop;
	Deselect:
		BFGG A 1 A_D64Lower;
		Loop;
	Select:
		BFGG A 1 A_D64Raise;
		Loop;
	Fire:
		BFGG A 20 A_StartSound("doom64/weapons/bfgf", CHAN_WEAPON, CHANF_OVERLAP);
		BFGG B 10 A_D64GunFlash(null, 255);
		BFGG B 10 A_D64FireBFG("Doom64BFGBall");
		BFGG B 20 A_D64ReFire;
		Goto Ready;
	Flash:
		BFGG C 8 Bright;
		BFGG D 5 Bright;
		BFGG E 3 Bright;
		Stop;
	Spawn:
		BFUG A -1;
		Stop;
	}
}

// MT_PROJ_BFG: the BFG's ball, radius 13, height 8, speed 40 (also with
// -fast), (1 to 8) x 100 damage; Kex sound 11 when it explodes. Its
// explosion: the green screen flash of the player who fired it and opacity
// 170 (A_D64BFGFlash), 3/4 of it (14015ca30), the 40 rays (A_D64BFGSpray,
// which also takes a quarter off), a quarter off again, then two images.
class Doom64BFGBall : Doom64Missile
{
	Default
	{
		Radius 13;
		Height 8;
		Speed 40;
		Damage 100;
		RenderStyle "Translucent";
		Alpha 1;
		DeathSound "doom64/weapons/bfgx";
		Obituary "$OB_MPBFG_BOOM";
	}
	States
	{
	Spawn:
		BFS1 AB 2 Bright;
		Loop;
	Death:
		BFS1 C 8 Bright A_D64BFGFlash;
		BFS1 D 6 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		BFS1 E 3 Bright A_D64BFGSpray("Doom64BFGExtra");
		BFS1 F 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		BFS1 GH 2 Bright;
		Stop;
	}
}

// MT_BFGSPREAD: what each ray of the BFG leaves at the middle of the thing it
// hit; its second image fades to 3/4 of its opacity (14015ca30).
class Doom64BFGExtra : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		+NOBLOCKMAP
		RenderStyle "Translucent";
		Alpha 1;
	}
	States
	{
	Spawn:
		BFE2 A 4 Bright;
		BFE2 B 3 Bright { Alpha = (int(round(Alpha * 255)) * 3 >> 2) / 255.; }
		BFE2 CDEF 2 Bright;
		Stop;
	}
}

// 84, weapon 9 of the Kex engine (wp_laser): the lasers of A_D64FireLaser, as
// many as the demon artifacts of the player allow (Doom64Artifact1 to 3, bits
// 1, 2 and 4), one cell each; a shot every 8 tics while the button is held (5
// with one artifact, 4 with two or three: A_ReFire fires again as soon as its
// 3-tic frame starts); Kex sound 79; its flash at full opacity. Chosen alone,
// when out of ammo, after the BFG, with more cells than its last shot used.
class Doom64Unmaker : Doom64Weapon
{
	Default
	{
		Weapon.SelectionOrder 3000;
		Weapon.SlotNumber 8;
		Weapon.AmmoUse 1;
		Weapon.AmmoGive 40;
		Weapon.AmmoType "Cell";
		Weapon.MinSelectionAmmo1 2;
		Inventory.PickupMessage "$p_got_unmaker";
	}

	// The demon artifacts of the owner: bits 1, 2 and 4 (Kex player artifacts).
	int D64ArtifactBits()
	{
		if (Owner == null)
		{
			return 0;
		}
		return (Owner.CountInv("Doom64Artifact1") > 0 ? 1 : 0) | (Owner.CountInv("Doom64Artifact2") > 0 ? 2 : 0) | (Owner.CountInv("Doom64Artifact3") > 0 ? 4 : 0);
	}

	States
	{
	Ready:
		LASR A 2 A_D64WeaponReady;
		Loop;
	Deselect:
		LASR A 1 A_D64Lower;
		Loop;
	Select:
		LASR A 1 A_D64Raise;
		Loop;
	Fire:
		LASR A 8 { A_D64FireLaser(invoker.D64ArtifactBits(), "Doom64LaserMarker", "Doom64LaserPuff", "doom64/weapons/laser"); }
		LASR A 3 A_D64ReFire;
		Goto Ready;
	Flash:
		LASR B 3 Bright;
		Stop;
	Spawn:
		LSRG A -1;
		Stop;
	}
}

// MT_LASERMARKER (Kex type 24): at the middle of each piece of a laser, in the
// subsector of that piece; drawn as the piece itself (D64RENDERLASER: BOLT A
// stretched along it, a strip facing the camera). It goes with its piece.
class Doom64LaserMarker : Actor
{
	Default
	{
		Radius 20;
		Height 16;
		+NOBLOCKMAP
		+NOGRAVITY
		+NOINTERACTION
		+D64RENDERLASER
	}
	States
	{
	Spawn:
		BOLT A -1 Bright;
		Stop;
	}
}

// Kex type 28: the end of a laser, LASS A and B for 3 tics each at full
// brightness; it fades out by 24 a tic once the laser is gone.
class Doom64LaserPuff : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 8;
		+NOBLOCKMAP
		RenderStyle "Translucent";
		Alpha 1;
	}
	States
	{
	Spawn:
		LASS AB 3 Bright;
		Loop;
	}
}
