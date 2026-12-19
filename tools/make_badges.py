"""Draws tools/badges: the home city card badges x3 to x9 of cardCountBadges, from the game's own x2.

    <venv of aoe3-blender-tools>/Scripts/python -I tools/make_badges.py <2x_hc_icon.ddt> [--out <folder>]
        [--blender-tools <folder>] [--check]

The x, the colours of each row, the greys and the outline are those of the game's picture; only the digit is drawn anew,
in the pixel masks below. The files have its size and format (16 x 16, DXT3, 3 mips). `ui\\home_city\\2x_hc_icon.ddt` comes
out of art\\Art5.bar with `tools/bar.py` of aoe3-blender-tools, whose texture code this script uses (by default the
folder beside this repository); needs numpy. --check writes nothing and fails when a file of the folder differs.
"""
import argparse
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[1]

# 7 x 9 pixels at (8, 4): # full, - two thirds, + one third (the stock 2's three greys), . outline or empty
DIGITS = {
    2: ["+#####+", "##..-##", "#-...##", "....##-", "...###+", "..###+.", ".###...", "###.+#+", "#######"],
    3: ["+#####+", "##..-##", ".....##", "..####+", "..####+", ".....##", ".....##", "##..-##", "+#####+"],
    4: ["...+##.", "..+###.", "..####.", ".##+##.", "+#+.##.", "##..##.", "#######", "....##.", "....##."],
    5: ["#######", "##.....", "##.....", "#####+.", "+..-##+", ".....##", ".....##", "##..-##", "+#####+"],
    6: ["+#####+", "##-..##", "##.....", "#####+.", "##-.-#+", "##...##", "##...##", "##-.-##", "+#####+"],
    7: ["#######", "##...##", "....+##", "....##+", "...+##.", "...##+.", "..+##..", "..##+..", "..##..."],
    8: ["+#####+", "##-.-##", "##...##", "+##-##+", "+#####+", "##-.-##", "##...##", "##-.-##", "+#####+"],
    9: ["+#####+", "##-.-##", "##...##", "##...##", "+#-.-##", ".+#####", ".....##", "##..-##", "+#####+"],
}
FULL = [(0xEF, 0xEF, 0xF7)] * 4 + [(0xEF, 0xEB, 0xF7)] * 4 + [(0xE6, 0xE7, 0xEF)]  # the stock 2, row by row
TWO_THIRDS, ONE_THIRD, OUTLINE = (0x9F, 0xA1, 0xA5), (0x50, 0x52, 0x52), (0, 4, 0)
X, Y = 8, 4


def badge(stock, n):
    """The picture of x<n>: the stock x2's pixels with another digit and its outline."""
    out = stock.copy()
    # the digit's place, emptied: everything right of the x's own pixels
    for y in range(3, 14):
        for x in range(7, 16):
            if x > 7 or y not in (7, 8, 12, 13):
                out[y, x] = 0
    ink = {}
    for r, row in enumerate(DIGITS[n]):
        for c, ch in enumerate(row):
            if ch != ".":
                ink[(Y + r, X + c)] = {"#": FULL[r], "-": TWO_THIRDS, "+": ONE_THIRD}[ch]
    for y in range(16):
        for x in range(7, 16):
            if (y, x) in ink:
                continue
            side = any((y + a, x + b) in ink for a, b in ((0, 1), (0, -1), (1, 0), (-1, 0)))
            corner = any((y + a, x + b) in ink for a in (-1, 1) for b in (-1, 1))
            if side or corner:
                if out[y, x, 3] and x < 8:  # the x's own outline stays the stronger
                    out[y, x, 3] = max(out[y, x, 3], 255 if side else 153)
                else:
                    out[y, x] = (*OUTLINE, 255 if side else 153)
    for (y, x), colour in ink.items():
        out[y, x] = (*colour, 255)
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("stock", type=pathlib.Path)
    p.add_argument("--out", type=pathlib.Path, default=ROOT / "tools" / "badges")
    p.add_argument("--blender-tools", type=pathlib.Path, default=ROOT.parent / "aoe3-blender-tools")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    sys.path.insert(0, str(a.blender_tools / "aoe3_blender_tools"))
    from aoe3game import ddt

    data = a.stock.read_bytes()
    stock = np.asarray(ddt.decode(data)).astype("uint8")
    if stock.shape != (16, 16, 4):
        sys.exit(f"make_badges: {a.stock} is {stock.shape[1]} x {stock.shape[0]}, not the game's 16 x 16 picture")
    bad = 0
    for n in range(3, 10):
        raw = ddt.write_like(data, badge(stock, n))[0]
        path = a.out / f"{n}x_hc_icon.ddt"
        if a.check:
            same = path.exists() and path.read_bytes() == raw
            bad += not same
            print(f"{path.name}: {'the same' if same else 'DIFFERENT'}")
        else:
            a.out.mkdir(parents=True, exist_ok=True)
            path.write_bytes(raw)
            print(f"{path.name}: {len(raw)} bytes")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
