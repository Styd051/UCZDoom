# SPDX-License-Identifier: GPL-3.0-or-later
#
# gen_palette.py - generates a neutral PLAYPAL and COLORMAP for UCZDoom.
#
# The DOOM 64 (Kex) IWAD has no PLAYPAL/COLORMAP. UZDoom requires a PLAYPAL (not a COLORMAP, which
# it computes from the palette when missing). Doom 64 graphics are indexed PNGs with their own
# palettes, so the hardware renderer barely uses PLAYPAL; it still matters for translations, fonts,
# color matching and the software renderer. This palette is generated here (not taken from any
# game): a 6x6x6 colour cube plus a 40-step grey ramp.
#
# Since step 1.2 the engine builds the same palette itself in Doom 64 mode (BuildDoom64Palette in
# src/r_data/v_palette.cpp). This script stays as the reference and to inspect the palette; its
# COLORMAP output is only meant for external tools.
#
# Usage: python -I gen_palette.py <output dir>   -> playpal.lmp (14 x 768), colormap.lmp (34 x 256)

import argparse
import os


def base_palette():
    """256 RGB triplets: index 0 is black, then a 6x6x6 cube and a grey ramp."""
    levels = [0, 51, 102, 153, 204, 255]
    cube = [(r, g, b) for r in levels for g in levels for b in levels]      # 216 colours, cube[0] = black
    greys = [round(i * 255 / 41) for i in range(1, 41)]                     # 40 greys, none equal to a cube level
    pal = cube + [(v, v, v) for v in greys]
    assert len(pal) == 256 and pal[0] == (0, 0, 0)
    return pal


def blend(pal, color, amount):
    """Doom-style palette tint: move every entry towards 'color' by 'amount' (0..1)."""
    return [tuple(round(c + (t - c) * amount) for c, t in zip(entry, color)) for entry in pal]


def playpal(pal):
    """14 palettes like Doom: 0 normal, 1-8 red (pain), 9-12 gold (bonus), 13 green (radiation suit)."""
    pals = [pal]
    pals += [blend(pal, (255, 0, 0), i / 9) for i in range(1, 9)]
    pals += [blend(pal, (215, 186, 69), i / 8) for i in range(1, 5)]
    pals += [blend(pal, (0, 256, 0), 1 / 8)]
    return pals


def nearest_index(pal, rgb, cache):
    if rgb in cache:
        return cache[rgb]
    r, g, b = rgb
    best, best_d = 0, None
    for i, (pr, pg, pb) in enumerate(pal):
        # Perceptual weighting (green counts most), cheap and good enough for a colormap.
        d = 3 * (pr - r) ** 2 + 4 * (pg - g) ** 2 + 2 * (pb - b) ** 2
        if best_d is None or d < best_d:
            best, best_d = i, d
            if d == 0:
                break
    cache[rgb] = best
    return best


def colormap(pal):
    """34 maps of 256 bytes: 32 light levels, the invulnerability map, and an all-black map."""
    cache, maps = {}, []
    for level in range(32):
        scale = (32 - level) / 32
        maps.append([nearest_index(pal, tuple(round(c * scale) for c in entry), cache) for entry in pal])
    inverse = []
    for (r, g, b) in pal:
        grey = 255 - round(0.299 * r + 0.587 * g + 0.114 * b)
        inverse.append(nearest_index(pal, (grey, grey, grey), cache))
    maps.append(inverse)
    maps.append([nearest_index(pal, (0, 0, 0), cache)] * 256)
    return maps


def main():
    p = argparse.ArgumentParser(description="Generate a neutral PLAYPAL and COLORMAP for UCZDoom.")
    p.add_argument("outdir", help="output directory")
    a = p.parse_args()
    os.makedirs(a.outdir, exist_ok=True)
    pal = base_palette()
    with open(os.path.join(a.outdir, "playpal.lmp"), "wb") as f:
        for palette in playpal(pal):
            f.write(bytes(min(255, max(0, c)) for entry in palette for c in entry))
    with open(os.path.join(a.outdir, "colormap.lmp"), "wb") as f:
        for cmap in colormap(pal):
            f.write(bytes(cmap))
    print("wrote playpal.lmp (14 x 768) and colormap.lmp (34 x 256) to", a.outdir)


if __name__ == "__main__":
    main()
