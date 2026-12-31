/*
** d64_password.cpp
**
** [UCZDoom] The passwords of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Format of the Kex engine (written 140152a50, read 140152f00), the same as
** that of DOOM64-RE and Doom64EX (m_password.c), so a password goes from one
** game to the other. Checked with a password shown by the Kex engine on a
** video (docs/doom64/kex/kex-notes.md, "Étape 6.4b"). Written for UZDoom: no
** code is copied.
**
** 80 bits, shown as 16 characters of 5 bits each:
** - byte 0: map (6 bits), skill (2 bits);
** - byte 1: weapons, one bit each, without the fist and the pistol;
** - bytes 2 and 3: bullets, shells, cells and rockets, 4 bits each, in eighths
**   of the maximum (twice as much with the backpack), rounded up;
** - byte 4: health and armor, 4 bits each, in eighths of 200, rounded up;
** - byte 5: type of armor (2 bits), artifacts (3 bits), backpack (last bit);
** - bytes 6 to 9: two checks of the three words before (sum, exclusive or), with
**   the high byte first as on the N64;
** - then each byte, in order, is mixed with another one.
**
** Two bits are not enough for the skill "Nightmare!": the Kex engine writes "Be
** Gentle!" for it. Here, a bit of byte 5 that no game reads tells it, the one that
** Team GEC chose for this skill of theirs in DOOM64-RE, so that its passwords can be
** used too. The skill of byte 0 is then "Watch Me Die!", with the same things on the
** maps: what the Kex engine, the N64 and Doom64EX make of such a password.
**
** The menu "Password" (zscript/ui/menu/doom64_password.zs) types one. What it does
** with it follows the Kex engine too (140143dc0, 1401470e0, 1401472c0; kex-notes.md,
** "Étape 6.7a"):
** - the 16 signs and the place of the next one are kept until a new game. The
**   statistics screen writes its password there;
** - the last sign is read at once. The place stays on it, so that it can be changed;
** - the game starts with the first weapons, and with what the password says. The next
**   time that the player is born, after a death, only with the first weapons;
** - a password to MAP01, that of the end of "Hectic", unlocks the "Features", one to a
**   Lost Level unlocks these;
** - three words are not passwords, but unlock things.
**
*/

#include "d64_password.h"

#include "actor.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "d64_menus.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_level.h"
#include "g_levellocals.h"
#include "m_misc.h"
#include "menu.h"
#include "p_setup.h"
#include "printf.h"
#include "vm.h"

// The title loop also shows the fourth demo of DOOM 64 (g_unlockhecticdemo of the Kex engine).
CVAR(Bool, d64_unlockhecticdemo, false, CVAR_ARCHIVE)

EXTERN_CVAR(Bool, d64_unlockfeatures)

static const char PasswordChars[] = "bcdfghjklmnpqrstvwxyz0123456789?";

// The byte that each byte is mixed with.
static const uint8_t MixedWith[10] = { 1, 8, 9, 5, 6, 2, 7, 0, 4, 3 };

static const int SKILL_NIGHTMARE = 4;
static const uint8_t NIGHTMARE_BIT = 0x40;	// in byte 5

static uint16_t Word(const uint8_t *data, int i)
{
	return uint16_t(data[i] << 8 | data[i + 1]);
}

static uint16_t SumCheck(const uint8_t *data)
{
	return uint16_t(~(Word(data, 0) + Word(data, 2) + Word(data, 4)));
}

static uint16_t XorCheck(const uint8_t *data)
{
	return uint16_t(~(Word(data, 0) ^ Word(data, 2) ^ Word(data, 4)));
}

//==========================================================================
//
// FD64Password :: Encode
//
//==========================================================================

FString FD64Password::Encode() const
{
	if (map < 1 || map >= MAPS) return FString();

	uint8_t data[10];
	data[0] = uint8_t(map << 2 | clamp(skill, 0, 3));
	data[1] = uint8_t(weapons);
	data[2] = uint8_t(bullets << 4 | shells);
	data[3] = uint8_t(cells << 4 | rockets);
	data[4] = uint8_t(health << 4 | armor);
	data[5] = uint8_t((armortype & 3) | (artifacts & 7) << 2 | (skill == SKILL_NIGHTMARE ? NIGHTMARE_BIT : 0) | (backpack ? 0x80 : 0));

	const uint16_t sum = SumCheck(data), exor = XorCheck(data);
	data[6] = uint8_t(sum >> 8);
	data[7] = uint8_t(sum);
	data[8] = uint8_t(exor >> 8);
	data[9] = uint8_t(exor);

	for (int i = 0; i < 10; i++)
	{
		data[i] ^= data[MixedWith[i]];
	}

	FString text;
	for (int i = 0; i < LENGTH; i++)
	{
		int value = 0;
		for (int bit = i * 5; bit < i * 5 + 5; bit++)
		{
			value = value << 1 | (data[bit >> 3] >> (7 - (bit & 7)) & 1);
		}
		text += PasswordChars[value];
	}
	return text;
}

//==========================================================================
//
// FD64Password :: Decode
//
//==========================================================================

bool FD64Password::Decode(const char *text)
{
	uint8_t data[10] = {};
	int count = 0;
	for (; *text != 0; text++)
	{
		if (*text == ' ') continue;
		const char *found = strchr(PasswordChars, tolower(uint8_t(*text)));
		if (found == nullptr || count == LENGTH) return false;

		const int value = int(found - PasswordChars);
		for (int i = 0; i < 5; i++)
		{
			const int bit = count * 5 + i;
			if (value >> (4 - i) & 1) data[bit >> 3] |= 0x80 >> (bit & 7);
		}
		count++;
	}
	if (count != LENGTH) return false;

	for (int i = 9; i >= 0; i--)
	{
		data[i] ^= data[MixedWith[i]];
	}
	if (Word(data, 6) != SumCheck(data) || Word(data, 8) != XorCheck(data)) return false;

	FD64Password read;
	read.map = data[0] >> 2;
	read.skill = data[5] & NIGHTMARE_BIT ? SKILL_NIGHTMARE : data[0] & 3;
	read.weapons = data[1];
	read.bullets = data[2] >> 4;
	read.shells = data[2] & 15;
	read.cells = data[3] >> 4;
	read.rockets = data[3] & 15;
	read.health = data[4] >> 4;
	read.armor = data[4] & 15;
	read.armortype = data[5] & 3;
	read.artifacts = data[5] >> 2 & 7;
	read.backpack = !!(data[5] & 0x80);
	if (read.map < 1 || read.map >= MAPS || read.armortype > 2) return false;
	for (int amount : { read.bullets, read.shells, read.cells, read.rockets, read.health, read.armor })
	{
		if (amount > 8) return false;
	}
	*this = read;
	return true;
}

//==========================================================================
//
// What a password says, as items
//
//==========================================================================

static const char *const WeaponNames[] =
{
	"Doom64Chainsaw", "Doom64Shotgun", "Doom64SuperShotgun", "Doom64Chaingun",
	"Doom64RocketLauncher", "Doom64PlasmaRifle", "Doom64BFG9000", "Doom64Unmaker",
};

static const char *const ArtifactNames[] = { "Doom64Artifact1", "Doom64Artifact2", "Doom64Artifact3" };

static const struct
{
	const char *type;
	int maximum;		// twice as much with the backpack
	int FD64Password::*eighths;
}
AmmoTypes[] =
{
	{ "Clip", 200, &FD64Password::bullets },
	{ "Shell", 50, &FD64Password::shells },
	{ "Cell", 300, &FD64Password::cells },
	{ "RocketAmmo", 50, &FD64Password::rockets },
};

static AActor *FindItem(AActor *owner, const char *name)
{
	PClassActor *cls = PClass::FindActor(name);
	return cls == nullptr ? nullptr : owner->FindInventory(cls, true);
}

static int Eighths(int amount, int maximum)
{
	return clamp((amount * 8 + maximum - 1) / maximum, 0, 8);
}

//==========================================================================
//
// FD64Password :: Read
//
// The amounts are kept within what a password can say, for the mods that
// allow more.
//
//==========================================================================

void FD64Password::Read(player_t *player, int nextmap)
{
	*this = FD64Password();
	map = nextmap;
	skill = clamp<int>(gameskill, 0, SKILL_NIGHTMARE);
	if (player == nullptr || player->mo == nullptr) return;

	AActor *mo = player->mo;
	for (size_t i = 0; i < countof(WeaponNames); i++)
	{
		if (FindItem(mo, WeaponNames[i]) != nullptr) weapons |= 1 << i;
	}
	for (size_t i = 0; i < countof(ArtifactNames); i++)
	{
		if (FindItem(mo, ArtifactNames[i]) != nullptr) artifacts |= 1 << i;
	}
	backpack = FindItem(mo, "BackpackItem") != nullptr;
	for (const auto &ammo : AmmoTypes)
	{
		AActor *item = FindItem(mo, ammo.type);
		if (item != nullptr) this->*ammo.eighths = Eighths(max(item->IntVar(NAME_Amount), 0), backpack ? ammo.maximum * 2 : ammo.maximum);
	}

	health = Eighths(max(player->health, 0), 200);
	if (AActor *item = FindItem(mo, "BasicArmor"); item != nullptr && item->IntVar(NAME_Amount) > 0)
	{
		armor = Eighths(item->IntVar(NAME_Amount), 200);
		armortype = item->FloatVar(NAME_SavePercent) < 0.5 ? 1 : 2;
	}
}

//==========================================================================
//
// FD64Password :: Give
//
//==========================================================================

static AActor *GiveItem(AActor *owner, const char *name)
{
	if (AActor *item = FindItem(owner, name); item != nullptr) return item;
	if (PClassActor *cls = PClass::FindActor(name); cls != nullptr) owner->GiveInventoryType(cls->GetReplacement(owner->Level));
	return FindItem(owner, name);
}

void FD64Password::Give(player_t *player) const
{
	AActor *mo = player->mo;
	AActor *const ready = player->ReadyWeapon, *const pending = player->PendingWeapon;

	for (size_t i = 0; i < countof(WeaponNames); i++)
	{
		if (weapons & (1 << i)) GiveItem(mo, WeaponNames[i]);
	}
	for (size_t i = 0; i < countof(ArtifactNames); i++)
	{
		if (artifacts & (1 << i)) GiveItem(mo, ArtifactNames[i]);
	}
	if (backpack && FindItem(mo, "BackpackItem") == nullptr) GiveItem(mo, "Doom64Backpack");

	// The weapons and the backpack came with some.
	for (const auto &ammo : AmmoTypes)
	{
		const int amount = this->*ammo.eighths * (backpack ? ammo.maximum * 2 : ammo.maximum) / 8;
		AActor *item = amount > 0 ? GiveItem(mo, ammo.type) : FindItem(mo, ammo.type);
		if (item != nullptr) item->IntVar(NAME_Amount) = amount;
	}
	if (armor > 0 && armortype > 0)
	{
		GiveItem(mo, armortype == 1 ? "Doom64GreenArmor" : "Doom64BlueArmor");
		if (AActor *item = FindItem(mo, "BasicArmor"); item != nullptr) item->IntVar(NAME_Amount) = armor * 200 / 8;
	}
	player->health = mo->health = max(health * 200 / 8, 1);

	player->ReadyWeapon = ready;
	player->PendingWeapon = pending;
}

//==========================================================================
//
// The game that a password starts
//
//==========================================================================

static FD64Password Started;
static FString StartedMap;		// until its player is born

static bool StartGame(const FD64Password &password)
{
	const level_info_t *info = FindLevelByNum(password.map);
	if (netgame || info == nullptr || !P_CheckMapData(info->MapName.GetChars())) return false;

	if (password.map == 1)
	{
		d64_unlockfeatures = true;
		M_SaveDefaults(nullptr);
	}
	if (password.map > 33) D64_UnlockLostLevels();

	Started = password;
	StartedMap = info->MapName;
	M_ClearMenus();
	G_DeferedInitNew(StartedMap.GetChars(), password.skill);
	return true;
}

bool D64_PasswordStarts()
{
	return StartedMap.IsNotEmpty();
}

void D64_GivePassword(player_t *player)
{
	if (StartedMap.IsEmpty()) return;
	const bool right = player == &players[consoleplayer] && player->mo->Level->MapName.CompareNoCase(StartedMap) == 0;
	StartedMap = "";
	if (right) Started.Give(player);
}

//==========================================================================
//
// What is typed in the menu
//
//==========================================================================

enum ETyped		// Doom64Password.ETyped
{
	TYPED_Sign,
	TYPED_Wrong,
	TYPED_Game,
	TYPED_Demo,
	TYPED_All,
};

static const struct { const char *text; ETyped typed; } SecretWords[] =
{
	{ "rvnh3ct1cd3m0???", TYPED_Demo },
	{ "???03?15?1983???", TYPED_All },
	{ "k41s3r?w4s?h3r3?", TYPED_All },
};

static char TypedSigns[FD64Password::LENGTH + 1];	// 0 for none
static int TypedPlace;

void D64_ForgetPassword()
{
	memset(TypedSigns, 0, sizeof(TypedSigns));
	TypedPlace = 0;
}

static ETyped TypeSign(char sign)
{
	TypedSigns[TypedPlace] = sign;
	if (TypedPlace < FD64Password::LENGTH - 1)
	{
		TypedPlace++;
		return TYPED_Sign;
	}

	for (const auto &word : SecretWords)
	{
		if (memcmp(TypedSigns, word.text, FD64Password::LENGTH)) continue;
		if (word.typed == TYPED_All)
		{
			d64_unlockfeatures = true;
			D64_UnlockLostLevels();
		}
		d64_unlockhecticdemo = true;
		M_SaveDefaults(nullptr);
		return word.typed;
	}

	FD64Password password;
	return password.Decode(TypedSigns) && StartGame(password) ? TYPED_Game : TYPED_Wrong;
}

// Takes off the sign at the place, if there is one, and goes back by one: the sign there is for the next time.
// False if there was nothing to do.
static bool EraseSign()
{
	const bool something = TypedSigns[TypedPlace] != 0 || TypedPlace > 0;
	TypedSigns[TypedPlace] = 0;
	if (TypedPlace > 0) TypedPlace--;
	return something;
}

DEFINE_ACTION_FUNCTION(_Doom64Password, GetSigns)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_STRING(PasswordChars);
}

DEFINE_ACTION_FUNCTION(_Doom64Password, GetTyped)
{
	PARAM_PROLOGUE;
	PARAM_INT(place);
	const char sign[2] = { place >= 0 && place < FD64Password::LENGTH ? TypedSigns[place] : '\0', '\0' };
	ACTION_RETURN_STRING(sign);
}

DEFINE_ACTION_FUNCTION(_Doom64Password, GetPlace)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_INT(TypedPlace);
}

DEFINE_ACTION_FUNCTION(_Doom64Password, Type)
{
	PARAM_PROLOGUE;
	PARAM_INT(sign);
	if (sign < 0 || sign >= (int)countof(PasswordChars) - 1) ACTION_RETURN_INT(TYPED_Sign);
	ACTION_RETURN_INT(TypeSign(PasswordChars[sign]));
}

DEFINE_ACTION_FUNCTION(_Doom64Password, Erase)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_BOOL(EraseSign());
}

DEFINE_ACTION_FUNCTION(_Doom64Password, Keep)
{
	PARAM_PROLOGUE;
	PARAM_STRING(text);
	int count = 0;
	for (const char *sign = text.GetChars(); *sign != 0 && count < FD64Password::LENGTH; sign++)
	{
		if (*sign != ' ') TypedSigns[count++] = *sign;
	}
	return 0;
}

//==========================================================================
//
// For the statistics screen: "cg5k zbps ttpt n1k8", or nothing.
//
//==========================================================================

static FString Spaced(const FString &password)
{
	FString text;
	for (unsigned i = 0; i < password.Len(); i++)
	{
		if (i > 0 && i % 4 == 0) text += ' ';
		text += password[i];
	}
	return text;
}

DEFINE_ACTION_FUNCTION(FLevelLocals, D64EncodePassword)
{
	PARAM_PROLOGUE;
	PARAM_POINTER(player, player_t);
	PARAM_INT(map);

	FD64Password password;
	password.Read(player, map);
	ACTION_RETURN_STRING(Spaced(password.Encode()));
}

//==========================================================================
//
// CCMD d64_password
//
// Without parameter: the password to enter the next map with what the player
// has now. With a password: what it says. With the 12 numbers that a password
// keeps, in the order of FD64Password: that password (tests).
//
//==========================================================================

CCMD(d64_password)
{
	FD64Password password;
	if (argv.argc() == 13)
	{
		int *const fields[] = { &password.map, &password.skill, &password.weapons, &password.bullets, &password.shells, &password.cells,
			&password.rockets, &password.health, &password.armor, &password.armortype, &password.artifacts };
		for (size_t i = 0; i < countof(fields); i++) *fields[i] = atoi(argv[int(i) + 1]);
		password.backpack = atoi(argv[12]) != 0;
	}
	else if (argv.argc() > 1)
	{
		FString text;
		for (int i = 1; i < argv.argc(); i++) text += argv[i];
		if (!password.Decode(text.GetChars()))
		{
			Printf("Not a DOOM 64 password.\n");
			return;
		}
	}
	else if (gamestate == GS_LEVEL)
	{
		password.Read(&players[consoleplayer], primaryLevel->levelnum + 1);
	}
	else
	{
		Printf("Usage: d64_password [password]\n");
		return;
	}
	Printf("%s: map %d skill %d weapons %02x bullets %d shells %d cells %d rockets %d health %d armor %d type %d artifacts %d backpack %d\n",
		Spaced(password.Encode()).GetChars(), password.map, password.skill, password.weapons, password.bullets, password.shells, password.cells,
		password.rockets, password.health, password.armor, password.armortype, password.artifacts, password.backpack);
}
