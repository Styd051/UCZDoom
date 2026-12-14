/*
** d64_view.cpp
**
** [UZDoom-64] DOOM 64 effects on the view: the quake of line special 225.
**
** Behaviour of the Kex engine (special 225 in P_UseSpecialLine 14017a910,
** thinker Quake 140162330, view 140188d70, weapon 140191220; see
** docs/doom64/kex/kex-notes.md, "Séisme"), compared with DOOM64-RE
** (p_misc.c T_Quake, r_main.c, r_phase3.c) and Doom64EX (p_spec.cc). Written
** for UZDoom: no code is copied.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#include "doomdef.h"
#include "doomstat.h"
#include "d_player.h"
#include "g_levellocals.h"
#include "s_sound.h"
#include "serializer_doom.h"
#include "statnums.h"
#include "c_cvars.h"
#include "printf.h"

#include "d64_macros.h"
#include "d64_random.h"
#include "d64_view.h"

// The quake sound: Kex sound 83 (SFX_115), which loops (sound/d64_sound.cpp).
static const char *const D64_SND_QUAKE = "doom64/misc/quake";

// What the quake adds to the view, in the units of the Kex engine (as its
// globals 140669324 and 140669328): an angle (BAM) and a height (16.16).
static int D64QuakeAngle;
static int D64QuakeHeight;

// d64_debugquake 1: prints the offsets of each tic of a quake (tests).
CVAR(Bool, d64_debugquake, false, 0)

//==========================================================================
//
// DDoom64Quake (Kex engine 140162330)
//
// Each tic, two random numbers: the view turns by about 1.4 degrees or not
// at all, and rises by about 4 units or not at all:
// ((r & 1) << 24) - 0x80 and ((r & 1) << 18) - 2. DOOM64-RE takes
// 128 << 16 and 2 << 16 away, for a shake of 0.7 degree and 2 units either
// way; the Kex engine keeps Doom64EX's values. The tic the count runs out,
// the view comes back and the sound stops. Like all the thinkers of the Kex
// engine, it runs before the things: with the lights (STAT_LIGHT), in the
// order they were made.
//
//==========================================================================

class DDoom64Quake : public DThinker
{
	DECLARE_CLASS(DDoom64Quake, DThinker)
public:
	static const int DEFAULT_STAT = STAT_LIGHT;

	void Construct(int tics)
	{
		m_Tics = tics;
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("tics", m_Tics);
	}

	void Tick() override
	{
		if (--m_Tics < 1)
		{
			D64QuakeAngle = D64QuakeHeight = 0;
			soundEngine->StopSoundID(S_FindSound(D64_SND_QUAKE));
			if (d64_debugquake) Printf("D64QUAKE tic %d: ends\n", Level->maptime);
			Destroy();
			return;
		}
		D64QuakeAngle = ((D64_Random() & 1) << 24) - 0x80;
		D64QuakeHeight = ((D64_Random() & 1) << 18) - 2;
		if (d64_debugquake)
		{
			Printf("D64QUAKE tic %d: angle %08x (%.4f degrees), height %08x (%.5f), %d tics left\n", Level->maptime,
				uint32_t(D64QuakeAngle), DAngle::fromBam(uint32_t(D64QuakeAngle)).Normalized180().Degrees(), uint32_t(D64QuakeHeight),
				D64QuakeHeight / 65536., m_Tics);
		}
	}

	void OnDestroy() override
	{
		// Also when the map ends during a quake.
		D64QuakeAngle = D64QuakeHeight = 0;
		Super::OnDestroy();
	}

	int m_Tics = 0;
};

IMPLEMENT_CLASS(DDoom64Quake, false, false)

//==========================================================================
//
// D64_StartQuake
//
// The sound plays from no place, at full volume, unless the game runs
// without sound (the Kex engine's -nosound); its table entry makes it loop.
//
//==========================================================================

bool D64_StartQuake(FLevelLocals *Level, int tics)
{
	Level->CreateThinker<DDoom64Quake>(tics);
	S_Sound(CHAN_AUTO, CHANF_LOOP, D64_SND_QUAKE, 1, ATTN_NONE);
	return true;
}

//==========================================================================
//
// Offsets of the view and of the weapon
//
// The Kex engine adds the angle to the view's and the height to the eyes'
// (140188d70), for the player and for the cameras. The weapon of a player
// standing on the floor moves by the angle >> 24 and the height >> 16 in its
// 320 x 240 frame (140191220): 0 or -1 across, 3 or -1 up and down.
//
//==========================================================================

void D64_GetQuakeViewOffsets(DAngle &yaw, double &z)
{
	yaw = DAngle::fromBam(uint32_t(D64QuakeAngle));
	z = D64QuakeHeight / 65536.;
}

FVector2 D64_GetQuakeWeaponOffset(const player_t *player)
{
	if (player == nullptr || !player->onground || (D64QuakeAngle == 0 && D64QuakeHeight == 0)) return FVector2(0, 0);
	return FVector2(float(D64QuakeAngle >> 24), float(D64QuakeHeight >> 16));
}
