/*
** hw_d64pieces.cpp
**
** [UCZDoom] What a view of a DOOM 64 map reaches, as in the Kex engine.
**
**---------------------------------------------------------------------------
**
** Copyright 2027 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Behaviour of the Kex engine (notes in docs/doom64/kex, "Ce que la vue
** atteint"). It walks the nodes of the map from the view and leaves out what
** nearer walls hide (140182310, 140182090, 140181e30). Then it draws, piece by
** piece (a piece is a subsector):
** - the segs in view, one by one, not their whole line (1401854a0);
** - the floor and the ceiling of this piece alone (140186e40);
** - the things whose own piece is reached (14018e2d0), cut by the reached
**   pieces they span (14018dd80, 14018eec0): what is in a piece the view does
**   not reach is not drawn. A one-sided wall does not cut them.
** So nothing of a part of the map that is behind a wall shows above this wall,
** under an open sky. UZDoom draws the whole floor of a sector, whole lines and
** all the things of a sector as soon as one piece of it is reached, and lets
** its sky hide the rest; a DOOM 64 map has no such sky (HWWall::SkyPlane).
**
** And what is reached is drawn, even a part of the map that only one-sided
** lines join to the rest, when they hide nothing (D64_CheckClip). UZDoom never
** draws it (subsector_t::mapsection).
**
** One difference is kept: the Kex engine leaves out a thing whose own piece is
** not reached, even if it stands out from behind a corner. Here, its parts in
** the pieces that are reached are drawn.
**
** The walls are handled by HWDrawInfo::AddLines and HWWall::Process, the
** things by HWSprite::Process.
**
** Written for UZDoom: no code is copied.
**
*/

#include "hw_d64pieces.h"
#include <algorithm>
#include "actor.h"
#include "c_dispatch.h"
#include "d64_view.h"
#include "hw_clock.h"
#include "hw_drawinfo.h"
#include "hw_drawstructs.h"
#include "hw_renderstate.h"
#include "hwrenderer/scene/hw_portal.h"
#include "r_utility.h"

//==========================================================================
//
// Reached by the walk of this view? If UZDoom built the nodes, the level
// loader fills their holes with dummy subsectors: they go with their
// neighbours.
//
//==========================================================================

static bool IsReached(const HWDrawInfo *di, const subsector_t *sub)
{
	if (di->ss_renderflags[sub->Index()] & SSRF_PROCESSED) return true;
	if (!(sub->flags & SSECF_HOLE)) return false;
	for (unsigned i = 0; i < sub->numlines; i++)
	{
		const seg_t *partner = sub->firstline[i].PartnerSeg;
		if (partner && (di->ss_renderflags[partner->Subsector->Index()] & SSRF_PROCESSED)) return true;
	}
	return false;
}

//==========================================================================
//
// D64_DrawReachedFlats
//
// The triangles of the subsectors of a section follow one another in the
// index buffer: the ones in a row are drawn together.
//
//==========================================================================

void D64_DrawReachedFlats(HWDrawInfo *di, FRenderState &state, const FSection *section, int iboindex)
{
	const auto &ranges = di->Level->Doom64FlatRanges;
	unsigned start = 0, count = 0;
	auto draw = [&]()
	{
		if (count == 0) return;
		state.DrawIndexed(DT_Triangles, iboindex + start, count);
		flatvertices += count;
		flatprimitives++;
		count = 0;
	};

	for (auto sub : section->subsectors)
	{
		const FDoom64FlatRange &range = ranges[sub->Index()];
		if (range.count == 0 || !IsReached(di, sub)) continue;
		if (range.start != start + count) draw();
		if (count == 0) start = range.start;
		count += range.count;
	}
	draw();
}

//==========================================================================
//
// D64_FindReachedParts
//
//==========================================================================

struct FD64Picture
{
	const HWDrawInfo *di;
	DVector2 start, delta;
	bool overwalls;			// its own subsector is reached: one-sided walls do not cut it
	TArray<FD64PicturePart> &parts;

	void Add(double from, double to)
	{
		constexpr float MARGIN = 1e-5f;
		FD64PicturePart part = { float(from), float(to) };
		for (unsigned i = parts.Size(); i-- > 0; )
		{
			if (parts[i].start > part.end + MARGIN || parts[i].end < part.start - MARGIN) continue;
			part = { min(part.start, parts[i].start), max(part.end, parts[i].end) };
			parts.Delete(i);
		}
		parts.Push(part);
	}

	// The part in a subsector, which goes on past its one-sided walls.
	void AddOverWalls(const FDoom64Subsector &sub)
	{
		if (sub.numpoints == 0) return;
		const FDoom64OutlinePoint *outline = &di->Level->Doom64Outlines[sub.firstpoint];
		double from = 0, to = 1;
		for (unsigned i = 0; i < sub.numpoints; i++)
		{
			if (outline[i].wall) continue;
			const DVector2 edge = outline[(i + 1) % sub.numpoints].pos - outline[i].pos, off = start - outline[i].pos;
			// how far on its right, which is the inside
			const double d1 = off.X * edge.Y - off.Y * edge.X, d2 = d1 + delta.X * edge.Y - delta.Y * edge.X;
			if (d1 < 0 && d2 < 0) return;
			if (d1 < 0) from = max(from, d1 / (d1 - d2));
			if (d2 < 0) to = min(to, d1 / (d1 - d2));
		}
		if (from < to) Add(from, to);
	}

	void Find(void *node, double from, double to)
	{
		while (!((size_t)node & 1))
		{
			const node_t *bsp = (const node_t *)node;
			const double d1 = D64_SideOfNode(bsp, start + delta * from), d2 = D64_SideOfNode(bsp, start + delta * to);
			const int side1 = d1 > 0, side2 = d2 > 0;
			if (side1 != side2)
			{
				const double middle = from + (to - from) * d1 / (d1 - d2);
				Find(bsp->children[side1], from, middle);
				from = middle;
			}
			node = bsp->children[side2];
		}

		const subsector_t *sub = (const subsector_t *)((uint8_t *)node - 1);
		if (!IsReached(di, sub)) return;
		Add(from, to);
		const unsigned num = sub->Index();
		if (overwalls && num < di->Level->Doom64Subsectors.Size()) AddOverWalls(di->Level->Doom64Subsectors[num]);
	}
};

void D64_FindReachedParts(const HWDrawInfo *di, const AActor *thing, const DVector2 &start, const DVector2 &end, TArray<FD64PicturePart> &parts)
{
	parts.Clear();
	FD64Picture picture = { di, start, end - start, D64_OwnNodes(di->Level) && IsReached(di, thing->subsector), parts };
	if (di->Level->nodes.Size() == 0) picture.Add(0, 1);
	else picture.Find(di->Level->HeadNode(), 0, 1);
}

//==========================================================================
//
// d64_pieces [frames]: writes what the next frames reach to the log, one line
// per frame, to compare it with the rule of the Kex engine replayed from the
// map data. The view (place in 1/65536 of a unit, binary angles of its
// direction and of the two limits of its sides), then each subsector with
// its segs in view.
//
//==========================================================================

static int ListedFrames;
static TArray<unsigned> ListedSegs;

CCMD(d64_pieces)
{
	ListedFrames = argv.argc() > 1 ? atoi(argv[1]) : 1;
	ListedSegs.Clear();
}

bool D64_ListsPieces()
{
	return ListedFrames > 0;
}

void D64_ListSeg(unsigned num)
{
	ListedSegs.Push(num);
}

void D64_ListPieces(const HWDrawInfo *di)
{
	const FLevelLocals *Level = di->Level;
	const auto &vp = di->Viewpoint;
	if (di->mCurrentPortal == nullptr && D64_OwnNodes(Level))
	{
		const double fov = vp.FieldOfView.Degrees(), aspect = r_viewwindow.WidescreenRatio;
		FString text;
		text.Format("D64PIECES %s %d %d %u %u %u:", Level->MapName.GetChars(), FLOAT2FIXED(vp.Pos.X), FLOAT2FIXED(vp.Pos.Y), vp.Angles.Yaw.BAMs(),
			DAngle::fromDeg(D64_PictureAngle(fov, aspect, vp.HWAngles.Pitch.Degrees()) + 1).BAMs(), DAngle::fromDeg(D64_ViewAngle(fov, aspect)).BAMs());
		std::sort(ListedSegs.begin(), ListedSegs.end());
		unsigned next = 0;
		for (unsigned i = 0; i + 1 < Level->Doom64SegStarts.Size(); i++)
		{
			if (!(di->ss_renderflags[i] & SSRF_PROCESSED)) continue;
			text.AppendFormat(" %u", i);
			while (next < ListedSegs.Size() && ListedSegs[next] < Level->Doom64SegStarts[i + 1]) text.AppendFormat("/%u", ListedSegs[next++] - Level->Doom64SegStarts[i]);
		}
		Printf(PRINT_LOG, "%s\n", text.GetChars());
		ListedFrames--;
	}
	ListedSegs.Clear();
}
