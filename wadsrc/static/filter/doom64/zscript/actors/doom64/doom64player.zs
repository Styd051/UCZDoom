/*
** doom64player.zs
**
** [UCZDoom] DOOM 64 player.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Checked in the Kex engine (14017ff70, 1401801e0, 1401803f0, 140180510,
** 1401806e0, 140160f30, 140188d70), DOOM64-RE (p_user.c), Doom64EX
** (p_user.cc) and DZDoom:
** - radius 19, height 64, eyes 56 units above the floor;
** - D64PHYSICS: the Kex gravity, thing collision, pickup reach, floor
**   friction (0xD200 per tic) and view coming back by a quarter of the gap
**   after a step up;
** - thrust: the movement of the player command (gameinfo normforwardmove and
**   normsidemove of mapinfo/doom64.txt: 0xE000 walking, 0x16000 running, as
**   Kex) doubled, and only on the floor: no control in the air;
** - lines are used up to 64 units away (Kex 140160f30; DOOM64-RE says 70);
** - view: bobbing from the speed of the player itself, view height coming
**   back by half a unit more every tic, death view down to 8 units with
**   taunts, recoil of the view when firing (set by the weapons through
**   PlayerPawn.D64SetRecoilPitch);
** - starts with the fist and the pistol and 50 bullets (DOOM64-RE
**   G_PlayerReborn); the weapons of steps 3.13 and 3.14 (doom64weapons.zs);
** - attack frames of the Kex thing table: E 12 tics then F (bright) 6 when
**   the weapon starts firing, F 6 alone with a flash; back to the first
**   frame after them (Doom: F goes back to E).
**
*/

class Doom64Player : DoomPlayer
{
	// Recoil of the view, in 1/2^32 of a turn as in the Kex engine: the weapons set it, it fades
	// every tic and lifts the view.
	int D64RecoilPitch;
	// Time of the last taunt while dead (counted from the death).
	int D64MockTime;
	// Green screen flash of the BFG (Kex bfgcount): 100, then 6 less every tic.
	int D64BFGCount;
	// Light of the visor that is left: 300, then 4 less every tic (Doom64LightAmpFade).
	int D64VisorFactor;

	Default
	{
		Radius 19;
		Height 64;
		Player.ViewHeight 56;
		Player.UseRange 64;
		ReactionTime 0;
		DefThreshold 90;
		Player.ForwardMove 2, 2;
		Player.SideMove 2, 2;
		BloodType "Doom64Blood";
		+D64PHYSICS
		Player.StartItem "Doom64Pistol";
		Player.StartItem "Doom64Fist";
		Player.StartItem "Clip", 50;
		Player.WeaponSlot 1, "Doom64Fist", "Doom64Chainsaw";
		Player.WeaponSlot 2, "Doom64Pistol";
		Player.WeaponSlot 3, "Doom64Shotgun", "Doom64SuperShotgun";
		Player.WeaponSlot 4, "Doom64Chaingun";
		Player.WeaponSlot 5, "Doom64RocketLauncher";
		Player.WeaponSlot 6, "Doom64PlasmaRifle";
		Player.WeaponSlot 7, "Doom64BFG9000";
		Player.WeaponSlot 8, "Doom64Unmaker";
	}

	States
	{
	Missile:
		PLAY E 12;
	Melee:
		PLAY F 6 Bright;
		Goto Spawn;
	// DOOM 64 has one image less than DOOM for the death (states 10 to 24 of the Kex engine): M is
	// the corpse, and the gibs start at N.
	Death:
		PLAY H 0 A_PlayerSkinCheck("AltSkinDeath");
	Death1:
		PLAY H 10;
		PLAY I 10 A_PlayerScream;
		PLAY J 10 A_NoBlocking;
		PLAY KL 10;
		PLAY M -1;
		Stop;
	XDeath:
		PLAY N 0 A_PlayerSkinCheck("AltSkinXDeath");
	XDeath1:
		PLAY N 5;
		PLAY O 5 A_XScream;
		PLAY P 5 A_NoBlocking;
		PLAY QRSTU 5;
		PLAY V -1;
		Stop;
	Crush:
		// Crushed corpse (step 4.7): the gibs of the Kex engine (state 498, image A027 A) and its
		// sound 23, as for the monsters.
		A027 A -1 A_StartSound("misc/gibbed", CHAN_BODY);
		Stop;
	}

	//===========================================================================
	//
	// No thrust at all in the air (UZDoom gives a little, MAPINFO aircontrol):
	// the Kex engine (1401806e0), DOOM64-RE and Doom64EX push the player only
	// when on the floor.
	//
	//===========================================================================

	override void ApplyAirControl(out double movefactor, out double bobfactor)
	{
		movefactor = 0;
		bobfactor = 0;
	}

	//===========================================================================
	//
	// Push of the keys, in the whole numbers of the Kex engine (1401806e0,
	// d64_move.cpp): forwards, then to the side, only when the player was on the
	// floor after their last step.
	//
	//===========================================================================

	override void MovePlayer()
	{
		if (!D64KexMoves())
		{
			Super.MovePlayer();
			return;
		}

		UserCmd cmd = player.cmd;
		if (player.turnticks)
		{
			player.turnticks--;
			A_SetAngle(Angle + (180. / TURN180_TICKS), SPF_INTERPOLATE);
		}
		else
		{
			Angle += cmd.yaw * (360. / 65536.);
		}
		if (!(cmd.forwardmove | cmd.sidemove)) return;

		double fm = cmd.forwardmove, sm = cmd.sidemove;
		[fm, sm] = TweakSpeeds(fm, sm);
		double factor = Speed * (CanCrouch() ? player.crouchfactor : 1.);
		if (player.onground) D64Thrust(int(fm * factor * 8), int(sm * factor * 8));

		if (!(player.cheats & CF_PREDICTING)) PlayRunning();
		if (player.cheats & CF_REVERTPLEASE)
		{
			player.cheats &= ~CF_REVERTPLEASE;
			player.camera = player.mo;
		}
	}

	//===========================================================================
	//
	// Choice of a weapon (Kex 1401806e0, as DOOM64-RE): any that the player
	// has, even without ammunition. The next and the previous ones go from the
	// chainsaw to the unmaker, and stop there; before the chainsaw comes the
	// fist. Those of a mod have the place of their slot.
	//
	//===========================================================================

	override Weapon PickWeapon(int slot, bool checkammo)
	{
		return Super.PickWeapon(slot, false);
	}

	override Weapon PickNextWeapon()
	{
		return PickNeighbor(1);
	}

	override Weapon PickPrevWeapon()
	{
		return PickNeighbor(-1);
	}

	private Weapon PickNeighbor(int step)
	{
		Array<Weapon> owned;
		for (int i = 1; i <= NUM_WEAPON_SLOTS; i++)
		{
			int slot = i % NUM_WEAPON_SLOTS;
			for (int j = 0; j < player.weapons.SlotSize(slot); j++)
			{
				let weap = Weapon(FindInventory(player.weapons.GetWeapon(slot, j)));
				if (weap == null) continue;
				if (weap is "Doom64Chainsaw") owned.Insert(0, weap);
				else owned.Push(weap);
			}
		}

		let now = player.PendingWeapon != WP_NOCHANGE ? player.PendingWeapon : player.ReadyWeapon;
		int place = owned.Find(now);
		if (place == owned.Size()) return step > 0 ? Super.PickNextWeapon() : Super.PickPrevWeapon();

		place += step;
		if (place < 0) place = now is "Doom64Chainsaw" ? 1 : 0;
		let weap = owned[min(place, owned.Size() - 1)];

		// Back to the weapon in hand before it went down.
		if (weap == player.ReadyWeapon && player.PendingWeapon != WP_NOCHANGE) player.PendingWeapon = weap;
		return weap;
	}

	//===========================================================================
	//
	// Recoil (Kex 1401806e0 and 140180510, as DOOM64-RE): after the weapons
	// have acted, three quarters are kept every tic while alive; while dead, a
	// quarter goes every tic, down to 0 under 0x80000. The view is lifted by
	// it (Kex 140188d70: pitch + recoil; UZDoom pitches up with negative
	// values).
	//
	//===========================================================================

	override void D64SetRecoilPitch(int recoil)
	{
		D64RecoilPitch = recoil;
	}

	override void D64SetBFGCount(int count)
	{
		D64BFGCount = count;
	}

	override int D64GetBFGCount()
	{
		return D64BFGCount;
	}

	//===========================================================================
	//
	// Arrival in the next map. The Kex engine makes a new player there, without
	// recoil nor green flash (1401631e0, 14017ee20). But only a new game or a
	// death ends the light of the visor (140140990): what is left of it goes on
	// fading (1401806e0), brighter than the dark beginning of the map.
	// The rest is in D64_PlayerArrives (src/playsim/doom64/d64_things.cpp).
	//
	//===========================================================================

	override void Travelled()
	{
		Super.Travelled();

		D64RecoilPitch = 0;
		D64BFGCount = 0;
		A_SetViewPitch(0);
		if (D64VisorFactor > 0)
		{
			Doom64LightAmpFade.Start(self, D64VisorFactor);
		}
	}

	override void PlayerThink()
	{
		if (bJustAttacked && player != null && D64KexMoves())
		{
			// The chainsaw pulls the player (Kex 1401806e0: 0xC800 instead of the keys).
			player.cmd.yaw = 0;
			player.cmd.forwardmove = 0x1900;
			player.cmd.sidemove = 0;
			bJustAttacked = false;
		}
		Super.PlayerThink();

		if (player == null || player.mo != self) return;

		if (player.playerstate == PST_DEAD)
		{
			D64RecoilPitch = (D64RecoilPitch >= 0x80000) ? D64RecoilPitch - (D64RecoilPitch >> 2) : 0;
		}
		else
		{
			D64RecoilPitch = (D64RecoilPitch * 3) >> 2;
		}
		A_SetViewPitch(-D64RecoilPitch * (360. / 4294967296.), SPF_INTERPOLATE);

		// The green flash of the BFG, alive or dead (Kex 1401806e0, 140180510).
		if (D64BFGCount > 0)
		{
			D64BFGCount = max(D64BFGCount - 6, 0);
		}
	}

	//===========================================================================
	//
	// Bobbing (Kex 1401803f0, DOOM64-RE, Doom64EX): from the speed of the
	// player itself, a quarter of its square (UZDoom's movebob setting, 0.25 by
	// default), at most 16; in the whole numbers of the Kex engine (D64Cut).
	//
	//===========================================================================

	void D64SetBob()
	{
		double bob = D64KexMoves() ? D64Cut((D64Cut(Vel.X * Vel.X) + D64Cut(Vel.Y * Vel.Y)) * player.GetMoveBob())
			: (Vel.X * Vel.X + Vel.Y * Vel.Y) * player.GetMoveBob();
		player.bob = min(bob, MAXBOB);
	}

	// Eye height with the bobbing (one swing every 20 tics), under the ceiling of the sector.
	void D64SetBobbedViewZ()
	{
		int step = Level.maptime * 409;
		double swing = D64KexMoves() ? D64Cut(D64Cut(player.bob / 2) * D64Sine(step)) : player.bob / 2 * sin(step * (360. / 8192.));
		player.viewz = pos.Z + player.viewheight + swing;
		double top = CurSector.ceilingplane.ZAtPoint(pos.XY) - 4;
		if (player.viewz > top)
		{
			player.viewz = top;
		}
	}

	//===========================================================================
	//
	// View height (Kex 1401803f0): in the air, the eyes are at the view height
	// without bobbing; on the floor, the view height moves back to 56 by its
	// delta, which grows by half a unit every tic (Doom: a quarter), never
	// under 28.
	//
	//===========================================================================

	override void CalcHeight()
	{
		if (player.cheats & (CF_NOCLIP2 | CF_NOVELOCITY))
		{
			Super.CalcHeight();
			return;
		}

		D64SetBob();

		if (!player.onground)
		{
			player.viewz = pos.Z + player.viewheight;
			return;
		}

		if (player.playerstate == PST_LIVE)
		{
			double defaultviewheight = ViewHeight + player.crouchviewdelta;

			player.viewheight += player.deltaviewheight;
			if (player.viewheight > defaultviewheight)
			{
				player.viewheight = defaultviewheight;
				player.deltaviewheight = 0;
			}
			if (player.viewheight < defaultviewheight / 2)
			{
				player.viewheight = defaultviewheight / 2;
				if (player.deltaviewheight <= 0)
				{
					player.deltaviewheight = 1. / 65536;
				}
			}
			if (player.deltaviewheight)
			{
				player.deltaviewheight += 0.5;
				if (!player.deltaviewheight)
				{
					player.deltaviewheight = 1. / 65536;
				}
			}
		}

		D64SetBobbedViewZ();
	}

	//===========================================================================
	//
	// Death (Kex 140180510, as DOOM64-RE): the view sinks by 1 every tic down
	// to 8 units and turns 5 degrees per tic to the killer (0x38E38E3 of 2^32
	// for a turn, and the angles of the Kex engine); a taunt from
	// Doom64.kpf every 1800 tics; the player is reborn only once the view is
	// down, with the fire or use button.
	//
	//===========================================================================

	override void Die(Actor source, Actor inflictor, int dmgflags, Name MeansOfDeath)
	{
		Super.Die(source, inflictor, dmgflags, MeansOfDeath);
		D64MockTime = Level.maptime;
	}

	override void DeathThink()
	{
		player.Uncrouch();
		TickPSprites();

		player.onground = (pos.Z <= floorz);
		player.deltaviewheight = 0;
		if (player.viewheight > 8)
		{
			player.viewheight -= 1;
		}
		if (player.viewheight < 8)
		{
			player.viewheight = 8;
		}
		// No pitch in DOOM 64; if UZDoom's options allow looking up and down, level the view.
		if (Pitch < 0)
		{
			Pitch += 3;
		}
		else if (Pitch > 0)
		{
			Pitch -= 3;
		}
		if (abs(Pitch) < 3)
		{
			Pitch = 0.;
		}

		// The Kex engine computes "on the floor" the wrong way round here: on the floor, the eyes are
		// at the view height without bobbing; in the air, with bobbing.
		D64SetBob();
		if (pos.Z <= floorz)
		{
			player.viewz = pos.Z + player.viewheight;
		}
		else
		{
			D64SetBobbedViewZ();
		}

		if (player.attacker && player.attacker != self)
		{ // Watch the killer; the damage flash fades only while looking at it.
			double toKiller = D64AngleTo(player.attacker);
			double diff = deltaangle(Angle, toKiller);
			double step = D64KexMoves() ? 0x38E38E3 * (360. / 4294967296.) : 5;
			if (abs(diff) < 5)
			{
				Angle = toKiller;
				if (player.damagecount)
				{
					player.damagecount--;
				}
				if (player.poisoncount)
				{
					player.poisoncount--;
				}
			}
			else
			{
				Angle += (diff < 0) ? -step : step;
			}
		}
		else
		{
			if (player.damagecount)
			{
				player.damagecount--;
			}
			if (player.poisoncount)
			{
				player.poisoncount--;
			}
		}

		if (Level.maptime - D64MockTime > 1799)
		{
			// The Kex engine draws the phrase from its random numbers for any dead player.
			int mock = D64Random() % 12;
			if (player == players[consoleplayer])
			{
				Console.PrintfEx(PRINT_LOW, "%s", StringTable.Localize(String.Format("$p_mock_%02d", mock)));
			}
			D64MockTime = Level.maptime;
		}

		bool pressed = (player.cmd.buttons & (BT_ATTACK | BT_USE)) != 0;
		if ((pressed || ((deathmatch || alwaysapplydmflags) && sv_forcerespawn)) && !sv_norespawn && player.viewheight <= 8)
		{
			if (Level.maptime >= player.respawn_time || (pressed && player.Bot == NULL))
			{
				player.cls = NULL;		// Force a new class if the player is using a random class
				A_StopSound(Doom64Weapon.HUMCHANNEL);	// Kex: the new player's weapon coming up stops the plasma rifle's hum
				player.playerstate = (multiplayer || level.AllowRespawn || sv_singleplayerrespawn || G_SkillPropertyInt(SKILLP_PlayerRespawn)) ? PST_REBORN : PST_ENTER;
				if (special1 > 2)
				{
					special1 = 0;
				}
			}
		}
	}
}
