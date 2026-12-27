/*
** d64_switches.cpp
**
** [UCZDoom] DOOM 64 switches.
**
** In DOOM 64, the flags of a line say which texture of its front side is a
** switch: SWITCHX02 the upper one, SWITCHX04 the lower one, both the middle
** one. The switch texture is the neighbour of the current one in the
** texture list (index ^ 1, counted from the first "SWX" texture), and a
** repeatable switch comes back after 15 tics. Behaviour of the Kex engine
** and DOOM64-RE (docs/doom64/kex/kex-notes.md, "Specials de base"). The Kex
** engine clears the following entries of its button list when a button
** comes back, so that other pressed switches may stay on; this follows
** DOOM64-RE instead, where every switch comes back. Written for UZDoom: no
** code is copied.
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

#include "doomdef.h"
#include "p_local.h"
#include "s_sound.h"
#include "serializer_doom.h"
#include "g_levellocals.h"
#include "d64_copies.h"
#include "d64_defs.h"
#include "d64_sound.h"
#include "d64_switches.h"
#include "d64_textures.h"

static constexpr int D64_BUTTONTIME = 15;		// tics before a repeatable switch comes back

static const char *const D64_SND_SWITCH = "switches/normbutn";
static const char *const D64_SND_EXITSWITCH = "switches/exitbutn";

//==========================================================================
//
// A pressed repeatable switch, waiting to come back.
//
//==========================================================================

class DDoom64Button : public DThinker
{
	DECLARE_CLASS(DDoom64Button, DThinker)
public:
	void Construct(side_t *side, int part, FTextureID texture)
	{
		m_Side = side;
		m_Part = part;
		m_Texture = texture;
		m_Timer = D64_BUTTONTIME;
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("side", m_Side)
			("part", m_Part)
			("texture", m_Texture)
			("timer", m_Timer);
	}

	void Tick() override
	{
		if (--m_Timer > 0) return;
		const int index = Doom64Textures.IndexOf(m_Texture);
		if (index >= 0) D64_SetSideTexture(m_Side, m_Part, (unsigned)index);
		else m_Side->SetTexture(m_Part, m_Texture);
		S_Sound(m_Side->linedef->frontsector, CHAN_AUTO, 0, S_FindSound(D64_SND_SWITCH), 1, ATTN_NORM);
		Destroy();
	}

	side_t *m_Side;
	int m_Part;
	FTextureID m_Texture;	// texture to put back
	int m_Timer;
};

IMPLEMENT_CLASS(DDoom64Button, false, false)

//==========================================================================
//
// D64_IsDoom64Line
//
//==========================================================================

bool D64_IsDoom64Line(const line_t *line)
{
	return line != nullptr && unsigned(line->Index()) < line->GetLevel()->Doom64LineFlags.Size();
}

//==========================================================================
//
// D64_CheckUseHeight
//
// The centre of the switch plate (docs/doom64/specs.md, section 12) must be
// between the feet of the player and 64 units above them; otherwise the
// player hears "oof". Front side and sectors of the line, as in DOOM64-RE
// (P_CheckUseHeight) and the Kex engine. Monsters are not checked.
//
//==========================================================================

bool D64_CheckUseHeight(AActor *user, line_t *line)
{
	if (user == nullptr || user->player == nullptr) return true;

	const uint32_t d64flags = line->GetLevel()->Doom64LineFlags[line->Index()];
	const double rowoffset = line->sidedef[0]->GetTextureYOffset(side_t::mid);
	double centre;
	switch (d64flags & (D64_ML_SWITCHX08 | D64_ML_CHECKFLOORHEIGHT))
	{
	case D64_ML_SWITCHX08:
		if (line->backsector == nullptr) return true;
		centre = line->backsector->CenterCeiling() + rowoffset + 32;
		break;
	case D64_ML_CHECKFLOORHEIGHT:
		if (line->backsector == nullptr) return true;
		centre = line->backsector->CenterFloor() + rowoffset - 32;
		break;
	case D64_ML_SWITCHX08 | D64_ML_CHECKFLOORHEIGHT:
		centre = line->frontsector->CenterFloor() + rowoffset + 32;
		break;
	default:
		return true;	// no plate
	}

	if (centre >= user->Z() && centre <= user->Z() + 64) return true;
	S_Sound(user, CHAN_VOICE, 0, "*usefail", 1, ATTN_IDLE);
	return false;
}

//==========================================================================
//
// D64_ChangeSwitchTexture
//
//==========================================================================

bool D64_ChangeSwitchTexture(side_t *side, int useAgain)
{
	line_t *line = side->linedef;
	FLevelLocals *Level = line->GetLevel();
	side = line->sidedef[0];	// always the front side

	int part;
	switch (Level->Doom64LineFlags[line->Index()] & (D64_ML_SWITCHX02 | D64_ML_SWITCHX04))
	{
	case D64_ML_SWITCHX02:						part = side_t::top; break;
	case D64_ML_SWITCHX04:						part = side_t::bottom; break;
	case D64_ML_SWITCHX02 | D64_ML_SWITCHX04:	part = side_t::mid; break;
	default:									return false;	// not a switch
	}

	// The texture list entry of the side, even when UZDoom does not draw it (the middle of a
	// two-sided line without DRAWMASKED, whose switch plate still shows it).
	const int index = (int)D64_GetSideTexture(side, part);
	const FTextureID texture = Doom64Textures.Texture(index);
	const int first = Doom64Textures.FirstSwitch();
	if (first < 0) return false;

	D64_SetSideTexture(side, part, unsigned(((index - first) ^ 1) + first));

	// Exits have their own switch sound.
	const int number = line->args[0] & D64_SPECIAL_NUMBER;
	const char *sound = number == 52 || number == 124 ? D64_SND_EXITSWITCH : D64_SND_SWITCH;
	if (D64_PlacesSounds())
	{
		// Like the first DOOM, the Kex engine takes the place of the first button of its list (14017a910), which is
		// set after the sound: a switch is heard from no place, unless another one is about to come back.
		auto iterator = Level->GetThinkerIterator<DDoom64Button>();
		DDoom64Button *first = iterator.Next();
		if (first != nullptr) S_Sound(first->m_Side->linedef->frontsector, CHAN_AUTO, 0, S_FindSound(sound), 1, ATTN_NORM);
		else S_Sound(CHAN_AUTO, CHANF_NONE, S_FindSound(sound), 1, ATTN_NONE);
	}
	else S_Sound(line->frontsector, CHAN_AUTO, 0, S_FindSound(sound), 1, ATTN_NORM);

	// A repeatable switch comes back, except when the special cleared itself
	// (doors that stay open). One button at a time per switch.
	if (useAgain && line->special != 0)
	{
		auto iterator = Level->GetThinkerIterator<DDoom64Button>();
		DDoom64Button *button;
		while ((button = iterator.Next()) != nullptr)
		{
			if (button->m_Side == side) return true;
		}
		Level->CreateThinker<DDoom64Button>(side, part, texture);
	}
	return true;
}
