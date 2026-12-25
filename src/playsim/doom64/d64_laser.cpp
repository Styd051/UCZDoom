/*
** d64_laser.cpp
**
** [UCZDoom] The laser of the DOOM 64 Unmaker.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Observed in the Kex engine (docs/doom64/kex/kex-notes.md, "Armes du joueur,
** cinquième partie"), as in DOOM64-RE (P_LaserCrossBSP, T_LaserThinker):
** - A_FireLaser (140168b00) makes each laser go from 30 units ahead of the
**   shooter, 40 units up, to where its shot stopped;
** - 140167ba0 cuts it along the partition lines of the BSP, so that each piece
**   lies in one subsector, and puts a marker at the middle of each piece (map
**   thing type 24, doomednum 90, flag 0x10000000: the renderer draws the piece
**   for it, 14018e8d0); a thing of type 28 marks the end;
** - its thinker (kexDoomThinkerLaser, 140168a70) adds 64 to the count of the
**   first piece every tic and moves its start 32 units along the shot; once
**   the count reaches the length of the piece, the piece and its marker go and
**   the next piece starts; after the last one, the end fades out (24 a tic).
** The pieces keep the 16.16 fixed point numbers of the Kex engine. UZDoom
** rebuilds the nodes of the maps, so the cuts are not exactly those of the Kex
** engine, which uses the nodes stored in the map.
**
*/

#include <cmath>

#include "d64_laser.h"
#include "actor.h"
#include "dthinker.h"
#include "g_levellocals.h"
#include "m_fixed.h"
#include "r_defs.h"
#include "serializer.h"
#include "vm.h"

struct D64LaserSegment
{
	fixed_t x1, y1, z1;		// start, moving
	fixed_t x2, y2, z2;		// end
	fixed_t sx, sy, sz;		// move of the start each tic
	int dist, distmax;
	TObjPtr<AActor*> marker;
};

FSerializer &Serialize(FSerializer &arc, const char *key, D64LaserSegment &seg, D64LaserSegment *def)
{
	if (arc.BeginObject(key))
	{
		arc("x1", seg.x1)("y1", seg.y1)("z1", seg.z1)
			("x2", seg.x2)("y2", seg.y2)("z2", seg.z2)
			("sx", seg.sx)("sy", seg.sy)("sz", seg.sz)
			("dist", seg.dist)("distmax", seg.distmax)
			("marker", seg.marker)
			.EndObject();
	}
	return arc;
}

//==========================================================================
//
// DDoom64Laser
//
//==========================================================================

class DDoom64Laser : public DThinker
{
	DECLARE_CLASS(DDoom64Laser, DThinker)
	HAS_OBJECT_POINTERS
public:
	TArray<D64LaserSegment> Segments;	// in order from the start; the first one shrinks
	TObjPtr<AActor*> Puff;				// what marks the end

	void Construct()
	{
		Puff = nullptr;
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("segments", Segments)("puff", Puff);
	}

	size_t PropagateMark() override
	{
		for (auto &seg : Segments)
		{
			GC::Mark(seg.marker);
		}
		return Segments.Size() * sizeof(D64LaserSegment) + Super::PropagateMark();
	}

	void Tick() override;
};

IMPLEMENT_CLASS(DDoom64Laser, false, true)

IMPLEMENT_POINTERS_START(DDoom64Laser)
	IMPLEMENT_POINTER(Puff)
IMPLEMENT_POINTERS_END

// A_D64Fade of doom64shared.zs: the fade of the Kex engine (P_FadeMobj 140164140).
static void D64_FadeThing(AActor *mo, int amount, int alpha)
{
	static VMFunction *func = nullptr;
	if (func == nullptr)
	{
		PClass::FindFunction(&func, NAME_Actor, FName("A_D64Fade"));
	}
	if (func != nullptr)
	{
		VMValue params[] = { mo, amount, alpha };
		VMCall(func, params, 3, nullptr, 0);
	}
}

void DDoom64Laser::Tick()
{
	if (Segments.Size() == 0)
	{
		Destroy();
		return;
	}
	D64LaserSegment &seg = Segments[0];
	seg.dist += 64;
	if (seg.dist < seg.distmax)
	{
		seg.x1 += seg.sx;
		seg.y1 += seg.sy;
		seg.z1 += seg.sz;
		return;
	}
	AActor *marker = seg.marker;
	Segments.Delete(0);
	if (Segments.Size() == 0)
	{
		AActor *puff = Puff;
		Destroy();
		if (puff != nullptr)
		{
			D64_FadeThing(puff, -24, 0);
		}
	}
	if (marker != nullptr)
	{
		marker->Destroy();
	}
}

//==========================================================================
//
// D64_LaserCrossBSP: 140167ba0, DOOM64-RE's P_LaserCrossBSP. The pieces are
// built as a list (next: index of the following piece, -1 at the end).
//
//==========================================================================

struct D64LaserBuild
{
	TArray<D64LaserSegment> pieces;
	TArray<int> next;
};

static void D64_LaserCrossBSP(FLevelLocals *Level, void *bspnode, D64LaserBuild &build, int index, PClassActor *markertype)
{
	while (bspnode != nullptr && !((size_t)bspnode & 1))
	{
		const node_t *node = (const node_t *)bspnode;
		const D64LaserSegment seg = build.pieces[index];
		const int ndx = node->dx / FRACUNIT;
		const int ndy = node->dy / FRACUNIT;
		const int ds1 = ((seg.x1 - node->x) / FRACUNIT) * ndy - ((seg.y1 - node->y) / FRACUNIT) * ndx;
		const int ds2 = ((seg.x2 - node->x) / FRACUNIT) * ndy - ((seg.y2 - node->y) / FRACUNIT) * ndx;
		const int s1 = ds1 < 0;
		const int s2 = ds2 < 0;
		if (s1 == s2)
		{
			bspnode = node->children[s1];
			continue;
		}

		// the piece crosses the partition line: cut it there
		const int frac = int((int64_t(ds1) << FRACBITS) / (int64_t(ds1) - ds2));
		const fixed_t x = ((seg.x2 - seg.x1) >> FRACBITS) * frac + seg.x1;
		const fixed_t y = ((seg.y2 - seg.y1) >> FRACBITS) * frac + seg.y1;
		const fixed_t z = ((seg.z2 - seg.z1) >> FRACBITS) * frac + seg.z1;
		const int dist = int((int64_t(seg.distmax) * frac) >> FRACBITS);

		D64LaserSegment child = seg;
		child.x1 = x;
		child.y1 = y;
		child.z1 = z;
		child.dist = 0;
		child.distmax = seg.distmax - dist;
		child.marker = nullptr;

		D64LaserSegment &first = build.pieces[index];
		first.x2 = x;
		first.y2 = y;
		first.z2 = z;
		first.distmax = dist;

		const int childindex = build.pieces.Push(child);
		build.next.Push(build.next[index]);
		build.next[index] = childindex;

		D64_LaserCrossBSP(Level, node->children[s1], build, index, markertype);
		index = childindex;
		bspnode = node->children[s2];
	}

	// in a subsector: the marker at the middle of the piece
	D64LaserSegment &seg = build.pieces[index];
	const DVector3 middle(
		FIXED2DBL(fixed_t((int64_t(seg.x1) + seg.x2) >> 1)),
		FIXED2DBL(fixed_t((int64_t(seg.y1) + seg.y2) >> 1)),
		FIXED2DBL(fixed_t((int64_t(seg.z1) + seg.z2) >> 1)));
	if (markertype != nullptr)
	{
		seg.marker = Spawn(Level, markertype, middle, ALLOW_REPLACE);
	}
}

//==========================================================================
//
// D64_SpawnLaser
//
//==========================================================================

void D64_SpawnLaser(AActor *shooter, const DVector3 &start, const DVector3 &end, DAngle angle, double slope,
	PClassActor *markertype, PClassActor *pufftype)
{
	FLevelLocals *Level = shooter->Level;

	D64LaserSegment seg;
	seg.x1 = FLOAT2FIXED(start.X);
	seg.y1 = FLOAT2FIXED(start.Y);
	seg.z1 = FLOAT2FIXED(start.Z);
	seg.x2 = FLOAT2FIXED(end.X);
	seg.y2 = FLOAT2FIXED(end.Y);
	seg.z2 = FLOAT2FIXED(end.Z);
	seg.sx = FLOAT2FIXED(angle.Cos() * 32);
	seg.sy = FLOAT2FIXED(angle.Sin() * 32);
	seg.sz = FLOAT2FIXED(slope * 32);
	seg.dist = 0;
	const int dx = (seg.x1 - seg.x2) >> FRACBITS;
	const int dy = (seg.y1 - seg.y2) >> FRACBITS;
	const int dz = (seg.z1 - seg.z2) >> FRACBITS;
	seg.distmax = int(sqrt(double(dx) * dx + double(dy) * dy + double(dz) * dz));
	seg.marker = nullptr;

	D64LaserBuild build;
	build.pieces.Push(seg);
	build.next.Push(-1);
	D64_LaserCrossBSP(Level, Level->HeadNode(), build, 0, markertype);

	auto laser = Level->CreateThinker<DDoom64Laser>();
	for (int i = 0; i >= 0; i = build.next[i])
	{
		laser->Segments.Push(build.pieces[i]);
	}
	if (pufftype != nullptr)
	{
		laser->Puff = Spawn(Level, pufftype, end, ALLOW_REPLACE);
	}
}

//==========================================================================
//
// D64_GetLaserSegment
//
//==========================================================================

bool D64_GetLaserSegment(const AActor *marker, DVector3 &start, DVector3 &end)
{
	auto it = marker->Level->GetThinkerIterator<DDoom64Laser>();
	DDoom64Laser *laser;
	while ((laser = it.Next()) != nullptr)
	{
		for (auto &seg : laser->Segments)
		{
			if (seg.marker.ForceGet() == marker)
			{
				start = DVector3(FIXED2DBL(seg.x1), FIXED2DBL(seg.y1), FIXED2DBL(seg.z1));
				end = DVector3(FIXED2DBL(seg.x2), FIXED2DBL(seg.y2), FIXED2DBL(seg.z2));
				return true;
			}
		}
	}
	return false;
}
