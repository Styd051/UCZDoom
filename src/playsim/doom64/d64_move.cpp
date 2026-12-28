/*
** d64_move.cpp
**
** [UCZDoom] The moves of the player as the DOOM 64 Kex engine computes them.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Written from the behaviour of the Kex engine (14017ff70, 140160e10,
** 140164fe0, 140164c90, 140164a80, 140164950, 14017a100, 14017a020, 140161a80,
** 140161890, 140188a50, 1401557f0, 1401555f0, 14017e880), checked with DOOM64-RE (p_user.c,
** p_move.c, p_slide.c, p_maputl.c) and with the traces of the original demos.
**
** The original demos only hold buttons: they stay right if every number does.
** So these moves use the whole numbers of the original (1/65536 of a unit) and
** round where it rounds. The actors keep them in floating point, which holds
** them exactly. What the Kex engine does, and UZDoom does not:
** - a move is done at once or not at all, whatever the speed; then comes the
**   slide along the first wall met by three corners of the player;
** - the blocks and the nodes are those of the map: a line which is not in a
**   block does not stop anyone, and things are in the block of their centre;
** - the side of a line is found with whole units;
** - only one item is picked up by each move tried, once it is done;
** - the player slows down and stops whatever the keys are.
**
** Kept from UZDoom: the crossed lines run through P_ActivateLine, so that the
** mods hear of them, and a mod may still tell which things meet.
**
*/

#include <algorithm>

#include "actor.h"
#include "actorinlines.h"
#include "c_cvars.h"
#include "d_player.h"
#include "doomstat.h"
#include "filesystem.h"
#include "g_levellocals.h"
#include "p_local.h"
#include "p_spec.h"
#include "printf.h"
#include "r_utility.h"
#include "vm.h"

#include "d64_demo.h"
#include "d64_move.h"

CVAR(Bool, d64_kexmoves, true, CVAR_ARCHIVE | CVAR_SERVERINFO)

bool P_CanCollideWith(AActor *tmthing, AActor *thing);
void P_CollidedWith(AActor *const collider, AActor *const collidee);
void PlayerLandedOnThing(AActor *mo, AActor *onmobj);

//==========================================================================
//
// Whole numbers, as the original: 16.16, with the overflows of 32 bits.
//
//==========================================================================

static constexpr int UNIT = 1 << 16;
static constexpr int BLOCKSHIFT = 23;	// blocks of 128 units

static int Fix(double value) { return FloatToFixed(value); }
static double Real(int value) { return value / 65536.; }
static int Add(int a, int b) { return int(unsigned(a) + unsigned(b)); }
static int Sub(int a, int b) { return int(unsigned(a) - unsigned(b)); }
static int Mul(int a, int b) { return int((int64_t(a) * b) >> 16); }

static int Div(int a, int b)
{
	if (abs(a) >> 14 >= abs(b)) return (a ^ b) < 0 ? INT_MIN : INT_MAX;
	return int((int64_t(a) << 16) / b);
}

// The sines of the original, from sinetable.lmp of Doom64.kpf: they are up to 27 / 65536 away from the real ones.
static const int *Sines()
{
	static constexpr int COUNT = 10240;		// 8192 for a turn, and a quarter more for the cosines
	static int table[COUNT];
	static int fromlump = -2;

	const int lump = fileSystem.CheckNumForFullName("sinetable.lmp");
	if (lump == fromlump) return table;
	fromlump = lump;

	if (lump >= 0 && fileSystem.FileLength(lump) >= ptrdiff_t(sizeof(table)))
	{
		auto data = fileSystem.ReadFile(lump);
		for (int i = 0; i < COUNT; i++) table[i] = LittleLong(((const int *)data.data())[i]);
	}
	else
	{
		Printf("No sinetable.lmp of Doom64.kpf: the moves of the player will not be exactly those of the original\n");
		for (int i = 0; i < COUNT; i++) table[i] = int(sin((i + 0.5) * (M_PI / 4096)) * UNIT);
	}
	return table;
}

static int Sine(unsigned angle) { return Sines()[angle >> 19]; }
static int Cosine(unsigned angle) { return Sines()[(angle >> 19) + 2048]; }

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
	return IsKexPlayer(mo) && !(mo->flags & MF_NOGRAVITY) && !(mo->flags2 & MF2_FLY) && mo->waterlevel == 0
		&& !(mo->player->cheats & (CF_NOCLIP2 | CF_FLY | CF_NOVELOCITY));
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
	line_t *Lines[64];					// those with something to do when they are crossed
	int NumLines;
} Try;

static int FloorAt(const sector_t *sec) { return Fix(sec->floorplane.ZatPoint(DVector2(Real(Try.X), Real(Try.Y)))); }
static int CeilingAt(const sector_t *sec) { return Fix(sec->ceilingplane.ZatPoint(DVector2(Real(Try.X), Real(Try.Y)))); }

// False if it stops the player.
static bool TestThing(AActor *mo, AActor *thing)
{
	if (thing == mo || !(thing->flags & (MF_SOLID | MF_SPECIAL | MF_SHOOTABLE))) return true;
	if ((thing->ObjectFlags & OF_EuthanizeMe) || (thing->flags9 & MF9_D64LATEREMOVE)) return true;

	const int dx = abs(Sub(Fix(thing->X()), Try.X)), dy = abs(Sub(Fix(thing->Y()), Try.Y));
	const int distance = dx < dy ? dx + dy - (dx >> 1) : dx + dy - (dy >> 1);
	if (Fix(thing->radius) + Fix(mo->radius) - distance <= 0) return true;

	// What UZDoom and the mods may ask for.
	if ((thing->flags2 | mo->flags2) & MF2_THRUACTORS) return true;
	if ((thing->ThruBits & mo->ThruBits) && ((thing->flags8 | mo->flags8) & MF8_ALLOWTHRUBITS)) return true;
	if ((mo->flags6 & MF6_THRUSPECIES) && mo->GetSpecies() == thing->GetSpecies()) return true;
	if ((dmflags3 & DF3_NO_PLAYER_CLIP) && thing->player != nullptr && thing->player->mo == thing && mo->IsFriend(thing)) return true;
	if ((thing->flags & MF_SOLID) && !P_CanCollideWith(mo, thing)) return true;

	if ((thing->flags & MF_SPECIAL) && (mo->flags & MF_PICKUP))
	{
		Try.Item = thing;
		return true;
	}
	if (!(thing->flags & MF_SOLID)) return true;
	mo->BlockingMobj = thing;
	return false;
}

// False if it stops the player.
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
	if (back == nullptr || (line->flags & (ML_BLOCKING | ML_BLOCKEVERYTHING | ML_BLOCK_PLAYERS)))
	{
		mo->BlockingLine = line;
		return false;
	}

	const int frontfloor = FloorAt(front), frontceiling = CeilingAt(front), backfloor = FloorAt(back), backceiling = CeilingAt(back);
	if (frontfloor == frontceiling || backfloor == backceiling)
	{
		mo->BlockingLine = line;	// closed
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

// Finds what is there. False if something stops the player; the heights are then those found so far.
static bool TestPlace(AActor *mo, int x, int y)
{
	FLevelLocals *Level = mo->Level;
	Try.X = x;
	Try.Y = y;
	Try.Sector = Try.FloorSector = Try.CeilingSector = PointInSector(Level, x, y);
	Try.Floor = Try.DropOff = FloorAt(Try.Sector);
	Try.Ceiling = CeilingAt(Try.Sector);
	Try.Item = nullptr;
	Try.NumLines = 0;
	mo->BlockingMobj = nullptr;
	mo->BlockingLine = nullptr;
	if (mo->flags & MF_NOCLIP) return true;

	const int radius = Fix(mo->radius);
	const int left = std::max(0, BlockX(Level, Sub(x, radius))), right = std::min(Level->Doom64BlockmapSize[0] - 1, BlockX(Level, Add(x, radius)));
	const int bottom = std::max(0, BlockY(Level, Sub(y, radius))), top = std::min(Level->Doom64BlockmapSize[1] - 1, BlockY(Level, Add(y, radius)));

	for (int bx = left; bx <= right; bx++)
	{
		for (int by = bottom; by <= top; by++)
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
	for (int bx = left; bx <= right; bx++)
	{
		for (int by = bottom; by <= top; by++)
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
static bool LooksAhead()
{
	return !D64_IsDemo();
}

static int LookAhead(int place, int speed)
{
	return abs(speed) > 0xfffff ? Add(place, speed / 2) : place;
}

int D64_CrossedSide(const AActor *mo, const line_t *line)
{
	int x = Fix(mo->X()), y = Fix(mo->Y());
	if (PointOnLineSide(x, y, line) != 0) return 1;
	return LooksAhead() ? PointOnLineSide(LookAhead(x, SpeedX(mo)), LookAhead(y, SpeedY(mo)), line) : 0;
}

static void CrossLines(AActor *mo, int oldx, int oldy)
{
	FLevelLocals *Level = mo->Level;
	const bool ahead = LooksAhead();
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

		if (mo->player->cheats & CF_PREDICTING)
		{
			P_PredictLine(line, mo, oldside, SPAC_Cross);
			continue;
		}
		P_ActivateLine(line, mo, oldside, SPAC_Cross);
		if (ahead && PointOnLineSide(x, y, line) != side) last = Level->maptime;
		if (mo->ObjectFlags & OF_EuthanizeMe) return;
	}
}

static bool MoveTo(AActor *mo, int x, int y)
{
	const bool predicting = !!(mo->player->cheats & CF_PREDICTING);
	const int oldx = Fix(mo->X()), oldy = Fix(mo->Y());
	sector_t *oldsec = mo->Sector;

	mo->flags6 |= MF6_INTRYMOVE;	// as P_TryMove, for the mods
	bool ok = TestPlace(mo, x, y);
	if (!ok && mo->BlockingMobj != nullptr && !predicting) P_CollidedWith(mo, mo->BlockingMobj);

	if (ok && !(mo->flags & MF_NOCLIP))
	{
		const int z = Fix(mo->Z()), height = Fix(mo->Height);
		ok = Sub(Try.Ceiling, Try.Floor) >= height;
		if (!(mo->flags & MF_TELEPORT)) ok = ok && Sub(Try.Ceiling, z) >= height && Sub(Try.Floor, z) <= Fix(mo->MaxStepHeight);
		if (!(mo->flags & (MF_DROPOFF | MF_FLOAT))) ok = ok && Sub(Try.Floor, Try.DropOff) <= Fix(mo->MaxDropOffHeight);
	}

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
// The move of the player (Kex engine 14017ff70), in two halves for
// AActor::Tick, which then counts the tics of their image.
//
//==========================================================================

double D64_XYMovement(AActor *mo)
{
	player_t *player = mo->player;
	const double oldfloorz = mo->floorz;

	if (SpeedX(mo) != 0 || SpeedY(mo) != 0)
	{
		if (!MoveTo(mo, Add(Fix(mo->X()), SpeedX(mo)), Add(Fix(mo->Y()), SpeedY(mo)))) Slide(mo);
		if (mo->ObjectFlags & OF_EuthanizeMe) return oldfloorz;

		// A corpse does not stop half-way off a step.
		if (mo->Z() <= mo->floorz && (!(mo->flags & MF_CORPSE) || mo->floorz == mo->Sector->floorplane.ZatPoint(mo)))
		{
			const int speedx = SpeedX(mo), speedy = SpeedY(mo);
			if (abs(speedx) < 0x1000 && abs(speedy) < 0x1000)
			{
				if (!(player->cheats & CF_PREDICTING)) PlayIdle(mo);
				SetSpeed(mo, 0, 0);
			}
			else
			{
				SetSpeed(mo, (speedx >> 8) * 0xd2, (speedy >> 8) * 0xd2);
				const double friction = P_GetFriction(mo, nullptr) / ORIG_FRICTION;		// ice or mud of a mod
				if (friction != 1) SetSpeed(mo, int(SpeedX(mo) * friction), int(SpeedY(mo) * friction));
			}
		}
	}

	player->onground = mo->Z() <= mo->floorz;	// before the fall of this tic
	return oldfloorz;
}

void D64_ZMovement(AActor *mo)
{
	player_t *player = mo->player;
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
		// Starts to fall at 2 units a tic, then 1 more every tic, with the gravity of the map and of the player.
		speed = speed == 0 ? -Fix(2. * mo->Level->gravity * mo->Sector->gravity * 0.00125) : speed - Fix(mo->GetGravity());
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

bool D64_IsNearSector(const AActor *mo, const sector_t *sector)
{
	if (sector->Lines.Size() == 0) return false;
	int left = INT_MAX, right = INT_MIN, bottom = INT_MAX, top = INT_MIN;
	for (const line_t *line : sector->Lines)
	{
		left = std::min(left, Fix(line->bbox[BOXLEFT]));
		right = std::max(right, Fix(line->bbox[BOXRIGHT]));
		bottom = std::min(bottom, Fix(line->bbox[BOXBOTTOM]));
		top = std::max(top, Fix(line->bbox[BOXTOP]));
	}

	constexpr int MARGIN = 32 * UNIT;
	const FLevelLocals *Level = mo->Level;
	const int bx = BlockX(Level, Fix(mo->X())), by = BlockY(Level, Fix(mo->Y()));
	return bx >= BlockX(Level, Sub(left, MARGIN)) && bx <= BlockX(Level, Add(right, MARGIN))
		&& by >= BlockY(Level, Sub(bottom, MARGIN)) && by <= BlockY(Level, Add(top, MARGIN));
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
		mo->player->viewz += mo->Z() - oldz;
		mo->UpdateRenderSectorList();
	}
	return Try.Ceiling - Try.Floor >= height;
}

//==========================================================================
//
// A teleport (Kex engine 14017e7c0 and 14017e880): what is there dies first
//
//==========================================================================

bool D64_TeleportPlayer(AActor *mo, const DVector2 &pos)
{
	const int x = Fix(pos.X), y = Fix(pos.Y);
	auto it = mo->Level->GetThinkerIterator<AActor>();
	while (AActor *thing = it.Next())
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
// For the scripts of the player (doom64player.zs) and of the weapons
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
