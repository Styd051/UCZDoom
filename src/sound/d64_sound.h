/*
** d64_sound.h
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
*/

#pragma once

#include "tarray.h"
#include "vectors.h"

struct FRolloffInfo;
struct SoundListener;

// Builds the distance volume curve of the DOOM 64 Kex engine, used by the
// "custom" rolloff of the DOOM 64 SNDINFO when no SNDCURVE lump is loaded.
void D64_MakeSoundCurve(TArray<uint8_t> &curve);

// Lets DOOM 64 use its own volumes, d64_soundvolume and d64_musicvolume, and other games those of UZDoom.
void D64_SetVolumes();

// Whether DOOM 64 places and limits its sounds as the Kex engine does (d64_soundplace).
bool D64_PlacesSounds();

// Gain (negative: too far away to be heard or updated) and pan of a sound, for SoundListener::Place.
void D64_PlaceSound(const SoundListener &listener, const FVector3 &pos, const FRolloffInfo &rolloff, float distscale, float &gain, float &pan);

// Whether a sound may start: playing is how many times it already plays. Counts those of this tic.
bool D64_CountSound(int lump, unsigned playing);

// The echo of a sound which starts there, asked for by its sector (d64_reverb): the ID of an environment, or 0.
int D64_SoundEcho(const FVector3 &pos);

// d64_debugsounds: starts, refusals and stops in the console.
extern bool D64DebugSounds;

// Gives the looping sounds of the Kex engine their loop points (plasma rifle
// hum), after the SNDINFO lumps are read.
void D64_SetSoundLoops();
