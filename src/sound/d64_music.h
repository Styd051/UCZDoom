/*
** d64_music.h
**
** [UCZDoom] DOOM 64 music: instruments and loops.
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

#include <stddef.h>
#include <stdint.h>

struct GameSong;

// Where the instruments of the game are (DOOMSND.DLS, next to the IWAD), or an empty name.
void D64_SetMusicBank(const char *path);

// For a MIDI song of DOOM 64: the device and the instruments to play it with, the song itself with
// the loop of the Kex engine, and its low-pass filter. False: UZDoom plays the song in its own way.
bool D64_PrepareSong(int lump, const uint8_t *data, size_t size, GameSong &song);
