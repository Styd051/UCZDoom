/*
** hw_d64pieces.h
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
*/

#pragma once

#include "g_levellocals.h"

struct HWDrawInfo;
class FRenderState;

// The level has the nodes of the DOOM 64 map itself (MapLoader::LoadDoom64Nodes), not ones built by UZDoom.
inline bool D64_OwnNodes(const FLevelLocals *Level)
{
	return Level->maptype == MAPTYPE_DOOM64 && Level->Doom64SegStarts.Size() > 0;
}

// Above 0 if the place is on the side of the second child of the node, as in R_PointOnSide, but exact.
inline double D64_SideOfNode(const node_t *node, const DVector2 &pos)
{
	return (pos.Y - FIXED2DBL(node->y)) * FIXED2DBL(node->dx) + (FIXED2DBL(node->x) - pos.X) * FIXED2DBL(node->dy);
}

// Draws the subsectors of a section of floor or ceiling that the view reaches.
void D64_DrawReachedFlats(HWDrawInfo *di, FRenderState &state, const FSection *section, int iboindex);

// A part of the width of a picture, from 0 to 1.
struct FD64PicturePart
{
	float start, end;
};

// The parts to draw of the picture of a thing, which stands from start to end: those in subsectors the view reaches.
void D64_FindReachedParts(const HWDrawInfo *di, const AActor *thing, const DVector2 &start, const DVector2 &end, TArray<FD64PicturePart> &parts);

// The command d64_pieces: writes what the next frames reach to the log.
bool D64_ListsPieces();
void D64_ListSeg(unsigned num);
void D64_ListPieces(const HWDrawInfo *di);
