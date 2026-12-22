/*
** doom64keys.zs
**
** [UZDoom-64] The keys and the artifacts of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (pickup 14015de30, thing and state tables
** 1403e9540 / 1403e31a0, artifact switches 1401624f0, locks 14017a910),
** DOOM64-RE (p_inter.c, p_spec.c, doominfo.c), Doom64EX and DZDoom
** (docs/doom64/kex/kex-notes.md, "Clés, verrous et artefacts"):
** - keys: radius 20, height 16, not in deathmatch, they do not fall; image A,
**   then A at full brightness, 5 tics each; message of Doom64.kpf, sound 24;
**   a key already owned is still picked up, without the message;
** - locks (d64_specials.cpp): the card or the skull of the colour;
** - artifacts: radius 20, height 16, ABCDEDCB at full brightness, 4 tics each;
**   always picked up, even when owned, sound 24; the Kex engine gives the
**   second one the text of the third and the reverse ($p_got_artifact3 for
**   ART2); kept for the whole game, for the Unmaker (step 3.14) and the
**   artifact switches 90, 91 and 92.
**
** The keys derive from those of Doom and keep their name as Species, so the
** locks of UZDoom (LOCKDEFS, ACS) also accept them.
**
*/

// What the DOOM 64 keys share (Kex engine 14015de30, DOOM64-RE P_GiveCard): a
// key already owned is picked up silently (sound and flash, no message); a new
// one first sets the pickup flash counter to 4, before the 4 added to it by
// every pickup (Inventory.Touch).
mixin class Doom64KeyPickup
{
	bool D64AlreadyOwned;

	override bool TryPickup(in out Actor toucher)
	{
		D64AlreadyOwned = toucher.FindInventory(GetClass()) != null;
		bool res = Super.TryPickup(toucher);
		if (res && !D64AlreadyOwned && toucher.player != null)
		{
			toucher.player.bonuscount = 4;
		}
		return res;
	}

	override String PickupMessage()
	{
		return D64AlreadyOwned ? "" : Super.PickupMessage();
	}
}

// 5, MT_ITEM_BLUECARDKEY.
class Doom64BlueCard : BlueCard
{
	mixin Doom64KeyPickup;

	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Species "BlueCard";
		Inventory.PickupMessage "$p_got_keycard_blue";
	}
	States
	{
	Spawn:
		BKEY A 5;
		BKEY A 5 Bright;
		Loop;
	}
}

// 13, MT_ITEM_REDCARDKEY.
class Doom64RedCard : RedCard
{
	mixin Doom64KeyPickup;

	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Species "RedCard";
		Inventory.PickupMessage "$p_got_keycard_red";
	}
	States
	{
	Spawn:
		RKEY A 5;
		RKEY A 5 Bright;
		Loop;
	}
}

// 6, MT_ITEM_YELLOWCARDKEY.
class Doom64YellowCard : YellowCard
{
	mixin Doom64KeyPickup;

	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Species "YellowCard";
		Inventory.PickupMessage "$p_got_keycard_yellow";
	}
	States
	{
	Spawn:
		YKEY A 5;
		YKEY A 5 Bright;
		Loop;
	}
}

// 39, MT_ITEM_YELLOWSKULLKEY.
class Doom64YellowSkull : YellowSkull
{
	mixin Doom64KeyPickup;

	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Species "YellowSkull";
		Inventory.PickupMessage "$p_got_skull_yellow";
	}
	States
	{
	Spawn:
		YSKU A 5;
		YSKU A 5 Bright;
		Loop;
	}
}

// 38, MT_ITEM_REDSKULLKEY.
class Doom64RedSkull : RedSkull
{
	mixin Doom64KeyPickup;

	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Species "RedSkull";
		Inventory.PickupMessage "$p_got_skull_red";
	}
	States
	{
	Spawn:
		RSKU A 5;
		RSKU A 5 Bright;
		Loop;
	}
}

// 40, MT_ITEM_BLUESKULLKEY.
class Doom64BlueSkull : BlueSkull
{
	mixin Doom64KeyPickup;

	Default
	{
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		Species "BlueSkull";
		Inventory.PickupMessage "$p_got_skull_blue";
	}
	States
	{
	Spawn:
		BSKU A 5;
		BSKU A 5 Bright;
		Loop;
	}
}

// The three demon artifacts. One of each is kept for the whole game (not
// dropped, not lost when the level changes). The Kex engine picks them up even
// when owned and plays sound 24, like Doom64EX; DOOM64-RE refused them and
// played the power-up sound.
class Doom64Artifact : Inventory abstract
{
	Default
	{
		Radius 20;
		Height 16;
		+NOGRAVITY
		+D64PHYSICS
		+D64LATECALL
		+INVENTORY.ALWAYSPICKUP
		+INVENTORY.UNDROPPABLE
		+INVENTORY.UNTOSSABLE
		Inventory.MaxAmount 1;
	}

	// The Kex engine has a red line for the messages of the artifacts.
	override int D64MessageFlags()
	{
		return PRINT_D64ARTIFACT;
	}
}

// 1042, MT_ITEM_ARTIFACT1: for switch 90.
class Doom64Artifact1 : Doom64Artifact
{
	Default
	{
		Inventory.PickupMessage "$p_got_artifact1";
	}
	States
	{
	Spawn:
		ART1 ABCDEDCB 4 Bright;
		Loop;
	}
}

// 1043, MT_ITEM_ARTIFACT2: for switch 91. Text of the third artifact, as in the
// Kex engine.
class Doom64Artifact2 : Doom64Artifact
{
	Default
	{
		Inventory.PickupMessage "$p_got_artifact3";
	}
	States
	{
	Spawn:
		ART2 ABCDEDCB 4 Bright;
		Loop;
	}
}

// 1044, MT_ITEM_ARTIFACT3: for switch 92. Text of the second artifact, as in the
// Kex engine.
class Doom64Artifact3 : Doom64Artifact
{
	Default
	{
		Inventory.PickupMessage "$p_got_artifact2";
	}
	States
	{
	Spawn:
		ART3 ABCDEDCB 4 Bright;
		Loop;
	}
}
