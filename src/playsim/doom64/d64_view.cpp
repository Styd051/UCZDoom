/*
** d64_view.cpp
**
** [UCZDoom] DOOM 64 effects on the view: the quake of line special 225 and
** the cameras of specials 200, 201 and 243.
**
** Behaviour of the Kex engine (P_UseSpecialLine 14017a910; quake: thinker
** 140162330, view 140188d70, weapon 140191220; cameras: 1401540f0, thinkers
** AimCamera 140153eb0 and MoveCamera 140154630; see docs/doom64/kex/
** kex-notes.md, "Séisme" and "Caméras"), compared with DOOM64-RE (p_misc.c
** T_Quake, T_AimCamera, P_SetAimCamera, T_MoveCamera, P_SetMovingCamera;
** r_main.c, r_phase3.c) and Doom64EX (p_spec.cc). Written for UZDoom: no
** code is copied. The view of a camera uses UZDoom's player camera
** (player_t::camera), which also hides the weapon and hears the sounds
** from there, as the Kex engine does.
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
#include "doomstat.h"
#include "gi.h"
#include "menu.h"
#include "actor.h"
#include "actorinlines.h"
#include "m_fixed.h"
#include "serialize_obj.h"
#include "d_player.h"
#include "g_levellocals.h"
#include "s_sound.h"
#include "serializer_doom.h"
#include "statnums.h"
#include "c_cvars.h"
#include "printf.h"

#include "d64_macros.h"
#include "d64_random.h"
#include "d64_title.h"
#include "d64_view.h"

// The quake sound: Kex sound 83 (SFX_115), which loops (sound/d64_sound.cpp).
static const char *const D64_SND_QUAKE = "doom64/misc/quake";

// What the quake adds to the view, in the units of the Kex engine (as its
// globals 140669324 and 140669328): an angle (BAM) and a height (16.16).
static int D64QuakeAngle;
static int D64QuakeHeight;

// d64_debugquake 1: prints the offsets of each tic of a quake (tests).
CVAR(Bool, d64_debugquake, false, 0)

//==========================================================================
//
// DDoom64Quake (Kex engine 140162330)
//
// Each tic, two random numbers: the view turns by about 1.4 degrees or not
// at all, and rises by about 4 units or not at all:
// ((r & 1) << 24) - 0x80 and ((r & 1) << 18) - 2. DOOM64-RE takes
// 128 << 16 and 2 << 16 away, for a shake of 0.7 degree and 2 units either
// way; the Kex engine keeps Doom64EX's values. The tic the count runs out,
// the view comes back and the sound stops. Like all the thinkers of the Kex
// engine, it runs before the things: with the lights (STAT_LIGHT), in the
// order they were made.
//
//==========================================================================

class DDoom64Quake : public DThinker
{
	DECLARE_CLASS(DDoom64Quake, DThinker)
public:
	static const int DEFAULT_STAT = STAT_LIGHT;

	void Construct(int tics)
	{
		m_Tics = tics;
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("tics", m_Tics);
	}

	void Tick() override
	{
		if (--m_Tics < 1)
		{
			D64QuakeAngle = D64QuakeHeight = 0;
			soundEngine->StopSoundID(S_FindSound(D64_SND_QUAKE));
			if (d64_debugquake) Printf("D64QUAKE tic %d: ends\n", Level->maptime);
			Destroy();
			return;
		}
		D64QuakeAngle = ((D64_Random() & 1) << 24) - 0x80;
		D64QuakeHeight = ((D64_Random() & 1) << 18) - 2;
		if (d64_debugquake)
		{
			Printf("D64QUAKE tic %d: angle %08x (%.4f degrees), height %08x (%.5f), %d tics left\n", Level->maptime,
				uint32_t(D64QuakeAngle), DAngle::fromBam(uint32_t(D64QuakeAngle)).Normalized180().Degrees(), uint32_t(D64QuakeHeight),
				D64QuakeHeight / 65536., m_Tics);
		}
	}

	void OnDestroy() override
	{
		// Also when the map ends during a quake.
		D64QuakeAngle = D64QuakeHeight = 0;
		Super::OnDestroy();
	}

	int m_Tics = 0;
};

IMPLEMENT_CLASS(DDoom64Quake, false, false)

//==========================================================================
//
// D64_StartQuake
//
// The sound plays from no place, at full volume, unless the game runs
// without sound (the Kex engine's -nosound); its table entry makes it loop.
//
//==========================================================================

bool D64_StartQuake(FLevelLocals *Level, int tics)
{
	Level->CreateThinker<DDoom64Quake>(tics);
	S_Sound(CHAN_AUTO, CHANF_LOOP, D64_SND_QUAKE, 1, ATTN_NONE);
	return true;
}

//==========================================================================
//
// Offsets of the view and of the weapon
//
// The Kex engine adds the angle to the view's and the height to the eyes'
// (140188d70), for the player and for the cameras. The weapon of a player
// standing on the floor moves by the angle >> 24 and the height >> 16 in its
// 320 x 240 frame (140191220): 0 or -1 across, 3 or -1 up and down.
//
//==========================================================================

void D64_GetQuakeViewOffsets(DAngle &yaw, double &z)
{
	yaw = DAngle::fromBam(uint32_t(D64QuakeAngle));
	z = D64QuakeHeight / 65536.;
}

FVector2 D64_GetQuakeWeaponOffset(const player_t *player)
{
	if (player == nullptr || !player->onground || (D64QuakeAngle == 0 && D64QuakeHeight == 0)) return FVector2(0, 0);
	return FVector2(float(D64QuakeAngle >> 24), float(D64QuakeHeight >> 16));
}

// The automap (Kex engine 140136ed0) moves by the angle >> 7 and the height, taken as map units.
DVector2 D64_GetQuakeMapOffset()
{
	return DVector2((D64QuakeAngle >> 7) / 65536., D64QuakeHeight / 65536.);
}

//==========================================================================
//
// Cameras
//
// The Kex engine keeps, for each player, the thing the view comes from
// (cameratarget, as UZDoom's player_t::camera). While it is not the player,
// neither the weapon nor the screen flashes are drawn.
//
//==========================================================================

static constexpr uint32_t D64_ANG1 = 0xB60B60;		// ANG1, turn of a moving camera per tic
static constexpr uint32_t D64_ANG5 = 0x38E38E3;		// ANG5, turn of an aiming camera per tic
static constexpr int D64_CAMMOVETICS = 164;			// tics of each part of a moving camera's path

bool D64_ViewFromCamera(const player_t *player)
{
	return player != nullptr && player->camera != nullptr && player->camera != player->mo;
}

// The player of the activator; the first player without one. With a thing that is not a
// player, the Kex engine's camera specials would read from a null player (DOOM64-RE uses the
// first player for every camera).
static int D64_CameraPlayerNum(FLevelLocals *Level, AActor *activator)
{
	if (activator != nullptr && activator->player != nullptr) return int(activator->player - players);
	return Level->PlayerInGame(0) ? 0 : -1;
}

static player_t *D64_CameraPlayer(FLevelLocals *Level, int num)
{
	if (num < 0 || num >= MAXPLAYERS || !Level->PlayerInGame(num)) return nullptr;
	player_t *player = Level->Players[num];
	return player->mo != nullptr ? player : nullptr;
}

static AActor *D64_ViewThing(player_t *player)
{
	return player->camera != nullptr ? player->camera.Get() : player->mo;
}

// The view moves at once to its new thing, without interpolation (Kex engine 140188d70).
static void D64_SetView(player_t *player, AActor *thing)
{
	player->camera = thing;
	thing->renderflags |= RF_NOINTERPOLATEVIEW;
}

// The first thing of this thing id, in the order of the thinkers, as the Kex engine looks
// through its list of things; with 'camera', only the cameras (thing type 0).
static AActor *D64_FindThing(FLevelLocals *Level, int tid, bool camera)
{
	static PClassActor *cameraclass = PClass::FindActor("Doom64Camera");
	auto it = Level->GetThinkerIterator<AActor>();
	AActor *mo;
	while ((mo = it.Next()) != nullptr)
	{
		if (mo->tid == tid && (!camera || (cameraclass != nullptr && mo->IsKindOf(cameraclass)))) return mo;
	}
	return nullptr;
}

// Turns 'from' towards 'to' by 'step', or straight to it when it is nearer (angles as BAM).
static uint32_t D64_TurnTowards(uint32_t from, uint32_t to, uint32_t step)
{
	const uint32_t delta = to - from;
	if (uint32_t(delta - step) < uint32_t(0u - (2 * step - 1))) return delta > 0x7fffffff ? from - step : from + step;
	return to;
}

static uint32_t D64_AngleTo(double dx, double dy)
{
	return DVector2(dx, dy).Angle().BAMs();
}

//==========================================================================
//
// DDoom64AimCamera (Kex engine 140153eb0)
//
// Special 200: each tic the camera turns towards the player, at most 5
// degrees. It stops when the view leaves this camera or comes back to the
// player. DOOM64-RE's test is always true, so its camera faces the player at
// once.
//
//==========================================================================

class DDoom64AimCamera : public DThinker
{
	DECLARE_CLASS(DDoom64AimCamera, DThinker)
	HAS_OBJECT_POINTERS
public:
	static const int DEFAULT_STAT = STAT_LIGHT;

	void Construct(AActor *camera, int playernum)
	{
		m_Camera = camera;
		m_Player = playernum;
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("camera", m_Camera)
			("player", m_Player);
	}

	void Tick() override
	{
		player_t *player = D64_CameraPlayer(Level, m_Player);
		AActor *view = player != nullptr ? D64_ViewThing(player) : nullptr;
		if (view == nullptr || view != m_Camera || view == player->mo)
		{
			Destroy();
			return;
		}
		const uint32_t target = D64_AngleTo(player->mo->X() - view->X(), player->mo->Y() - view->Y());
		view->Angles.Yaw = DAngle::fromBam(D64_TurnTowards(view->Angles.Yaw.BAMs(), target, D64_ANG5));
	}

	TObjPtr<AActor *> m_Camera = MakeObjPtr<AActor *>(nullptr);
	int m_Player = 0;
};

IMPLEMENT_CLASS(DDoom64AimCamera, false, true)

IMPLEMENT_POINTERS_START(DDoom64AimCamera)
	IMPLEMENT_POINTER(m_Camera)
IMPLEMENT_POINTERS_END

//==========================================================================
//
// D64_SetAimCamera (Kex engine 1401540f0)
//
// The first thing of thing id 'tag' becomes the view, unless the view
// already comes from a thing of this thing id. When it is the player, the
// view is the player's again; otherwise, with 200, the camera faces the
// player and keeps turning towards them (DDoom64AimCamera).
//
//==========================================================================

bool D64_SetAimCamera(FLevelLocals *Level, AActor *activator, int tag, bool aim)
{
	const int playernum = D64_CameraPlayerNum(Level, activator);
	player_t *player = D64_CameraPlayer(Level, playernum);
	if (player == nullptr) return false;
	if (D64_ViewThing(player)->tid == tag) return false;

	AActor *mo = D64_FindThing(Level, tag, false);
	if (mo == nullptr) return false;

	D64_SetView(player, mo);
	if (mo != player->mo && aim)
	{
		mo->Angles.Yaw = DAngle::fromBam(D64_AngleTo(player->mo->X() - mo->X(), player->mo->Y() - mo->Y()));
		Level->CreateThinker<DDoom64AimCamera>(mo, playernum);
	}
	return true;
}

//==========================================================================
//
// D64_PlaceCamera
//
// The Kex engine writes the new place in the camera and nothing else: the
// floor and the ceiling that bound its height (floorz, ceilingz) stay those
// of the place where the map put it. A camera that flies into a floor goes
// on through it, instead of jumping on top of it. SetOrigin would take the
// heights of the new place.
// Maps also fly a common thing, an item for example. In the Kex engine it
// stays in the block of its first place, so a player that it flies through
// does not pick it up: here it leaves the blocks.
//
//==========================================================================

static void D64_PlaceCamera(AActor *camera, const DVector3 &pos, bool moving)
{
	const double floorz = camera->floorz, ceilingz = camera->ceilingz, dropoffz = camera->dropoffz;
	if (!(camera->flags & MF_NOBLOCKMAP))
	{
		FLinkContext ctx;
		camera->UnlinkFromWorld(&ctx);
		camera->flags |= MF_NOBLOCKMAP;
		camera->LinkToWorld(&ctx);
	}
	camera->SetOrigin(pos, moving);
	camera->floorz = floorz;
	camera->ceilingz = ceilingz;
	camera->dropoffz = dropoffz;
}

//==========================================================================
//
// DDoom64MoveCamera (Kex engine 140154630)
//
// Special 243. Each tic, the thing of the view:
// - turns towards the camera of thing id 'tag', at most 1 degree a tic;
// - from 48 units away, tilts up or down towards it, at most 1 degree;
// - moves along its path: 164 tics to the camera of thing id tag + 1, then
//   tag + 2..., in steps of a 164th (16.16 fixed point, as the Kex engine).
// With no next camera, the thinker ends and the view stays where it is.
//
//==========================================================================

class DDoom64MoveCamera : public DThinker
{
	DECLARE_CLASS(DDoom64MoveCamera, DThinker)
public:
	static const int DEFAULT_STAT = STAT_LIGHT;

	void Construct(int playernum, const DVector3 &target, int next)
	{
		m_Player = playernum;
		m_Target[0] = FloatToFixed(target.X);
		m_Target[1] = FloatToFixed(target.Y);
		m_Target[2] = FloatToFixed(target.Z);
		m_Tic = D64_CAMMOVETICS;
		m_Next = next;
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("player", m_Player)
			.Array("target", m_Target, 3)
			.Array("step", m_Step, 3)
			("tic", m_Tic)
			("next", m_Next);
	}

	void Tick() override
	{
		player_t *player = D64_CameraPlayer(Level, m_Player);
		if (player == nullptr)
		{
			Destroy();
			return;
		}
		AActor *view = D64_ViewThing(player);
		const int pos[3] = { FloatToFixed(view->X()), FloatToFixed(view->Y()), FloatToFixed(view->Z()) };

		// Turn towards the first camera.
		const uint32_t target = D64_AngleTo(FixedToFloat(m_Target[0] - pos[0]), FixedToFloat(m_Target[1] - pos[1]));
		view->Angles.Yaw = DAngle::fromBam(D64_TurnTowards(view->Angles.Yaw.BAMs(), target, D64_ANG1));

		// Tilt towards it (the Kex engine's pitch looks up for positive angles, UZDoom's down).
		const int dx = abs(pos[0] - m_Target[0]), dy = abs(pos[1] - m_Target[1]);
		const int dist = dx + dy - (min(dx, dy) >> 1);
		if (dist >= 48 * FRACUNIT)
		{
			const uint32_t pitch = D64_AngleTo(FixedToFloat(dist), FixedToFloat(m_Target[2] - pos[2]));
			const uint32_t newpitch = D64_TurnTowards((-view->Angles.Pitch).BAMs(), pitch, D64_ANG1);
			view->Angles.Pitch = -DAngle::fromBam(newpitch).Normalized180();
		}

		// Move along the path.
		if (++m_Tic < D64_CAMMOVETICS)
		{
			D64_PlaceCamera(view, DVector3(FixedToFloat(pos[0] + m_Step[0]), FixedToFloat(pos[1] + m_Step[1]), FixedToFloat(pos[2] + m_Step[2])), true);
			return;
		}
		AActor *next = D64_FindThing(Level, m_Next, true);
		if (next != nullptr)
		{
			m_Step[0] = (FloatToFixed(next->X()) - pos[0]) / D64_CAMMOVETICS;
			m_Step[1] = (FloatToFixed(next->Y()) - pos[1]) / D64_CAMMOVETICS;
			m_Step[2] = (FloatToFixed(next->Z()) - pos[2]) / D64_CAMMOVETICS;
			m_Tic = 0;
			m_Next++;
			return;
		}
		Destroy();
	}

	int m_Player = 0;
	int m_Target[3] = {};	// the first camera (16.16)
	int m_Step[3] = {};		// move per tic (16.16)
	int m_Tic = 0;
	int m_Next = 0;			// thing id of the next camera
};

IMPLEMENT_CLASS(DDoom64MoveCamera, false, false)

//==========================================================================
//
// D64_SetMovingCamera (Kex engine 14017a910, case 0xf3)
//
// The first thing of thing id 'tag' becomes the view: it takes the angle
// and the place (not the height) of the thing the view came from, then
// flies to the cameras tag + 1, tag + 2... looking at where it stood. Only a
// player activator has a view (the Kex engine then does nothing); the
// special always succeeds, as in the Kex engine and Doom64EX (DOOM64-RE:
// never). Unlike DOOM64-RE, the first thing need not be a camera.
//
//==========================================================================

bool D64_SetMovingCamera(FLevelLocals *Level, AActor *activator, int tag)
{
	if (activator == nullptr || activator->player == nullptr) return true;
	const int playernum = int(activator->player - players);
	player_t *player = D64_CameraPlayer(Level, playernum);
	if (player == nullptr) return true;

	AActor *mo = D64_FindThing(Level, tag, false);
	if (mo == nullptr) return true;

	AActor *view = D64_ViewThing(player);
	Level->CreateThinker<DDoom64MoveCamera>(playernum, mo->Pos(), mo->tid + 1);
	mo->Angles.Yaw = view->Angles.Yaw;
	D64_PlaceCamera(mo, DVector3(view->X(), view->Y(), mo->Z()), false);
	D64_SetView(player, mo);
	return true;
}

//==========================================================================
//
// D64_FieldOfView
//
// Kex engine 140189330: r_fov is the angle from the top to the bottom of the
// screen, whatever its shape and wherever the view comes from: 74 degrees,
// unless the player changes it; always 74 in the title map and in the demos.
// UZDoom counts the width of a 4:3 screen: its 90 is 73.74 from top to
// bottom, as on the N64 (DOOM64-RE r_main.c, guFrustum), and everything looks
// 0.47 % bigger. So 90 stands for the 74 of the Kex engine here, and the other
// angles follow.
//
//==========================================================================

static constexpr double KEX_FOV = 74;
static constexpr double UZDOOM_FOV = 90;

double D64_FieldOfView(player_t *player, double fov)
{
	if (!(gameinfo.flags & GI_DOOM64)) return fov;

	AActor *camera = player->camera;
	const bool ownview = camera == nullptr || camera->player != nullptr;
	// A mod can give its own angle to a camera.
	if (ownview || ((camera->flags9 & MF9_D64PHYSICS) && camera->CameraFOV == UZDOOM_FOV))
	{
		if (D64_IsTitleMap()) fov = UZDOOM_FOV;
		else if (!ownview) fov = player->DesiredFOV;
	}
	return 2 * g_atan(g_tan(fov * M_PI / 360) * g_tan(KEX_FOV * M_PI / 360) / 0.75) * 180 / M_PI;
}

//==========================================================================
//
// D64_ViewAngle
//
// Kex engine 140189330: half a radian is added to the field of view up and
// down, and the angle to the side is cut to whole degrees: 65 at 16:9.
//
//==========================================================================

double D64_ViewAngle(double fov, double aspect)
{
	const double vertical = 2 * g_atan(g_tan(fov * M_PI / 360) * 0.75);
	return floor(g_atan(g_tan((vertical + 0.5) * 0.5) * aspect) * 180 / M_PI);
}

//==========================================================================
//
// D64_PictureAngle
//
// The side of the picture itself: the one of its corners in a tilted view.
// UZDoom only guesses it (HWDrawInfo::FrustumAngle), up to 9 degrees too
// wide, which can be more than D64_ViewAngle.
//
//==========================================================================

double D64_PictureAngle(double fov, double aspect, double pitch)
{
	const double top = g_tan(fov * M_PI / 360) * 0.75;
	const double ahead = g_cos(pitch * M_PI / 180) - top * fabs(g_sin(pitch * M_PI / 180));
	return ahead > 0 ? g_atan(top * aspect / ahead) * 180 / M_PI : 180;
}

//==========================================================================
//
// D64_SetFOV
//
//==========================================================================

void D64_SetFOV(player_t *player, float fov)
{
	const bool moving = player->FOV != player->DesiredFOV;	// already, or a weapon zooms
	player->DesiredFOV = fov;
	if (!(gameinfo.flags & GI_DOOM64) || netgame || menuactive == MENU_Off || moving) return;
	player->FOV = fov;
	if (player->mo != nullptr) player->mo->PrevFOV = DAngle::fromDeg(fov);
}
