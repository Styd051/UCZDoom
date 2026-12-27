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
*/

#include "d64_sound.h"
#include "c_cvars.h"
#include "filesystem.h"
#include "gi.h"
#include "i_sound.h"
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
