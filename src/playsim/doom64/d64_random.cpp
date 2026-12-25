/*
** d64_random.cpp
**
** [UCZDoom] The random numbers of the DOOM 64 Kex engine.
**
** The Kex engine draws its random numbers as DOOM did: the next of the 256
** numbers of DOOM's table (rndtable), with one index for the play simulation
** (P_Random, index 140668124) and one for the sky effects (M_Random,
** 140668134), each moved on before it is read. The table of the Kex engine
** (1403e2fa0) is DOOM's, as in DOOM64-RE (d_main.c). Both indices go back to
** 0 when a map is set up (P_SetupLevel 140178df0), and so for a new game, a
** warp or a demo; a saved game keeps them (140171f30, 1401741a0). Same
** behaviour in DOOM64-RE; Doom64EX uses the generator of Boom, DZDoom and the
** UZDoom mods those of UZDoom.
**
** UCZDoom draws them for the DOOM 64 actions and engine code, at the places
** and in the order of the Kex engine (docs/doom64/kex/kex-notes.md, "Hasard").
** UZDoom's own generators (FRandom) are left as they are: they do not move
** these indices.
**
** The table is that of the DOOM source code released by id Software under the
** GNU GPL (m_random.c).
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

#include "serializer.h"
#include "s_soundinternal.h"
#include "vm.h"

#include "d64_random.h"

static const unsigned char D64RndTable[256] =
{
	  0,   8, 109, 220, 222, 241, 149, 107,  75, 248, 254, 140,  16,  66,  74,  21,
	211,  47,  80, 242, 154,  27, 205, 128, 161,  89,  77,  36,  95, 110,  85,  48,
	212, 140, 211, 249,  22,  79, 200,  50,  28, 188,  52, 140, 202, 120,  68, 145,
	 62,  70, 184, 190,  91, 197, 152, 224, 149, 104,  25, 178, 252, 182, 202, 182,
	141, 197,   4,  81, 181, 242, 145,  42,  39, 227, 156, 198, 225, 193, 219,  93,
	122, 175, 249,   0, 175, 143,  70, 239,  46, 246, 163,  53, 163, 109, 168, 135,
	  2, 235,  25,  92,  20, 145, 138,  77,  69, 166,  78, 176, 173, 212, 166, 113,
	 94, 161,  41,  50, 239,  49, 111, 164,  70,  60,   2,  37, 171,  75, 136, 156,
	 11,  56,  42, 146, 138, 229,  73, 146,  77,  61,  98, 196, 135, 106,  63, 197,
	195,  86,  96, 203, 113, 101, 170, 247, 181, 113,  80, 250, 108,   7, 255, 237,
	129, 226,  79, 107, 112, 166, 103, 241,  24, 223, 239, 120, 198,  58,  60,  82,
	128,   3, 184,  66, 143, 224, 145, 224,  81, 206, 163,  45,  63,  90, 168, 114,
	 59,  33, 159,  95,  28, 139, 123,  98, 125, 196,  15,  70, 194, 253,  54,  14,
	109, 226,  71,  17, 161,  93, 186,  87, 244, 138,  20,  52, 123, 251,  26,  36,
	 17,  46,  52, 231, 232,  76,  31, 221,  84,  37, 216, 165, 212, 106, 197, 242,
	 98,  43,  39, 175, 254, 145, 190,  84, 118, 222, 187, 136, 120, 163, 236, 249,
};

static int d64_prndindex;	// P_Random
static int d64_rndindex;	// M_Random

int D64_Random()
{
	d64_prndindex = (d64_prndindex + 1) & 0xff;
	return D64RndTable[d64_prndindex];
}

int D64_MRandom()
{
	d64_rndindex = (d64_rndindex + 1) & 0xff;
	return D64RndTable[d64_rndindex];
}

//==========================================================================
//
// D64_PickSound
//
// Kex engine A_Look (14015ac70): sight sounds 27 to 29 give 27 or 28, 30 and
// 31 give 30 or 31; A_Scream (14015c800): death sounds 40 to 42 give 40 or
// 41, 43 and 44 give 43 or 44; each time with P_Random & 1. These pairs are
// the $random sounds of the DOOM 64 SNDINFO; UZDoom would pick them with the
// C library's rand().
//
//==========================================================================

FSoundID D64_PickSound(FSoundID sound)
{
	if (soundEngine == nullptr || !sound.isvalid())
	{
		return sound;
	}
	const sfxinfo_t *sfx = soundEngine->GetSfx(sound);
	if (sfx == nullptr || !sfx->bRandomHeader)
	{
		return sound;
	}
	const FRandomSoundList *list = soundEngine->ResolveRandomSound(const_cast<sfxinfo_t *>(sfx));
	if (list == nullptr || list->Choices.Size() == 0)
	{
		return sound;
	}
	return list->Choices[D64_Random() % list->Choices.Size()];
}

void D64_ClearRandom()
{
	d64_prndindex = d64_rndindex = 0;
}

void D64_SerializeRandom(FSerializer &arc)
{
	arc("d64prndindex", d64_prndindex)
		("d64rndindex", d64_rndindex);
	d64_prndindex &= 0xff;
	d64_rndindex &= 0xff;
}

int D64_RandomTableValue(int index)
{
	return D64RndTable[index & 0xff];
}

int D64_RandomIndex()
{
	return d64_prndindex;
}

int D64_MRandomIndex()
{
	return d64_rndindex;
}

void D64_SetRandomIndex(int index)
{
	d64_prndindex = index & 0xff;
}

DEFINE_ACTION_FUNCTION(AActor, D64Random)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_INT(D64_Random());
}

DEFINE_ACTION_FUNCTION(AActor, D64MRandom)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_INT(D64_MRandom());
}
