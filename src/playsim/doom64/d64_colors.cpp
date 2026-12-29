/*
** d64_colors.cpp
**
** [UCZDoom] DOOM 64 sector and wall colours.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour reproduced from the DOOM 64 Kex engine (observed, see
** docs/doom64/specs.md, section 12, and docs/doom64/kex/kex-notes.md) and
** DOOM64-RE:
**
** - Light table: entries 0-255 are greys, the next ones the colours of the
**   map's LIGHTS lump. The brightness setting scales them by
**   (brightness + 100) / 100: greys directly, colours through their HSV
**   value (capped at 1).
** - Each sector has 5 entries: floor, ceiling, things, upper wall and lower
**   wall. Walls of lines without BLENDING take the things colour; with
**   BLENDING they go from the upper colour at the ceiling to the lower
**   colour at the floor of the front sector, or only over their section
**   with BLENDFULLTOP / BLENDFULLBOTTOM (INVERSEBLEND flips the upper one).
**
** These map onto UZDoom's sector colours (SpecialColors) and per-section
** wall colours (side_t::part), which the hardware renderer multiplies with
** the textures, as the Kex shader does.
**
** Light amplification visor: the Kex engine gives the console player's
** pickup a light factor of 300 (14015de30) and uses the greater of it and the
** brightness setting, plus 100 (140160b30): 400 % by default instead of 150 %.
** Once the visor runs out, the factor drops by 4 each tic (player think,
** 14017f4c0). DOOM64-RE uses the greater of brightness + 100 and the factor,
** and lowers it during the last 120 tics. The visor (doom64items.zs) sets the
** factor with D64SetInfraredFactor; a new map starts without it.
**
** Display brightness: the Kex engine also brightens the whole 3D view with
** its r_brightness setting (0 to 2, default 1): a full screen grey of
** min(r, 1) blended as screen colour * grey + screen colour, then a second
** one of r - 1 above 1. By default the view is thus twice as bright.
**
*/

#include "d64_colors.h"
#include "d64_defs.h"
#include "d64_lights.h"
#include "d64_view.h"
#include "c_cvars.h"
#include "g_levellocals.h"
#include "g_mapinfo.h"
#include "gi.h"
#include "renderstyle.h"
#include "v_2ddrawer.h"
#include "serializer.h"
#include "dthinker.h"
#include "actor.h"
#include "d_player.h"
#include "d_main.h"
#include "vm.h"

// The light amplification visor's factor (0 without the visor).
static int D64InfraredFactor;

// Same range and default as the Kex engine's g_brightness.
CUSTOM_CVAR(Int, d64_brightness, 50, CVAR_ARCHIVE | CVAR_NOINITCALL)
{
	if (self < 0) self = 0;
	else if (self > 100) self = 100;
	else
	{
		for (auto Level : AllLevels())
		{
			if (Level->maptype == MAPTYPE_DOOM64) D64_UpdateColors(Level);
		}
	}
}

// Same range and default as the Kex engine's r_brightness.
CVAR(Float, d64_displaybrightness, 1.f, CVAR_ARCHIVE)

//==========================================================================
//
// D64_LightColor
//
// Scales a light table entry like the Kex engine: float HSV conversion,
// truncation to integers.
//
//==========================================================================

static PalEntry D64_LightColor(PalEntry base, unsigned index, float factor)
{
	if (index < 256)
	{
		const int v = min(255, int(index * factor));
		return PalEntry(255, v, v, v);
	}

	const float r = base.r / 255.f, g = base.g / 255.f, b = base.b / 255.f;
	const float mx = max(r, max(g, b));
	const float mn = min(r, min(g, b));
	const float eps = 1e-5f;

	float h = 0, s = 0, v = mx;
	if (mx >= eps)
	{
		s = (mx - mn) / mx;
	}
	else
	{
		v = 0;
	}
	if (s >= eps)
	{
		const float d = mx - mn;
		if (r == mx) h = (g - b) / d;
		else if (g == mx) h = 2 + (b - r) / d;
		else h = 4 + (r - g) / d;
		h /= 6;
		if (h < 0) h += 1;
	}

	v = min(v * factor, 1.f);

	float ro, go, bo;
	if (s < eps)
	{
		ro = go = bo = v;
	}
	else
	{
		float hh = h * 360;
		if (hh >= 360) hh -= 360;
		hh /= 60;
		const int i = int(hh);
		const float f = hh - i;
		const float p = (1 - s) * v;
		const float q = (1 - f * s) * v;
		const float t = (1 - (1 - f) * s) * v;
		switch (i)
		{
		case 0:		ro = v; go = t; bo = p; break;
		case 1:		ro = q; go = v; bo = p; break;
		case 2:		ro = p; go = v; bo = t; break;
		case 3:		ro = p; go = q; bo = v; break;
		case 4:		ro = t; go = p; bo = v; break;
		default:	ro = v; go = p; bo = q; break;
		}
	}
	return PalEntry(255, uint8_t(int(ro * 255)), uint8_t(int(go * 255)), uint8_t(int(bo * 255)));
}

//==========================================================================
//
// D64_ApplyColors
//
// Gives the colours shown by the light table to the sectors and to the walls.
//
//==========================================================================

static void D64_ApplyColors(FLevelLocals *Level)
{
	const auto &table = Level->Doom64LightsShown;

	auto sectorColor = [&](const sector_t *sec, int which) -> PalEntry
	{
		const unsigned slot = sec->Index() * D64_NUMSECTORLIGHTS + which;
		if (slot >= Level->Doom64SectorLights.Size()) return PalEntry(255, 255, 255, 255);
		const unsigned index = Level->Doom64SectorLights[slot];
		return index < table.Size() ? table[index] : PalEntry(255, 255, 255, 255);
	};

	for (auto &sec : Level->sectors)
	{
		sec.SpecialColors[sector_t::floor] = sectorColor(&sec, D64_LIGHT_FLOOR);
		sec.SpecialColors[sector_t::ceiling] = sectorColor(&sec, D64_LIGHT_CEILING);
		sec.SpecialColors[sector_t::sprites] = sectorColor(&sec, D64_LIGHT_THING);
		sec.SpecialColors[sector_t::walltop] = sectorColor(&sec, D64_LIGHT_UPPERWALL);
		sec.SpecialColors[sector_t::wallbottom] = sectorColor(&sec, D64_LIGHT_LOWERWALL);
	}

	const int partflags = side_t::part::UseOwnSpecialColors | side_t::part::ClampGradient | side_t::part::FlipGradient;
	for (unsigned i = 0; i < Level->lines.Size(); i++)
	{
		const uint32_t flags = i < Level->Doom64LineFlags.Size() ? Level->Doom64LineFlags[i] : 0;
		for (auto side : Level->lines[i].sidedef)
		{
			if (side == nullptr) continue;
			const sector_t *sec = side->sector;
			for (int tier = side_t::top; tier <= side_t::bottom; tier++) side->ChangeTextureFlags(tier, partflags, 0);

			if (!(flags & D64_ML_BLENDING))
			{
				// One colour for the whole wall: the things colour.
				const PalEntry thing = sectorColor(sec, D64_LIGHT_THING);
				for (int tier = side_t::top; tier <= side_t::bottom; tier++)
				{
					side->SetSpecialColor(tier, 0, thing);
					side->SetSpecialColor(tier, 1, thing);
				}
				continue;
			}

			// The sector gradient (walltop / wallbottom) unless the section has its own.
			const PalEntry upper = sectorColor(sec, D64_LIGHT_UPPERWALL);
			const PalEntry lower = sectorColor(sec, D64_LIGHT_LOWERWALL);
			if (flags & D64_ML_BLENDFULLTOP)
			{
				side->SetSpecialColor(side_t::top, 0, upper);
				side->SetSpecialColor(side_t::top, 1, lower);
				side->ChangeTextureFlags(side_t::top, 0, side_t::part::ClampGradient | ((flags & D64_ML_INVERSEBLEND) ? side_t::part::FlipGradient : 0));
			}
			if (flags & D64_ML_BLENDFULLBOTTOM)
			{
				side->SetSpecialColor(side_t::bottom, 0, upper);
				side->SetSpecialColor(side_t::bottom, 1, lower);
				side->ChangeTextureFlags(side_t::bottom, 0, side_t::part::ClampGradient);
			}
			side->Flags |= WALLF_EXTCOLOR;
		}
	}
}

//==========================================================================
//
// D64_UpdateColors / D64_RefreshColors
//
// As in the Kex engine, each light of the table has three colours: the base,
// the one set by the light factor of the map and the one shown. A new factor
// (140160a00) sets the last two from the base; a colour that turns into
// another (d64_lights.cpp) only changes the one it shows until it is done.
//
//==========================================================================

void D64_UpdateColors(FLevelLocals *Level, float percent)
{
	if (percent < 0) percent = float(max<int>(d64_brightness, D64InfraredFactor) + 100);
	const float factor = percent / 100.f;
	const auto &base = Level->Doom64Lights;

	auto &set = Level->Doom64LightsSet;
	set.Resize(base.Size());
	for (unsigned i = 0; i < base.Size(); i++)
	{
		set[i] = D64_LightColor(base[i], i, factor);
	}
	Level->Doom64LightsShown = set;
	D64_ApplyColors(Level);
}

void D64_RefreshColors(FLevelLocals *Level)
{
	if (Level->maptype != MAPTYPE_DOOM64 || !Level->Doom64ColorsDirty) return;
	Level->Doom64ColorsDirty = false;
	D64_ApplyColors(Level);
}

//==========================================================================
//
// Fade-in at the beginning of a map
//
// The light factor starts from 0 and grows by 2 each tic up to the
// brightness setting + 100: about 2.5 seconds with the default setting.
// Kex engine (thinker 140160990, started with the map by 14017eb30, not
// when a saved game is loaded). Like the Kex engine, Doom64EX and DZDoom,
// the fade stops at its last step below the setting's factor (2 lower)
// without applying it; changing the brightness setting applies it.
// DOOM64-RE applies the final factor.
//
// It runs with the lights, before the colours that turn into others (it is
// there first): they show over it, as in the Kex engine.
//
//==========================================================================

class DDoom64FadeIn : public DThinker
{
	DECLARE_CLASS(DDoom64FadeIn, DThinker)
public:
	static const int DEFAULT_STAT = STAT_LIGHT;

	void Construct()
	{
		m_Factor = 0;
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("factor", m_Factor);
	}

	void Tick() override
	{
		m_Factor += 2;
		if (m_Factor < d64_brightness + 100)
		{
			D64_UpdateColors(Level, m_Factor);
			return;
		}
		Destroy();
	}

	float m_Factor;
};

IMPLEMENT_CLASS(DDoom64FadeIn, false, false)

// Colours of a loaded game: with the light factor of the fade-in if it still runs, and the colours
// that were turning into others.
void D64_RestoreColors(FLevelLocals *Level)
{
	auto it = Level->GetThinkerIterator<DDoom64FadeIn>();
	DDoom64FadeIn *fade = it.Next();
	D64_UpdateColors(Level, fade != nullptr ? fade->m_Factor : -1.f);
	D64_ShowLightMorphs(Level);
	D64_ApplyColors(Level);
}

void D64_StartFadeIn(FLevelLocals *Level)
{
	D64InfraredFactor = 0;
	Level->CreateThinker<DDoom64FadeIn>();
	D64_UpdateColors(Level, 0);
}

//==========================================================================
//
// D64SetInfraredFactor
//
// Sets the light amplification visor's factor (0 to stop it) and updates the
// colours of the map if it changed.
//
//==========================================================================

DEFINE_ACTION_FUNCTION(AActor, D64SetInfraredFactor)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(factor);

	factor = max(factor, 0);
	if (factor != D64InfraredFactor)
	{
		D64InfraredFactor = factor;
		if (self->Level->maptype == MAPTYPE_DOOM64)
		{
			D64_UpdateColors(self->Level);
		}
	}
	return 0;
}

//==========================================================================
//
// D64_FlashColor
//
// The Kex engine adds a colour to the scene it draws (walls, switch plates,
// floors, sprites with the Unmaker's laser, and the weapon, not the sky), in
// its scene shader after the colour and before the fog: texel x colour +
// flash. It is chosen each tic by 140197240 from the player's state
// (PlayerPawn.D64FlashColor in ZScript).
//
//==========================================================================

PalEntry D64_FlashColor(player_t *player)
{
	if (player == nullptr || player->mo == nullptr || !(player->mo->flags9 & MF9_D64PHYSICS)) return 0;

	// No flash while the view comes from a camera (Kex engine 140197240, player flag 0x10).
	if (D64_ViewFromCamera(player)) return 0;

	PalEntry color = 0;
	IFVM(PlayerPawn, D64FlashColor)
	{
		color = CallVM<int>(func, player->mo);
	}
	if ((color.d & 0xffffff) == 0) return 0;
	return PalEntry(255, color.r, color.g, color.b);
}

//==========================================================================
//
// D64_DrawFlash
//
// The software renderer has no shader to add the flash before the fog: there,
// an additive layer over the view, before the display brightness, which
// brightens it too as in the Kex engine.
//
//==========================================================================

void D64_DrawFlash(F2DDrawer *drawer, player_t *player)
{
	if (V_IsHardwareRenderer()) return;	// added by the shader (D64SceneFlash)

	const PalEntry color = D64_FlashColor(player);
	if ((color.d & 0xffffff) == 0) return;

	drawer->AddColorOnlyQuad(0, 0, drawer->GetWidth(), drawer->GetHeight(), color, &LegacyRenderStyles[STYLE_Add]);
}

//==========================================================================
//
// D64_DrawDisplayBrightness
//
//==========================================================================

void D64_DrawDisplayBrightness(F2DDrawer *drawer, player_t *player)
{
	if (!(gameinfo.flags & GI_DOOM64)) return;

	float amount = clamp<float>(d64_displaybrightness, 0.f, 2.f);

	// Not while the invulnerability's grey flash is shown (Kex engine 14018a490: the player's
	// invulnerability counter must be under 62 with bit 8 clear): the view is then the scene
	// plus the grey, washed out but readable.
	if (player != nullptr && player->mo != nullptr)
	{
		IFVM(PlayerPawn, D64InvulnerabilityFlash)
		{
			if (CallVM<int>(func, player->mo)) amount = 0;
		}
	}


	FRenderStyle style;
	style.BlendOp = STYLEOP_Add;
	style.SrcAlpha = STYLEALPHA_DstCol;
	style.DestAlpha = STYLEALPHA_One;
	style.Flags = 0;

	while (amount > 0)
	{
		const int grey = int(min(amount, 1.f) * 255);
		drawer->AddColorOnlyQuad(0, 0, drawer->GetWidth(), drawer->GetHeight(), PalEntry(255, grey, grey, grey), &style);
		amount -= 1.f;
	}

	// The picture of UZDoom can hold more than white. That of the Kex engine cannot: what is drawn
	// over it, such as the darker picture behind the menus, starts from white. (Where a driver does
	// not know this operation, the factors leave the picture as it is.)
	style.BlendOp = STYLEOP_Min;
	style.SrcAlpha = STYLEALPHA_Zero;
	style.DestAlpha = STYLEALPHA_One;
	drawer->AddColorOnlyQuad(0, 0, drawer->GetWidth(), drawer->GetHeight(), PalEntry(255, 255, 255, 255), &style);
}
