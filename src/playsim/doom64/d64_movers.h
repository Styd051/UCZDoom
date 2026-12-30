/*
** d64_movers.h
**
** [UCZDoom] DOOM 64 floors, ceilings, platforms and stairs.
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

#pragma once

#include "dsectoreffect.h"

class AActor;
struct FLevelLocals;
struct line_t;

//==========================================================================
//
// Base of the DOOM 64 sector movers. As in DOOM 64, a sector has a single
// mover at a time, for its floor and its ceiling together, so a mover
// takes both the floor and the ceiling of its sector.
//
//==========================================================================

class DDoom64Mover : public DMover
{
	DECLARE_CLASS(DDoom64Mover, DMover)
	HAS_OBJECT_POINTERS
public:
	void Construct(sector_t *sector);
	void Serialize(FSerializer &arc) override;
	void OnDestroy() override;

protected:
	// Moves a plane towards a height as T_MovePlane of DOOM 64 does (not as sector_t::MoveFloor and MoveCeiling do).
	EMoveResult MoveFloorTo(double speed, double height, bool crush, int direction);
	EMoveResult MoveCeilingTo(double speed, double height, bool crush, int direction);
	// Puts the planes at these heights, then looks at the things: false if there is no room for one of them.
	bool PutFloor(double height, bool crush, bool goback = false);
	bool PutCeiling(double height, bool crush, bool goback = false);
	bool PutPlanes(double floor, double ceiling, bool goback = false);
	void PlayMoverSound(const char *sound) const;

private:
	double SetPlane(int pos, double height);
	bool HasRoom(int pos, double moved, bool crush, bool goback);

protected:
	TObjPtr<DInterpolation*> m_Interp_Ceiling;
	TObjPtr<DInterpolation*> m_Interp_Floor;
};

//==========================================================================
//
// Floors and stairs
//
//==========================================================================

class DDoom64Floor : public DDoom64Mover
{
	DECLARE_CLASS(DDoom64Floor, DDoom64Mover)
public:
	enum EFloorType
	{
		floorLowerToHighest,		// 19: down to the highest neighbouring floor
		floorLowerToLowest,			// 38
		floorTurboLower,			// 36: down to the highest neighbouring floor + 8
		floorRaiseToLowestCeiling,	// 5
		floorRaiseToNearest,		// 119
		floorRaiseToTexture,		// 30: the Kex engine starts it without a speed or a goal
		floorLowerAndChange,		// 37
		floorRaise24,				// 58
		floorRaise24AndChange,		// 59
		floorRaiseAndCrush,			// 56
		floorStairs,				// 8, 100
		floorCustom,				// 212, 228, 229: up or down by the macro integer
		floorCustomToHeight,		// 244, 247: to the height of the macro integer
	};

	void Construct(sector_t *sector, EFloorType type, double speed, double destheight, int direction, bool crush);
	void Serialize(FSerializer &arc) override;
	void Tick() override;

	void SetChange(FTextureID texture, int special) { m_Texture = texture; m_NewSpecial = special; }

protected:
	EFloorType	m_Type;
	double		m_Speed;
	double		m_DestHeight;
	int			m_Direction;
	bool		m_Crush;
	FTextureID	m_Texture;		// floorLowerAndChange: texture and special set at the end
	int			m_NewSpecial;
};

bool D64_DoFloor(FLevelLocals *Level, line_t *line, int tag, DDoom64Floor::EFloorType type, double speed);
bool D64_BuildStairs(FLevelLocals *Level, int tag, double stepsize, double speed);

//==========================================================================
//
// Ceilings and crushers
//
//==========================================================================

class DDoom64Ceiling : public DDoom64Mover
{
	DECLARE_CLASS(DDoom64Ceiling, DDoom64Mover)
public:
	enum ECeilingType
	{
		ceilLowerToFloor,			// 43
		ceilLowerAndCrush,			// 44: to the floor + 8, slower when something is in the way
		ceilCrushAndRaise,			// 25
		ceilFastCrushAndRaise,		// 6
		ceilSilentCrushAndRaise,	// 141
		ceilCustom,					// 210, 226, 227: up or down by the macro integer
		ceilCrushAndRaiseOnce,		// 232: down to the floor + 8, crushing, then back up
		ceilCustomToHeight,			// 245, 252: to the height of the macro integer
	};

	void Construct(sector_t *sector, ECeilingType type, int tag, double speed, double bottom, double top, int direction, bool crush, bool silent);
	void Serialize(FSerializer &arc) override;
	void Tick() override;

	int GetTag() const { return m_Tag; }
	bool IsMoving() const { return m_Direction != 0; }
	void Stop() { m_OldDirection = m_Direction; m_Direction = 0; }
	void Resume() { m_Direction = m_OldDirection; }

protected:
	ECeilingType m_Type;
	int			m_Tag;
	double		m_Speed;
	double		m_BottomHeight;
	double		m_TopHeight;
	int			m_Direction;	// 1 = up, -1 = down, 0 = stopped (in stasis)
	int			m_OldDirection;
	bool		m_Crush;
	bool		m_Silent;
};

bool D64_DoCeiling(FLevelLocals *Level, int tag, DDoom64Ceiling::ECeilingType type, double speed);
bool D64_CeilingCrushStop(FLevelLocals *Level, int tag);

//==========================================================================
//
// Platforms
//
//==========================================================================

class DDoom64Plat : public DDoom64Mover
{
	DECLARE_CLASS(DDoom64Plat, DDoom64Mover)
public:
	enum EPlatType
	{
		platPerpetualRaise,			// 53
		platRaiseAndChange,			// 66, 67
		platRaiseToNearestAndChange,// 22
		platDownWaitUpStay,			// 10
		platBlazeDWUS,				// 121
		platUpWaitDownStay,			// 122
		platBlazeUWDS,				// 123
		platCustomDownUp,			// 236: down by the macro integer, wait, up, stay
		platCustomDownUpFast,		// 237
		platCustomUpDown,			// 238: up by the macro integer, wait, down, stay
		platCustomUpDownFast,		// 239
	};

	enum EPlatState
	{
		down = -1,
		waiting = 0,
		up = 1,
		in_stasis = 2,
	};

	void Construct(sector_t *sector, EPlatType type, int tag, double speed, double low, double high, int wait, EPlatState status);
	void Serialize(FSerializer &arc) override;
	void Tick() override;

	int GetTag() const { return m_Tag; }
	bool IsStopped() const { return m_Status == in_stasis; }
	void Stop() { m_OldStatus = m_Status; m_Status = in_stasis; }
	void Resume() { m_Status = m_OldStatus; }

protected:
	EPlatType	m_Type;
	int			m_Tag;
	double		m_Speed;
	double		m_Low;
	double		m_High;
	int			m_Wait;
	int			m_Count;
	EPlatState	m_Status;
	EPlatState	m_OldStatus;
};

bool D64_DoPlat(FLevelLocals *Level, line_t *line, int tag, DDoom64Plat::EPlatType type, int amount);
bool D64_StopPlat(FLevelLocals *Level, int tag);

//==========================================================================
//
// Split sectors (specials 214 and 241): floor and ceiling move together
//
//==========================================================================

class DDoom64Split : public DDoom64Mover
{
	DECLARE_CLASS(DDoom64Split, DDoom64Mover)
public:
	void Construct(sector_t *sector, double ceilingdest, int ceilingdir, double floordest, int floordir);
	void Serialize(FSerializer &arc) override;
	void Tick() override;

protected:
	double		m_CeilingDest;
	double		m_FloorDest;
	int			m_CeilingDir;
	int			m_FloorDir;
};

// 'together': 214, floor and ceiling move the same way (an elevator);
// otherwise 241, they move apart (or closer with a negative macro integer).
bool D64_SplitSector(FLevelLocals *Level, int tag, bool together);

//==========================================================================
//
// Helpers shared with the doors
//
//==========================================================================

// A sector moved by a thinker cannot start another one (one mover per sector).
bool D64_SectorBusy(const sector_t *sec);
// Heights of the neighbouring sectors, with the values of DOOM 64 when there is none.
double D64_LowestCeilingSurrounding(const sector_t *sec);
double D64_HighestCeilingSurrounding(const sector_t *sec);
double D64_LowestFloorSurrounding(const sector_t *sec);
double D64_HighestFloorSurrounding(const sector_t *sec);
double D64_NextHighestFloor(const sector_t *sec);
