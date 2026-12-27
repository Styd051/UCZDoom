/*
** d64_sound.cpp
**
** [UCZDoom] DOOM 64 sound settings.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Distance attenuation of the DOOM 64 Kex engine (observed, see
** docs/doom64/kex/kex-notes.md, "Sons"): full volume up to 200 units,
** silent from 1700 units, and in between
**
**   v = (1700 - distance) * 127 / 1500   (linear, 0 to 127)
**   volume = v * (v / 127)^2              (cubic, 16.16 fixed point)
**
** DOOM64-RE keeps the linear volume. The DOOM 64 SNDINFO selects this curve
** with "$rolloff * custom 200 1700"; UZDoom then reads entry
** N * (distance - 200) / 1500 of the curve, a volume out of 127.
**
** Volumes: the Kex engine starts with its music at half and its sounds at 0.85
** (snd_musicvolume and snd_volume of its default.cfg). DOOM 64 has these two
** settings for itself, so that they leave those of the other games alone.
**
** Place: d64_soundplace gives the sounds the distance, the left and the right
** of the Kex engine, and its limits. No sound cuts another of the same thing
** there; UZDoom keeps one per channel, and two of the same sound near a place.
**
** Echo: a sector can have two flags, "Echo Sounds" and "Heavy Echo Sounds" in
** the map editors. d64_reverb lets the sounds which start there resound.
**
*/

#include <algorithm>
#include <math.h>

#include "d64_sound.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d64_defs.h"
#include "doomstat.h"
#include "filesystem.h"
#include "g_levellocals.h"
#include "gi.h"
#include "i_sound.h"
#include "printf.h"
#include "s_soundinternal.h"

EXTERN_CVAR(Float, snd_sfxvolume)
EXTERN_CVAR(Float, snd_musicvolume)

//==========================================================================
//
// CVARs d64_soundvolume and d64_musicvolume
//
// They act through the callbacks of UZDoom's own volumes. The Kex engine
// gives snd_volume * 0.5 * 0.85 * the volume of the sound to FMOD
// (1401938f0, 140193960). The 0.5 is the general volume of UZDoom, which
// starts at that value. The 0.85 is in OpenAL: FMOD plays a sound in the
// middle at .707 on each side, OpenAL Soft at .596, which is .85 * .701.
//
//==========================================================================

CUSTOM_CVAR(Float, d64_soundvolume, 0.85f, CVAR_ARCHIVE)
{
	if (self < 0.f) self = 0.f;
	else if (self > 1.f) self = 1.f;
	else if (gameinfo.flags & GI_DOOM64) snd_sfxvolume->Callback();
}

CUSTOM_CVAR(Float, d64_musicvolume, 0.5f, CVAR_ARCHIVE)
{
	if (self < 0.f) self = 0.f;
	else if (self > 1.f) self = 1.f;
	else if (gameinfo.flags & GI_DOOM64) snd_musicvolume->Callback();
}

void D64_SetVolumes()
{
	if (gameinfo.flags & GI_DOOM64) I_SetGameVolumes(&d64_soundvolume, &d64_musicvolume);
	else I_SetGameVolumes(nullptr, nullptr);
}

//==========================================================================
//
// D64_PlaceSound
//
// S_AdjustSoundParams of the Kex engine (140195480): the distance is flat, the
// longer side plus half of the shorter one, in whole units. The pan is 160 / 128
// of the sine of the angle: a sound is on one side only from 53 degrees on.
// Nothing tells front from back. FMOD keeps the power of a sound while its pan
// changes (measured in videos), which is what SoundListener::Place asks for.
//
// A sound too far away does not start, and one which gets too far away keeps
// its last volume.
//
//==========================================================================

// The place and the limits of the Kex engine, or those of UZDoom.
CVAR(Bool, d64_soundplace, true, CVAR_ARCHIVE)

bool D64_PlacesSounds()
{
	return d64_soundplace && (gameinfo.flags & GI_DOOM64);
}

void D64_PlaceSound(const SoundListener &listener, const FVector3 &pos, const FRolloffInfo &rolloff, float distscale, float &gain, float &pan)
{
	const float dx = pos.X - listener.position.X, dy = pos.Z - listener.position.Z;
	const float ax = fabsf(dx), ay = fabsf(dy);

	gain = soundEngine->GetRolloff(&rolloff, floorf(ax + ay - std::min(ax, ay) * .5f) * distscale);
	if (gain <= 0) gain = -1;

	pan = 0;
	if (dx != 0 || dy != 0)
	{
		const float sine = (dy * cosf(listener.angle) - dx * sinf(listener.angle)) / sqrtf(dx * dx + dy * dy);
		pan = std::clamp(sine * (-160.f / 128.f), -1.f, 1.f);
	}
}

//==========================================================================
//
// D64_CountSound
//
// Limits of the Kex engine (S_StartSound 140194a50): the same sound starts six
// times a tic at most and takes half of its 64 channels at most. UZDoom has more
// channels in all, set by the player (snd_channels).
//
//==========================================================================

bool D64_CountSound(int lump, unsigned playing)
{
	static constexpr unsigned TIC_SOUNDS = 6, SAME_SOUNDS = 32;
	static TArray<int> started;
	static int tic = -1;

	if (tic != gametic)
	{
		tic = gametic;
		started.Clear();
	}
	unsigned now = 0;
	for (int other : started) if (other == lump) now++;
	if (now >= TIC_SOUNDS || playing >= SAME_SOUNDS) return false;
	started.Push(lump);
	return true;
}

//==========================================================================
//
// D64_SoundEcho
//
// The Kex engine (S_StartSound 1401953d0, 140194a50) looks at the sector below
// the place where a sound starts, not at that of the player: 1.75 seconds of
// echo with the first flag, 3 with the second, 4 with both. The sound keeps it
// until its end. DOOM64-RE and Doom64EX have one large room instead, twice as
// loud with the second flag alone, and the first flag wins.
//
// The echoes themselves are in filter/doom64/reverbs.txt.
//
//==========================================================================

CVAR(Bool, d64_reverb, true, CVAR_ARCHIVE)

static constexpr int D64_ECHOES = 64 << 8;	// + 1, 2 and 3 in reverbs.txt, after the two flags

int D64_SoundEcho(const FVector3 &pos)
{
	const auto &flags = primaryLevel->Doom64SectorFlags;
	if (!d64_reverb || !(gameinfo.flags & GI_DOOM64) || flags.Size() == 0) return 0;

	const unsigned sector = primaryLevel->PointInSector(pos.X, pos.Z)->Index();
	const int echo = sector < flags.Size() ? flags[sector] & (D64_MS_REVERB | D64_MS_REVERBHEAVY) : 0;
	return echo ? D64_ECHOES + echo : 0;
}

bool D64DebugSounds;

CCMD(d64_debugsounds)
{
	D64DebugSounds = !D64DebugSounds;
	Printf("d64_debugsounds %s\n", D64DebugSounds ? "on" : "off");
}

static constexpr int D64_SOUND_MINDIST = 200;
static constexpr int D64_SOUND_MAXDIST = 1700;

void D64_MakeSoundCurve(TArray<uint8_t> &curve)
{
	const int range = D64_SOUND_MAXDIST - D64_SOUND_MINDIST;
	curve.Resize(range);
	for (int i = 0; i < range; i++)
	{
		// Distance D64_SOUND_MINDIST + i, same integer steps as the Kex engine.
		const int v = (range - i) * 127 / range;
		const int f = (v << 16) / 127;
		const int f2 = int((int64_t(f) * f) >> 16);
		curve[i] = uint8_t((int64_t(f2) * v) >> 16);
	}
}

//==========================================================================
//
// D64_SetSoundLoops
//
// The looping sounds of the Kex engine (sound table 1403ec9f0: a loop flag,
// then where the loop starts and ends, given to FMOD in bytes,
// FMOD_TIMEUNIT_PCMBYTES, 140194a50): sound 80 (SFX_112, the hum of the
// plasma rifle) and sound 83 (SFX_115). In their 16-bit mono WAV, samples 3426
// to 47360 and 4050 to 34470; FMOD plays the last one, OpenAL stops before its
// end, hence the + 1. They loop only when played as looping sounds.
//
//==========================================================================

void D64_SetSoundLoops()
{
	static const struct { const char *lump; int startbyte, endbyte; } loops[] =
	{
		{ "SFX_112", 6852, 94720 },
		{ "SFX_115", 8100, 68940 },
	};
	auto &sounds = soundEngine->GetSounds();
	for (const auto &loop : loops)
	{
		const int lump = fileSystem.CheckNumForName(loop.lump);
		if (lump < 0)
		{
			continue;
		}
		for (auto &sfx : sounds)
		{
			if (sfx.lumpnum == lump)
			{
				sfx.LoopStart = loop.startbyte / 2;
				sfx.LoopEnd = loop.endbyte / 2 + 1;
			}
		}
	}
}
