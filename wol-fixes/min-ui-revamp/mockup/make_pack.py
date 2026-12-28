"""Writes the pack's layouts (..\\data) and pictures (..\\art) from the mock-up's current version.

    <aoe3-blender-tools>\\venv\\Scripts\\python -I make_pack.py --tools <aoe3-blender-tools> --game <WoL copy>

make_layout.py builds everything in a temporary folder; this adds what only the game needs: the pictures as .ddt, the
age bar's where the game cuts them, and the two of the shipments' bar. The copy is only read, and must not have the pack.
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.dirname(HERE)
KEEP = {"ui/uhc/empty.ddt", "ui/ingame/stat_icon_armor.ddt"}     # made by hand, not by the mock-up
# pictures that the game also uses elsewhere at another size: the mouse's own and the minimap's. The first one is
# ui\uhc\garrison in the pack; the second stays as it is.
RENAME = {"ui/cursors/cursor_garrison.png": "ui/uhc/garrison.ddt", "ui/uhc/cost_ships.png": "ui/uhc/cost_shipment.ddt"}
# the game gives experience the population's picture (resource 5); the home city's skill points have the medal
ALSO = {"ui/uhc/cost_skill.ddt": "ui/uhc/cost_population.ddt"}
SKIP = {"ui/minimap/native_settlement_16x16.png", "ui/ingame/stat_icon_armor.png"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tools", required=True)
    ap.add_argument("--game", required=True)
    a = ap.parse_args()
    if os.path.exists(os.path.join(a.game, "min-ui-revamp-backup")):
        raise SystemExit("this copy has the pack: the layouts are made from WoL's own")
    for p in ("", "tools", "aoe3_blender_tools"):
        sys.path.insert(0, os.path.join(a.tools, p))
    import numpy as np
    from core.airepaint import resize
    from core.pngio import read_png
    from aoe3game import ddt
    sys.path.insert(0, HERE)
    from make_layout import groove
    version = "F"                     # with the pieces of the legacy version, L, in the same files
    out = tempfile.mkdtemp(prefix="min-ui-revamp-")
    try:
        r = subprocess.run([sys.executable, "-I", "-X", "utf8", os.path.join(HERE, "make_layout.py"), "--tools", a.tools, "--game", a.game, "--out", out])
        if r.returncode:
            return r.returncode
        for file in glob.glob(os.path.join(out, version, "data", "*.xml")):
            shutil.copyfile(file, os.path.join(PACK, "data", os.path.basename(file)))
        pictures = {}

        def png(file):
            with open(file, "rb") as fh:
                return read_png(fh.read())

        base = os.path.join(out, "art")
        for file in glob.glob(os.path.join(base, "**", "*.png"), recursive=True):
            rel = os.path.relpath(file, base).replace("\\", "/")
            if rel in SKIP or "/age_" in rel:
                continue
            name = RENAME.get(rel, rel[:-4] + ".ddt")
            pictures[name] = png(file)
            if name in ALSO:
                pictures[ALSO[name]] = pictures[name]
        from make_layout import age_bars
        import hud_shot
        age_bars(hud_shot.Copy(a.game), out)
        for k in range(1, 6):
            # the bar at the left and right it has in WoL's texture (0.609375 to 0.939453), over the whole height
            bar = png(os.path.join(out, f"age_{k}.png")).astype(np.float32)
            x1, x2 = round(0.609375 * 1024), round(0.939453125 * 1024)
            whole = np.zeros((64, 1024, 4), np.float32)
            whole[:, x1:x2] = np.dstack([resize(bar[:, :, :3], 64, x2 - x1), resize(np.repeat(bar[:, :, 3:], 3, 2), 64, x2 - x1)[:, :, :1]])
            whole[:, :x1], whole[:, x2:] = whole[:, x1:x1 + 1], whole[:, x2 - 1:x2]
            pictures[f"ui/uhc/age_{k}.ddt"] = np.clip(whole + .5, 0, 255).astype(np.uint8)
        # the shipments' bar without its green (that is among the others): 64 x 42 on a 1920 x 1080 screen, each pixel as large as the texture has it
        ring = groove(64, 42)
        pictures["ui/uhc/ring.ddt"] = ring[(np.arange(64) * 42 // 64)][:, np.arange(128) // 2]
        for name in ("patrol", "guard"):
            pictures[f"ui/command/command_{name}.ddt"] = png(os.path.join(HERE, "samples", f"orderwide_command_{name}.png"))
        art = os.path.join(PACK, "art")
        for file in glob.glob(os.path.join(art, "**", "*.ddt"), recursive=True):
            rel = os.path.relpath(file, art).replace("\\", "/")
            if rel not in pictures and rel not in KEEP:
                os.remove(file)
                print("removed", rel)
        for rel, rgba in sorted(pictures.items()):
            file = os.path.join(art, rel)
            os.makedirs(os.path.dirname(file), exist_ok=True)
            with open(file, "wb") as fh:
                # the panels' as WoL's own wood: one level, or the game shows a smaller, blurred one
                fh.write(ddt.write_bgra(rgba, mips=rgba.shape[0] == rgba.shape[1] and not rel.endswith("uhc_panels.ddt")))
        print(len(pictures), "pictures")
    finally:
        shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
