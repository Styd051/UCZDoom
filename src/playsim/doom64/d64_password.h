/*
** d64_password.h
**
** [UZDoom-64] The passwords of DOOM 64.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UZDoom-64 Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#pragma once

#include "zstring.h"

class player_t;

// What a password keeps of a game.
struct FD64Password
{
	static const int MAPS = 40;		// the passwords stop before this map
	static const int LENGTH = 16;	// characters

	int map = 0;		// the map to start, from 1
	int skill = 0;		// 0 to 3
	int weapons = 0;	// bits: chainsaw, shotgun, super shotgun, chaingun, rocket launcher, plasma rifle, BFG, Unmaker
	int bullets = 0;	// ammo, in eighths of what the player can carry, rounded up
	int shells = 0;
	int cells = 0;
	int rockets = 0;
	int health = 0;		// in eighths of 200, rounded up, as the armor
	int armor = 0;
	int armortype = 0;	// 0 none, 1 green, 2 blue
	int artifacts = 0;	// bits: the three artifacts of the Unmaker
	bool backpack = false;

	// The game of a player who enters a map.
	void Read(player_t *player, int nextmap);

	// The same, back to the player, who has the first weapons.
	void Give(player_t *player) const;

	// The 16 characters, without spaces; empty if the map cannot be in a password.
	FString Encode() const;

	// Reads a password (capitals and spaces allowed). False if it is not a right one.
	bool Decode(const char *text);
};

// True from the choice of a password in the menu until its player is born.
bool D64_PasswordStarts();

// To a player who was just born, with the first weapons: what the password that started the game says.
void D64_GivePassword(player_t *player);

// The menu "Password" is empty again, for a new game.
void D64_ForgetPassword();
