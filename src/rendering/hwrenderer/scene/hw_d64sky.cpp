/*
** hw_d64sky.cpp
**
** [UCZDoom] The sky of a DOOM 64 map, drawn as the Kex engine does.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (notes in docs/doom64/kex, "Ciels"): the sky
** is not a dome but a background drawn over the whole screen before the
** world, when a subsector with a sky floor or ceiling was reached in the
** last frame (R_Subsector 140182090; so the void of a map shows it too).
** Sky floors and ceilings are not drawn, and nothing else is: the world is
** drawn over the background, also above a sky ceiling (HWWall::SkyPlane).
** It is drawn in a virtual screen 240 rows high and 240 x aspect ratio
** wide, without fog or flash:
** - "void": the base colour over the whole screen;
** - "pic": the picture, rows (128 - height) to 128, repeated 4 times a
**   turn (u = -angle / 90 degrees), 240 x aspect texels across;
** - "backpic": the background picture the same way, down to row 170, with
**   its transparency;
** - "fadeinbackground": the picture again down to row 240, then a black
**   veil and the background picture fitted to the screen height and
**   centred, both with the opacity counted by special 254 (d64_sky.cpp).
** - "cloud" (14018c0e0, 14018c380): on a plane in perspective (vertical
**   field 74 degrees), from 160 units ahead and 121 up (top of the screen)
**   to 300 ahead on the horizon, 225 x aspect wide at each side, first the
**   gradient from the high colour to the low colour, each doubled (bytes
**   that wrap), then CLOUD times the base colour at the opacity 0x60,
**   1.125 x aspect pictures across and 2 deep, moved by the view angle and
**   by the drift of d64_sky.cpp; lightning changes the gradient colours.
** The Kex engine creates the sky pictures filtered smoothly (mode 2 of
** 1400a23e0, from 140184280), whatever r_filtering says: they use the
** CLAMP_LINEAR samplers.
** - "fire" (14018c8d0): the fire of d64_sky.cpp in greys, over the top
**   half of the screen (rows 0 to 120), 240 x aspect / 64 repeats across,
**   16 a turn (u = -angle / 22.5 degrees), v from 0.01 to 1, times a
**   gradient from the high colour (top) to the low colour (row 120).
** Written for UZDoom: no code is copied.
**
*/

#include "hw_d64sky.h"
#include "d64_sky.h"
#include "d64_skydefs.h"
#include "flatvertices.h"
#include "g_levellocals.h"
#include "hw_renderstate.h"
#include "texturemanager.h"
#include "v_video.h"
#include "hwrenderer/data/hw_viewpointbuffer.h"
#include "hwrenderer/scene/hw_drawinfo.h"

static constexpr float D64_SKYROWS = 240.f;

EXTERN_CVAR(Int, r_distance_cull_type)

//==========================================================================
//
// D64_FarClip
//
// The projection of the Kex engine (140189330) ends at a depth of 3808, as
// the one of the N64 (DOOM64-RE r_main.c, guFrustum): what is farther is not
// drawn, and the sky shows there. The fog is computed on the same 3808
// (SetFog in hw_setcolor.cpp), so both go together: with the distance fog of
// UZDoom instead (r_distance_cull_type 2), there is no limit. Doom64EX has
// none (dglViewFrustum).
//
//==========================================================================

float D64_FarClip(const FLevelLocals *Level)
{
	return Level->maptype == MAPTYPE_DOOM64 && r_distance_cull_type < 2 ? 3808.f : 0.f;
}

//==========================================================================
//
// One rectangle of the virtual screen.
//
//==========================================================================

static void SkyQuad(FRenderState &state, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1)
{
	auto vert = screen->mVertexData->AllocVertices(4);
	auto vp = vert.first;
	vp[0].Set(x0, y0, 0, u0, v0);
	vp[1].Set(x1, y0, 0, u1, v0);
	vp[2].Set(x0, y1, 0, u0, v1);
	vp[3].Set(x1, y1, 0, u1, v1);
	state.Draw(DT_TriangleStrip, vert.second, 4);
}

static void SkyColor(FRenderState &state, float width, PalEntry color, float alpha)
{
	state.EnableTexture(false);
	state.SetColor(color.r / 255.f, color.g / 255.f, color.b / 255.f, alpha);
	SkyQuad(state, 0, 0, width, D64_SKYROWS, 0, 0, 1, 1);
	state.EnableTexture(true);
	state.ResetColor();
}

//==========================================================================
//
// A picture repeated across the screen, its bottom on 'row'. The Kex engine
// (14018be10) and Doom64EX do not show the very top of the picture.
//
//==========================================================================

static constexpr float PICTURE_TOP = 0.006f;

static void SkyPicture(FRenderState &state, float width, FTextureID texid, float row, double yaw)
{
	auto tex = TexMan.GetGameTexture(texid, true);
	if (tex == nullptr || !tex->isValid()) return;
	const float texwidth = float(tex->GetDisplayWidth());
	const float texheight = float(tex->GetDisplayHeight());

	double u0 = -yaw / 90.;
	u0 -= floor(u0);
	const float u1 = float(u0) + width / texwidth;

	state.SetMaterial(tex, UF_Texture, 0, CLAMP_LINEAR_Y, 0, -1, nullptr);
	SkyQuad(state, 0, row - texheight, width, row, float(u0), PICTURE_TOP, u1, 1);
}

//==========================================================================
//
// A picture fitted to the screen, keeping its proportions: as high as the
// screen and centred, or as wide as the screen at the top.
//
//==========================================================================

static void SkyFittedPicture(FRenderState &state, float width, FTextureID texid, float alpha)
{
	auto tex = TexMan.GetGameTexture(texid, true);
	if (tex == nullptr || !tex->isValid()) return;
	const float texwidth = float(tex->GetDisplayWidth());
	const float texheight = float(tex->GetDisplayHeight());

	float w = width, h = D64_SKYROWS;
	if (width / D64_SKYROWS <= texwidth / texheight) h = width * texheight / texwidth;
	else w = D64_SKYROWS * texwidth / texheight;
	const float x = (width - w) * 0.5f;

	state.SetColor(1.f, 1.f, 1.f, alpha);
	state.SetMaterial(tex, UF_Texture, 0, CLAMP_LINEAR_XY, 0, -1, nullptr);
	SkyQuad(state, x, 0, x + w, h, 0, 0, 1, 1);
	state.ResetColor();
}

//==========================================================================
//
// A gradient between two heights for the next textured draw. Without
// EnableGradient, the OpenGL and GLES renderers do not send it.
//
//==========================================================================

static void StartGradient(FRenderState &state, PalEntry high, PalEntry low, float highpos, float lowpos)
{
	state.EnableGradient(true);
	state.SetObjectColor(high);
	state.SetObjectColor2(low);
	state.SetGradientPlanes(FVector4(0, 0, 1, highpos), FVector4(0, 0, 1, lowpos));
}

static void EndGradient(FRenderState &state)
{
	state.EnableGradient(false);
	state.SetObjectColor(0xffffffff);
	state.SetObjectColor2(0);
}

//==========================================================================
//
// The viewpoint of the virtual screen.
//
//==========================================================================

static void SkyScreenView(HWDrawInfo *di, FRenderState &state, float width)
{
	HWViewpointUniforms vp = di->VPUniforms;
	vp.ViewMatrix.loadIdentity();
	vp.ProjectionMatrix.ortho(0, width, D64_SKYROWS, 0, -1.0f, 1.0f);
	vp.mClipLine.X = -10000000.0f;
	vp.mClipHeightDirection = 0.f;
	vp.mFarClip = 0.f;
	vp.CalcDependencies();
	screen->mViewpoints->SetViewpoint(state, &vp);
}

//==========================================================================
//
// The cloudy sky: gradient, then clouds, on the same plane in perspective.
// The Kex engine builds it at (x, -160, 121) and (x, -300, 0) and turns it
// by pi and -pi/2: in view space (y up, looking down -z), the far edge is
// at height 0, 300 ahead, the near edge at height 121, 160 ahead.
//
//==========================================================================

static PalEntry DoubledColor(PalEntry c)
{
	return PalEntry(255, uint8_t(c.r * 2), uint8_t(c.g * 2), uint8_t(c.b * 2));
}

static void SkyCloudPlane(FRenderState &state, float aspect, float u0, float v0)
{
	const float x = 225.f * aspect;
	const float u1 = u0 + 1.125f * aspect;
	const float v1 = v0 + 2.f;
	auto vert = screen->mVertexData->AllocVertices(4);
	auto vp = vert.first;
	// The texture runs from right to left on the screen, as in the Kex engine.
	vp[0].Set(-x, 121.f, -160.f, u1, v0);
	vp[1].Set(x, 121.f, -160.f, u0, v0);
	vp[2].Set(-x, 0.f, -300.f, u1, v1);
	vp[3].Set(x, 0.f, -300.f, u0, v1);
	state.Draw(DT_TriangleStrip, vert.second, 4);
}

static void SkyClouds(HWDrawInfo *di, FRenderState &state, const FDoom64SkyDef *sky, float aspect)
{
	auto tex = TexMan.GetGameTexture(sky->PicTexture, true);
	if (tex == nullptr || !tex->isValid()) return;
	FLevelLocals *Level = di->Level;

	HWViewpointUniforms vp = di->VPUniforms;
	vp.ViewMatrix.loadIdentity();
	vp.ProjectionMatrix.perspective(74.f, aspect, 0.1f, 1000.f);
	vp.mClipLine.X = -10000000.0f;
	vp.mClipHeightDirection = 0.f;
	vp.mFarClip = 0.f;
	vp.CalcDependencies();
	screen->mViewpoints->SetViewpoint(state, &vp);

	float offx, offy;
	D64_GetCloudOffsets(offx, offy);
	const unsigned fineangle = unsigned(di->Viewpoint.Angles.Yaw.BAMs()) >> 19;
	const float u0 = 2.f * fineangle / 8192.f - offx;

	// Gradient: high colour at the near edge (height 121), low colour on the horizon (height 0).
	// The shader without a texture (func_notexture.fp) only knows the first colour: the picture is
	// drawn as a white stencil, without blending, so that getTexel applies both.
	state.SetMaterial(tex, UF_Texture, 0, CLAMP_LINEAR, 0, -1, nullptr);
	state.SetTextureMode(TM_STENCIL);
	state.SetRenderStyle(STYLE_Source);
	StartGradient(state, DoubledColor(Level->Doom64SkyHigh), DoubledColor(Level->Doom64SkyLow), 121.f, 0);
	SkyCloudPlane(state, aspect, u0, offy);
	EndGradient(state);
	state.SetRenderStyle(STYLE_Translucent);
	state.SetTextureMode(TM_NORMAL);

	// Clouds: CLOUD times the base colour, at the opacity 0x60 over the gradient.
	const PalEntry base = sky->BaseColor;
	state.SetColor(base.r / 255.f, base.g / 255.f, base.b / 255.f, 0x60 / 255.f);
	SkyCloudPlane(state, aspect, u0, offy);
	state.ResetColor();
}

//==========================================================================
//
// The burning sky: the texture D64FIRE, sent again to the GPU at the start
// of each frame after the fire moved (D64_RefreshSkyTextures).
//
//==========================================================================

static FTextureID D64FireTexture()
{
	return TexMan.CheckForTexture("D64FIRE", ETextureType::Override);
}

void D64_RefreshSkyTextures()
{
	if (!D64_TakeFireChanged()) return;
	auto tex = TexMan.GetGameTexture(D64FireTexture(), false);
	if (tex != nullptr) tex->CleanHardwareData();
}

static void SkyFire(FRenderState &state, float width, const FDoom64SkyDef *sky, double yaw)
{
	auto tex = TexMan.GetGameTexture(D64FireTexture(), false);
	if (tex == nullptr || !tex->isValid()) return;

	double u0 = -yaw / 22.5;
	u0 -= floor(u0);

	StartGradient(state, sky->HighColor, PalEntry(255, sky->LowColor.r, sky->LowColor.g, sky->LowColor.b), 0, D64_SKYROWS / 2);
	state.SetMaterial(tex, UF_Texture, 0, CLAMP_LINEAR_Y, 0, -1, nullptr);
	SkyQuad(state, 0, 0, width, D64_SKYROWS / 2, float(u0), 0.01f, float(u0) + width / 64.f, 1.f);
	EndGradient(state);
}

//==========================================================================
//
// D64_DrawSky
//
//==========================================================================

bool D64_DrawSky(HWDrawInfo *di, FRenderState &state)
{
	FLevelLocals *Level = di->Level;
	if (Level->maptype != MAPTYPE_DOOM64) return false;
	const FDoom64SkyDef *sky = D64_FindSkyDef(Level->Doom64SkyIndex);
	if (sky == nullptr) return false;

	// Behind the whole view, only if a subsector with a sky floor or ceiling was reached in the
	// last frame (HWDrawInfo::DoSubsector; the sky effects tick then too, D64_SkyTicker).
	if (!Level->Doom64SkyWasVisible) return false;

	// Screen space: the virtual screen of the Kex engine over the 3D view.
	const float aspect = float(screen->mSceneViewport.width) / float(max(screen->mSceneViewport.height, 1));
	const float width = D64_SKYROWS * aspect;
	SkyScreenView(di, state, width);

	state.EnableDepthTest(false);
	state.SetDepthMask(false);
	state.EnableFog(false);
	state.SetD64Flash(0);	// no screen flash on the sky either (its own shader in the Kex engine)
	state.SetD64Filter(false);	// nor the 3-point filter of the world: the sky is smoothed (CLAMP_LINEAR...)
	state.SetObjectColor(0xffffffff);
	state.SetObjectColor2(0);
	state.SetAddColor(0);
	state.SetTextureMode(TM_NORMAL);
	state.SetRenderStyle(STYLE_Translucent);
	state.AlphaFunc(Alpha_GEqual, 0.f);
	state.SetVertexBuffer(screen->mVertexData);

	const double yaw = di->Viewpoint.Angles.Yaw.Degrees();

	// The Kex engine draws on a screen cleared to black.
	SkyColor(state, width, 0, 1.f);

	if (sky->Flags & D64_SKY_VOID)
	{
		SkyColor(state, width, sky->BaseColor, 1.f);
	}
	else if (sky->PicTexture.isValid())
	{
		if (sky->Flags & D64_SKY_CLOUD)
		{
			SkyClouds(di, state, sky, aspect);
			SkyScreenView(di, state, width);
		}
		else
		{
			SkyPicture(state, width, sky->PicTexture, 128.f, yaw);
		}
	}

	if (sky->Flags & D64_SKY_FIRE)
	{
		SkyFire(state, width, sky, yaw);
	}

	if (sky->BackPicTexture.isValid())
	{
		if (sky->Flags & D64_SKY_FADEINBACKGROUND)
		{
			SkyPicture(state, width, sky->PicTexture, 240.f, yaw);
			const float alpha = Level->Doom64SkyFade / 255.f;
			SkyColor(state, width, 0, alpha);
			SkyFittedPicture(state, width, sky->BackPicTexture, alpha);
		}
		else if (sky->Flags & D64_SKY_BACKPIC)
		{
			SkyPicture(state, width, sky->BackPicTexture, 170.f, yaw);
		}
	}

	screen->mViewpoints->Bind(state, di->vpIndex);
	state.EnableDepthTest(true);
	state.SetDepthMask(true);
	state.ResetColor();
	return true;
}
