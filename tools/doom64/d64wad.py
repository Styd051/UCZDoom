# SPDX-License-Identifier: GPL-3.0-or-later
#
# d64wad.py - minimal reader for the DOOM 64 (Kex) WAD and map format.
# Part of the UCZDoom tools. Reads the user's own game data; nothing is copied into the repo.
#
# Format reference: docs/doom64/specs.md

import struct
from dataclasses import dataclass, field

# Names of the lumps inside a nested map WAD, in file order (lump 0 is the map label).
MAP_LUMPS = ("THINGS", "LINEDEFS", "SIDEDEFS", "VERTEXES", "SEGS", "SSECTORS", "NODES",
             "SECTORS", "REJECT", "BLOCKMAP", "LEAFS", "LIGHTS", "MACROS")

MACRO_FLAG = 0x100        # special word: 0x100..0x1FF = macro index + 256
SPECIAL_MASK = 0x1FF
KEY_BITS = {0x200: "red", 0x400: "blue", 0x800: "yellow"}
ACTIVATION_BITS = {0x1000: "cross", 0x2000: "shoot", 0x4000: "use", 0x8000: "repeat"}


@dataclass
class Lump:
    name: str
    offset: int
    size: int


class Wad:
    """A WAD file (IWAD or PWAD) held in memory."""

    def __init__(self, data: bytes):
        magic, count, dirofs = struct.unpack_from("<4sii", data, 0)
        if magic not in (b"IWAD", b"PWAD"):
            raise ValueError("not a WAD file")
        self.data = data
        self.lumps = []
        for i in range(count):
            pos, size, name = struct.unpack_from("<ii8s", data, dirofs + 16 * i)
            self.lumps.append(Lump(name.split(b"\0")[0].decode("ascii", "replace"), pos, size))

    @classmethod
    def open(cls, path):
        with open(path, "rb") as f:
            return cls(f.read())

    def read(self, lump: Lump) -> bytes:
        return self.data[lump.offset:lump.offset + lump.size]

    def index(self, name: str) -> int:
        """Index of the first lump with this name, or -1."""
        for i, lump in enumerate(self.lumps):
            if lump.name.upper() == name.upper():
                return i
        return -1

    def section(self, start: str, end: str):
        """Lumps strictly between two markers (e.g. T_START / T_END)."""
        a, b = self.index(start), self.index(end)
        if a < 0 or b < 0 or b < a:
            return []
        return self.lumps[a + 1:b]


def texture_hash(name: str) -> int:
    """16-bit texture name hash used by Doom64EX's wadgen and the Kex engine."""
    h = 1315423911
    for ch in name[:8]:
        if ch == "\0":
            break
        h ^= (((h << 5) & 0xFFFFFFFF) + ord(ch.upper()) + (h >> 2)) & 0xFFFFFFFF
        h &= 0xFFFFFFFF
    return h & 0xFFFF


def texture_table(wad: Wad):
    """Hash -> (index, name) for the T_START..T_END textures. The first texture wins on collision."""
    table = {}
    for i, lump in enumerate(wad.section("T_START", "T_END")):
        table.setdefault(texture_hash(lump.name), (i, lump.name))
    return table


@dataclass
class MapData:
    name: str
    things: list = field(default_factory=list)     # (x, y, z, angle, type, options, tid)
    lines: list = field(default_factory=list)      # (v1, v2, flags, special, tag, side0, side1)
    sides: list = field(default_factory=list)      # (xoff, yoff, top, bottom, mid, sector)
    sectors: list = field(default_factory=list)    # (floor, ceil, floorpic, ceilpic, colors(5), special, tag, flags)
    lights: list = field(default_factory=list)     # (r, g, b, tag)
    macros: list = field(default_factory=list)     # list of macros, each a list of (batch, tag, special)


def _records(raw: bytes, fmt: str):
    size = struct.calcsize(fmt)
    return [struct.unpack_from(fmt, raw, i) for i in range(0, len(raw) - len(raw) % size, size)]


def parse_macros(raw: bytes):
    """MACROS lump: count, total, then per macro 'count' and count+1 records (last = terminator)."""
    if len(raw) < 8:
        return []
    count, _total = struct.unpack_from("<hh", raw, 0)
    pos, macros = 4, []
    for _ in range(count):
        (n,) = struct.unpack_from("<h", raw, pos)
        pos += 2
        records = [struct.unpack_from("<hhh", raw, pos + 6 * k) for k in range(n + 1)]
        pos += 6 * (n + 1)
        macros.append(records[:n])   # drop the unreliable terminator record
    return macros


def parse_map(name: str, raw: bytes) -> MapData:
    """Parse a map lump (a nested WAD) into its records."""
    inner = Wad(raw)
    lumps = {lump.name.upper(): inner.read(lump) for lump in inner.lumps[1:]}
    m = MapData(name)
    m.things = _records(lumps.get("THINGS", b""), "<7h")
    m.lines = _records(lumps.get("LINEDEFS", b""), "<HHIHHHH")
    m.sides = _records(lumps.get("SIDEDEFS", b""), "<hhHHHh")
    for rec in _records(lumps.get("SECTORS", b""), "<hhHH5HhHH"):
        m.sectors.append(rec[:4] + (rec[4:9],) + rec[9:])
    m.lights = [(r, g, b, tag) for (r, g, b, _pad, tag) in _records(lumps.get("LIGHTS", b""), "<BBBBh")]
    m.macros = parse_macros(lumps.get("MACROS", b""))
    return m


def iter_maps(wad: Wad):
    """Yield every MAPxx of the IWAD as MapData."""
    for lump in wad.lumps:
        n = lump.name.upper()
        if len(n) == 5 and n.startswith("MAP") and n[3:].isdigit() and lump.size > 12:
            yield parse_map(n, wad.read(lump))
