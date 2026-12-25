# SPDX-License-Identifier: GPL-3.0-or-later
#
# ex_info_to_zscript.py - converts the Doom64EX thing tables (src/engine/common/info.cc,
# GPL v2 or later, (c) Samuel Villarreal et al.) into a ZScript DRAFT for UCZDoom.
#
# The output is a starting point for phase 3 (Doom 64 actors), to be reviewed by hand against
# DOOM64-RE and Kex: it is not loaded by the engine as is. Doom 64 durations are in 30 Hz tics.
#
# Usage: python -I ex_info_to_zscript.py <info.cc> <output dir> [--uzdoom-zscript <wadsrc/static/zscript>]
#   -> doom64_actors_draft.zs, doomednums_draft.txt, report.txt

import argparse
import os
import re
from collections import OrderedDict

STATE_RE = re.compile(r"/\*(S_\w+)\*/\s*\{\s*SPR_(\w+)\s*,\s*(\d+)\s*,\s*(-?\d+)\s*,\s*([^,]+?)\s*,\s*(S_\w+)\s*\}")
MOBJ_START_RE = re.compile(r"/\*(MT_\w+)\*/")
FIELD_RE = re.compile(r"^\s*(.+?),?\s*//\s*(\w+)\s*$")

FLAG_MAP = OrderedDict([
    ("MF_SOLID", "SOLID"), ("MF_SHOOTABLE", "SHOOTABLE"), ("MF_NOSECTOR", "NOSECTOR"),
    ("MF_NOBLOCKMAP", "NOBLOCKMAP"), ("MF_SPAWNCEILING", "SPAWNCEILING"), ("MF_DROPOFF", "DROPOFF"),
    ("MF_PICKUP", "PICKUP"), ("MF_FLOAT", "FLOAT"), ("MF_MISSILE", "MISSILE"), ("MF_SHADOW", "SHADOW"),
    ("MF_NOBLOOD", "NOBLOOD"), ("MF_COUNTKILL", "COUNTKILL"), ("MF_COUNTITEM", "COUNTITEM"),
    ("MF_SPECIAL", "SPECIAL"), ("MF_NOTDMATCH", "NOTDMATCH"),
])
LABELS = (("Spawn", "spawnstate"), ("See", "seestate"), ("Melee", "meleestate"),
          ("Missile", "missilestate"), ("Pain", "painstate"), ("Death", "deathstate"),
          ("XDeath", "xdeathstate"))
NULL_STATE = "S_000"


def parse_info(text):
    states = OrderedDict()
    for m in STATE_RE.finditer(text):
        name, spr, frame, tics, action, nxt = m.groups()
        act = re.sub(r"/\*.*?\*/", "", action).strip().strip("{}").strip()
        if act in ("nullptr", "NULL", "0", ""):
            act = None
        states[name] = {"sprite": spr, "frame": int(frame), "tics": int(tics), "action": act, "next": nxt}

    mobjs = OrderedDict()
    body = text[text.find("mobjinfo_t mobjinfo"):]
    current = None
    for line in body.splitlines():
        m = MOBJ_START_RE.search(line)
        if m:
            current = OrderedDict()
            mobjs[m.group(1)] = current
            continue
        if current is None:
            continue
        f = FIELD_RE.match(line)
        if f:
            current[f.group(2)] = re.sub(r"/\*.*?\*/", "", f.group(1)).strip()
    return states, mobjs


def class_name(mt):
    return "Doom64" + "".join(part.capitalize() for part in mt[3:].split("_"))


def fixed_value(expr):
    """'20*FRACUNIT' -> 20, '16' -> 16, other expressions are returned as text."""
    expr = expr.strip()
    m = re.fullmatch(r"(-?\d+)\s*\*\s*FRACUNIT", expr)
    if m:
        return int(m.group(1))
    if re.fullmatch(r"-?\d+", expr):
        return int(expr)
    return expr


def sound_name(expr):
    expr = expr.strip()
    if not expr.startswith("sfx_") or expr == "sfx_None":
        return None
    return "doom64/" + expr[4:]


def frame_text(st):
    idx = st["frame"] & 0x7FFF
    letter = chr(ord("A") + idx) if idx < 29 else "?"
    return letter, bool(st["frame"] & 0x8000)


def emit_states(mobj, states, known_actions, missing):
    owner, blocks, aliases = {}, [], []
    for label, field in LABELS:
        start = mobj.get(field, NULL_STATE)
        if start == NULL_STATE:
            continue
        if start in owner:
            aliases.append((label, owner[start]))
            continue
        seq, s = [], start
        while s != NULL_STATE and s not in owner and s in states:
            owner[s] = (label, len(seq))
            seq.append(s)
            if states[s]["tics"] == -1:
                break
            s = states[s]["next"]
        blocks.append((label, seq))

    out = ["\tStates", "\t{"]
    for label, seq in blocks:
        out.append(f"\t{label}:")
        for s in seq:
            st = states[s]
            letter, bright = frame_text(st)
            line = f"\t\t{st['sprite']} {letter} {st['tics']}"
            if bright:
                line += " Bright"
            if st["action"]:
                line += f" {st['action']}"
                if known_actions is not None and st["action"] not in known_actions:
                    missing.add(st["action"])
            out.append(line + f";\t// {s}")
        last = states[seq[-1]]
        if last["tics"] == -1 or last["next"] == NULL_STATE:
            out.append("\t\tStop;")
        else:
            lab, off = owner.get(last["next"], (None, 0))
            if lab is None:
                out.append(f"\t\tStop;\t// next state {last['next']} not reached from this actor")
            elif lab == label and off == 0:
                out.append("\t\tLoop;")
            else:
                out.append(f"\t\tGoto {lab}{'+' + str(off) if off else ''};")
    for label, (lab, off) in aliases:
        out.append(f"\t{label}:")
        out.append(f"\t\tGoto {lab}{'+' + str(off) if off else ''};")
    out.append("\t}")
    return out


def emit_class(mt, mobj, states, known_actions, missing):
    out = [f"// {mt}  (DoomEdNum {mobj.get('doomednum', '?')})",
           f"class {class_name(mt)} : Actor", "{", "\tDefault", "\t{"]
    props = [("Health", "spawnhealth"), ("Speed", "speed"), ("Radius", "radius"), ("Height", "height"),
             ("Mass", "mass"), ("Damage", "damage"), ("PainChance", "painchance"),
             ("ReactionTime", "reactiontime")]
    for prop, field in props:
        if field in mobj:
            v = fixed_value(mobj[field])
            if prop == "Damage" and v == 0:
                continue
            out.append(f"\t\t{prop} {v};" if isinstance(v, int) else f"\t\t// {prop} {v}; (expression to check)")
    for prop, field in (("SeeSound", "seesound"), ("AttackSound", "attacksound"), ("PainSound", "painsound"),
                        ("DeathSound", "deathsound"), ("ActiveSound", "activesound")):
        snd = sound_name(mobj.get(field, ""))
        if snd:
            out.append(f'\t\t{prop} "{snd}";')
    flags = [x.strip() for x in mobj.get("flags", "0").split("|")]
    for f in flags:
        if f in FLAG_MAP:
            out.append(f"\t\t+{FLAG_MAP[f]}")
    if "MF_GRAVITY" not in flags:
        out.append("\t\t+NOGRAVITY")
    for f in flags:
        if f not in FLAG_MAP and f not in ("MF_GRAVITY", "0"):
            out.append(f"\t\t// {f}: Doom 64 flag, to implement")
    alpha = fixed_value(mobj.get("alpha", "255"))
    if isinstance(alpha, int) and alpha < 255:
        out.append(f'\t\tRenderStyle "Translucent";')
        out.append(f"\t\tAlpha {alpha / 255:.4f};\t// Doom 64 alpha {alpha}")
    pal = mobj.get("palette", "0")
    if pal not in ("0", ""):
        out.append(f"\t\t// Doom 64 palette variant {pal}: needs a palette-swapped sprite set")
    out.append("\t}")
    out += emit_states(mobj, states, known_actions, missing)
    out.append("}")
    return out


def scan_known_actions(zscript_dir):
    """Collect A_* functions declared in UZDoom's ZScript (declarations, not calls)."""
    names = set()
    decl = re.compile(r"\b(?:native|action|virtual|static)?\b[^;{}()\n]*\b(A_\w+)\s*\(")
    for root, _dirs, files in os.walk(zscript_dir):
        for fn in files:
            if fn.endswith(".zs"):
                with open(os.path.join(root, fn), encoding="utf-8", errors="replace") as f:
                    for line in f:
                        s = line.strip()
                        if s.startswith("//"):
                            continue
                        if ("void" in s or "native" in s or "action" in s or "bool" in s or "int " in s) and decl.search(s):
                            names.update(decl.findall(s))
    return names


def main():
    p = argparse.ArgumentParser(description="Convert Doom64EX info.cc tables to a ZScript draft.")
    p.add_argument("info_cc", help="path to Doom64EX src/engine/common/info.cc")
    p.add_argument("outdir", help="output directory")
    p.add_argument("--uzdoom-zscript", help="UZDoom wadsrc/static/zscript dir, to flag unknown actions")
    a = p.parse_args()

    with open(a.info_cc, encoding="utf-8", errors="replace") as f:
        states, mobjs = parse_info(f.read())
    known = scan_known_actions(a.uzdoom_zscript) if a.uzdoom_zscript else None
    missing = set()

    lines = ["// UCZDoom - DRAFT generated by tools/doom64/ex_info_to_zscript.py",
             "// Source: Doom64EX src/engine/common/info.cc (GPL v2 or later, (c) Samuel Villarreal et al.)",
             "// Not loaded by the engine: review against DOOM64-RE and Kex before use (phase 3).",
             "// Durations are Doom 64 tics (30 Hz).", ""]
    ednums = ["DoomEdNums", "{"]
    for mt, mobj in mobjs.items():
        lines += emit_class(mt, mobj, states, known, missing)
        lines.append("")
        ed = mobj.get("doomednum", "-1").strip()
        if ed.lstrip("-").isdigit() and int(ed) >= 0:
            ednums.append(f"\t{ed} = {class_name(mt)}")
    ednums.append("}")

    os.makedirs(a.outdir, exist_ok=True)
    with open(os.path.join(a.outdir, "doom64_actors_draft.zs"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    with open(os.path.join(a.outdir, "doomednums_draft.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(ednums) + "\n")
    report = [f"states parsed: {len(states)}", f"thing types parsed: {len(mobjs)}",
              f"DoomEdNums: {len(ednums) - 3}"]
    if known is not None:
        report.append(f"UZDoom action functions found: {len(known)}")
        report.append(f"Doom 64 actions missing in UZDoom ({len(missing)}): " + ", ".join(sorted(missing)))
    with open(os.path.join(a.outdir, "report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(report) + "\n")
    print("\n".join(report))


if __name__ == "__main__":
    main()
