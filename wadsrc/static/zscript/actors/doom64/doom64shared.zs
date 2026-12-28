/*
** doom64shared.zs
**
** [UCZDoom] The DOOM 64 actions, thrust and screen flashes, available in
** every game.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The DOOM 64 classes (Doom64Monster, Doom64Player, the items...) are only
** compiled in DOOM 64 mode (filter/doom64/zscript.zs): their sprites and sounds
** only exist in DOOM64.WAD, and a mod made for another game may use the same
** names (Doom 64: Unseen Evil has a Doom64ArmorBonus).
**
** What is here does not name any of these classes, so that every game can use
** it: the D64PHYSICS and D64LATECALL flags (src/scripting/thingdef_data.cpp),
** the native actions (src/playsim/doom64/d64_enemy.cpp), the damage thrust and
** the screen flashes of the Kex engine.
**
*/

extend class PlayerPawn
{
	// Recoil of the view of the Kex engine (player recoilpitch, in 1/2^32 of a
	// turn), set by the DOOM 64 weapons when they fire (0x2AA8000, 3.75 degrees:
	// the shotguns, the chaingun, the rocket launcher). A player class that shows
	// it overrides this (Doom64Player: it fades and lifts the view every tic); the
	// others ignore it.
	virtual void D64SetRecoilPitch(int recoil) {}

	// Green screen flash of the BFG in the Kex engine (player bfgcount): set to
	// 100 by the ball's A_D64BFGFlash, 6 less every tic. A player class that shows
	// it keeps the count (Doom64Player); the others ignore it.
	virtual void D64SetBFGCount(int count) {}
	virtual clearscope int D64GetBFGCount() { return 0; }

	// Keys that a DOOM 64 door just refused, for the display to flash them (Kex
	// 14017a910, D64_CheckKeys in d64_specials.cpp): 0 blue, 1 yellow and 2 red
	// card, 3 to 5 the skulls. D64KeyRefusedTics gives the tics since then, a high
	// number if the door did not refuse this key.
	private int D64KeyRefusedTime[6];

	void D64KeyRefused(int key)
	{
		D64KeyRefusedTime[key] = Level.totaltime + 1;
	}

	clearscope int D64KeyRefusedTics(int key)
	{
		int time = D64KeyRefusedTime[key];
		return time > 0 && time <= Level.totaltime + 1 ? Level.totaltime + 1 - time : int.max;
	}

	// True while the invulnerability's grey flash is shown: its counter above 61,
	// or with bit 8 during the last 61 tics. The Kex engine then also leaves out
	// its display brightness (14018a490), so the view is the scene plus the grey,
	// not twice that (D64_DrawDisplayBrightness).
	clearscope bool D64InvulnerabilityFlash()
	{
		let invul = Powerup(FindInventory("PowerInvulnerable", true));
		return invul != null && (invul.EffectTics > 61 || (invul.EffectTics & 8));
	}

	// The colour that the Kex engine adds to the whole 3D view (140197240, the
	// ST_UpdateFlash of DOOM64-RE with the values of Doom64EX), drawn for the
	// players with D64PHYSICS instead of UZDoom's pickup and pain blends
	// (D64_DrawFlash, src/playsim/doom64/d64_colors.cpp). The first that applies:
	// - invulnerability: grey 128, blinking every 8 tics during the last 61;
	// - BFG: green, its count (D64GetBFGCount);
	// - damage (twice the damage taken, at most 100, down by 1 per tic) or
	//   berserk (Inventory.D64RedFlash, at most 32): red, the greater of the two;
	// - radiation suit: (0, 32, 4), blinking like the invulnerability;
	// - pickups (4 each, down by 1 per tic): n = (count + 8) / 8, (10n, 10n, n).
	clearscope Color D64FlashColor()
	{
		if (player == null)
		{
			return 0;
		}
		if (D64InvulnerabilityFlash())
		{
			return Color(255, 128, 128, 128);
		}
		int bfg = D64GetBFGCount();
		if (bfg > 0)
		{
			return Color(255, 0, bfg & 255, 0);
		}
		int red = min(player.damagecount, 160);
		int berserk = 0;
		for (let item = Inv; item != null; item = item.Inv)
		{
			berserk = max(berserk, min(item.D64RedFlash(), 32));
		}
		if (red > 0 || berserk > 0)
		{
			return Color(255, max(red, berserk), 0, 0);
		}
		let suit = Powerup(FindInventory("PowerIronFeet", true));
		if (suit != null && (suit.EffectTics > 61 || (suit.EffectTics & 8)))
		{
			return Color(255, 0, 32, 4);
		}
		if (player.bonuscount > 0)
		{
			int n = min((player.bonuscount + 8) >> 3, 100);
			int c = (n * 10) & 255;
			return Color(255, c, c, n);
		}
		return 0;
	}
}

extend class Inventory
{
	// Red that this item adds to the DOOM 64 screen flash of its owner
	// (PlayerPawn.D64FlashColor), at most 32 counted. In the Kex engine, only the
	// strength of the berserk does it (Doom64PowerStrength).
	virtual clearscope int D64RedFlash()
	{
		return 0;
	}

	// Flags added to the print level of the pickup message: PRINT_D64ARTIFACT for
	// the artifacts, whose message has its own line in the Kex engine.
	virtual clearscope int D64MessageFlags()
	{
		return 0;
	}
}

extend class Actor
{
	// Moves of the player as the Kex engine computes them (src/playsim/doom64/d64_move.cpp):
	// - D64KexMoves: true for a DOOM 64 player moved like this now (setting d64_kexmoves);
	// - D64Thrust: the push of the keys, forwards and to the right, in 1/65536 of a unit a tic;
	// - D64KickBack: the kick of a weapon, backwards;
	// - D64Sine, D64Cosine: from the table of the original, 8192 steps for a turn;
	// - D64Cut: a number cut to 1/65536, as every product of the Kex engine.
	native clearscope bool D64KexMoves();
	native static clearscope double D64Sine(int step);
	native static clearscope double D64Cosine(int step);
	static clearscope double D64Cut(double value) { return floor(value * 65536) / 65536; }
	native void D64Thrust(int forward, int side);
	native void D64KickBack(int speed);

	// Monster AI of the Kex engine (src/playsim/doom64/d64_enemy.cpp). It needs
	// D64LATECALL: the monsters see their target only at the vision pass of each
	// tic, on the last tic of a state, before anything moves.
	// - A_D64Look: waits; wakes up when it sees player 0 (not behind it more than
	//   80 units away) or when a sound woke its sector; sight sound, See state.
	//   With D64BOT (the marine bots), the nearest living monster instead;
	// - A_D64Chase: melee within 80 units of its centre, missile attack less often
	//   with the distance, else walks towards the target (0 to 7 steps before
	//   choosing again), opening the "use" doors that block it; active sound one
	//   time in 85;
	// - A_D64FaceTarget: turns to the target (up to 45 degrees off if it is
	//   invisible);
	// - A_D64PosAttack: the Zombieman's shot (3 to 24 damage, angle off by up to
	//   22 degrees), with the puff given;
	// - A_D64SPosAttack: the shotgun guy's shot, three pellets of 3 to 15 damage;
	// - A_D64PlayAttack: the second marine bot's shot, aimed up or down at the
	//   first thing in front of it, 3 to 15 damage, angle off by up to 22 degrees.
	native void A_D64Look();
	native void A_D64Chase();
	native void A_D64FaceTarget();
	native void A_D64PosAttack(class<Actor> pufftype = "BulletPuff");
	native void A_D64SPosAttack(class<Actor> pufftype = "BulletPuff");
	native void A_D64PlayAttack(class<Actor> pufftype = "BulletPuff");

	// Hitscan of the DOOM 64 weapons (d64_shoot.cpp): D64BulletSlope is the aim
	// of the player's bullets (the first thing in front within 1024 units, else
	// 5.625 degrees to the left, else to the right; 0 if none); D64LineAttack
	// shoots from 12 units above the middle of the shooter, inside the window of
	// slope 0.75 above and below, or at the slope given when aimed, and returns
	// the thing hit; a player who does not aim only strikes level (d64_kexmoves).
	// D64AngleTo is the angle to another thing, D64SawTurn turns the player
	// towards what the chainsaw cuts, D64NoiseAlert makes the noise of a shot
	// (false if it must be that of UZDoom).
	native double D64BulletSlope();
	native double D64AngleTo(Actor other);
	native void D64SawTurn(Actor cut);
	native bool D64NoiseAlert();
	native Actor D64LineAttack(double angle, double range, int damage, class<Actor> pufftype = "BulletPuff", bool aimed = false, double slope = 0);

	// Missiles of the DOOM 64 weapons (d64_enemy.cpp): D64SpawnPlayerMissile aims
	// as D64BulletSlope but from height units above the shooter's feet, fires the
	// missile from there, and explodes it at once when a wall is within 50 units
	// or when it cannot move offset units ahead (the Kex engine: rocket 42 and
	// 30, plasma 32 and 40, BFG 32 and 30). D64PlasmaAnimPic gives the next frame
	// of the plasma rifle's coil: 0, 1, 2, 0..., one counter for the whole game.
	native Actor D64SpawnPlayerMissile(class<Actor> type, double height = 32, double offset = 0);
	native static int D64PlasmaAnimPic();

	// The BFG ball of the Kex engine:
	// - A_D64BFGFlash (A_BFGFlash 1401677f0): the green screen flash of the
	//   player who fired it (count 100) and the opacity 170 of 255;
	// - A_D64BFGSpray (140167820, d64_enemy.cpp): 40 aims from the one who fired
	//   it, from 45 degrees left of its angle, 2.25 degrees apart, up to 1024
	//   units; each thing found gets a spraytype at the middle of its height and
	//   15 to 120 damage; then the ball keeps 3/4 of its opacity.
	void A_D64BFGFlash()
	{
		if (target == null)
		{
			return;
		}
		if (target.player != null && target.player.mo != null)
		{
			target.player.mo.D64SetBFGCount(100);
		}
		Alpha = 170 / 255.;
	}
	native void A_D64BFGSpray(class<Actor> spraytype = "BFGExtra");

	// One laser of the Unmaker (d64_enemy.cpp, d64_laser.cpp, Kex A_FireLaser
	// 140168b00): aimed from 40 units above the feet up to 4096 units, the shot
	// of the Kex engine with (1 to 8) x 10 damage and neither puff nor blood, and
	// the laser from 30 units ahead to where the shot stopped, cut along the BSP
	// with a markertype (D64RENDERLASER) in each piece and a pufftype at the end;
	// it shrinks from its start. Returns true if the shot hit a thing.
	native bool D64FireLaser(double angle, class<Actor> markertype = null, class<Actor> pufftype = null);

	// Attacks of the Kex engine:
	// - A_D64MeleeAttack: turns to the target; in melee range (seen, under 80
	//   units from the centre), the sound and (1 to 8) x damage (Imp: 3, Demon: 4);
	// - A_D64MissileAttack: the missile starts height units above the feet and
	//   offset units ahead (turned by angle degrees), towards the target if aim
	//   is set; it flies to the middle of the target's height, explodes at once
	//   if it has no room, and (with D64LATECALL) hits at the end of the tic.
	native void A_D64MeleeAttack(int damage = 3, sound hitsound = "");
	native void A_D64MissileAttack(class<Actor> missiletype, double height = 64, double offset = 0, double angle = 0, bool aim = true, double turn = 0);

	// - A_D64ComboAttack: turns to the target (if face); in melee range, the
	//   sound and (1 to 8) x damage, else the missile from height units above the
	//   feet (Cacodemon: 8, its ball at 46; Baron and Hell Knight: 11, at 48, the
	//   claw sound, not turning);
	// - A_D64SkullAttack: charges at speed units a tic towards the middle of
	//   the target (SKULLFLY); a blocked charge bashes at the end of the tic
	//   (with D64LATECALL): (1 to 8) x damage to the thing hit, then the spawn
	//   state. Hurt while charging, the skull stops where it is;
	// - A_D64PainAttack: turns to the target and throws two spawntype 30 degrees
	//   to each side; A_D64PainDie: no longer solid, throws three (left, behind,
	//   right). None when there are more than 17 of them; one with no room, or
	//   behind a one-sided line, dies at once and explodes (128).
	native void A_D64ComboAttack(class<Actor> missiletype, int damage, double height = 64, sound meleesound = "", bool face = true);
	// A_D64MissileAttack's turn turns the missile after it starts (Mancubus).
	// A_D64SpidRefire: the Arachnotron's refire (special1 = shots before it aims
	// again, 5 when the attack starts).
	native void A_D64SpidRefire();
	native void A_D64SkullAttack(double speed = 40);
	native void A_D64PainAttack(class<Actor> spawntype = "LostSoul");
	native void A_D64PainDie(class<Actor> spawntype = "LostSoul");

	// Bosses of the Kex engine:
	// - A_D64RectChase: with a living target less than 600 units away, turns to
	//   it, attack sound and Melee state; else A_D64Chase (the Mother Demon);
	// - A_D64RectGroundFire: three firetype from its feet, ahead and 45 degrees
	//   to each side, the way it faces after turning to its target;
	// - A_D64RectMissile: unless 9 missiletype exist, four of them from its arms
	//   (68 units to each side at 68 above its feet, 50 at 139), flying sideways,
	//   homing on its target after 5 or 1 tics (threshold, A_D64RectTracer);
	// - A_D64Tracer: a smoketype behind the missile, then 22.5 degrees a tic
	//   towards a living tracer and up 0.25 or down 0.125 towards three quarters
	//   of its height (no longer once threshold, counting down, is below -100);
	// - A_D64TargetCamera: the title map's Cyberdemon takes the thing whose tid
	//   is its own plus 1 as its target, for good, and goes to its Missile state.
	native void A_D64RectChase();
	native void A_D64RectGroundFire(class<Actor> firetype);
	native void A_D64RectMissile(class<Actor> missiletype);
	native void A_D64Tracer(class<Actor> smoketype = null);
	native void A_D64TargetCamera();

	// Homing missile of the Mother Demon (Kex engine A_RectTracer 14015be40,
	// decoded by hand): A_D64Tracer once threshold is below 0, until then
	// threshold counts down.
	void A_D64RectTracer(class<Actor> smoketype = null)
	{
		if (threshold < 0)
		{
			A_D64Tracer(smoketype);
		}
		else
		{
			threshold--;
		}
	}

	// Smoke of the rocket (Kex engine A_SpawnSmoke 14015c9f0, decoded by hand,
	// which is DOOM64-RE's; Doom64EX: rising twice as fast): a smoketype at its
	// place, rising 0.5 unit a tic.
	void A_D64SpawnSmoke(class<Actor> smoketype)
	{
		let smoke = Spawn(smoketype, Pos, ALLOW_REPLACE);
		if (smoke != null)
		{
			smoke.Vel.Z = 0.5;
		}
	}

	// Fire of the Mother Demon on the floor (Kex engine A_MoveGroundFire
	// 14015c050, which is Doom64EX's): back down to the floor if it rises above
	// it, then a firetype on the floor under it that fades out by 8 a tic and is
	// removed (DOOM64-RE: without the first part).
	void A_D64MoveGroundFire(class<Actor> firetype)
	{
		if (Pos.Z > floorz && Vel.Z > 0)
		{
			SetZ(floorz);
		}
		let fire = Spawn(firetype, (Pos.XY, floorz), ALLOW_REPLACE);
		if (fire != null)
		{
			fire.A_D64Fade(-8, 0);
		}
	}

	// Death of the Cyberdemon (Kex engine 14015b8a0: 4, 12) and of the Mother
	// Demon (14015c0a0: 3, 32), through 1401645c0: its death sound at full
	// volume everywhere, then a Doom64MobjExplode spawning count spawntype, one
	// every delay tics, from the next tic on.
	void A_D64BossExplode(class<Actor> spawntype, int delay = 4, int count = 12)
	{
		A_StartSound(DeathSound, CHAN_VOICE, CHANF_DEFAULT, 1, ATTN_NONE);
		if (count > 0)
		{
			let exp = Doom64MobjExplode(new("Doom64MobjExplode"));
			exp.mo = self;
			exp.spawntype = spawntype;
			exp.delay = 0;
			exp.delaymax = delay;
			exp.count = count;
			exp.starttime = Level.maptime;
		}
	}

	// Death sound from the place of the thing, also for the bosses (Kex engine
	// A_Scream). A $random death sound of the SNDINFO is picked with the random
	// numbers of the Kex engine (D64Random), as its pairs of death sounds.
	native void A_D64Scream();

	// The corpse stops blocking (Kex engine A_Fall). Unlike A_NoBlocking, it drops
	// nothing: DOOM 64 drops the items at the death (Doom64Monster.Die).
	void A_D64Fall()
	{
		bSolid = false;
	}

	// Fade of the Kex engine (P_FadeMobj 140164140, the Spectre's A_FadeOut
	// 14015c7d0 and A_FadeIn 14015c7e0): starts a Doom64MobjFade that changes the
	// opacity of this thing by amount (out of 255) each tic until it reaches alpha
	// (out of 255); a thing faded out to 0 is removed (and an item counted for the
	// intermission is taken out of the total). Each call starts its own
	// fade, as in the Kex engine: two fades the same way add up, and a fade in
	// started while a fade out still runs cancels it out. The thing needs a
	// translucent render style.
	void A_D64Fade(int amount, int alpha)
	{
		let fade = Doom64MobjFade(new("Doom64MobjFade"));
		fade.mo = self;
		fade.amount = amount;
		fade.dest = alpha;
	}

	// Radius attack of the DOOM 64 explosions (Kex engine 140161360), from this
	// thing on behalf of its target. Returns the number of things hurt.
	native int A_D64Explode(int damage = 128);

	// Barrel explosion (Kex engine 14015c900): death sound, the explosion thing
	// given (none by default; the barrel of DOOM 64 gives Doom64BarrelExplosion),
	// radius attack of 128, then its trigger on death.
	native void A_D64BarrelExplode(class<Actor> spawntype = null);

	// Random numbers of the Kex engine (src/playsim/doom64/d64_random.cpp):
	// DOOM's table of 256 numbers, with one index for the play simulation
	// (D64Random, Kex P_Random) and one for the sky effects (D64MRandom, Kex
	// M_Random), back to 0 when a map is set up and kept by saved games. 0 to
	// 255. The DOOM 64 actions draw them where the Kex engine does; UZDoom's
	// random() does not move them.
	native static int D64Random();
	native static int D64MRandom();

	// Triggers of the Kex engine, set by the DOOM 64 map options 0x40 and 0x80
	// as the flags D64TRIGTOUCH and D64TRIGDEATH:
	// - A_D64OnDeathTrigger (Kex A_OnDeathTrigger): with D64TRIGDEATH, once no
	//   thing with this thing id has health left, runs the first line whose tag
	//   is the thing id, with this thing as the activator. The DOOM 64 monsters
	//   call it on one frame of their death, A_D64PainDie and A_D64BarrelExplode
	//   at their end;
	// - D64TouchTrigger: runs the first line whose tag is tid (nothing for 0),
	//   with the toucher as the activator. Called when an item with
	//   D64TRIGTOUCH is picked up (Inventory.Touch) and by the DOOM 64 trigger
	//   item (89) each time it is touched.
	// The line runs whatever its activation, as if the activator had used it:
	// keys for a player, the rules of the monsters for other things; its switch
	// turns if it is a use or shoot line, and its special is cleared unless it
	// repeats (src/playsim/doom64/d64_specials.cpp).
	native void A_D64OnDeathTrigger();
	native static void D64TouchTrigger(int tid, Actor toucher);

	// Light factor of the light amplification visor (300 when picked up, then
	// lowered by 4 per tic once it runs out; 0 without it). The DOOM 64 map
	// colours use the greater of it and the brightness setting, plus 100
	// (Kex engine 140160b30; src/playsim/doom64/d64_colors.cpp).
	native void D64SetInfraredFactor(int factor);

	// What a D64LATECALL missile does besides its damage where it hits a thing (victim) or a wall
	// (Kex engine 140162d00), before it explodes. Not called on a floor or a ceiling.
	virtual void D64MissileHit(Actor victim, int damage)
	{
	}

	// The puff of a DOOM 64 shot (Kex engine 140163800), made by this thing, and the three drops
	// of blood of this thing (1401638b0), small under 9 damage.
	native void D64SpawnPuff(class<Actor> type, Vector3 spot);
	native void D64SpawnBlood(Vector3 spot, int damage);

	private native bool D64DamageThrust(Actor inflictor, Actor origin, int damage, int kickback, double ang, bool isgiven);

	// Damage thrust of the Kex engine (P_DamageMobj 14015ec10), which is that of
	// DOOM64-RE and Doom64EX, for the things with D64PHYSICS (ApplyKickback,
	// interaction.zs). Written for UZDoom: no code is copied.
	// - thrust = damage x 25 / mass, in whole units per tic (rounded down);
	//   UZDoom: damage x 12.5 / mass, up to 32;
	// - a thing killed by under 40 damage, more than 64 units above what hurt it,
	//   falls forwards one time in two: 4 times the thrust, towards it; UZDoom
	//   also needs a thrust under 10 and a thing that falls;
	// - then a player goes no faster than 16 units per tic on each axis (the
	//   monsters have no limit; Doom64EX holds every thing to 16);
	// - the angle is the one from the origin to the thing (0 if they are at the
	//   same spot, as in the Kex engine; UZDoom chooses at random).
	// kickback is UZDoom's (the weapon's, 100 by default; 0 for the chainsaw, which
	// pushes nothing in the Kex engine either): the Kex thrust is for 100.
	// D64DamageThrust does it in the whole numbers of the Kex engine, with its
	// angles and its sines, for the things which move as in this engine (setting
	// d64_kexmoves); the rest of the function is for the others. isgiven: ang is
	// not the angle from the origin.
	void D64ApplyKickback(Actor inflictor, Actor origin, int damage, int kickback, double ang, bool isgiven = false)
	{
		if (Mass <= 0 || damage <= 0)
		{
			return;
		}
		if (D64DamageThrust(inflictor, origin, damage, kickback, ang, isgiven))
		{
			return;
		}

		// 16.16 fixed point, as in the Kex engine.
		double fixed = floor(damage * 1638400. * kickback / (100. * Mass));
		if (damage < 40 && damage > health && pos.Z - origin.pos.Z > 64
			&& !bNoForwardFall && (inflictor == null || !inflictor.bNoForwardFall)
			&& (D64Random() & 1))
		{
			ang += 180.;
			fixed *= 4;
		}
		Thrust(floor(fixed / 65536.), ang);

		if (player != null)
		{
			Vel.X = clamp(Vel.X, -16., 16.);
			Vel.Y = clamp(Vel.Y, -16., 16.);
		}
	}
}

// The fade of A_D64Fade (Kex engine kexDoomThinkerMobjFade, 140164040): each
// tic, nothing more once the thing has the opacity sought; else the step, and
// at the end the opacity sought (a thing faded out to 0 is removed). Doom64EX:
// the same; DOOM64-RE does not start a fade out on a thing already fading.
class Doom64MobjFade : Thinker
{
	Actor mo;
	int amount;
	int dest;
	int restore;		// MF_SHOOTABLE (4) and MF_SPECIAL (1) given back at the end of a fade in (special 224)
	bool restorenormal;	// the thing was opaque (STYLE_Normal) before the fade (D64_StartFade)

	override void Tick()
	{
		if (mo == null)
		{
			Destroy();
			return;
		}
		int alpha = int(round(mo.Alpha * 255));
		if (alpha == dest)
		{
			Destroy();
			return;
		}
		alpha += amount;
		if (amount > 0 ? alpha < dest : alpha > dest)
		{
			mo.Alpha = alpha / 255.;
			return;
		}
		mo.Alpha = dest / 255.;
		if (amount > 0)
		{
			if (restore & 4) mo.bShootable = true;
			if (restore & 1) mo.bSpecial = true;
			if (restorenormal && dest >= 255) mo.A_SetRenderStyle(1, STYLE_Normal);
		}
		else if (dest == 0)
		{
			// The Kex engine takes a counted item out of the total (not a monster).
			if (mo.bCountItem) level.total_items--;
			mo.Destroy();
		}
		Destroy();
	}
}

// The explosions of A_D64BossExplode (Kex engine kexDoomThinkerMobjExp,
// 140164480): every delaymax tics, starting with its first tic, a spawntype
// within 63.75 units of the thing on each axis, twice its height above its feet
// (the dead thing has a quarter of its height: half of the living one, as
// DOOM64-RE puts it), with the death sound of the explosion one time in two
// (the 1st, 3rd...; DOOM64-RE: the 2nd, 4th...); none once the thing is gone.
// It ends after count of them (Doom64EX: one more, every delaymax + 1 tics).
// The Kex engine kills things at the end of the tic (missile impacts, then the
// player's thinking), so the thinker first runs at the next tic; UZDoom's
// player thinks before the other things: the tic of its start is skipped.
class Doom64MobjExplode : Thinker
{
	Actor mo;
	class<Actor> spawntype;
	int delay;
	int delaymax;
	int count;
	int starttime;

	override void Tick()
	{
		if (Level.maptime == starttime)
		{
			return;
		}
		if (--delay >= 1)
		{
			return;
		}
		delay = delaymax;
		if (mo != null && spawntype != null)
		{
			// The six draws of the Kex engine, in its order.
			int r1 = Actor.D64Random(), r2 = Actor.D64Random();
			int r3 = Actor.D64Random(), r4 = Actor.D64Random();
			int r5 = Actor.D64Random(), r6 = Actor.D64Random();
			double dx = (r1 - r2) / 4.;
			double dy = (r3 - r4) / 4.;
			double dz = (r5 - r6) / 4.;
			let e = Actor.Spawn(spawntype, mo.Pos + (dx, dy, dz + mo.Height * 2), ALLOW_REPLACE);
			if (e != null && !(count & 1))
			{
				e.A_StartSound(e.DeathSound, CHAN_VOICE);
			}
		}
		if (--count <= 0)
		{
			Destroy();
		}
	}
}

//===========================================================================
//
// Weapons of the Kex engine (DOOM 64 remaster; p_pspr of DOOM64-RE). Checked
// in the Kex engine (A_WeaponReady 140166830, P_FireWeapon 140166720,
// P_CheckAmmo 140166530, A_ReFire 140166940, A_Raise 140166b10, A_Lower
// 140166980, P_BringUpWeapon 140166350, A_GunFlash 140166b50, A_Punch
// 140166ba0, A_Saw 140166cb0, A_ChainSawReady 140166e40, P_BulletSlope
// 140167180, P_GunShot 140167200, A_FirePistol 140167290, A_FireShotgun
// 140167350, A_FireShotgun2 1401674b0, A_FireCGun 140167680, A_FireMissile
// 140166f60, A_PlasmaAnimate 140167060, A_FirePlasma 1401670a0, A_FireBFG
// 140167030, A_FireLaser 140168b00, P_SpawnPlayerMissile 140163c20, the drawing
// of the weapon 140191220; docs/doom64/kex/kex-notes.md, "Armes"). For weapons drawn
// as the Kex engine does: WeaponScaleX and WeaponScaleY 1 (a 320 x 240
// screen), YAdjust -40 and DONTBOB (these functions move the weapon).
// The Kex engine never stops a sound to start another one from the same
// thing (140194a50 takes a free channel): the sounds here overlap
// (CHANF_OVERLAP), so a chaingun shot does not cut the one before.
// - A_D64WeaponReady: the weapon bobs with the view, 1 + bob x cos and
//   32 + bob x |sin| of 128 x 360 / 8192 degrees a tic, without the smoothing
//   of UZDoom; it goes back to (1, 32) when firing; the player leaves its
//   attack frames; then A_WeaponReady;
// - A_D64Raise / A_D64Lower: 7 units a tic (UZDoom: 6);
// - A_D64ReFire: fires again while the button is held, no other weapon is
//   waiting and the player lives (UZDoom also fires while a weapon waits),
//   else checks the ammo;
// - A_D64GunFlash / A_D64SetFlash: the flash layer, drawn at the opacity
//   given (A_GunFlash: 100 of 255, the BFG keeps 255) times the player's;
//   index: that many states after the flash state (the chaingun); the
//   flash loses its first tic at once, as in the Kex engine;
// - A_D64Punch: 3 to 24 damage (x 10 with the berserk strength), up to 80
//   units, angle off by up to 5.6 degrees; the sound and a turn to the thing
//   hit only when it hits;
// - A_D64Saw: 3 to 24 damage up to 80 units and 1/65536, the sound of the
//   miss or of the hit, and a turn of 4.5 degrees towards the thing hit;
// - A_D64FirePistol / A_D64GunShot: one bullet of 4 to 16 damage up to 2048
//   units at the aim of D64BulletSlope, angle off by up to 5.6 degrees after
//   the first shot;
// - A_D64FireShotgun: 7 bullets, never straight, and the recoil of the view;
// - A_D64FireShotgun2: 20 pellets of 5, 10 or 15 damage, angle off by up to
//   11.2 degrees and slope by up to 0.12, the recoil, and a push of 2 units a
//   tic backwards when on the floor;
// - A_D64FireCGun: nothing without ammo; one bullet as the pistol, the weapon
//   1 unit left or right and at 31 or 35 (even or odd ammo before the shot),
//   the flash of the frame at opacity 160, the recoil;
// - A_D64FireMissile: one ammo, the recoil, a push of 2 units a tic backwards
//   when on the floor, and the missile from 42 units up, 30 ahead;
// - A_D64FirePlasma: one ammo, no flash, and the missile from 32 units up,
//   40 ahead;
// - A_D64PlasmaAnimate: the flash layer (the coil) at the next of its three
//   frames (D64PlasmaAnimPic), its loop running on by itself;
// - A_D64FireBFG: 40 cells (the weapon's AmmoUse) and the missile from 32 units
//   up, 30 ahead, without recoil;
// - A_D64FireLaser: the Unmaker; artifacts holds the demon artifacts of the
//   player (bits 1, 2, 4). With none, one laser; with one, one laser and a
//   5-tic frame; with two, two lasers 2 degrees apart from 1 degree to the
//   left, a 4-tic frame; with three, three lasers (1 to 4) x 3 degrees apart
//   by the refire count; the angle only moves on after a laser that hit no
//   thing. One cell a laser; the cells of the last shot are those needed to
//   fire (AmmoUse), and one more to be chosen when out of ammo. Then the sound,
//   the attack frame of the player and the flash.
//
//===========================================================================

extend class Weapon
{
	action void A_D64WeaponReady(int flags = 0)
	{
		if (player == null)
		{
			return;
		}
		let pmo = player.mo;
		if (pmo != null && (pmo.InStateSequence(pmo.CurState, pmo.MissileState) || pmo.InStateSequence(pmo.CurState, pmo.MeleeState)))
		{
			pmo.SetState(pmo.SpawnState);
		}
		let psp = player.GetPSprite(PSP_WEAPON);
		if (psp != null && player.PendingWeapon == WP_NOCHANGE && player.health > 0)
		{
			if (player.cmd.buttons & BT_ATTACK)
			{
				psp.x = 1;
				psp.y = WEAPONTOP;
			}
			else
			{
				if (D64KexMoves())
				{
					int step = Level.maptime * 128;
					psp.x = 1 + D64Cut(player.bob * D64Cosine(step));
					psp.y = WEAPONTOP + D64Cut(player.bob * D64Sine(step & 4095));
				}
				else
				{
					double an = ((Level.maptime * 128) & 8191) * (360. / 8192);
					psp.x = 1 + player.bob * cos(an);
					psp.y = WEAPONTOP + player.bob * abs(sin(an));
				}
			}
		}
		A_WeaponReady(flags | WRF_NOBOB);
	}

	action void A_D64Raise()
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		let psp = player.GetPSprite(PSP_WEAPON);
		if (psp == null)
		{
			return;
		}
		if (psp.y >= WEAPONBOTTOM)
		{
			ResetPSprite(psp);
		}
		psp.x = 1;
		psp.y = (player.cheats & CF_INSTANTWEAPSWITCH) ? WEAPONTOP : psp.y - 7;
		if (psp.y > WEAPONTOP)
		{
			return;
		}
		psp.y = WEAPONTOP;
		psp.SetState(player.ReadyWeapon.GetReadyState());
	}

	action void A_D64Lower()
	{
		A_Lower(7);
	}

	action void A_D64ReFire()
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		if ((player.cmd.buttons & BT_ATTACK) && player.PendingWeapon == WP_NOCHANGE && player.health > 0)
		{
			player.refire++;
			let psp = player.GetPSprite(PSP_WEAPON);
			if (psp != null)
			{
				psp.x = 1;
				psp.y = WEAPONTOP;
			}
			player.mo.FireWeapon(null);
		}
		else
		{
			player.refire = 0;
			player.ReadyWeapon.CheckAmmo(Weapon.PrimaryFire, true);
		}
	}

	action void A_D64SetFlash(statelabel flashlabel = null, int alpha = 255, int index = 0)
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		let weap = player.ReadyWeapon;
		State flash = (flashlabel == null) ? weap.FindState('Flash') : weap.FindState(flashlabel);
		if (flash != null && index > 0)
		{
			player.SetSafeFlash(weap, flash, index);
		}
		else
		{
			player.SetPsprite(PSP_FLASH, flash);
		}
		let fl = player.FindPSprite(PSP_FLASH);
		if (fl != null)
		{
			A_OverlayFlags(PSP_FLASH, PSPF_ALPHA, true);
			A_OverlayAlpha(PSP_FLASH, alpha / 255.);
			// The Kex engine moves the weapon sprite, then the flash, in the same
			// pass (P_MovePsprites 1401691f0): a flash set by the weapon loses its
			// first tic at once (a flash of 3 tics shows 2). UZDoom waits for the
			// next tic, and fires the first shot after its pass.
			fl.processPending = false;
			if (fl.Tics > 0 && --fl.Tics == 0)
			{
				fl.SetState(fl.CurState.NextState);
			}
		}
	}

	action void A_D64GunFlash(statelabel flashlabel = null, int alpha = 100)
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		player.mo.PlayAttacking2();
		A_D64SetFlash(flashlabel, alpha);
	}

	action void A_D64Punch(class<Actor> pufftype = "BulletPuff", sound hitsound = "")
	{
		if (player == null)
		{
			return;
		}
		int damage = ((D64Random() & 7) + 1) * 3;
		if (FindInventory("PowerStrength", true) != null)
		{
			damage *= 10;
		}
		int r1 = D64Random();
		int r2 = D64Random();
		let hit = D64LineAttack(angle + (r1 - r2) * (360. / 16384), 80, damage, pufftype);
		if (hit != null)
		{
			A_StartSound(hitsound, CHAN_WEAPON, CHANF_OVERLAP);
			angle = D64AngleTo(hit);
		}
	}

	action void A_D64Saw(sound fullsound = "", sound hitsound = "", class<Actor> pufftype = "BulletPuff")
	{
		if (player == null)
		{
			return;
		}
		int damage = ((D64Random() & 7) + 1) * 3;
		int r1 = D64Random();
		int r2 = D64Random();
		let hit = D64LineAttack(angle + (r2 - r1) * (360. / 16384), 80 + 1. / 65536, damage, pufftype);
		if (hit == null)
		{
			A_StartSound(fullsound, CHAN_WEAPON, CHANF_OVERLAP);
			return;
		}
		A_StartSound(hitsound, CHAN_WEAPON, CHANF_OVERLAP);
		if (D64KexMoves())
		{
			D64SawTurn(hit);
		}
		else
		{
			double target = AngleTo(hit);
			double delta = deltaangle(angle, target);
			if (delta >= 0)
			{
				angle = (delta <= 4.5) ? angle + 4.5 : target - 90. / 21;
			}
			else
			{
				angle = (delta < -4.5) ? target + 90. / 21 : angle - 4.5;
			}
		}
		bJustAttacked = true;
	}

	action void A_D64GunShot(bool accurate, double slope, class<Actor> pufftype = "BulletPuff")
	{
		int damage = ((D64Random() & 3) + 1) * 4;
		double an = angle;
		if (!accurate)
		{
			int r1 = D64Random();
			int r2 = D64Random();
			an += (r2 - r1) * (360. / 16384);
		}
		D64LineAttack(an, 2048, damage, pufftype, true, slope);
	}

	action void A_D64FirePistol(class<Actor> pufftype = "BulletPuff", sound firesound = "")
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		A_StartSound(firesound, CHAN_WEAPON, CHANF_OVERLAP);
		player.mo.PlayAttacking2();
		player.ReadyWeapon.DepleteAmmo(player.ReadyWeapon.bAltFire, false);
		A_D64SetFlash(null, 255);
		A_D64GunShot(player.refire == 0, D64BulletSlope(), pufftype);
	}

	action void A_D64FireShotgun(class<Actor> pufftype = "BulletPuff", sound firesound = "")
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		A_StartSound(firesound, CHAN_WEAPON, CHANF_OVERLAP);
		player.mo.PlayAttacking2();
		player.ReadyWeapon.DepleteAmmo(player.ReadyWeapon.bAltFire, false);
		A_D64SetFlash(null, 255);
		double slope = D64BulletSlope();
		player.mo.D64SetRecoilPitch(0x2AA8000);
		for (int i = 0; i < 7; i++)
		{
			A_D64GunShot(false, slope, pufftype);
		}
	}

	action void A_D64FireShotgun2(class<Actor> pufftype = "BulletPuff", sound firesound = "")
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		A_StartSound(firesound, CHAN_WEAPON, CHANF_OVERLAP);
		player.mo.PlayAttacking2();
		player.ReadyWeapon.DepleteAmmo(player.ReadyWeapon.bAltFire, false);
		A_D64SetFlash(null, 255);
		double slope = D64BulletSlope();
		player.mo.D64SetRecoilPitch(0x2AA8000);
		if (player.onground)
		{
			if (D64KexMoves()) D64KickBack(0x20000);
			else Thrust(2, angle + 180);
		}
		for (int i = 0; i < 20; i++)
		{
			// Kex: damage from the 1st draw, angle (2nd - 3rd) << 19, slope
			// (4th - 5th) << 5 in 16.16 fixed point.
			int damage = 5 * (D64Random() % 3 + 1);
			int r1 = D64Random();
			int r2 = D64Random();
			int r3 = D64Random();
			int r4 = D64Random();
			D64LineAttack(angle + (r1 - r2) * (360. / 8192), 2048, damage, pufftype, true, slope + (r3 - r4) / 2048.);
		}
	}

	action void A_D64FireCGun(class<Actor> pufftype = "BulletPuff", sound firesound = "", int flashalpha = 160)
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		let weap = player.ReadyWeapon;
		int ammo = (weap.Ammo1 != null) ? weap.Ammo1.Amount : 0;
		if (weap.Ammo1 != null && ammo <= 0 && !weap.CheckAmmo(Weapon.PrimaryFire, false))
		{
			return;
		}
		A_StartSound(firesound, CHAN_WEAPON, CHANF_OVERLAP);
		player.mo.PlayAttacking2();
		weap.DepleteAmmo(weap.bAltFire, false);
		int index = 0;
		let psp = player.GetPSprite(PSP_WEAPON);
		if (psp != null)
		{
			psp.x = (D64Random() & 1) ? 1 : -1;
			psp.y = (ammo & 1) ? 35 : 31;
			// The flash as far from the first one as this frame is from the
			// attack state (Kex: flashstate + state - S_CHAIN1).
			State atk = weap.FindState('Fire');
			if (atk != null)
			{
				index = max(atk.DistanceTo(psp.CurState), 0);
			}
		}
		A_D64SetFlash(null, flashalpha, index);
		player.mo.D64SetRecoilPitch(0x2AA8000);
		A_D64GunShot(player.refire == 0, D64BulletSlope(), pufftype);
	}

	action void A_D64FireMissile(class<Actor> missiletype = "Rocket")
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		player.ReadyWeapon.DepleteAmmo(player.ReadyWeapon.bAltFire, false);
		player.mo.D64SetRecoilPitch(0x2AA8000);
		if (player.onground)
		{
			if (D64KexMoves()) D64KickBack(0x20000);
			else Thrust(2, angle + 180);
		}
		D64SpawnPlayerMissile(missiletype, 42, 30);
	}

	action void A_D64FirePlasma(class<Actor> missiletype = "PlasmaBall")
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		player.ReadyWeapon.DepleteAmmo(player.ReadyWeapon.bAltFire, false);
		player.SetPsprite(PSP_FLASH, null);
		D64SpawnPlayerMissile(missiletype, 32, 40);
	}

	action void A_D64PlasmaAnimate(statelabel flashlabel = null)
	{
		A_D64SetFlash(flashlabel, 255, D64PlasmaAnimPic());
	}

	action void A_D64FireBFG(class<Actor> missiletype = "BFGBall")
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		player.ReadyWeapon.DepleteAmmo(player.ReadyWeapon.bAltFire, false);
		D64SpawnPlayerMissile(missiletype, 32, 30);
	}

	action void A_D64FireLaser(int artifacts = 0, class<Actor> markertype = null, class<Actor> pufftype = null, sound firesound = "")
	{
		if (player == null || player.ReadyWeapon == null)
		{
			return;
		}
		let weap = player.ReadyWeapon;
		let psp = player.GetPSprite(PSP_WEAPON);
		int count = ((artifacts & 3) != 0) + ((artifacts & 3) == 3) + ((artifacts & 4) != 0);
		int lasers = 1;
		double an = angle;
		double spread = 0;
		double bam = 360. / 4294967296.;
		if (count == 1)
		{
			if (psp != null) psp.Tics = 5;
		}
		else if (count == 2)
		{
			if (psp != null) psp.Tics = 4;
			lasers = 2;
			spread = 0x16C0000 * bam;
			an -= 0xB60000 * bam;
		}
		else if (count == 3)
		{
			if (psp != null) psp.Tics = 4;
			lasers = 3;
			spread = ((player.refire & 3) + 1) * 0x2220000 * bam;
			an -= spread;
		}
		weap.AmmoUse1 = lasers;
		weap.MinSelAmmo1 = lasers + 1;
		for (int i = 0; i < lasers; i++)
		{
			weap.DepleteAmmo(weap.bAltFire, false, 1, true);
			if (!D64FireLaser(an, markertype, pufftype))
			{
				an += spread;
			}
		}
		A_StartSound(firesound, CHAN_WEAPON, CHANF_OVERLAP);
		player.mo.PlayAttacking2();
		A_D64SetFlash(null, 255);
	}
}
