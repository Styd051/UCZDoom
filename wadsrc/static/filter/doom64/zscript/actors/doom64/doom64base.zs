/*
** doom64base.zs
**
** [UCZDoom] Base classes of the DOOM 64 things.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (game tic 14017f4c0, P_SetMobjState 140162af0,
** thing table 1403e9540), DOOM64-RE (p_base.c, p_mobj.c, doominfo.c),
** Doom64EX and DZDoom:
** - D64PHYSICS: the Kex gravity (-2, then -0.75 per tic), thing collision,
**   pickup reach and floor friction (src/playsim/p_mobj.cpp, p_map.cpp), and
**   the damage thrust (D64ApplyKickback, doom64shared.zs);
** - D64LATECALL: the Kex state timing (src/playsim/doom64/d64_mobj.cpp): one
**   state change per tic, the action played once all the things have moved,
**   a state of 0 tics lasting 1 tic, 0 or 1 tic less on the first death
**   state;
** - in the DOOM 64 thing table, the monsters fall (except the Cacodemon, the
**   Lost Soul and the Pain Elemental), the missiles and the other things do
**   not (except the floor fire of the Mother Demon).
**
** Like all the DOOM 64 classes, they are only compiled in DOOM 64 mode
** (filter/doom64/zscript.zs). Mods for DOOM 64 can inherit from them in ZScript
** or DECORATE; in any game, an actor can also set the two flags itself and use
** the DOOM 64 actions (zscript/actors/doom64/doom64shared.zs).
**
*/

// Kex engine (P_DamageMobj 14015ec10, P_KillMobj 14015ea20): a monster hurt by
// another follows it for 90 tics before it may change target; its blood is that
// of DOOM 64; what it drops (DropItem) falls at its death, on the floor below
// it, and does not fall afterwards (UZDoom drops them when the corpse stops
// blocking, A_NoBlocking). Like every thing but the player, it falls 0.75 unit
// a tic faster each tic, after a start at 2 (P_ZMovement 140153bb0,
// AActor::FallAndSink).
class Doom64Monster : Actor
{
	Default
	{
		Monster;
		+D64PHYSICS
		+D64LATECALL
		Gravity 0.75;
		DefThreshold 90;
		BloodType "Doom64Blood";
	}

	States
	{
	// A corpse crushed by a floor or ceiling (Kex engine PIT_ChangeSector 1401555f0, step 4.7):
	// state 498, the gibs A027 A for ever, and sound 23; UZDoom's Grind makes it flat and
	// not solid. As in the Kex engine, only once its death has ended (tics -1): its last frames,
	// with A_D64OnDeathTrigger, are always played.
	Crush:
		A027 A -1 A_StartSound("misc/gibbed", CHAN_BODY);
		Stop;
	}

	// Each class is its own species, as each thing type of the Kex engine: a missile does not hurt
	// a thing of its shooter's type (position test 140153430, like DOOM64-RE and Doom64EX), but a
	// Nightmare Imp hurts an Imp and a Baron a Hell Knight. Without this, UZDoom would give every
	// DOOM 64 monster the species Doom64Monster (AActor::GetSpecies). A Species set in the class stays.
	override void BeginPlay()
	{
		Super.BeginPlay();
		if (Species == 'None')
		{
			Species = GetClassName();
		}
	}

	override void Die(Actor source, Actor inflictor, int dmgflags, Name MeansOfDeath)
	{
		Super.Die(source, inflictor, dmgflags, MeansOfDeath);
		for (let di = GetDropItems(); di != null; di = di.Next)
		{
			if (di.Name == 'None')
			{
				continue;
			}
			class<Actor> cls = di.Name;
			let mo = A_DropItem(cls, di.Amount, di.Probability);
			if (mo != null)
			{
				mo.SetZ(mo.floorz);
				mo.bNoGravity = mo.Default.bNoGravity;
			}
		}
	}
}

// The DOOM 64 missiles hit at the end of the tic (D64LATECALL: damage, then
// explosion, d64_mobj.cpp) and leave no blood on the walls behind what they hit.
// The few that fall (-NOGRAVITY) fall like the monsters.
class Doom64Missile : Actor
{
	Default
	{
		Projectile;
		+D64PHYSICS
		+D64LATECALL
		+BLOODLESSIMPACT
		Gravity 0.75;
	}
}

class Doom64Decoration : Actor
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Gravity 0.75;
	}
}
