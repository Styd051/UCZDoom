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

// Builds the distance volume curve of the DOOM 64 Kex engine, used by the
// "custom" rolloff of the DOOM 64 SNDINFO when no SNDCURVE lump is loaded.
void D64_MakeSoundCurve(TArray<uint8_t> &curve);

// Lets DOOM 64 use its own volumes, d64_soundvolume and d64_musicvolume, and other games those of UZDoom.
void D64_SetVolumes();

// Gives the looping sounds of the Kex engine their loop points (plasma rifle
// hum), after the SNDINFO lumps are read.
void D64_SetSoundLoops();
