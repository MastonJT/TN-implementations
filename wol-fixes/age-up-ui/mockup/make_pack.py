"""Writes the pack's three layouts (..\\data) and its picture (..\\art) from make_layout.py.

    <aoe3-blender-tools>\\venv\\Scripts\\python -I make_pack.py --tools <aoe3-blender-tools> --game <WoL copy>

The copy is only read, and must have WoL's own files (originals.json). With --five <folder> the generic window has five
places (request #62) and everything goes to that folder, not to the pack.
"""
import argparse
import hashlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.dirname(HERE)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tools", required=True)
    ap.add_argument("--game", required=True)
    ap.add_argument("--five", metavar="FOLDER")
    a = ap.parse_args()
    out, five = a.five or PACK, bool(a.five)
    for p in ("", "tools", "aoe3_blender_tools"):
        sys.path.insert(0, os.path.join(a.tools, p))
    sys.path.insert(0, HERE)
    import make_layout as m
    from aoe3game import ddt, uilayout
    import hud_shot
    with open(os.path.join(PACK, "originals.json"), encoding="utf-8") as fh:
        for rel, want in json.load(fh)["targets"].items():
            if want and hashlib.sha256(open(os.path.join(a.game, rel), "rb").read()).hexdigest() != want:
                raise SystemExit(f"{rel} of this copy is not WoL's own")
    game = hud_shot.Copy(a.game)
    picture, where = m.sheet(game, five=five)
    for kind in m.FILES:
        m.Window(uilayout, game, kind, five).restyle(where).write(os.path.join(out, "data"))
    data = ddt.write_dxt(picture, ddt.DXT5, refine=True)
    file = os.path.join(out, "art", *m.ART.split("\\")) + ".ddt"
    os.makedirs(os.path.dirname(file), exist_ok=True)
    with open(file, "wb") as fh:
        fh.write(data)
    seen = ddt.decode(data).astype(int) - picture
    shown = picture[..., 3] > 0
    print(f"{len(data)} bytes; error of the compression: {(seen[shown][:, :3] ** 2).mean() ** .5:.2f} of 255")


if __name__ == "__main__":
    main()
