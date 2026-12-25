/*
** d64_strings.h
**
** [UCZDoom] DOOM 64 localization strings.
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

class FStringTable;
namespace FileSys { class FileSystem; }

// Loads localization/loc_<language>.txt (Doom64.kpf) into the string table.
void D64_LoadStrings(FStringTable &strings, FileSys::FileSystem &files);
