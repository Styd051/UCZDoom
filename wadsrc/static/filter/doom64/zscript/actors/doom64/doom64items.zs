/*
** doom64items.zs
**
** [UCZDoom] DOOM 64 health, armor, ammo and power-ups.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (thing table 1403e9540 and its states, identical
** to DOOM64-RE doominfo.c; pickup 14015de30), DOOM64-RE (p_inter.c),
** Doom64EX (p_inter.cc) and DZDoom (DECORATE classes based on the Doom ones).
** The amounts and rules are Doom's, so these classes are based on the Doom
** ones and change only what DOOM 64 does differently:
** - the health and armor bonuses give 2 instead of 1;
** - their frames (the Kex thing table);
** - their messages, from Doom64.kpf ($p_got_...); the medikit says that it was
**   needed when the health was under 25 before it was picked up (the Kex engine
**   corrects DOOM64-RE and Doom64EX, which look at the health after);
** - 4 or 8 shells are announced as given: 8 when the skill doubles the ammo;
** - their sounds (filter/doom64/sndinfo.txt): Kex sound 24 for the items, 78
**   for the supercharge and the megasphere;
** - like every DOOM 64 thing, they do not fall (no gravity flag in the thing
**   table) and use the DOOM 64 physics and state timing.
** The ammo pickups give the Doom ammo types, used by the weapons until the
** DOOM 64 weapons of steps 3.13 and 3.14.
**
** Power-ups (Kex player think 14017f4c0, light factor 140160b30), their
** durations in tics at 30 Hz:
** - invulnerability 900; berserk: health up to 100, the fist, and the strength
**   (punches x 10); invisibility 1800: the player is drawn at alpha 127 and
**   blinks opaque every 8 tics during the last 61, the monsters aim badly;
**   radiation suit 1800; computer map, refused when the map is known;
**   light amplification visor 3600 (see D64SetInfraredFactor);
** - no colormap and no Doom screen tint: the Kex engine adds its own colours to
**   the view (step 3.7c).
**
*/

//===========================================================================
//
// Health
//
//===========================================================================

// 2011, MT_ITEM_STIMPACK
class Doom64Stimpack : Stimpack
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_stimpack";
	}
	States
	{
	Spawn:
		STIM A -1;
		Stop;
	}
}

// 2012, MT_ITEM_MEDKIT
class Doom64Medikit : Medikit
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_medikit";
		Health.LowMessage 25, "$p_got_medineed";
	}
	States
	{
	Spawn:
		MEDI A -1;
		Stop;
	}
}

// 2014, MT_ITEM_BONUSHEALTH: 2 health up to 200 (1 in Doom).
class Doom64HealthBonus : HealthBonus
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.Amount 2;
		Inventory.PickupMessage "$p_got_health_bonus";
	}
	States
	{
	Spawn:
		BON1 ABCD 3;
		Loop;
	}
}

// 2013, MT_ITEM_SOULSPHERE
class Doom64Soulsphere : Soulsphere
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_supercharge";
	}
	States
	{
	Spawn:
		SOUL ABCDCB 6 Bright;
		Loop;
	}
}

//===========================================================================
//
// Armor
//
//===========================================================================

// 2018, MT_ITEM_ARMOR1
class Doom64GreenArmor : GreenArmor
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_armor";
	}
	States
	{
	Spawn:
		ARM1 AB 6 Bright;
		Loop;
	}
}

// 2019, MT_ITEM_ARMOR2
class Doom64BlueArmor : BlueArmor
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_megaarmor";
	}
	States
	{
	Spawn:
		ARM2 AB 6 Bright;
		Loop;
	}
}

// 2015, MT_ITEM_BONUSARMOR: 2 armor up to 200 (1 in Doom), green armor when there was none.
class Doom64ArmorBonus : ArmorBonus
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Armor.SaveAmount 2;
		Inventory.PickupMessage "$p_got_armor_bonus";
	}
	States
	{
	Spawn:
		BON2 ABCDCB 3;
		Loop;
	}
}

// 83, MT_ITEM_MEGASPHERE: health 200, and armor 200 (blue) if the player has less.
class Doom64Megasphere : Megasphere
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_megasphere";
	}
	States
	{
	Spawn:
		MEGA ABCDCB 4 Bright;
		Loop;
	}
}

//===========================================================================
//
// Ammo
//
//===========================================================================

// 2007, MT_AMMO_CLIP: 10 bullets, 5 when dropped by a zombieman.
class Doom64Clip : Clip
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_clip";
	}
	States
	{
	Spawn:
		CLIP A -1;
		Stop;
	}
}

// 2048, MT_AMMO_CLIPBOX
class Doom64ClipBox : ClipBox
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_bullet_box";
	}
	States
	{
	Spawn:
		AMMO A -1;
		Stop;
	}
}

// 2008, MT_AMMO_SHELL
class Doom64Shell : Shell
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_shells_4";
	}
	States
	{
	Spawn:
		SHEL A -1;
		Stop;
	}

	// The Kex engine announces 8 shells in the skills that double the ammo.
	override String PickupMessage()
	{
		return G_SkillPropertyFloat(SKILLP_AmmoFactor) >= 2 ? "$p_got_shells_8" : Super.PickupMessage();
	}
}

// 2049, MT_AMMO_SHELLBOX
class Doom64ShellBox : ShellBox
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_shell_box";
	}
	States
	{
	Spawn:
		SBOX A -1;
		Stop;
	}
}

// 2010, MT_AMMO_ROCKET
class Doom64RocketAmmo : RocketAmmo
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_rocket";
	}
	States
	{
	Spawn:
		RCKT A -1;
		Stop;
	}
}

// 2046, MT_AMMO_ROCKETBOX
class Doom64RocketBox : RocketBox
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_rocket_box";
	}
	States
	{
	Spawn:
		BROK A -1;
		Stop;
	}
}

// 2047, MT_AMMO_CELL
class Doom64Cell : Cell
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_energy_cell";
	}
	States
	{
	Spawn:
		CELL A -1;
		Stop;
	}
}

// 17, MT_AMMO_CELLPACK
class Doom64CellPack : CellPack
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_cell_pack";
	}
	States
	{
	Spawn:
		CELP A -1;
		Stop;
	}
}

// 8, MT_AMMO_BACKPACK: doubles the maximum ammo once, and gives one clip of each ammo.
class Doom64Backpack : Backpack
{
	Default
	{
		Height 16;
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_backpack";
	}
	States
	{
	Spawn:
		BPAK A -1;
		Stop;
	}
}

//===========================================================================
//
// Power-ups
//
//===========================================================================

// 2022, MT_ITEM_INVULSPHERE: 900 tics.
class Doom64InvulnerabilitySphere : InvulnerabilitySphere
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Powerup.Duration 900;
		Powerup.Color "None";
		Inventory.PickupMessage "$p_got_invulnerability";
	}
	States
	{
	Spawn:
		PINV ABCDCB 6 Bright;
		Loop;
	}
}

// 2023, MT_ITEM_BERSERK: health up to 100, the fist, and the strength.
class Doom64Berserk : Berserk
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_berserk";
	}
	States
	{
	Spawn:
		PSTR A -1 Bright;
		Stop;
	Pickup:
		TNT1 A 0 A_GiveInventory("Doom64PowerStrength");
		TNT1 A 0 HealThing(100, 0);
		TNT1 A 0 A_SelectWeapon("Doom64Fist");	// Kex 14015de30: the fist unless already in hand
		Stop;
	}
}

// The strength of the berserk. Instead of Doom's red tint, its counter starts
// at 90 and goes down by 1 per tic to 1: the red flash of the Kex engine
// (PlayerPawn.D64FlashColor, doom64shared.zs) is this counter, at most 32.
class Doom64PowerStrength : PowerStrength
{
	int Fade;

	override int D64RedFlash()
	{
		return Fade > 1 ? Fade : 0;
	}

	override void InitEffect()
	{
		Super.InitEffect();
		Fade = 90;
	}

	override bool HandlePickup(Inventory item)
	{
		if (item.GetClass() == GetClass())
		{
			Fade = 90;
		}
		return Super.HandlePickup(item);
	}

	override void Tick()
	{
		Super.Tick();
		if (Fade > 1)
		{
			Fade--;
		}
	}

	override color GetBlend()
	{
		return 0;
	}
}

// 2024, MT_ITEM_INVISSPHERE: 1800 tics; the sphere itself is drawn at alpha 176.
class Doom64BlurSphere : BlurSphere
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		-VISIBILITYPULSE
		-ZDOOMTRANS
		RenderStyle "Translucent";
		Alpha 0.690196;
		Powerup.Type "Doom64PowerInvisibility";
		Powerup.Duration 1800;
		Inventory.PickupMessage "$p_got_invisibility";
	}
	States
	{
	Spawn:
		PINS A 2 Bright;
		PINS B 3 Bright;
		PINS C 2 Bright;
		PINS D 1 Bright;
		PINS B 2 Bright;
		PINS C 1 Bright;
		Loop;
	}
}

// The player is drawn at alpha 127, and opaque one time in two 8-tic periods
// during the last 61 tics (Kex player think 14017f4c0; DOOM64-RE toggles the
// shadow flag instead).
class Doom64PowerInvisibility : PowerInvisibility
{
	Default
	{
		Powerup.Duration 1800;
		Powerup.Mode "Translucent";
	}

	override void DoEffect()
	{
		Super.DoEffect();
		if (Owner != null)
		{
			bool opaque = EffectTics < 62 && !(EffectTics & 8);
			Owner.A_SetRenderStyle(opaque ? 1. : 127. / 255., STYLE_Translucent);
		}
	}
}

// 2025, MT_ITEM_RADSPHERE: 1800 tics.
class Doom64RadSuit : RadSuit
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Height 16;
		Powerup.Duration 1800;
		Powerup.Color "None";
		Inventory.PickupMessage "$p_got_radiation_shield";
	}
	States
	{
	Spawn:
		SUIT AB 4 Bright;
		Loop;
	}
}

// 2026, MT_ITEM_AUTOMAP: refused when the map is already known.
class Doom64Allmap : Allmap
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Inventory.PickupMessage "$p_got_computer_map";
	}
	States
	{
	Spawn:
		PMAP ABCD 5 Bright;
		Loop;
	}

	override bool TryPickup(in out Actor toucher)
	{
		if (Level.allmap)
		{
			return false;
		}
		return Super.TryPickup(toucher);
	}
}

// 2045, MT_ITEM_PVIS: light amplification visor, 3600 tics.
class Doom64Infrared : Infrared
{
	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Powerup.Type "Doom64PowerLightAmp";
		Powerup.Duration 3600;
		Inventory.PickupMessage "$p_got_light_amp";
	}
	States
	{
	Spawn:
		PVIS A 3 Bright;
		PVIS B 3;
		Loop;
	}
}

// The visor brightens the map's colours for the console player: light factor
// 300 while it lasts, then lowered by 4 per tic (Doom64LightAmpFade). The
// player remembers it, for the next map (Doom64Player.Travelled).
class Doom64PowerLightAmp : Powerup
{
	Default
	{
		Powerup.Duration 3600;
	}

	override void DoEffect()
	{
		Super.DoEffect();
		if (Owner != null && Owner.player != null)
		{
			Doom64LightAmpFade.SetFactor(Owner, 300);
		}
	}

	override void EndEffect()
	{
		Super.EndEffect();
		if (Owner != null && Owner.player != null)
		{
			Doom64LightAmpFade.Start(Owner, 300);
		}
	}
}

class Doom64LightAmpFade : Thinker
{
	Actor Player;
	int Factor;

	static void Start(Actor who, int factor)
	{
		let fade = new("Doom64LightAmpFade");
		fade.Player = who;
		fade.Factor = factor;
	}

	static void SetFactor(Actor who, int factor)
	{
		let pawn = Doom64Player(who);
		if (pawn != null)
		{
			pawn.D64VisorFactor = factor;
		}
		if (who.player != null && who.PlayerNumber() == consoleplayer)
		{
			who.D64SetInfraredFactor(factor);
		}
	}

	override void Tick()
	{
		// Gone with its player, or replaced by a new visor.
		if (Player == null || Player.FindInventory("Doom64PowerLightAmp", true) != null)
		{
			Destroy();
			return;
		}
		Factor = max(0, Factor - 4);
		SetFactor(Player, Factor);
		if (Factor == 0)
		{
			Destroy();
		}
	}
}
