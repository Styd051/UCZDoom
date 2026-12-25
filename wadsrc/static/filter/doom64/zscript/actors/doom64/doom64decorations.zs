/*
** doom64decorations.zs
**
** [UCZDoom] DOOM 64 decorations and remains.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (thing table 1403e9540 and state table
** 1403e31a0, identical to DOOM64-RE doominfo.c), Doom64EX (info.cc, same
** values) and DZDoom (same sizes and alpha): size, solidity, ceiling things,
** alpha and frames of each thing. The editor number and the DOOM64-RE name
** are given above each class. The sprites are read from the user's
** DOOM64.WAD.
**
** All of them come from Doom64Decoration: no gravity, the DOOM 64 physics and
** state timing. Frames marked Bright are drawn without the sector "things"
** colour, as in the Kex engine.
**
** The explosive barrel (1001) and its explosion (thing 90 of the table) were
** checked the same way, with the barrel's action in the Kex engine (14015c900),
** DOOM64-RE (A_BarrelExplode) and Doom64EX (same as Kex); the action and the
** radius attack are in src/playsim/doom64/d64_enemy.cpp.
**
*/

// 24, MT_GIB_CRUSHED
class Doom64CrushedGibs : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A027 A -1;
		Stop;
	}
}

// 34, MT_PROP_CANDLE
class Doom64Candle : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		CAND AB 2;
		Loop;
	}
}

// 1003, MT_PROP_TORCHBLUE
class Doom64BlueTorch : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A031 ABCDE 4;
		Loop;
	}
}

// 1005, MT_GIB_MEATSTICK
class Doom64MeatOnStick : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A006 A -1;
		Stop;
	}
}

// 1006, MT_GIB_MEATHANG
class Doom64HangingMeat : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 95;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A021 A -1;
		Stop;
	}
}

// 1007, MT_GIB_TORSOHANG
class Doom64HangingTorso : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 83;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A003 A -1;
		Stop;
	}
}

// 1008, MT_GIB_RIBFLOOR
class Doom64FloorRibs : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A020 A -1;
		Stop;
	}
}

// 1009, MT_GIB_TWITCHFLOOR
class Doom64TwitchingBody : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A014 AB 6;
		Loop;
	}
}

// 1010, MT_GIB_BLOODPOOL
class Doom64PoolOfBlood : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A016 A -1;
		Stop;
	}
}

// 1011, MT_GIB_BONEFLOOR
class Doom64FloorBones : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A027 A -1;
		Stop;
	}
}

// 1012, MT_GIB_MEATRIBFLOOR
class Doom64MeatAndRibs : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A008 A -1;
		Stop;
	}
}

// 1013, MT_GIB_MEATRIBCAGE
class Doom64RibCage : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A007 A -1;
		Stop;
	}
}

// 1014, MT_GIB_CHAINHOOK
class Doom64ChainHook : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 95;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A015 A -1;
		Stop;
	}
}

// 1015, MT_PROP_TECHLAMP1
class Doom64TechLamp : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 54;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		LMP1 A -1;
		Stop;
	}
}

// 1016, MT_PROP_TECHLAMP2
class Doom64TechLamp2 : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 12;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		LMP2 A -1;
		Stop;
	}
}

// 1017, MT_GIB_HANGCAGE
class Doom64HangingCage : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 91;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A001 A -1;
		Stop;
	}
}

// 1018, MT_GIB_CHAINPINSER
class Doom64ChainPincers : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 101;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A012 A -1;
		Stop;
	}
}

// 1019, MT_GIB_CHAINARM
class Doom64ChainArm : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 58;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A010 A -1;
		Stop;
	}
}

// 1020, MT_GIB_HANGMACE1
class Doom64HangingMace : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 80;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A018 A -1;
		Stop;
	}
}

// 1022, MT_GIB_HEADSTICK1
class Doom64HeadOnStick : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A017 A -1;
		Stop;
	}
}

// 1023, MT_GIB_HEADSTICK2
class Doom64HeadOnStick2 : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A026 A -1;
		Stop;
	}
}

// 1024, MT_GIB_DOUBLEMEATSTICK
class Doom64DoubleMeatOnStick : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A022 A -1;
		Stop;
	}
}

// 1025, MT_PROP_TORCHRED
class Doom64RedTorch : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A032 ABCDE 4;
		Loop;
	}
}

// 1028, MT_PROP_STATUE1
class Doom64Statue : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A028 A -1;
		Stop;
	}
}

// 1029, MT_PROP_STATUE2
class Doom64Statue2 : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A029 A -1;
		Stop;
	}
}

// 1031, MT_PROP_TECHPOLELONG
class Doom64LongTechPole : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 80;
		+SOLID
	}
	States
	{
	Spawn:
		A035 A -1;
		Stop;
	}
}

// 1032, MT_PROP_TECHPOLESHORT
class Doom64ShortTechPole : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 62;
		+SOLID
	}
	States
	{
	Spawn:
		A036 A -1;
		Stop;
	}
}

// 1033, MT_PROP_FIREBLUE
class Doom64BlueFire : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		RenderStyle "Translucent";
		Alpha 0.752941;
	}
	States
	{
	Spawn:
		BFLM ABCDE 4 Bright;
		Loop;
	}
}

// 1034, MT_PROP_FIRERED
class Doom64RedFire : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		RenderStyle "Translucent";
		Alpha 0.752941;
	}
	States
	{
	Spawn:
		RFLM ABCDE 4 Bright;
		Loop;
	}
}

// 1035, MT_PROP_FIREYELLOW
class Doom64YellowFire : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		RenderStyle "Translucent";
		Alpha 0.752941;
	}
	States
	{
	Spawn:
		YFLM ABCDE 4 Bright;
		Loop;
	}
}

// 1036, MT_PROP_TREESTUMPSMALL
class Doom64SmallTreeStump : Doom64Decoration
{
	Default
	{
		Radius 16;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		TRE3 A -1;
		Stop;
	}
}

// 1037, MT_PROP_TREESTUMPLARGE
class Doom64LargeTreeStump : Doom64Decoration
{
	Default
	{
		Radius 16;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		TRE2 A -1;
		Stop;
	}
}

// 1038, MT_PROP_TREE
class Doom64Tree : Doom64Decoration
{
	Default
	{
		Radius 16;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		TRE1 A -1;
		Stop;
	}
}

// 1039, MT_PROP_TORCHYELLOW
class Doom64YellowTorch : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
	}
	States
	{
	Spawn:
		A030 ABCDE 4;
		Loop;
	}
}

// 1045, MT_PROP_BLOODYPOLE
class Doom64BloodyPole : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A013 A -1;
		Stop;
	}
}

// 1046, MT_GIB_HANGMACE2
class Doom64HangingMace2 : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 56;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A019 A -1;
		Stop;
	}
}

// 1047, MT_GIB_HANGWHITEMEAT
class Doom64HangingWhiteMeat : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 64;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A004 A -1;
		Stop;
	}
}

// 1048, MT_GIB_HANGHEAD
class Doom64HangingHead : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 60;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A005 A -1;
		Stop;
	}
}

// 1049, MT_GIB_HANGRIB
class Doom64HangingRibs : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 98;
		+SPAWNCEILING
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		A023 A -1;
		Stop;
	}
}

// 1050, MT_PROP_POLEBASELONG
class Doom64LongPoleBase : Doom64Decoration
{
	Default
	{
		Radius 12;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A033 A -1;
		Stop;
	}
}

// 1051, MT_PROP_POLEBASESHORT
class Doom64ShortPoleBase : Doom64Decoration
{
	Default
	{
		Radius 8;
		Height 16;
		+SOLID
	}
	States
	{
	Spawn:
		A034 A -1;
		Stop;
	}
}

// 2051, MT_PROP_FIRE
class Doom64BigFire : Doom64Decoration
{
	Default
	{
		Radius 16;
		Height 64;
		RenderStyle "Translucent";
		Alpha 0.54902;
	}
	States
	{
	Spawn:
		FIRE ABCDE 3;
		Loop;
	}
}

// 1001, MT_PROP_BARREL
class Doom64ExplosiveBarrel : Doom64Decoration
{
	Default
	{
		Health 20;
		Radius 16;
		Height 50;
		+SOLID
		+SHOOTABLE
		+NOBLOOD
		+DONTGIB		// a crusher only gibs the dead things on their last frame
		DeathSound "world/barrelx";
		Obituary "$OB_BARREL";
	}
	States
	{
	Spawn:
		BAR1 A -1;
		Stop;
	Death:
		BAR1 B 5;
		BAR1 C 5;
		BAR1 D 5;
		BAR1 E 5 Bright A_D64BarrelExplode("Doom64BarrelExplosion");
		// Removed at the end of this frame, as in the Kex engine. UZDoom's option
		// sv_barrelrespawn brings it back 30 seconds later instead.
		TNT1 A 900 A_BarrelDestroy;
		TNT1 A 5 A_Respawn;
		Wait;
	}

	// In the Kex engine, the thing that kills the barrel does not become its
	// target (UZDoom makes it so): the explosion hurts on behalf of the first
	// thing that hurt the barrel without killing it, or of none.
	override void Die(Actor source, Actor inflictor, int dmgflags, Name MeansOfDeath)
	{
		let hurtfirst = target;
		Super.Die(source, inflictor, dmgflags, MeansOfDeath);
		target = hurtfirst;
	}
}

// Thing 90 of the table, MT_EXPLOSION1: spawned by the barrel.
class Doom64BarrelExplosion : Doom64Decoration
{
	Default
	{
		Radius 20;
		Height 16;
		RenderStyle "Translucent";
		Alpha 0.313725;
		+NOBLOCKMAP
	}
	States
	{
	Spawn:
		MISL B 6 Bright;
		MISL C 5 Bright;
		MISL DEF 2 Bright;
		Stop;
	}
}
