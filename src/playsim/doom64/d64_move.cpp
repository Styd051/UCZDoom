/*
** d64_move.cpp
**
** [UCZDoom] The moves of the player, of the monsters and of the missiles as the
** DOOM 64 Kex engine computes them.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Written from the behaviour of the Kex engine (the player 14017ff70, tests of a
** place 140160e10, 140164fe0, 140164c90, 140164a80 and 140164950, slide
** 14017a100, 14017a020, 140161a80 and 140161890, what flies 1401538f0,
** 140153430 and 140153bb0, steps 14015a550, moving sectors 1401557f0 and
** 1401555f0, teleports 14017e880 and 14017e7c0, thrust 14015ec10, nodes
** 140188a50), checked with DOOM64-RE (p_user.c, p_move.c, p_slide.c, p_base.c,
** p_maputl.c) and with the traces of the original demos.
**
** The original demos only hold buttons: they stay right if every number does.
** So these moves use the whole numbers of the original (1/65536 of a unit) and
** round where it rounds. The actors keep them in floating point, which holds
** them exactly. What the Kex engine does, and UZDoom does not:
** - the player moves at once or not at all, whatever the speed; then comes the
**   slide along the first wall met by three corners of the player;
** - what is thrown (missiles, corpses, blood) has a test of its own: lines, then
**   things, block by block, and things meet as squares, not as octagons;
** - the blocks and the nodes are those of the map: a line which is not in a
**   block does not stop anyone, and things are in the block of their centre;
** - the side of a line is found with whole units;
** - only one item is picked up by each move tried, once it is done;
** - the player slows down and stops whatever the keys are;
** - when a sector moves, all that is in its blocks is looked at again.
**
** Only the things with D64PHYSICS move like this. Kept from UZDoom: the crossed
** lines run through P_ActivateLine, so that the mods hear of them; a mod may
** still tell which things meet; a missile of a mod that bounces, rips or hugs
** the floor moves as in UZDoom.
**
*/

#include <algorithm>

#include "actor.h"
#include "actorinlines.h"
#include "c_cvars.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_levellocals.h"
#include "p_local.h"
#include "p_spec.h"
#include "r_sky.h"
#include "r_utility.h"
#include "vm.h"

#include "d64_demo.h"
#include "d64_fixed.h"
#include "d64_mobj.h"
#include "d64_move.h"
#include "d64_random.h"

using namespace D64Fixed;

CVAR(Bool, d64_kexmoves, true, CVAR_ARCHIVE | CVAR_SERVERINFO)

bool P_CanCollideWith(AActor *tmthing, AActor *thing);
void P_CollidedWith(AActor *const collider, AActor *const collidee);
void PlayerLandedOnThing(AActor *mo, AActor *onmobj);
bool P_ReflectOffActor(AActor *mo, AActor *blocking);

static constexpr int BLOCKSHIFT = 23;	// blocks of 128 units

// Behind this vector (1) or in front of it (0), in whole units.
static int PointOnSide(int x, int y, int lx, int ly, int dx, int dy)
{
	if (dx == 0) return x <= lx ? dy > 0 : dy < 0;
	if (dy == 0) return y <= ly ? dx < 0 : dx > 0;
	return (Sub(x, lx) >> 16) * (dy >> 16) <= (Sub(y, ly) >> 16) * (dx >> 16);
}

static int PointOnLineSide(int x, int y, const line_t *line)
{
	const int lx = line->v1->fixX(), ly = line->v1->fixY();
	return PointOnSide(x, y, lx, ly, line->v2->fixX() - lx, line->v2->fixY() - ly);
}

enum ESlope { HORIZONTAL, VERTICAL, POSITIVE, NEGATIVE };

static ESlope SlopeOf(const line_t *line)
{
	const int dx = line->v2->fixX() - line->v1->fixX(), dy = line->v2->fixY() - line->v1->fixY();
	if (dx == 0) return VERTICAL;
	if (dy == 0) return HORIZONTAL;
	return Div(dy, dx) > 0 ? POSITIVE : NEGATIVE;
}

//==========================================================================
//
// Who moves like this
//
//==========================================================================

bool D64_KexMoves(const FLevelLocals *Level)
{
	return Level->maptype == MAPTYPE_DOOM64 && Level->Doom64BlockThings.Size() != 0 && (d64_kexmoves || D64_IsDemo());
}

static bool IsKexPlayer(const AActor *mo)
{
	return mo->player != nullptr && mo->player->mo == mo && (mo->flags9 & MF9_D64PHYSICS) && D64_KexMoves(mo->Level);
}

bool D64_MovesExactly(const AActor *mo)
{
	if (!(mo->flags9 & MF9_D64PHYSICS) || mo->waterlevel != 0) return false;
	if (mo->player != nullptr)
	{
		return IsKexPlayer(mo) && !(mo->flags & MF_NOGRAVITY) && !(mo->flags2 & MF2_FLY)
			&& !(mo->player->cheats & (CF_NOCLIP2 | CF_FLY | CF_NOVELOCITY));
	}

	// What only the things of mods do.
	if ((mo->BounceFlags & BOUNCE_TypeMask) || (mo->flags2 & (MF2_RIP | MF2_SLIDE | MF2_BLASTED))
		|| (mo->flags3 & (MF3_FLOORHUGGER | MF3_CEILINGHUGGER))) return false;
	if ((mo->flags & (MF_MISSILE | MF_SKULLFLY)) && !(mo->flags9 & MF9_D64LATECALL)) return false;
	return D64_KexMoves(mo->Level);
}

DVector2 D64_Vector(const FLevelLocals *Level, DAngle angle, double length)
{
	if (!D64_KexMoves(Level)) return angle.ToVector(length);
	const unsigned bam = angle.BAMs();
	return DVector2(Real(Mul(Cosine(bam), Fix(length))), Real(Mul(Sine(bam), Fix(length))));
}

DAngle D64_Angle(const FLevelLocals *Level, const DVector2 &from, const DVector2 &to)
{
	if (!D64_KexMoves(Level)) return (to - from).Angle();
	return DAngle::fromBam(AngleOf(Sub(Fix(to.X), Fix(from.X)), Sub(Fix(to.Y), Fix(from.Y))));
}

bool D64_MovesLast(const DThinker *thinker)
{
	return thinker->Level != nullptr && thinker->Level->maptype == MAPTYPE_DOOM64
		&& const_cast<DThinker *>(thinker)->IsKindOf(RUNTIME_CLASS(AActor)) && IsKexPlayer(static_cast<const AActor *>(thinker));
}

void D64_MovePlayers(FLevelLocals *Level)
{
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (!Level->PlayerInGame(i)) continue;
		AActor *mo = Level->Players[i]->mo;
		if (mo != nullptr && !(mo->ObjectFlags & OF_EuthanizeMe) && D64_MovesLast(mo)) mo->CallTick();
	}
}

//==========================================================================
//
// Nodes and blocks of the map
//
//==========================================================================

static sector_t *PointInSector(const FLevelLocals *Level, int x, int y)
{
	const auto &nodes = Level->Doom64Nodes;
	unsigned num = nodes.Size() == 0 ? 0x8000 : nodes.Size() - 1;
	while (!(num & 0x8000))
	{
		const FDoom64Node &node = nodes[num];
		num = node.children[PointOnSide(x, y, node.x, node.y, node.dx, node.dy)];
	}
	return const_cast<sector_t *>(&Level->sectors[Level->Doom64SubsectorSectors[num & 0x7fff]]);
}

sector_t *D64_PointInSector(const FLevelLocals *Level, const DVector2 &pos)
{
	return PointInSector(Level, Fix(pos.X), Fix(pos.Y));
}

static int BlockX(const FLevelLocals *Level, int x) { return Sub(x, Level->Doom64BlockmapOrigin[0] * UNIT) >> BLOCKSHIFT; }
static int BlockY(const FLevelLocals *Level, int y) { return Sub(y, Level->Doom64BlockmapOrigin[1] * UNIT) >> BLOCKSHIFT; }

// Its place in the lists, or -1 outside of the map.
static int BlockIndex(const FLevelLocals *Level, int bx, int by)
{
	const int columns = Level->Doom64BlockmapSize[0], rows = Level->Doom64BlockmapSize[1];
	return bx >= 0 && by >= 0 && bx < columns && by < rows ? by * columns + bx : -1;
}

void D64_LinkThing(AActor *mo)
{
	FLevelLocals *Level = mo->Level;
	if (Level->Doom64BlockThings.Size() == 0) return;
	D64_UnlinkThing(mo);

	const int block = BlockIndex(Level, BlockX(Level, Fix(mo->X())), BlockY(Level, Fix(mo->Y())));
	if (block < 0) return;
	AActor *&first = Level->Doom64BlockThings[block];
	mo->D64BlockNext = first;
	if (first != nullptr) first->D64BlockPrev = &mo->D64BlockNext;
	mo->D64BlockPrev = &first;
	first = mo;
}

void D64_UnlinkThing(AActor *mo)
{
	if (mo->D64BlockPrev == nullptr) return;
	*mo->D64BlockPrev = mo->D64BlockNext;
	if (mo->D64BlockNext != nullptr) mo->D64BlockNext->D64BlockPrev = mo->D64BlockPrev;
	mo->D64BlockNext = nullptr;
	mo->D64BlockPrev = nullptr;
}

//==========================================================================
//
// The place tried by a move (Kex engine 140164c90, 140164950, 140164a80)
//
//==========================================================================

static struct
{
	int X, Y;
	int Floor, Ceiling, DropOff;		// between which the thing would be, and the lowest floor touched
	sector_t *Sector, *FloorSector, *CeilingSector;
	AActor *Item;						// the last one touched
	AActor *Hit;						// hurt by a missile or a charging skull
	line_t *Door;						// a closed one stops a monster, who may use it
	line_t *Edge;						// the last one to lower the ceiling, or the one that stops what flies
	bool Fits;							// high enough: what floats may go up or down
	line_t *Lines[64];					// those with something to do when they are crossed
	int NumLines;
} Try;

static int FloorAt(const sector_t *sec) { return Fix(sec->floorplane.ZatPoint(DVector2(Real(Try.X), Real(Try.Y)))); }
static int CeilingAt(const sector_t *sec) { return Fix(sec->ceilingplane.ZatPoint(DVector2(Real(Try.X), Real(Try.Y)))); }

// What UZDoom and the mods may ask for.
static bool PassesThrough(AActor *mo, AActor *thing)
{
	if ((thing->flags2 | mo->flags2) & MF2_THRUACTORS) return true;
	if ((thing->ThruBits & mo->ThruBits) && ((thing->flags8 | mo->flags8) & MF8_ALLOWTHRUBITS)) return true;
	if ((mo->flags6 & MF6_THRUSPECIES) && mo->GetSpecies() == thing->GetSpecies()) return true;
	if ((dmflags3 & DF3_NO_PLAYER_CLIP) && mo->player != nullptr && thing->player != nullptr && thing->player->mo == thing
		&& mo->IsFriend(thing)) return true;
	return (thing->flags & MF_SOLID) && !P_CanCollideWith(mo, thing);
}

static bool IsRemoved(const AActor *thing)
{
	return (thing->ObjectFlags & OF_EuthanizeMe) || (thing->flags9 & MF9_D64LATEREMOVE);
}

// A missile over or under this thing, or that of its own shooter, goes on. Else it stops, and may hurt it.
static bool TestMissile(AActor *mo, AActor *thing)
{
	const int z = Fix(mo->Z()), thingz = Fix(thing->Z());
	if (Add(thingz, Fix(thing->Height)) < z || Add(z, Fix(mo->Height)) < thingz) return true;

	AActor *shooter = mo->target;
	if (shooter != nullptr)
	{
		if (thing == shooter) return true;
		if (!P_CanAttackHurt(thing, shooter))		// of the same kind
		{
			mo->BlockingMobj = thing;
			return false;
		}
	}
	if (thing->flags & MF_SHOOTABLE) Try.Hit = thing;
	else if (!(thing->flags & MF_SOLID)) return true;
	mo->BlockingMobj = thing;
	return false;
}

// False if it stops the player, the monster or the missile.
static bool TestThing(AActor *mo, AActor *thing)
{
	if (thing == mo || !(thing->flags & (MF_SOLID | MF_SPECIAL | MF_SHOOTABLE)) || IsRemoved(thing)) return true;

	const int dx = abs(Sub(Fix(thing->X()), Try.X)), dy = abs(Sub(Fix(thing->Y()), Try.Y));
	const int distance = dx < dy ? dx + dy - (dx >> 1) : dx + dy - (dy >> 1);
	if (Fix(thing->radius) + Fix(mo->radius) - distance <= 0) return true;
	if (PassesThrough(mo, thing)) return true;

	if (mo->flags & MF_SKULLFLY)
	{
		Try.Hit = mo->BlockingMobj = thing;
		return false;
	}
	if (mo->flags & MF_MISSILE) return TestMissile(mo, thing);

	if ((thing->flags & MF_SPECIAL) && (mo->flags & MF_PICKUP))
	{
		Try.Item = thing;
		return true;
	}
	if (!(thing->flags & MF_SOLID)) return true;
	mo->BlockingMobj = thing;
	return false;
}

// The lines that stop this one whatever the heights are. A missile only minds those which stop everything.
static bool IsBarrier(const AActor *mo, const line_t *line)
{
	if (mo->flags & MF_MISSILE) return false;
	if (mo->player != nullptr) return !!(line->flags & (ML_BLOCKING | ML_BLOCK_PLAYERS));
	return (line->flags & ML_BLOCKING) || ((line->flags & ML_BLOCKMONSTERS) && !(mo->flags3 & MF3_NOBLOCKMONST));
}

// False if it stops the player, the monster or the missile.
static bool TestLine(AActor *mo, line_t *line)
{
	const int radius = Fix(mo->radius);
	const int left = Sub(Try.X, radius), right = Add(Try.X, radius), bottom = Sub(Try.Y, radius), top = Add(Try.Y, radius);
	const int lineleft = Fix(line->bbox[BOXLEFT]), linetop = Fix(line->bbox[BOXTOP]);
	if (right <= lineleft || left >= Fix(line->bbox[BOXRIGHT]) || top <= Fix(line->bbox[BOXBOTTOM]) || bottom >= linetop) return true;

	int side1, side2;
	switch (SlopeOf(line))
	{
	case HORIZONTAL:
		side1 = linetop < top;
		side2 = linetop < bottom;
		break;
	case VERTICAL:
		side1 = lineleft < right;
		side2 = lineleft < left;
		break;
	case POSITIVE:
		side1 = PointOnLineSide(left, top, line);
		side2 = PointOnLineSide(right, bottom, line);
		break;
	default:
		side1 = PointOnLineSide(right, top, line);
		side2 = PointOnLineSide(left, bottom, line);
		break;
	}
	if (side1 == side2) return true;

	sector_t *front = line->frontsector, *back = line->backsector;
	if (back == nullptr || IsBarrier(mo, line))
	{
		mo->BlockingLine = line;
		return false;
	}

	const int frontfloor = FloorAt(front), frontceiling = CeilingAt(front), backfloor = FloorAt(back), backceiling = CeilingAt(back);
	if ((line->flags & ML_BLOCKEVERYTHING) || frontfloor == frontceiling || backfloor == backceiling)
	{
		Try.Door = mo->BlockingLine = line;
		return false;
	}

	const int ceiling = std::min(frontceiling, backceiling), floor = std::max(frontfloor, backfloor);
	if (ceiling < Try.Ceiling)
	{
		Try.Ceiling = ceiling;
		Try.CeilingSector = ceiling == backceiling ? back : front;
	}
	if (floor > Try.Floor)
	{
		Try.Floor = floor;
		Try.FloorSector = floor == backfloor ? back : front;
	}
	Try.DropOff = std::min({ Try.DropOff, frontfloor, backfloor });

	if (line->special != 0 && (line->activation & (SPAC_Cross | SPAC_AnyCross)) && Try.NumLines < int(countof(Try.Lines)))
	{
		Try.Lines[Try.NumLines++] = line;
	}
	return true;
}

static void StartTest(AActor *mo, int x, int y)
{
	Try.X = x;
	Try.Y = y;
	Try.Sector = Try.FloorSector = Try.CeilingSector = PointInSector(mo->Level, x, y);
	Try.Floor = Try.DropOff = FloorAt(Try.Sector);
	Try.Ceiling = CeilingAt(Try.Sector);
	Try.Item = Try.Hit = nullptr;
	Try.Door = Try.Edge = nullptr;
	Try.Fits = false;
	Try.NumLines = 0;
	mo->BlockingMobj = nullptr;
	mo->BlockingLine = nullptr;
}

// The blocks touched by a thing around a place.
struct FBlockBox
{
	int Left, Right, Bottom, Top;

	FBlockBox(const FLevelLocals *Level, int left, int right, int bottom, int top)
	{
		Left = std::max(0, BlockX(Level, left));
		Right = std::min(Level->Doom64BlockmapSize[0] - 1, BlockX(Level, right));
		Bottom = std::max(0, BlockY(Level, bottom));
		Top = std::min(Level->Doom64BlockmapSize[1] - 1, BlockY(Level, top));
	}
};

// Finds what is there, for the player, a step of a monster or a missile just fired. False if something stops it; the heights
// are then those found so far.
static bool TestPlace(AActor *mo, int x, int y)
{
	FLevelLocals *Level = mo->Level;
	StartTest(mo, x, y);
	if (mo->flags & MF_NOCLIP) return true;

	const int radius = Fix(mo->radius);
	const FBlockBox box(Level, Sub(x, radius), Add(x, radius), Sub(y, radius), Add(y, radius));

	for (int bx = box.Left; bx <= box.Right; bx++)
	{
		for (int by = box.Bottom; by <= box.Top; by++)
		{
			AActor *next;
			for (AActor *thing = Level->Doom64BlockThings[BlockIndex(Level, bx, by)]; thing != nullptr; thing = next)
			{
				next = thing->D64BlockNext;
				if (!TestThing(mo, thing)) return false;
			}
		}
	}

	const int stamp = ++validcount;
	for (int bx = box.Left; bx <= box.Right; bx++)
	{
		for (int by = box.Bottom; by <= box.Top; by++)
		{
			const int block = BlockIndex(Level, bx, by);
			for (unsigned i = Level->Doom64BlockStarts[block]; i < Level->Doom64BlockStarts[block + 1]; i++)
			{
				line_t *line = &Level->lines[Level->Doom64BlockLines[i]];
				if (line->validcount == stamp) continue;
				line->validcount = stamp;
				if (!TestLine(mo, line)) return false;
			}
		}
	}
	return true;
}

//==========================================================================
//
// A move to a place (Kex engine 140160e10 and 140164fe0)
//
//==========================================================================

static int SpeedX(const AActor *mo) { return Fix(mo->Vel.X); }
static int SpeedY(const AActor *mo) { return Fix(mo->Vel.Y); }

static void SetSpeed(AActor *mo, int x, int y)
{
	mo->Vel.X = Real(x);
	mo->Vel.Y = Real(y);
}

static void SetHeights(AActor *mo)
{
	mo->floorz = Real(Try.Floor);
	mo->ceilingz = Real(Try.Ceiling);
	mo->dropoffz = Real(Try.DropOff);
	mo->floorsector = Try.FloorSector;
	mo->floorpic = Try.FloorSector->GetTexture(sector_t::floor);
	mo->floorterrain = Try.FloorSector->GetTerrain(sector_t::floor);
	mo->ceilingsector = Try.CeilingSector;
	mo->ceilingpic = Try.CeilingSector->GetTexture(sector_t::ceiling);
}

static void SetPlace(AActor *mo)
{
	FLinkContext ctx;
	mo->UnlinkFromWorld(&ctx);
	SetHeights(mo);
	mo->SetXY(DVector2(Real(Try.X), Real(Try.Y)));
	mo->LinkToWorld(&ctx, false, Try.Sector);
	if (mo->flags2 & MF2_FLOORCLIP) mo->AdjustFloorClip();
}

// The Kex engine finds the lines crossed by a fast player (16 units a tic or more) half a move further, in a game but not in
// a demo: its setting p_fixlineskips.
static bool LooksAhead(const AActor *mo)
{
	return mo->player != nullptr && !D64_IsDemo();
}

static int LookAhead(int place, int speed)
{
	return abs(speed) > 0xfffff ? Add(place, speed / 2) : place;
}

int D64_CrossedSide(const AActor *mo, const line_t *line)
{
	int x = Fix(mo->X()), y = Fix(mo->Y());
	if (PointOnLineSide(x, y, line) != 0) return 1;
	return LooksAhead(mo) ? PointOnLineSide(LookAhead(x, SpeedX(mo)), LookAhead(y, SpeedY(mo)), line) : 0;
}

static bool IsPredicting(const AActor *mo)
{
	return mo->player != nullptr && (mo->player->cheats & CF_PREDICTING);
}

static void CrossLines(AActor *mo, int oldx, int oldy)
{
	FLevelLocals *Level = mo->Level;
	const bool ahead = LooksAhead(mo);
	const int x = Try.X, y = Try.Y;
	const int farx = ahead ? LookAhead(x, SpeedX(mo)) : x, fary = ahead ? LookAhead(y, SpeedY(mo)) : y;

	while (Try.NumLines > 0)	// a teleport leaves none
	{
		line_t *line = Try.Lines[--Try.NumLines];
		const int side = PointOnLineSide(farx, fary, line), oldside = PointOnLineSide(oldx, oldy, line);
		if (side == oldside || line->special == 0 || (mo->flags6 & MF6_NOTRIGGER)) continue;

		// Not twice for a line which was run before it was really crossed.
		int &last = Level->Doom64LineCrossed[line->Index()];
		if (ahead && Level->maptime - last <= 1) continue;

		if (IsPredicting(mo))
		{
			P_PredictLine(line, mo, oldside, SPAC_Cross);
			continue;
		}
		P_ActivateLine(line, mo, oldside, mo->player != nullptr ? SPAC_Cross : SPAC_MCross);
		if (ahead && PointOnLineSide(x, y, line) != side) last = Level->maptime;
		if (mo->ObjectFlags & OF_EuthanizeMe) return;
	}
}

// Between the floor and the ceiling found, without too high a step nor too deep a drop.
static bool FitsThere(const AActor *mo)
{
	const int z = Fix(mo->Z()), height = Fix(mo->Height);
	if (Sub(Try.Ceiling, Try.Floor) < height) return false;
	Try.Fits = true;
	if (!(mo->flags & MF_TELEPORT) && (Sub(Try.Ceiling, z) < height || Sub(Try.Floor, z) > Fix(mo->MaxStepHeight))) return false;
	return (mo->flags & (MF_DROPOFF | MF_FLOAT)) || Sub(Try.Floor, Try.DropOff) <= Fix(mo->MaxDropOffHeight);
}

static bool MoveTo(AActor *mo, int x, int y)
{
	const bool predicting = IsPredicting(mo);
	const int oldx = Fix(mo->X()), oldy = Fix(mo->Y());
	sector_t *oldsec = mo->Sector;

	mo->flags6 |= MF6_INTRYMOVE;	// as P_TryMove, for the mods
	bool ok = TestPlace(mo, x, y);
	if (!ok && mo->BlockingMobj != nullptr && !predicting) P_CollidedWith(mo, mo->BlockingMobj);

	if (ok && !(mo->flags & MF_NOCLIP)) ok = FitsThere(mo);

	if (ok)
	{
		SetPlace(mo);
		if (!(mo->flags & (MF_NOCLIP | MF_TELEPORT))) CrossLines(mo, oldx, oldy);
		if (!predicting) mo->CheckSectorTransition(oldsec);
	}

	mo->flags6 &= ~MF6_INTRYMOVE;

	// Whether the move was done or not.
	AActor *item = Try.Item;
	Try.Item = nullptr;
	if (item != nullptr && !predicting && !(item->ObjectFlags & OF_EuthanizeMe)) P_TouchSpecialThing(item, mo);
	return ok;
}

//==========================================================================
//
// The lines met by a corner of the player, the nearest first (Kex engine
// 140161a80, 140161890 and 14017a020)
//
//==========================================================================

static struct
{
	int Fraction;		// of the move, up to the nearest wall
	line_t *Line;
} Wall;

static constexpr int NOWALL = UNIT + 1;

// Which part of the vector is before the line, or -1 if it does not meet it.
static int InterceptLine(const line_t *line, int x, int y, int dx, int dy)
{
	const int x1 = line->v1->fixX(), y1 = line->v1->fixY(), x2 = line->v2->fixX(), y2 = line->v2->fixY();
	const int normalx = dy >> 8, normaly = -dx >> 8;
	const int tox = Sub(x1, x) >> 8, toy = Sub(y1, y) >> 8;
	const int side1 = Add(Mul(tox, normalx), Mul(toy, normaly));
	const int side2 = Add(Mul(Sub(x2, x) >> 8, normalx), Mul(Sub(y2, y) >> 8, normaly));
	if ((side1 < 0) == (side2 < 0)) return -1;

	const int linex = Sub(x2, x1) >> 8, liney = Sub(y1, y2) >> 8;
	const int before = Add(Mul(tox, liney), Mul(toy, linex));
	const int after = Add(Mul(Sub(Add(x, dx), x1) >> 8, liney), Mul(Sub(Add(y, dy), y1) >> 8, linex));
	return Div(before, Add(before, after));
}

// True if the player may go through this opening.
static bool FitsThrough(const AActor *mo, const line_t *line)
{
	if (!(line->flags & ML_TWOSIDED)) return PointOnLineSide(Fix(mo->X()), Fix(mo->Y()), line) != 0;	// seen from behind
	if (line->backsector == nullptr) return false;

	const int ceiling = std::min(CeilingAt(line->frontsector), CeilingAt(line->backsector));
	const int floor = std::max(FloorAt(line->frontsector), FloorAt(line->backsector));
	const int z = Fix(mo->Z()), height = Fix(mo->Height);
	return Sub(ceiling, floor) >= height && Sub(ceiling, z) >= height && Sub(floor, z) <= Fix(mo->MaxStepHeight);
}

static void FindWall(const AActor *mo, int x, int y, int dx, int dy)
{
	FLevelLocals *Level = mo->Level;
	const int orgx = Level->Doom64BlockmapOrigin[0] * UNIT, orgy = Level->Doom64BlockmapOrigin[1] * UNIT;
	const int endx = Sub(Add(x, dx), orgx), endy = Sub(Add(y, dy), orgy);

	// Not from the very edge of a block; the move is shortened as much.
	constexpr int EDGE = (1 << BLOCKSHIFT) - 1;
	if ((Sub(x, orgx) & EDGE) == 0) x += UNIT, dx -= UNIT;
	if ((Sub(y, orgy) & EDGE) == 0) y += UNIT, dy -= UNIT;

	const int startx = Sub(x, orgx), starty = Sub(y, orgy);
	int bx = startx >> BLOCKSHIFT, by = starty >> BLOCKSHIFT;
	const int lastx = endx >> BLOCKSHIFT, lasty = endy >> BLOCKSHIFT;
	const int inx = startx >> 7, iny = starty >> 7;		// in blocks, 16.16

	auto partial = [](int in, int step) { return step > 0 ? UNIT - (in & 0xffff) : step < 0 ? in & 0xffff : UNIT; };
	const int stepx = (lastx > bx) - (lastx < bx), stepy = (lasty > by) - (lasty < by);
	const int slopey = stepx != 0 ? Div(Sub(endy, starty), abs(Sub(endx, startx))) : 256 * UNIT;
	const int slopex = stepy != 0 ? Div(Sub(endx, startx), abs(Sub(endy, starty))) : 256 * UNIT;
	int crossy = Add(iny, Mul(partial(inx, stepx), slopey));
	int crossx = Add(inx, Mul(partial(iny, stepy), slopex));

	struct { int fraction; line_t *line; } met[128];
	unsigned count = 0;
	const int stamp = ++validcount;
	for (int i = 0; i < 64; i++)
	{
		const int block = BlockIndex(Level, bx, by);
		if (block >= 0)
		{
			for (unsigned j = Level->Doom64BlockStarts[block]; j < Level->Doom64BlockStarts[block + 1]; j++)
			{
				line_t *line = &Level->lines[Level->Doom64BlockLines[j]];
				if (line->validcount == stamp) continue;
				line->validcount = stamp;
				const int fraction = InterceptLine(line, x, y, dx, dy);
				if (fraction >= 0 && count < countof(met)) met[count++] = { fraction, line };
			}
		}
		if (bx == lastx && by == lasty) break;

		if (crossy >> 16 == by)
		{
			crossy = Add(crossy, slopey);
			bx += stepx;
		}
		else if (crossx >> 16 == bx)
		{
			crossx = Add(crossx, slopex);
			by += stepy;
		}
	}

	for (unsigned left = count; left > 0; left--)
	{
		unsigned nearest = 0;
		for (unsigned i = 1; i < count; i++)
		{
			if (met[i].fraction < met[nearest].fraction) nearest = i;
		}
		if (met[nearest].fraction > UNIT) return;
		if (!FitsThrough(mo, met[nearest].line))
		{
			if (met[nearest].fraction < Wall.Fraction)
			{
				Wall.Fraction = met[nearest].fraction;
				Wall.Line = met[nearest].line;
			}
			return;
		}
		met[nearest].fraction = INT_MAX;
	}
}

//==========================================================================
//
// Slides along a wall (Kex engine 14017a100): goes near it, then along it
// with what is left of the move.
//
//==========================================================================

static void Slide(AActor *mo)
{
	for (int tries = 1; ; tries++)
	{
		const int x = Fix(mo->X()), y = Fix(mo->Y()), radius = Fix(mo->radius);
		const int speedx = SpeedX(mo), speedy = SpeedY(mo);
		Wall = { NOWALL, nullptr };
		if (tries < 3)
		{
			const int aheadx = speedx > 0 ? x + radius : x - radius, behindx = speedx > 0 ? x - radius : x + radius;
			const int aheady = speedy > 0 ? y + radius : y - radius, behindy = speedy > 0 ? y - radius : y + radius;
			FindWall(mo, aheadx, aheady, speedx, speedy);
			FindWall(mo, behindx, aheady, speedx, speedy);
			FindWall(mo, aheadx, behindy, speedx, speedy);
		}

		if (Wall.Fraction == NOWALL)
		{
			// Something else stops the player, or this goes nowhere: one direction, then the other.
			if (!MoveTo(mo, x, Add(y, speedy)) && !MoveTo(mo, Add(Fix(mo->X()), SpeedX(mo)), Fix(mo->Y()))) SetSpeed(mo, 0, 0);
			return;
		}

		const line_t *wall = Wall.Line;
		int fraction = Wall.Fraction - 0x800;
		if (fraction > 0 && !MoveTo(mo, Add(x, Mul(speedx, fraction)), Add(y, Mul(speedy, fraction))))
		{
			fraction = UNIT;
		}
		else
		{
			fraction = std::min(0xf800 - fraction, UNIT);
			if (fraction <= 0) return;
		}

		const ESlope slope = SlopeOf(wall);
		const int leftx = slope == VERTICAL ? 0 : Mul(SpeedX(mo), fraction), lefty = slope == HORIZONTAL ? 0 : Mul(SpeedY(mo), fraction);
		const unsigned angle = unsigned(mo->Level->Doom64LineAngles[wall->Index()]) << 16;
		int alongx = Cosine(angle), alongy = Sine(angle);
		if (PointOnLineSide(Fix(mo->X()), Fix(mo->Y()), wall))
		{
			alongx = -alongx;
			alongy = -alongy;
		}
		const int speed = Add(Mul(leftx, alongx), Mul(lefty, alongy));
		SetSpeed(mo, Mul(speed, alongx), Mul(speed, alongy));
		if (MoveTo(mo, Add(Fix(mo->X()), SpeedX(mo)), Add(Fix(mo->Y()), SpeedY(mo)))) return;
	}
}

//==========================================================================
//
// What flies or slides by its speed: missiles, charging skulls, corpses,
// blood (Kex engine 1401538f0 and its test of a place 140153430)
//
//==========================================================================

// Whether the box crosses the line. The corners are not chosen as for the player, nor the sides on the line itself.
static bool BoxCrosses(const line_t *line, int left, int right, int bottom, int top)
{
	const int lx = line->v1->fixX(), ly = line->v1->fixY();
	const int dx = Sub(line->v2->fixX(), lx) >> 16, dy = Sub(line->v2->fixY(), ly) >> 16;
	const bool positive = SlopeOf(line) == POSITIVE;
	const int x1 = positive ? left : right, x2 = positive ? right : left;
	return ((Sub(x1, lx) >> 16) * dy < (Sub(top, ly) >> 16) * dx) != ((Sub(x2, lx) >> 16) * dy < (Sub(bottom, ly) >> 16) * dx);
}

// False if something stops it.
static bool TestFlight(AActor *mo, int x, int y)
{
	FLevelLocals *Level = mo->Level;
	StartTest(mo, x, y);

	const int radius = Fix(mo->radius);
	const int left = Sub(x, radius), right = Add(x, radius), bottom = Sub(y, radius), top = Add(y, radius);
	const FBlockBox box(Level, left, right, bottom, top);
	const int stamp = ++validcount;
	for (int bx = box.Left; bx <= box.Right; bx++)
	{
		for (int by = box.Bottom; by <= box.Top; by++)
		{
			const int block = BlockIndex(Level, bx, by);
			for (unsigned i = Level->Doom64BlockStarts[block]; i < Level->Doom64BlockStarts[block + 1]; i++)
			{
				line_t *line = &Level->lines[Level->Doom64BlockLines[i]];
				if (line->validcount == stamp) continue;
				line->validcount = stamp;
				if (right <= Fix(line->bbox[BOXLEFT]) || left >= Fix(line->bbox[BOXRIGHT]) || top <= Fix(line->bbox[BOXBOTTOM])
					|| bottom >= Fix(line->bbox[BOXTOP]) || !BoxCrosses(line, left, right, bottom, top)) continue;

				if (line->backsector == nullptr || (line->flags & ML_BLOCKEVERYTHING)
					|| (!(mo->flags & MF_MISSILE) && (line->flags & (ML_BLOCKING | ML_BLOCKMONSTERS))))
				{
					Try.Edge = mo->BlockingLine = line;
					return false;
				}

				sector_t *front = line->frontsector, *back = line->backsector;
				const int frontfloor = FloorAt(front), backfloor = FloorAt(back), frontceiling = CeilingAt(front), backceiling = CeilingAt(back);
				const int ceiling = std::min(frontceiling, backceiling), floor = std::max(frontfloor, backfloor);
				if (ceiling < Try.Ceiling)
				{
					Try.Ceiling = ceiling;
					Try.CeilingSector = ceiling == backceiling ? back : front;
					Try.Edge = mo->BlockingLine = line;		// for the mark that a missile leaves on it, if it stops there
				}
				if (floor > Try.Floor)
				{
					Try.Floor = floor;
					Try.FloorSector = floor == backfloor ? back : front;
					mo->BlockingLine = line;
				}
				Try.DropOff = std::min({ Try.DropOff, frontfloor, backfloor });
			}

			AActor *next;
			for (AActor *thing = Level->Doom64BlockThings[block]; thing != nullptr; thing = next)
			{
				next = thing->D64BlockNext;
				if (thing == mo || !(thing->flags & MF_SOLID) || IsRemoved(thing)) continue;
				const int reach = Add(Fix(thing->radius), radius);
				if (abs(Sub(Fix(thing->X()), x)) >= reach || abs(Sub(Fix(thing->Y()), y)) >= reach || PassesThrough(mo, thing)) continue;

				if (mo->flags & MF_SKULLFLY) Try.Hit = thing;
				else if ((mo->flags & MF_MISSILE) && TestMissile(mo, thing)) continue;
				mo->BlockingMobj = thing;
				return false;
			}
		}
	}
	return true;
}

// Whether a missile vanishes there instead of exploding: on a wall painted as the sky (its texture is BLANK), or under a sky
// at the edge of a lower ceiling. In a game the missile must be above this ceiling; not in a demo, as on the console.
static bool VanishesAt(const AActor *mo, const line_t *line)
{
	if (line->backsector == nullptr)
	{
		const auto &blank = mo->Level->Doom64BlankSides;
		const unsigned side = line->sidedef[0]->Index();
		return side < blank.Size() && (blank[side] & 4);
	}
	return line->backsector->GetTexture(sector_t::ceiling) == skyflatnum
		&& (D64_IsDemo() || CeilingAt(line->backsector) < Fix(mo->Z()));
}

// What stops it waits for the end of the tic (D64_RunLateCalls).
static void Stop(AActor *mo)
{
	if (mo->BlockingMobj != nullptr) P_CollidedWith(mo, mo->BlockingMobj);
	if (mo->flags & MF_SKULLFLY)
	{
		D64_DeferSkullBash(mo, Try.Hit);
	}
	else if (!(mo->flags & MF_MISSILE))
	{
		SetSpeed(mo, 0, 0);
	}
	else if (Try.Hit == nullptr && Try.Edge != nullptr && VanishesAt(mo, Try.Edge))
	{
		D64_DeferRemoval(mo);
	}
	else if (Try.Hit == nullptr || !P_ReflectOffActor(mo, Try.Hit))
	{
		if (mo->BlockingMobj != nullptr) mo->BlockingLine = nullptr;
		D64_DeferMissileImpact(mo, Try.Hit);
	}
}

static void SlowDown(AActor *mo)
{
	const int speedx = SpeedX(mo), speedy = SpeedY(mo);
	if (abs(speedx) < 0x1000 && abs(speedy) < 0x1000)
	{
		if (mo->player != nullptr && !IsPredicting(mo)) PlayIdle(mo);
		SetSpeed(mo, 0, 0);
		return;
	}
	SetSpeed(mo, (speedx >> 8) * 0xd2, (speedy >> 8) * 0xd2);
	const double friction = P_GetFriction(mo, nullptr) / ORIG_FRICTION;		// ice or mud of a mod
	if (friction != 1) SetSpeed(mo, int(SpeedX(mo) * friction), int(SpeedY(mo) * friction));
}

// On the floor; a corpse does not stop half-way off a step.
static bool IsSlowedDown(const AActor *mo)
{
	return mo->Z() <= mo->floorz && (!(mo->flags & MF_CORPSE) || mo->floorz == mo->Sector->floorplane.ZatPoint(mo));
}

// In equal parts of at most 16 units, without the last three bits of the speed so that they add up.
static void MoveThing(AActor *mo)
{
	constexpr int LONGEST = 16 * UNIT;
	int leftx = SpeedX(mo) & ~7, lefty = SpeedY(mo) & ~7;
	int stepx = leftx, stepy = lefty;
	while (stepx > LONGEST || stepx < -LONGEST || stepy > LONGEST || stepy < -LONGEST)
	{
		stepx >>= 1;
		stepy >>= 1;
	}

	// Above 128 units a tic they do not add up any more, and it goes on until something stops it; but not out of the world.
	for (int parts = 0; (leftx != 0 || lefty != 0) && parts < 4096; parts++)
	{
		leftx = Sub(leftx, stepx);
		lefty = Sub(lefty, stepy);
		sector_t *oldsec = mo->Sector;
		if (!TestFlight(mo, Add(Fix(mo->X()), stepx), Add(Fix(mo->Y()), stepy)) || !FitsThere(mo))
		{
			Stop(mo);
			return;
		}
		SetPlace(mo);
		mo->CheckSectorTransition(oldsec);
		if (mo->ObjectFlags & OF_EuthanizeMe) return;
	}

	if (!(mo->flags & (MF_MISSILE | MF_SKULLFLY)) && IsSlowedDown(mo)) SlowDown(mo);
}

//==========================================================================
//
// The move of the player (Kex engine 14017ff70) and of the things, in two
// halves for AActor::Tick, which then counts the tics of their image.
//
//==========================================================================

double D64_XYMovement(AActor *mo)
{
	const double oldfloorz = mo->floorz;
	const bool moving = SpeedX(mo) != 0 || SpeedY(mo) != 0;
	if (mo->player == nullptr)
	{
		if (moving) MoveThing(mo);
		return oldfloorz;
	}

	if (moving)
	{
		if (!MoveTo(mo, Add(Fix(mo->X()), SpeedX(mo)), Add(Fix(mo->Y()), SpeedY(mo)))) Slide(mo);
		if (mo->ObjectFlags & OF_EuthanizeMe) return oldfloorz;
		if (IsSlowedDown(mo)) SlowDown(mo);
	}

	mo->player->onground = mo->Z() <= mo->floorz;	// before the fall of this tic
	return oldfloorz;
}

// Starts to fall at 2 units a tic, then faster every tic, with the gravity of the map and of the thing.
static int Fall(const AActor *mo, int speed)
{
	return speed == 0 ? -Fix(2. * mo->Level->gravity * mo->Sector->gravity * 0.00125) : speed - Fix(mo->GetGravity());
}

// The vertical move of a thing (Kex engine 140153bb0).
static void LiftThing(AActor *mo)
{
	int z = Fix(mo->Z()), speed = Fix(mo->Vel.Z);
	const int floor = Fix(mo->floorz), ceiling = Fix(mo->ceilingz), height = Fix(mo->Height);
	if (z == floor && speed == 0) return;

	z = Add(z, speed);
	if ((mo->flags & MF_FLOAT) && mo->target != nullptr && !(mo->flags2 & MF2_DORMANT))
	{
		// Goes to the height of its target once near enough; its own height counts, not the one of the target.
		const int climb = Sub(Add(height >> 1, Fix(mo->target->Z())), z) * 3;
		const int distance = Length(Sub(Fix(mo->target->X()), Fix(mo->X())), Sub(Fix(mo->target->Y()), Fix(mo->Y())));
		if (climb < 0 && distance < -climb) z -= Fix(mo->FloatSpeed);
		else if (climb >= 0 && distance < climb) z += Fix(mo->FloatSpeed);
	}

	const bool missile = !!(mo->flags & MF_MISSILE);
	bool landed = false, explodes = false, vanishes = false;
	if (z <= floor)
	{
		landed = speed < 0;
		if (landed) speed = 0;
		z = floor;
		explodes = missile && !(mo->flags & MF_NOCLIP) && !(mo->flags3 & MF3_NOEXPLODEFLOOR);
	}
	else if (!(mo->flags & MF_NOGRAVITY))
	{
		speed = Fall(mo, speed);
	}
	if (!explodes && z + height > ceiling)
	{
		if (speed > 0) speed = 0;
		z = ceiling - height;
		vanishes = missile && mo->Sector->GetTexture(sector_t::ceiling) == skyflatnum;
		explodes = missile && !vanishes && !(mo->flags & MF_NOCLIP);
	}

	mo->SetZ(Real(z));
	mo->Vel.Z = Real(speed);
	if (landed)
	{
		P_HitFloor(mo);
		mo->Crash();
	}
	if (mo->ObjectFlags & OF_EuthanizeMe) return;
	if (vanishes) D64_DeferRemoval(mo);
	if (explodes)
	{
		(z <= floor ? mo->BlockingFloor : mo->BlockingCeiling) = mo->Sector;
		mo->BlockingLine = nullptr;
		D64_DeferMissileImpact(mo, nullptr);
	}
}

void D64_ZMovement(AActor *mo)
{
	player_t *player = mo->player;
	if (player == nullptr)
	{
		LiftThing(mo);
		return;
	}
	int z = Fix(mo->Z()), speed = Fix(mo->Vel.Z);
	const int floor = Fix(mo->floorz), ceiling = Fix(mo->ceilingz), height = Fix(mo->Height);
	if (z == floor && speed == 0) return;

	const double oldeyes = mo->Z() + player->viewheight;
	if (z < floor)
	{
		// A step up: the view comes back slowly.
		player->viewheight -= Real(floor - z);
		player->deltaviewheight = Real(Fix(player->GetDeltaViewHeight() * 4) >> 2);
	}

	z = Add(z, speed);
	mo->SetZ(Real(z));
	if (z > floor)
	{
		speed = Fall(mo, speed);
		mo->Vel.Z = Real(speed);
	}
	else
	{
		mo->SetZ(mo->floorz);
		if (speed < 0)
		{
			P_HitFloor(mo);
			if (speed < -8 * UNIT)
			{
				PlayerLandedOnThing(mo, nullptr);
				player->deltaviewheight = Real(speed >> 3);
			}
			if (player->jumpTics < 0 || speed < -8 * UNIT) player->jumpTics = 7;
			mo->Vel.Z = 0;
		}
	}

	if (Fix(mo->Z()) + height > ceiling)
	{
		if (mo->Vel.Z > 0) mo->Vel.Z = 0;
		mo->SetZ(Real(ceiling - height));
	}

	// The eyes were placed before this move, but the picture comes after it.
	player->viewz += mo->Z() + player->viewheight - oldeyes;
}

//==========================================================================
//
// A floor or a ceiling moved (Kex engine 1401557f0 and 1401555f0): the heights
// are found again for all that is in the blocks of the sector, with 32 units
// around it, even what does not touch it.
//
//==========================================================================

void D64_FindNearSector(sector_t *sector, TArray<AActor *> &things)
{
	if (sector->Lines.Size() == 0) return;
	int left = INT_MAX, right = INT_MIN, bottom = INT_MAX, top = INT_MIN;
	for (const line_t *line : sector->Lines)
	{
		left = std::min(left, Fix(line->bbox[BOXLEFT]));
		right = std::max(right, Fix(line->bbox[BOXRIGHT]));
		bottom = std::min(bottom, Fix(line->bbox[BOXBOTTOM]));
		top = std::max(top, Fix(line->bbox[BOXTOP]));
	}

	constexpr int MARGIN = 32 * UNIT;
	FLevelLocals *Level = sector->Level;
	const FBlockBox box(Level, Sub(left, MARGIN), Add(right, MARGIN), Sub(bottom, MARGIN), Add(top, MARGIN));
	for (int bx = box.Left; bx <= box.Right; bx++)
	{
		for (int by = box.Bottom; by <= box.Top; by++)
		{
			for (AActor *mo = Level->Doom64BlockThings[BlockIndex(Level, bx, by)]; mo != nullptr; mo = mo->D64BlockNext)
			{
				if (D64_MovesExactly(mo)) things.Push(mo);
			}
		}
	}
}

bool D64_ClipHeight(AActor *mo, bool instant)
{
	const int z = Fix(mo->Z()), height = Fix(mo->Height);
	const bool onfloor = z == Fix(mo->floorz);
	const double oldz = mo->Z();

	TestPlace(mo, Fix(mo->X()), Fix(mo->Y()));
	SetHeights(mo);
	if (onfloor) mo->SetZ(mo->floorz);
	else if (z + height > Try.Ceiling) mo->SetZ(Real(Try.Ceiling - height));

	if (mo->Z() != oldz)
	{
		if (instant)
		{
			mo->Prev.Z += mo->Z() - oldz;
			mo->renderflags |= RF_NOINTERPOLATEVIEW;
		}
		if (mo->player != nullptr) mo->player->viewz += mo->Z() - oldz;
		mo->UpdateRenderSectorList();
	}
	return Try.Ceiling - Try.Floor >= height;
}

//==========================================================================
//
// A teleport (Kex engine 14017e7c0 and 14017e880): what is there dies first if
// it is a player who comes
//
//==========================================================================

bool D64_TeleportTo(AActor *mo, const DVector2 &pos)
{
	const int x = Fix(pos.X), y = Fix(pos.Y);
	auto it = mo->Level->GetThinkerIterator<AActor>();
	while (AActor *thing = mo->player != nullptr ? it.Next() : nullptr)
	{
		if (thing == mo || !(thing->flags & MF_SHOOTABLE) || (thing->flags9 & MF9_D64LATEREMOVE)) continue;
		const int reach = Fix(mo->radius) + Fix(thing->radius) + 4 * UNIT;
		if (abs(Sub(Fix(thing->X()), x)) > reach || abs(Sub(Fix(thing->Y()), y)) > reach) continue;
		P_DamageMobj(thing, mo, mo, TELEFRAG_DAMAGE, NAME_Telefrag);
		thing->flags &= ~(MF_SOLID | MF_SHOOTABLE);
	}

	mo->flags |= MF_TELEPORT;
	const bool ok = MoveTo(mo, x, y);
	mo->flags &= ~MF_TELEPORT;
	return ok;
}

//==========================================================================
//
// For the attacks of the monsters (d64_enemy.cpp)
//
//==========================================================================

bool D64_MoveTo(AActor *mo, const DVector2 &pos)
{
	return MoveTo(mo, Fix(pos.X), Fix(pos.Y));
}

bool D64_HasRoom(AActor *mo)
{
	return TestPlace(mo, Fix(mo->X()), Fix(mo->Y()));
}

// Kex engine 14015a550. The diagonals are 47000 / 65536 long.
bool D64_Step(AActor *mo, int dir, line_t *&door)
{
	static constexpr int DIAGONAL = 47000;
	static constexpr int StepX[8] = { UNIT, DIAGONAL, 0, -DIAGONAL, -UNIT, -DIAGONAL, 0, DIAGONAL };
	static constexpr int StepY[8] = { 0, DIAGONAL, UNIT, DIAGONAL, 0, -DIAGONAL, -UNIT, -DIAGONAL };

	door = nullptr;
	if (MoveTo(mo, Add(Fix(mo->X()), int(StepX[dir] * mo->Speed)), Add(Fix(mo->Y()), int(StepY[dir] * mo->Speed)))) return true;
	if ((mo->flags & MF_FLOAT) && Try.Fits)
	{
		mo->AddZ(Fix(mo->Z()) < Try.Floor ? 4 : -4);
		return true;
	}
	door = Try.Door;
	return false;
}

//==========================================================================
//
// For the scripts of the player (doom64player.zs), of the weapons and of the
// damage (doom64shared.zs)
//
//==========================================================================

static void Push(AActor *mo, unsigned angle, int speed)
{
	SetSpeed(mo, Add(SpeedX(mo), Mul(Cosine(angle), speed)), Add(SpeedY(mo), Mul(Sine(angle), speed)));
}

DEFINE_ACTION_FUNCTION(AActor, D64KexMoves)
{
	PARAM_SELF_PROLOGUE(AActor);
	ACTION_RETURN_BOOL(D64_MovesExactly(self));
}

// Kex engine 1401806e0: forwards, then to the side (1/65536 of a unit).
DEFINE_ACTION_FUNCTION(AActor, D64Thrust)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(forward);
	PARAM_INT(side);
	const unsigned angle = self->Angles.Yaw.BAMs();
	if (forward != 0) Push(self, angle, forward);
	if (side != 0) Push(self, angle - 0x40000000, side);
	return 0;
}

// The kick of a weapon: taken off, which does not round like a push backwards.
DEFINE_ACTION_FUNCTION(AActor, D64KickBack)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(speed);
	const unsigned angle = self->Angles.Yaw.BAMs();
	SetSpeed(self, Sub(SpeedX(self), Mul(Cosine(angle), speed)), Sub(SpeedY(self), Mul(Sine(angle), speed)));
	return 0;
}

// The thrust of a hit (Kex engine 14015ec10): 25 times the damage for a mass of 1, in whole units, away from what hit it. False
// if this thing does not move as in the Kex engine.
DEFINE_ACTION_FUNCTION(AActor, D64DamageThrust)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_OBJECT(inflictor, AActor);
	PARAM_OBJECT(origin, AActor);
	PARAM_INT(damage);
	PARAM_INT(kickback);
	PARAM_ANGLE(given);
	PARAM_BOOL(isgiven);
	if (!D64_MovesExactly(self)) ACTION_RETURN_BOOL(false);

	unsigned angle = isgiven ? given.BAMs() : AngleOf(Sub(Fix(self->X()), Fix(origin->X())), Sub(Fix(self->Y()), Fix(origin->Y())));
	if (damage >= TELEFRAG_DAMAGE) damage = 10000;		// as a teleport of the Kex engine
	int thrust = int(unsigned(damage) * (25u << 16)) / self->Mass;
	if (kickback != 100) thrust = int(thrust * (kickback / 100.));

	// One time in two, what dies high above it falls towards it.
	if (damage < 40 && damage > self->health && Sub(Fix(self->Z()), Fix(origin->Z())) > 64 * UNIT
		&& !(self->flags5 & MF5_NOFORWARDFALL) && (inflictor == nullptr || !(inflictor->flags5 & MF5_NOFORWARDFALL))
		&& (D64_Random() & 1))
	{
		angle += 0x80000000u;
		thrust = int(unsigned(thrust) * 4u);
	}

	thrust >>= 16;
	int speedx = Add(SpeedX(self), Cosine(angle) * thrust), speedy = Add(SpeedY(self), Sine(angle) * thrust);
	if (self->player != nullptr)
	{
		speedx = clamp(speedx, -16 * UNIT, 16 * UNIT);
		speedy = clamp(speedy, -16 * UNIT, 16 * UNIT);
	}
	SetSpeed(self, speedx, speedy);
	ACTION_RETURN_BOOL(true);
}
