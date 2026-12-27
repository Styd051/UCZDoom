version "5.0.0"

// [UCZDoom] The DOOM 64 classes, compiled only in DOOM 64 mode.
//
// This file is in the doom64 filter of uczdoom.pk3: the engine only loads it for
// the DOOM 64 (Kex) IWAD, after the main zscript.txt (filtered files come last),
// as a second engine script. Their sprites and sounds only exist in DOOM64.WAD,
// and a mod made for another game may use the same class names (Doom 64: Unseen
// Evil has a Doom64ArmorBonus), which would stop the engine if these classes
// were compiled for every game.
//
// What every game can use (D64PHYSICS, D64LATECALL, the DOOM 64 actions, the
// thrust and the screen flashes) is in zscript/actors/doom64/doom64shared.zs.

#include "zscript/actors/doom64/doom64base.zs"
#include "zscript/actors/doom64/doom64player.zs"
#include "zscript/actors/doom64/doom64decorations.zs"
#include "zscript/actors/doom64/doom64markers.zs"
#include "zscript/actors/doom64/doom64items.zs"
#include "zscript/actors/doom64/doom64keys.zs"
#include "zscript/actors/doom64/doom64monsters1.zs"
#include "zscript/actors/doom64/doom64monsters2.zs"
#include "zscript/actors/doom64/doom64monsters3.zs"
#include "zscript/actors/doom64/doom64monsters4.zs"
#include "zscript/actors/doom64/doom64bots.zs"
#include "zscript/actors/doom64/doom64weapons.zs"
#include "zscript/ui/statusbar/doom64_sbar.zs"
#include "zscript/ui/statscreen/doom64_statscreen.zs"
#include "zscript/ui/intermission/doom64_startup.zs"
#include "zscript/ui/intermission/doom64_story.zs"
#include "zscript/ui/intermission/doom64_cast.zs"
#include "zscript/ui/intermission/doom64_credits.zs"
#include "zscript/ui/menu/doom64_menus.zs"
#include "zscript/ui/menu/doom64_settings.zs"
#include "zscript/ui/menu/doom64_bindings.zs"
#include "zscript/ui/menu/doom64_password.zs"
#include "zscript/ui/menu/doom64_development.zs"
