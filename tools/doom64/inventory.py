# SPDX-License-Identifier: GPL-3.0-or-later
#
# inventory.py - inventory of what the DOOM 64 (Kex) maps use: thing types, line and sector
# specials, macro actions, flags and textures. Used as a checklist while implementing UCZDoom.
#
# Usage: python -I inventory.py <DOOM64.WAD> [-o report.md] [--json data.json]
# Reports are generated from the user's own game data: keep them out of the repository.

import argparse
import json
import os
import sys
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from d64wad import (Wad, iter_maps, texture_table, MACRO_FLAG, SPECIAL_MASK,  # noqa: E402
                    KEY_BITS, ACTIVATION_BITS)


def activation_name(special: int) -> str:
    parts = [n for bit, n in ACTIVATION_BITS.items() if special & bit]
    parts += [n + "-key" for bit, n in KEY_BITS.items() if special & bit]
    return "+".join(parts) or "none"


def build(wad_path: str) -> dict:
    wad = Wad.open(wad_path)
    textures = texture_table(wad)
    things, line_specials, macro_lines, sector_specials = Counter(), Counter(), Counter(), Counter()
    macro_actions, activations, tex_used, tex_unknown = Counter(), Counter(), Counter(), Counter()
    line_flags = sector_flags = thing_options = 0
    per_map = {}
    special_maps = defaultdict(set)

    for m in iter_maps(wad):
        info = {"things": len(m.things), "lines": len(m.lines), "sectors": len(m.sectors),
                "lights": len(m.lights), "macros": len(m.macros),
                "macro_actions": sum(len(x) for x in m.macros)}
        per_map[m.name] = info
        for (_x, _y, _z, _a, ttype, options, _tid) in m.things:
            things[ttype] += 1
            thing_options |= options & 0xFFFF
        for (_v1, _v2, flags, special, _tag, _s0, _s1) in m.lines:
            line_flags |= flags
            if not special:
                continue
            activations[activation_name(special)] += 1
            num = special & SPECIAL_MASK
            if special & MACRO_FLAG:
                macro_lines[num - 256] += 1
            else:
                line_specials[num] += 1
                special_maps[num].add(m.name)
        for sec in m.sectors:
            sector_specials[sec[5]] += 1
            sector_flags |= sec[7]
            for pic in (sec[2], sec[3]):
                (tex_used if pic in textures else tex_unknown)[pic] += 1
        for (_xo, _yo, top, bottom, mid, _sec) in m.sides:
            for pic in (top, bottom, mid):
                (tex_used if pic in textures else tex_unknown)[pic] += 1
        for macro in m.macros:
            for (_batch, _tag, special) in macro:
                macro_actions[special] += 1
                special_maps[special].add(m.name)

    return {
        "wad": os.path.basename(wad_path),
        "maps": per_map,
        "thing_types": dict(sorted(things.items())),
        "thing_options_or": thing_options,
        "line_specials": dict(sorted(line_specials.items())),
        "macro_indices_on_lines": dict(sorted(macro_lines.items())),
        "macro_action_specials": dict(sorted(macro_actions.items())),
        "activations": dict(sorted(activations.items())),
        "line_flags_or": line_flags,
        "sector_specials": dict(sorted(sector_specials.items())),
        "sector_flags_or": sector_flags,
        "textures_used": {textures[h][1]: n for h, n in sorted(tex_used.items(), key=lambda kv: textures[kv[0]][1])},
        "unknown_texture_hashes": {f"0x{h:04X}": n for h, n in sorted(tex_unknown.items())},
        "special_maps": {k: sorted(v) for k, v in sorted(special_maps.items())},
    }


def to_markdown(r: dict) -> str:
    def counts(d):
        return ", ".join(f"{k} ({v})" for k, v in d.items())
    out = [f"# Inventaire des cartes — {r['wad']}", ""]
    out.append(f"Cartes : {len(r['maps'])}")
    out.append("")
    out.append("| Carte | Objets | Lignes | Secteurs | Lumières | Macros | Actions de macro |")
    out.append("|---|---|---|---|---|---|---|")
    for name, i in r["maps"].items():
        out.append(f"| {name} | {i['things']} | {i['lines']} | {i['sectors']} | {i['lights']} "
                   f"| {i['macros']} | {i['macro_actions']} |")
    out += ["", f"## Types d'objets ({len(r['thing_types'])})", counts(r["thing_types"]),
            f"", f"Options d'objets utilisées (OU) : 0x{r['thing_options_or']:04X}",
            "", f"## Specials de ligne directs ({len(r['line_specials'])})", counts(r["line_specials"]),
            "", f"## Macros appelées par des lignes ({len(r['macro_indices_on_lines'])})",
            counts(r["macro_indices_on_lines"]),
            "", f"## Specials utilisés dans les macros ({len(r['macro_action_specials'])})",
            counts(r["macro_action_specials"]),
            "", "## Activation des lignes", counts(r["activations"]),
            "", f"Flags de ligne utilisés (OU) : 0x{r['line_flags_or']:08X}",
            "", f"## Specials de secteur ({len(r['sector_specials'])})", counts(r["sector_specials"]),
            "", f"Flags de secteur utilisés (OU) : 0x{r['sector_flags_or']:04X}",
            "", f"## Textures utilisées ({len(r['textures_used'])})", ", ".join(r["textures_used"]),
            "", f"## Hachages de texture inconnus ({len(r['unknown_texture_hashes'])})",
            counts(r["unknown_texture_hashes"]) or "aucun", ""]
    return "\n".join(out)


def main():
    p = argparse.ArgumentParser(description="Inventory of the DOOM 64 (Kex) maps.")
    p.add_argument("wad", help="path to DOOM64.WAD")
    p.add_argument("-o", "--output", help="Markdown report (default: stdout)")
    p.add_argument("--json", help="also write the raw data as JSON")
    a = p.parse_args()
    report = build(a.wad)
    md = to_markdown(report)
    if a.output:
        with open(a.output, "w", encoding="utf-8") as f:
            f.write(md)
    else:
        sys.stdout.write(md)
    if a.json:
        with open(a.json, "w", encoding="utf-8") as f:
            json.dump(report, f, indent=1)


if __name__ == "__main__":
    main()
