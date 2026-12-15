/*
** hw_d64sky.cpp
**
** [UZDoom-64] The sky of a DOOM 64 map, drawn as the Kex engine does.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (notes in docs/doom64/kex, "Ciels"): the sky
** is not a dome but a background drawn over the whole screen before the
** world, when a sky surface was seen in the last frame (so the void of a
** map shows it too), in a virtual screen 240 rows high and 240 x aspect
** ratio wide, without fog or flash:
** - "void": the base colour over the whole screen;
** - "pic": the picture, rows (128 - height) to 128, repeated 4 times a
**   turn (u = -angle / 90 degrees), 240 x aspect texels across;
** - "backpic": the background picture the same way, down to row 170, with
**   its transparency;
** - "fadeinbackground": the picture again down to row 240, then a black
**   veil and the background picture fitted to the screen height and
**   centred, both with the opacity counted by special 254 (d64_sky.cpp).
** Clouds and thunder (step 5.1b) and fire (step 5.1c) are not drawn yet.
** Written for UZDoom: no code is copied.
**
*/

#include "hw_d64sky.h"
#include "d64_skydefs.h"
#include "flatvertices.h"
#include "g_levellocals.h"
#include "hw_renderstate.h"
#include "texturemanager.h"
#include "v_video.h"
#include "hwrenderer/data/hw_viewpointbuffer.h"
#include "hwrenderer/scene/hw_drawinfo.h"

static constexpr float D64_SKYROWS = 240.f;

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
// A picture repeated across the screen, its bottom on 'row'.
//
//==========================================================================

static void SkyPicture(FRenderState &state, float width, FTextureID texid, float row, double yaw)
{
	auto tex = TexMan.GetGameTexture(texid, true);
	if (tex == nullptr || !tex->isValid()) return;
	const float texwidth = float(tex->GetDisplayWidth());
	const float texheight = float(tex->GetDisplayHeight());

	double u0 = -yaw / 90.;
	u0 -= floor(u0);
	const float u1 = float(u0) + width / texwidth;

	state.SetMaterial(tex, UF_Texture, 0, CLAMP_Y, 0, -1, nullptr);
	SkyQuad(state, 0, row - texheight, width, row, float(u0), 0, u1, 1);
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
	state.SetMaterial(tex, UF_Texture, 0, CLAMP_XY, 0, -1, nullptr);
	SkyQuad(state, x, 0, x + w, h, 0, 0, 1, 1);
	state.ResetColor();
}

//==========================================================================
//
// D64_DrawSky
//
//==========================================================================

bool D64_DrawSky(HWDrawInfo *di, FRenderState &state, bool background)
{
	FLevelLocals *Level = di->Level;
	if (Level->maptype != MAPTYPE_DOOM64) return false;
	const FDoom64SkyDef *sky = D64_FindSkyDef(Level->Doom64SkyIndex);
	if (sky == nullptr) return false;

	if (background)
	{
		// Behind the whole view, only if a sky surface was seen in the last frame.
		if (!Level->Doom64SkyWasVisible) return false;
	}
	else
	{
		// A sky surface is seen: the sky effects tick (D64_SkyTicker).
		Level->Doom64SkyVisible = true;
	}

	// Screen space: the virtual screen of the Kex engine over the 3D view.
	const float width = D64_SKYROWS * float(screen->mSceneViewport.width) / float(max(screen->mSceneViewport.height, 1));
	HWViewpointUniforms vp = di->VPUniforms;
	vp.ViewMatrix.loadIdentity();
	vp.ProjectionMatrix.ortho(0, width, D64_SKYROWS, 0, -1.0f, 1.0f);
	vp.mClipLine.X = -10000000.0f;
	vp.mClipHeightDirection = 0.f;
	vp.CalcDependencies();
	screen->mViewpoints->SetViewpoint(state, &vp);

	state.EnableDepthTest(false);
	state.SetDepthMask(false);
	state.EnableFog(false);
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
	else if (sky->PicTexture.isValid() && !(sky->Flags & D64_SKY_CLOUD))
	{
		SkyPicture(state, width, sky->PicTexture, 128.f, yaw);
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
