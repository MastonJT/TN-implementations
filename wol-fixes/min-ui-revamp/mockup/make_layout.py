"""Builds the layouts of the minimized UI revamp (WoL #150) from WoL's CURRENT ones, and the scenes that draw them.

    <aoe3-blender-tools>\\venv\\Scripts\\python -I make_layout.py --tools <aoe3-blender-tools> --game <WoL copy> --out <folder>

Writes <out>\\F\\data (the layout files) and <out>\\scenes-F.json, for aoe3-blender-tools' tools\\hud_shot.py.
The copy is only read. Every rectangle is in the game's 1024 x 768 layout space, whole numbers.

The sizes follow the rules that check_layout.py checks: a button is 24 x 32 units, an order 30 x 20 (their pictures are
twice as wide as tall) and the picture beside a number 15 x 20, on a 16:9 screen squares and a 2 to 1; the left half of
the screen and the right one mirror each other about x = 512. The frames are pieces of WoL's own texture at its own
scale: jute and copper bands at a panel's corners, knots where two ropes meet.
"""
import argparse
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SMALL = "ui\\ingame\\ingame_ui_small_01_ypack"          # wood, ropes, the grid, the resource rows (1024 x 1024)
PANEL = "ui\\ingame\\ingame_ui_small_02_ypack"          # the unit panel (512 x 512)
SITE = "ui\\ingame\\ingame_ui_small_04x_ypack"          # a trading post site's and a treasure's board (512 x 256)
PANELS = "ui\\ingame\\uhc_panels"                      # made here: the parts of those three that the layout shows, lighter
# each one's size, the part of it that is in uhc_panels (pixels) and where it is there
LIGHTER = {SMALL: ((1024, 1024), (0, 0, 700, 745), (0, 0)), PANEL: ((512, 512), (0, 50, 360, 142), (0, 760)), SITE: ((512, 256), (0, 0, 336, 80), (368, 760))}
STAT = "ui\\ingame\\stat_icon_"
PICTURE = {"food": "ui\\uhc\\cost_food", "wood": "ui\\uhc\\cost_wood", "gold": "ui\\uhc\\cost_gold", "oil": "ui\\uhc\\cost_fame",
           "export": "ui\\uhc\\cost_trade", "dance": "ui\\uhc\\dance"}
TRANSPARENT = ' transparent=""'
EMPTY = "ui\\uhc\\empty"                                  # nothing: a cell's picture until the DLL gives it one

# ---------------------------------------------------------------------------------- the version
DATA = (15, 20)          # the picture beside a number: 28 x 28 px at 1920 x 1080
SIZES = {
    # 140 units tall as WoL's own panels; the orders under the grid and the queue over it, where the game puts them
    "F": dict(bar=(0, 0, 348, 28), top=(352, 0, 672, 40), flag=(571, 5, 605, 35), age=(352, 0, 578, 40), boat=(614, 10, 628, 29), ships=(628, 4, 652, 31),
              pop=(696, 0, 854, 28), banner=(24, 73, 22), queue=(4, 508), map=(10, 566, 202, 758),
              chat=(0, 708, 64, 772), flare=(0, 708, 64, 772), corner=(148, 708, 212, 772),
              stats=(244, 628, 310, 768), names=(310, 628, 780, 668),
              portrait=(312, 670, 372, 750), hp=(312, 752, 372, 767), columns=(375, 668, 780, 768),
              grid=(822, 628, 1024, 741), commands=(822, 741, 1024, 768), wonder=(512, 592), button=(24, 32), cell=(30, 33), order=(30, 20)),
}
# "Legacy UI" (JTMaston, 2026-12-27), a choice of the player: the resources between the minimap and the unit panel, as in WoL's own
# minimized interface, the home city and the population over them, and no military population. The unit panel goes 42 to the right, as it is
SHIFT = 42
move = lambda r, x: (r[0] + x, r[1], *((r[2] + x,) + tuple(r[3:]) if len(r) > 2 else ()))
SIZES["L"] = dict(SIZES["F"], legacy=True, bar=(214, 628, 286, 768), top=(399, 0, 625, 40), age=(399, 0, 625, 40), banner=(4, 73, 22),
                  flag=(218, 600, 252, 630), boat=(253, 605, 267, 624), ships=(266, 599, 286, 626), city=(214, 596, 286, 632), pop=(214, 548, 286, 600),
                  stats=move((244, 628, 310, 768), SHIFT), names=move((310, 628, 780, 668), SHIFT), portrait=move((312, 670, 372, 750), SHIFT),
                  hp=move((312, 752, 372, 767), SHIFT), columns=move((375, 668, 780, 768), SHIFT), wonder=(512 + SHIFT, 592))
# the gadgets of the game that the legacy version has elsewhere: each has a hidden gadget uhcLegacy-<name> there, which the DLL moves it to
MOVED = ["unitselectionpanel", "uhcPowersMiddle", "uimain-homeCityToggle", "shipsTimerFG", "shipsTimerBG", "shipsDisplay", "uimain-Score", "titleBarPanel-text2",
         "uimain-AgeAdvBG", "uimain-AgeAdvFG", "idleVillagerBanner"] + [f"armyBanner-unfurled{k}" for k in range(9)]
BAR_CELL = 64            # one resource of the bar at the top, which is as long as its culture and age need
MENU = 878               # where the menu starts: the population is in the middle between the age and it
OFF = "1100 0 1110 10"          # outside the screen: a gadget the game still finds by its name


def rect(r):
    return " ".join(str(int(v)) for v in r)


def uv(x1, y1, x2, y2, size=1024):
    return " ".join(f"{v / size:.6g}" for v in (x1, y1, x2, y2))


def art(name, r, z, tex, crop, size=1024, inner="", solid=False):
    """solid: the mouse stops there (a panel's board); otherwise it goes through to what is under it."""
    if tex in LIGHTER:
        (w, h), part, at = LIGHTER[tex]
        x1, y1, x2, y2 = (v * k / size for v, k in zip(crop, (w, h) * 2))
        if not (part[0] <= x1 and part[1] <= y1 and x2 <= part[2] and y2 <= part[3]):
            raise SystemExit(f"{name}: outside the part of {tex} that is in uhc_panels")
        dx, dy = at[0] - part[0], at[1] - part[1]
        tex, crop, size = PANELS, (x1 + dx, y1 + dy, x2 + dx, y2 + dy), 1024
    head = f'<gadget name="{name}" type="gadget"{"" if solid else TRANSPARENT} size1024="{rect(r)}" z="{z}" background="{tex}" texturecoords="{uv(*crop, size)}"'
    return head + (f">{inner}</gadget>" if inner else "/>")


def text(name, r, z, body="", font="StatText", size=12, colour="255 255 255", align="", more="", tip=""):
    a = {"c": ' textcenterhoriz=""', "r": ' textjustifyright=""'}.get(align, "")
    t = f' mouseovertext="{tip}"' if tip else ""
    return (f'<gadget name="{name}" type="formatText" background="" textmarkup="" formattextusedatareplace="" size1024="{rect(r)}" '
            f'z="{z}" datarefreshrate=".5" textcolor="{colour}" textfont="{font}" textfontsize="{size}" '
            f'textcentervert=""{a}{t}{more}>{body}</gadget>')


def click(name, r, z, command, tip="", plain=False):
    """A button that draws nothing: today's panel has the same ones over its painted rows."""
    t = f' mouseovertext="{tip}"' if tip else ""
    if plain:
        return (f'<gadget name="{name}" type="button" size1024="{rect(r)}" z="{z}" foreground="" donthighlight="" '
                f'activateondown=""{t}><command>{command}</command></gadget>')
    return (f'<gadget name="{name}" type="stateButton" size1024="{rect(r)}" z="{z}" statebuttonuseinternalstates="" activateondown="" '
            f'textfont="SmallButtonFont" textfontsize="10" textcolor="255 255 255" background=""{t}>'
            f'<command>{command}</command><stateentry background=""/></gadget>')


def cells(r, n, gap=1):
    """n cells side by side filling r, whole numbers, the rest spread from the left."""
    x1, y1, x2, y2 = r
    w = x2 - x1 - gap * (n - 1)
    edges = [x1 + round(w * k / n) + gap * k for k in range(n + 1)]
    return [(edges[k], y1, edges[k + 1] - gap, y2) for k in range(n)]


def pair(name, r, z, **k):
    """A cell with a picture and its value: the picture square on a 16:9 screen, centred, two units of air before the value."""
    w, h = DATA
    y = r[1] + (r[3] - r[1] - h) // 2
    return [f'<gadget name="{name}Icon" type="gadget" background="{EMPTY}" size1024="{rect((r[0], y, r[0] + w, y + h))}" z="{z}"/>',
            text(name, (r[0] + w + 2, r[1], r[2], r[3]), z, **k)]


def bands(name, r, z, cut=(0, 5)):
    """The ropes of a panel that stands on the screen's bottom: jute with its copper band at the corners, plain between.
    cut: the round corner's width and height, where the ropes start."""
    x1, y1, x2, y2 = r
    w, h = min(55, (x2 - x1) // 3), min(52, (y2 - y1) // 2)
    (cx, cy), u = cut, 2 * w + 2                            # u: the texture's pixels in the w units
    at, down = cx * u / w, 10 + (cy - 5) * 102 / h
    out = [art(f"uhcFrame-{name}Top", (x1 + w, y1, x2 - w, y1 + 5), z, SMALL, (120, 1, 540, 10)),
           art(f"uhcFrame-{name}TopLeft", (x1 + cx, y1, x1 + w, y1 + 5), z, SMALL, (at, 1, u, 10)),
           art(f"uhcFrame-{name}TopRight", (x2 - w, y1, x2 - cx, y1 + 5), z, SMALL, (658 - u, 1, 658 - at, 10))]
    for side, x, crop in (("Left", x1, (0, 9)), ("Right", x2 - 5, (649, 658))):
        out += [art(f"uhcFrame-{name}{side}", (x, y1 + cy, x + 5, y1 + 5 + h), z, SMALL, (crop[0], down, crop[1], 112)),
                art(f"uhcFrame-{name}{side}Low", (x, y1 + 5 + h, x + 5, y2), z, SMALL, (crop[0], 114, crop[1], 226))]
    return out


def plain(name, r, z, cut, low=True, t=5):
    """The ropes of a bar, from one round corner to the other: the commands row of WoL's texture.
    low=False: no rope at the bottom, where another bar or a panel has its own. t: how thick the rope is."""
    x1, y1, x2, y2 = r
    cx, cy = cut
    out = [art(f"uhcFrame-{name}{end}", (x1 + cx, y, x2 - cx, y + t), z, SMALL, (16, crop[0], 640, crop[1]))
           for end, y, crop in (("Top", y1, (236, 245)), ("Bottom", y2 - t, (308, 318)))[:1 + low]]
    return out + [art(f"uhcFrame-{name}Left", (x1, y1 + cy, x1 + 5, y2 - cy * low), z, SMALL, (0, 247, 10, 306)),
                  art(f"uhcFrame-{name}Right", (x2 - 5, y1 + cy, x2, y2 - cy * low), z, SMALL, (650, 247, 658, 306))]


def knot(name, x, y, z):
    """The knot of two ropes that cross at x, y."""
    return art(f"uhcFrame-{name}Knot", (x - 4, y - 4, x + 4, y + 4), z, SMALL, (670, 484, 685, 499))


# a layout can only use the names and sizes that fonts2.xml defines: 18 px tall at 1920 x 1080, and 26
NAME, BIG_NAME = ("SmallIngame", 12), ("TimerDisplays", 18)
WOOD = (SMALL, (565, 613, 670, 643))        # the red wood of the resource rows
BLACK = (SMALL, (214, 248, 640, 305))       # the black wood of the commands row


MENUS = ("mainGameMenu", "mainGameMenuMP", "mainGameMenuRecGame", "CampaignMenu", "editorTestGameMenu", "GrandConquestMenu", "postGameMenu")
CORNERS = "ui\\ingame\\uhc_corners"         # made here: every round corner, its wood and its rope (cultureUI finds ui\ingame's)
BIG, LITTLE = (10, 13), (7, 9)              # a round corner in units: 18 and 13 px at 1920 x 1080 (JTMaston, 2026-12-23)


def lighter(rgb, want=36., power=.6, most=2.8):
    """WoL's dark woods lighter, the darkest parts most, and not foggy: each place is multiplied by one number, so its own
    contrast and colour stay and black stays black. The number comes from how light the place is around (its neighbours
    about 16 pixels away): up to 2.8 where that is under 6.5 of 255 (the outer cells of the grid), 1.9 at 12 (the planks of the bars), 1.3 at
    22 (the unit panel) and 1 from 36 on. The jute's highlights, the copper and the pictures hardly change."""
    import numpy as np
    weigh = np.array([.2126, .7152, .0722], np.float32)

    def around(q, r):
        for _ in range(2):
            for axis in (0, 1):
                q = np.moveaxis(q, axis, 0)
                c = np.cumsum(np.pad(q, ((r + 1, r),) + ((0, 0),) * (q.ndim - 1), "edge"), 0, np.float64)
                q = np.moveaxis((c[2 * r + 1:] - c[:-2 * r - 1]) / (2 * r + 1), 0, axis)
        return q
    light = rgb @ weigh
    k = np.clip((want / np.maximum(around(np.minimum(light, 60), 8), 1)) ** power, 1, most)
    k = 1 + (k - 1) * np.clip(1 - (light - 60) / 120, 0, 1)
    # the texture's compression leaves green and purple dots in what is nearly black, which would show now: there, the colour
    # is the neighbours'
    near = around(rgb, 4)
    calm = near * (light / np.maximum(near @ weigh, .5))[..., None]
    share = np.clip((22 - light) / 10, 0, 1)[..., None]
    return np.clip((rgb * (1 - share) + calm * share) * k[..., None], 0, 255).astype(np.float32)


class Corners:
    """The round corners of the panels. The game cannot cut a picture round, so a corner is a picture of its own: what the
    panel shows there, WoL's rope bent around it and nothing outside. The rest of the panel is uhc_panels, saved here too."""
    TILE, PAD, SIDE = 32, 4, 256

    def __init__(self, game):
        self.game, self.tiles, self.pictures = game, [], {}

    def pixels(self, tex):
        import numpy as np
        if tex not in self.pictures:
            a = np.asarray(self.game.texture(tex)[0]).astype(np.float32)
            self.pictures[tex] = np.dstack([lighter(a[:, :, :3]), a[:, :, 3:]]) if tex in LIGHTER else a
        return self.pictures[tex]

    def look(self, tex, u, v):
        """The texture's colour at the pixels u, v, between its neighbours."""
        import numpy as np
        a = self.pixels(tex)
        u, v = np.clip(u - .5, 0, a.shape[1] - 1.001), np.clip(v - .5, 0, a.shape[0] - 1.001)
        x, y = u.astype(int), v.astype(int)
        fx, fy = (u - x)[..., None], (v - y)[..., None]
        return ((a[y, x] * (1 - fx) + a[y, x + 1] * fx) * (1 - fy) + (a[y + 1, x] * (1 - fx) + a[y + 1, x + 1] * fx) * fy)[..., :3]

    def rope(self, end, cut, turn, across, w, h, jute):
        """The rope's colour: turn 0 where it meets the side's one, 1 where it meets the top's."""
        import numpy as np
        right = "Right" in end
        rx, ry = cut
        length = np.pi / 2 * 18 * 1.1 * rx / 10                                # its pixels in the texture around the corner
        mid = np.clip((turn - .35) / .3, 0, 1)[..., None]                      # the two ropes blend in the middle of the turn
        top, side = (1 - turn) * length, turn * length                          # how far from the straight rope
        if jute == "bands":
            u0, v0 = rx * (2 * w + 2) / w, 10 + (ry - 5) * 102 / h
        else:
            u0, v0 = 60, 50
        u, v = np.abs(u0 - top), np.abs(v0 - side)
        a = self.look(SMALL, 658 - u if right else u, 1 + across * 9)
        b = self.look(SMALL, 658 - across * 9 if right else across * 9, v)
        return a * mid + b * (1 - mid)

    def draw(self, boards, spot, end, cut, size, w=55, h=52, jute="bands", thick=(5, 5), shape="round"):
        """The corner at spot, size pixels. boards: [(rect, texture, crop, size)] from the back to the front.
        jute: the ropes that it joins, "bands" or "plain"; "frame": no rope, the board's own edge bent.
        shape: "round", or "fill": the square corner as it was, open where the buttons are."""
        import numpy as np
        s = 4
        gx, gy = np.meshgrid((np.arange(size[0] * s) + .5) / (size[0] * s), (np.arange(size[1] * s) + .5) / (size[1] * s))
        x, y = spot[0] + gx * (spot[2] - spot[0]), spot[1] + gy * (spot[3] - spot[1])

        def boards_at(x, y):
            out = np.zeros((*x.shape, 3), np.float32)
            for r, tex, crop, whole in boards:
                k = self.pixels(tex).shape[1] / whole
                inside = (x >= r[0]) & (x < r[2]) & (y >= r[1]) & (y < r[3])
                u = crop[0] + (x - r[0]) / (r[2] - r[0]) * (crop[2] - crop[0])
                v = crop[1] + (y - r[1]) / (r[3] - r[1]) * (crop[3] - crop[1])
                out = np.where(inside[..., None], self.look(tex, u * k, v * k), out)
            return out
        ex = gx if "Left" in end else 1 - gx                                    # from the screen's outer corner inwards
        ey = gy if "Top" in end else 1 - gy
        if shape == "fill":
            shown, out = (ex * cut[0] < 7) | (ey * cut[1] < 5), boards_at(x, y)
        else:
            dx, dy = 1 - ex, 1 - ey
            turn, rho = np.arctan2(dy, dx) / (np.pi / 2), np.hypot(dx, dy)
            shown = rho <= 1
            if jute == "frame":
                deep = np.clip(1 - rho, 0, 1)                                   # the board's straight edges, as deep as the point is
                side_x = spot[0] + deep * cut[0] if "Left" in end else spot[2] - deep * cut[0]
                flat_y = spot[1] + deep * cut[1] if "Top" in end else spot[3] - deep * cut[1]
                far_x = spot[2] + 12 if "Left" in end else spot[0] - 12
                far_y = spot[3] + 5 if "Top" in end else spot[1] - 5
                mid = np.clip((turn - .2) / .6, 0, 1)[..., None]
                out = boards_at(far_x + 0 * x, flat_y) * mid + boards_at(side_x, far_y + 0 * y) * (1 - mid)
            else:
                part = thick[0] / cut[0] * (1 - turn) + thick[1] / cut[1] * turn    # 5 units each way are not as many pixels
                rope = self.rope(end, cut, turn, np.clip((1 - rho) / part, 0, 1), w, h, jute)
                out = np.where((shown & (1 - rho < part))[..., None], rope, boards_at(x, y))
        small = lambda a: a.reshape(size[1], s, size[0], s, -1).mean((1, 3))
        alpha = small(shown.astype(np.float32))
        rgb = np.where(alpha > .02, small(out * shown[..., None]) / np.maximum(alpha, .02), 12.)
        return np.clip(np.dstack([rgb, alpha * 255]) + .5, 0, 255).astype(np.uint8)

    def tile(self, *a, **k):
        """Where in the picture this corner is; two that look the same are one."""
        import numpy as np
        n = self.TILE
        new = self.draw(*a, size=(n, n), **k)
        for i, q in enumerate(self.tiles):
            if np.abs(q.astype(int) - new).max() <= 6:
                break
        else:
            i = len(self.tiles)
            self.tiles.append(new)
        step = n + 2 * self.PAD
        row = self.SIDE // step
        if i >= row * row:
            raise SystemExit("uhc_corners: no room for another corner")
        px, py = i % row * step + self.PAD, i // row * step + self.PAD
        return px, py, px + n, py + n

    def save(self, folder):
        import numpy as np
        from core.pngio import encode_png
        step, out = self.TILE + 2 * self.PAD, np.zeros((self.SIDE, self.SIDE, 4), np.uint8)
        out[:, :, :3] = 12
        for k, q in enumerate(self.tiles):
            y, x = k // (self.SIDE // step) * step, k % (self.SIDE // step) * step
            out[y:y + step, x:x + step] = np.pad(q, ((self.PAD,) * 2, (self.PAD,) * 2, (0, 0)), "edge")
        panels = np.zeros((1024, 1024, 4), np.uint8)
        for tex, (size, (x1, y1, x2, y2), (x, y)) in LIGHTER.items():
            a = self.pixels(tex)
            if a.shape[1::-1] != size:
                raise SystemExit(f"{tex} is {a.shape[1]} x {a.shape[0]}, not {size}")
            panels[y:y + y2 - y1, x:x + x2 - x1] = np.clip(a[y1:y2, x1:x2] + .5, 0, 255)
        for name, picture in ((CORNERS, out), (PANELS, panels)):
            file = os.path.join(folder, *name.split("\\")) + ".png"
            os.makedirs(os.path.dirname(file), exist_ok=True)
            with open(file, "wb") as fh:
                fh.write(encode_png(picture))


def without(r, crop, holes):
    """r and its crop as up to three pieces, one over another, without the corners in holes."""
    ys = sorted({r[1], r[3], *(v for q in holes for v in (q[1], q[3]) if r[1] < v < r[3])})
    out = []
    for y1, y2 in zip(ys, ys[1:]):
        x1, x2 = r[0], r[2]
        for q in holes:
            if q[1] < y2 and y1 < q[3] and q[0] < x2 and x1 < q[2]:
                x1, x2 = (max(x1, q[2]), x2) if q[0] <= x1 else (x1, min(x2, q[0]))
        kx, ky = (crop[2] - crop[0]) / (r[2] - r[0]), (crop[3] - crop[1]) / (r[3] - r[1])
        out.append(((x1, y1, x2, y2), (crop[0] + (x1 - r[0]) * kx, crop[1] + (y1 - r[1]) * ky, crop[0] + (x2 - r[0]) * kx, crop[1] + (y2 - r[1]) * ky)))
    return out


class Build:
    def __init__(self, uilayout, game, sizes, corners, other=None):
        self.other = other                      # the same for the legacy version: its pieces go in the same files, for the DLL to choose
        self.u, self.game, self.s, self.docs = uilayout, game, sizes, {}
        self.button = sizes["button"]
        self.corners = corners                  # one picture for every version

    def panel(self, name, r, z, boards, cut, low=False, top=True, jute="bands", thick=(5, 5), own=False, body=None):
        """A panel with round corners: its boards [(name, rect, z, texture, crop, size, solid)] without them, its ropes (z) and
        the corners. top, low: which corners. A solid board keeps its name and its whole rectangle, for the DLL and the mouse,
        and holds its pieces. own: the ropes are in the board's picture. body: the ropes' rectangle, when it is another."""
        (x1, y1, x2, y2), (cx, cy) = r, cut
        spots = {"TopLeft": (x1, y1, x1 + cx, y1 + cy), "TopRight": (x2 - cx, y1, x2, y1 + cy)} if top else {}
        if low:
            spots.update(BottomLeft=(x1, y2 - cy, x1 + cx, y2), BottomRight=(x2 - cx, y2 - cy, x2, y2))
        out = []
        for board, q, bz, tex, crop, size, solid in boards:
            parts = [art(f"{board}{'ABC'[k]}" if solid else f"{board}{' AB'[k].strip()}", p, bz, tex, c, size)
                     for k, (p, c) in enumerate(without(q, crop, spots.values()))]
            out += [f'<gadget name="{board}" type="gadget" size1024="{rect(q)}" z="{bz}">{"".join(parts)}</gadget>'] if solid else parts
        if not own:
            out += bands(name, body or r, z, cut) if jute == "bands" else plain(name, r, z, cut, low)
        w, h = min(55, (x2 - x1) // 3), min(52, (y2 - y1) // 2)
        flat = [(q, tex, crop, size) for _n, q, _z, tex, crop, size, _s in sorted(boards, key=lambda b: b[2])]
        return out + [art(f"uhcFrame-{name}Bend{end}", spot, z, CORNERS,
                          self.corners.tile(flat, spot, end, cut, w=w, h=h, jute=jute, thick=thick), Corners.SIDE) for end, spot in spots.items()]

    def doc(self, stem):
        if stem not in self.docs:
            self.docs[stem] = self.u.parse(self.game.layout(stem)[0])
        return self.docs[stem]

    def get(self, stem, name):
        e = self.u.find(self.doc(stem), name)
        if isinstance(e, (list, tuple)):
            e = e[0] if e else None
        if e is None:
            raise SystemExit(f"{stem}: no gadget {name}")
        return e

    def place(self, stem, name, r, **attrs):
        e = self.get(stem, name)
        self.u.set_attr(e, "size1024", r if isinstance(r, str) else rect(r))
        for k, v in attrs.items():
            self.u.set_attr(e, k, v)
        return e

    def children(self, e):
        return [c for c in e.elements() if c.name_lower == "gadget"]

    # ------------------------------------------------------------ the bars at the top
    def data(self, name, r, z, picture):
        """A DATA picture at the left of r, centred up and down."""
        x, y = r[0] + 2, r[1] + (r[3] - r[1] - DATA[1]) // 2
        return f'<gadget name="{name}" type="gadget" transparent="" size1024="{rect((x, y, x + DATA[0], y + DATA[1]))}" z="{z}" background="{picture}"/>'

    def bar(self, culture, oil):
        """The resources that a culture has, and the bar's rectangle for that many."""
        kinds = ["food", "wood", "gold"] + (["oil"] if oil else []) + {"Asi": ["export"], "Nat": ["dance"]}.get(culture, [])
        x1, y1, x2, y2 = self.s["bar"]
        if self.s.get("legacy"):
            return kinds, (x1, y1, x2, y2)
        return kinds, (x1, y1, x1 + 8 + BAR_CELL * len(kinds), y2)

    def resources(self, variant, culture, oil, gatherers=True):
        kinds, (x1, y1, x2, y2) = self.bar(culture, oil)
        inner = (x1 + 4, y1 + 4, x2 - 4, y2 - 4)
        out, value = [], {"food": "resource(food)", "wood": "resource(wood)", "gold": "resource(gold)",
                          "oil": "resource(fame)", "export": "resource(trade)", "dance": "danceQuickValue"}
        count = {"oil": "numGatherers(fame)", "export": "numGatherers(trade)", "dance": "numDancers"}
        # the whole cell selects one who gathers it, and with Shift all of them (minUILayout); export has no gatherers in stock, and the
        # tribute screen is in the game's menu
        tips = {"food": "$$18397$$", "wood": "$$18419$$", "gold": "$$18420$$", "oil": "Oil Gatherers: {numGatherers(fame)}",
                "export": "$$61365$$", "dance": "{danceDescription}"}
        who = {k: f'uiFindResourceGatherers("{k}")' for k in ("food", "wood", "gold")}
        who.update(oil='uiFindResourceGatherers("fame")', export='uiFindResourceGatherers("trade")', dance="uiFindDancers")
        if self.s.get("legacy"):
            tall = (y2 - y1 - 8) / len(kinds)
            spots = [(x1 + 6, round(y1 + 4 + tall * k), x2 - 4, round(y1 + 4 + tall * (k + 1))) for k in range(len(kinds))]
        else:
            spots = cells(inner, len(kinds))
        for k, r in zip(kinds, spots):
            out.append(self.data(f"uhcRes-{k}{variant}", r, 12, PICTURE[k]))
            # one line tall: on a small screen the gatherers of a very large amount do not fit, and the game puts them on a second line
            left, y, right = r[0] + 2 + DATA[0] + 3, (r[1] + r[3]) // 2, r[2] + 2 * bool(self.s.get("legacy"))
            out.append(text(f"minimapPanel-{k}", (left, y - 7, right, y + 8), 13, "{" + value[k] + "}"
                            + ("" if not gatherers else ' ({' + count.get(k, f"numGatherers({k})") + "})"),
                            font="SmallNumbers", size=10))
            out.append(click(f"uhcRes-{k}Who{variant}", r, 14, who[k], tips[k]))
        return "".join(out)

    def bar_boards(self, name, r):
        """Black wood with a plank of red wood inside, the boards of a bar."""
        return [(f"{name}Back", r, 10, *BLACK, 1024, False), (f"{name}Plank", (r[0] + 4, r[1] + 4, r[2] - 4, r[3] - 4), 11, *WOOD, 1024, False)]

    def population(self, name, tag="", hidden=""):
        """The population's box, right of the age bar; in the legacy version over the resources, with the home city's box under it."""
        s = self.s
        x1, y1, x2, y2 = s["pop"]
        # as wide as what each one says on a 4:3 screen, where a letter takes a third more of the width: "188 / 200", "99 (12)"
        # (the villagers, and how many of them are idle) and three figures, the last one over the frame's edge
        legacy = s.get("legacy")
        three = [(x1 + 6, y1 + 4 + 22 * k, x2 - 2, y1 + 26 + 22 * k) for k in range(2)] if legacy else [(x1 + 2, y1 + 4, x1 + 69, y2 - 4), (x1 + 65, y1 + 4, x1 + 123, y2 - 4), (x1 + 117, y1 + 4, x2, y2 - 4)]
        body = self.panel("Pop" + tag, s["pop"], 16, self.bar_boards("uhcPop-" + tag, s["pop"]), LITTLE, low=True, jute="plain")
        for r, icon, value, tip in zip(three, ("building", "villager", "heavy_infantry"),
                                       ("{totalPop} / {popcap}", "{uhcVillagerPop} ({numIdle(AbstractVillager)})", "{uhcMilitaryPop}"),
                                       ("$$32714$$", "Population used by villagers (idle villagers)", "Population used by the military. Click: selects an idle soldier")):
            body.append(self.data(f"uhcPop-{icon}{tag}", r, 13, STAT + icon))
            body.append(text(f"uhcPop-{icon}{tag}Value", (r[0] + 2 + DATA[0] + 2, r[1], r[2], r[3]), 17, value, font="SmallNumbers", size=10, tip=tip))
            if icon != "building":  # as the villager row of today's panel; the military as the Find Idle Military hotkey
                body.append(click(f"uhcPop-{icon}{tag}Idle", r, 18,
                                  'uiFindIdleType("ValidIdleVillager")' if icon == "villager" else 'uiFindIdleType("Military")', tip))
        if legacy:
            body += self.panel("City" + tag, s["city"], 10, self.bar_boards("uhcCity-" + tag, s["city"]), LITTLE, jute="plain")
        size = s["pop"][:3] + (s["city"][3],) if legacy else s["pop"]
        return f'<gadget name="{name}" type="gadget"{hidden} size1024="{rect(size)}" z="11">{"".join(body)}</gadget>'

    def age_board(self, name, tag="", hidden=""):
        """The age bar's container with round corners, longer at its right for the flag and the shipments; the whole of it is centred."""
        tex, (x1, y1, x2, y2), new = "ui\\ingame\\ingame_ui_02x_ypack", self.s["top"], self.s["age"]
        # the picture starts at 569: the pixels before it are empty
        boards = [("uhcAgeLeft" + tag, (x1, y1, new[2] - 26, y2), 4, tex, (569, 394, 969, 468), 1024, False),
                  ("uhcAgeRightWood" + tag, (new[2] - 26, y1, x2 - 15, y2), 4, tex, (982, 394, 992, 468), 1024, False),
                  ("uhcAgeRight" + tag, (x2 - 15, y1, x2, y2), 4, tex, (992, 394, 1022, 468), 1024, False)]
        body = "".join(self.panel("Age" + tag, self.s["top"], 4, boards, BIG, top=False, low=True, jute="frame", own=True))
        return f'<gadget name="{name}" type="gadget"{hidden} size1024="{rect(self.s["top"])}" z="4">{body}</gadget>'

    def top(self):
        s, main = self.s, "uimainnew"
        for culture in ("Eur", "Asi", "Nat"):
            for kind in ("default", "advanced"):
                name = f"SettlerCountDialog-{kind}Panel{culture}Min"
                # not transparent: under a transparent holder the clicks of the buttons go through to the map
                e = self.place(main, name, self.bar(culture, False)[1], background=None, texturecoords=None, z="11", transparent=None)
                for c in self.children(e):
                    self.u.remove(c)
                for gw in ("preGW", "postGW"):
                    hidden = ' hidden=""' if gw == "preGW" else ""   # what shows without techGadgets
                    r = self.bar(culture, gw == "postGW")[1]
                    v = f"{kind[0]}{culture}{gw}"
                    body = "".join(self.panel(f"Res{v}", r, 16, self.bar_boards(f"uhcRes-{v}", r), *((BIG,) if s.get("legacy") else (LITTLE, True)), jute="plain")) + self.resources(v, culture, gw == "postGW")
                    if self.other:
                        far, q = self.other, self.other.s["bar"]
                        old = "".join(far.panel(f"Res{v}Old", q, 16, far.bar_boards(f"uhcRes-{v}Old", q), BIG, jute="plain")) + far.resources(v + "Old", culture, gw == "postGW")
                        body = (f'<gadget name="uhcBarNew{v}" type="gadget" size1024="{rect(r)}" z="12">{body}</gadget>'
                                f'<gadget name="uhcBarOld{v}" type="gadget" hidden="" size1024="{rect(q)}" z="12">{old}</gadget>')
                    self.u.insert(e, None, f'<gadget name="{name}-{gw}" type="gadget"{hidden} size1024="{rect(r)}" z="12">{body}</gadget>')
        # the population's box and, for the legacy version, its own with the home city's. In the minimap's file, which only the minimized
        # interface loads (uimainnew.xml is the normal one's too), and inside the minimap, which the game deletes when the option changes in a match
        panel = self.get("uiminimappanelnewmin", "minimapPanel")
        self.u.insert(panel, 0, self.population("uhcPopulation"))
        if self.other:
            self.u.insert(panel, 0, self.other.population("uhcPopulationOld", "Old", ' hidden=""'))
        # the age bar
        old, new = (374, 0, 600, 40), s["age"]
        sx, sy = (new[2] - new[0]) / (old[2] - old[0]), (new[3] - new[1]) / (old[3] - old[1])
        for name in ("uimain-Score", "titleBarPanel-text2", "uimain-AgeAdvBG", "uimain-AgeAdvFG"):
            r = self.u.rect(self.get(main, name))
            self.place(main, name, (new[0] + round((r[0] - old[0]) * sx), new[1] + round((r[1] - old[1]) * sy),
                                    new[0] + round((r[2] - old[0]) * sx), new[1] + round((r[3] - old[1]) * sy)))

        # in the minimap's file, which only the minimized interface loads, under the normal one's container: the DLL takes that one's
        # picture away there (uhcAgeBoard)
        self.u.insert(panel, None, self.age_board("uhcAgeBoard"))
        if self.other:
            self.u.insert(panel, None, self.other.age_board("uhcAgeBoardOld", "Old", ' hidden=""'))
        # the menu and its buttons in the panels' dark wood. This file is the normal interface's too: the menu changes there as well
        for e in [x for top in self.doc(main).elements() for x in (top, *top.walk())]:
            if e.name_lower == "stateentry":
                was = (e.get("background") or "").lower()
                if was.startswith("ui\\ingame\\button"):
                    self.u.set_attr(e, "background", "ui\\uhc\\menu_" + {"": "normal", "_clicked": "clicked", "_rollover": "rollover"}.get(was[16:], "disabled"))
        # and nothing black behind their round corners
        for name in MENUS:
            self.u.set_attr(self.get(main, name), "background", EMPTY)

        # the home city's header has the age bar's place: it follows it, and the city's name goes under the population
        # (a little narrower than WoL's, to end 3 before the flag: it would cover the flag's edge)
        header = "uihomecitytransportpanelheader"
        shrink = (s["flag"][0] - 3 - new[0]) / (old[2] - old[0])
        n = "homecitytransportpanel-"
        for name in ("header", "homecityAge", "AgeAdvFG", "homecityLevel", "homecityxpbar", "homecityxpbarfill", "homecityExp"):
            r = self.u.rect(self.get(header, n + name))
            self.place(header, n + name, (new[0] + round((r[0] - old[0]) * shrink), r[1], new[0] + round((r[2] - old[0]) * shrink), r[3]))
        self.place(header, n + "homecityName", (680, s["pop"][3] + 6, 889, s["pop"][3] + 28))
        # and the player's, its mirror image, under the resources
        self.place(header, n + "homecityPlayer", (135, s["pop"][3] + 6, 344, s["pop"][3] + 28))
        # the objectives of a campaign mission: under the population and the clock
        self.place(main, "objectivesDialogButton", (676, 54, 820, 78))

    # ------------------------------------------------------------ home city, minimap, banners, queue
    def left(self):
        s, m = self.s, "uiminimappanelnewmin"
        panel = self.get(m, "minimapPanel")
        for a in ("background", "clickthrufile", "texturecoords", "clickthrucoords"):
            self.u.set_attr(panel, a, None)
        self.u.set_attr(panel, "size1024", rect((0, 550, 212, 768)))
        pos = [c for c in panel.elements() if c.name_lower == "position"][0]
        self.u.set_attr(pos, "size1024", rect(s["map"]))
        cx = (s["map"][0] + s["map"][2]) // 2
        self.place(m, "minimapPanel-map", (cx - 65, 632, cx + 65, 765))
        for name, key in (("chat", "chat"), ("flareButton", "flare"), ("explorerButton", "corner"), ("FilterToggle", "corner")):
            q = s[key]
            e = self.place(m, "minimapPanel-" + name, q)
            # in the other panels' wood and rope, with names of their own: the normal interface keeps WoL's steel ones. The filter's
            # picture is the game's to give: the DLL gives it these
            for a in (e, *e.elements()):
                for key in ("background", "clickthrufile"):
                    if "minimap_small_" in (a.get(key) or ""):
                        self.u.set_attr(a, key, a.get(key).replace("ingame_minimap_small_", "uhc_map_").replace("_ypack", ""))
        # its help text goes under it: over it is outside the screen
        self.place(m, "uimain-homeCityToggle", s["flag"], z="20", anchortooltiptopright=None, anchortooltipbottomleft="")
        # the shipments beside the flag, with the ship a unit's cost shows. The bar of the next one runs on the flag's own edge,
        # over the stone frame that its picture has, so nothing is left between the two: a dark edge, and five green pieces that
        # the DLL lays on it. All that the layout adds is inside a gadget of the game's, which hides and deletes what is in it; on
        # its own it would stay under the normal interface when the player changes to it:
        # - the bar, in the game's own bar's background: it is there with a home city, also with no shipment to send. Not in the
        #   flag, whose picture is drawn over what is inside it. The game's bar, as wide as it, has no picture;
        # - the ship, in the number: with none to send, the game shows neither;
        # - the rest, in the minimap's panel. It is the first gadget of its file, or the game would delete another one in its
        #   place, and it is drawn before the age bar, whose board it holds.
        self.u.set_attr(panel, "z", "4")
        b, f = s["ships"], s["flag"]
        self.place(m, "shipsDisplayBG", OFF)
        for name, z in (("shipsTimerFG", "16"), ("shipsTimerBG", "21")):
            timer = self.place(m, name, f, z=z, background=EMPTY, transparent="", mouseovertext=None)
        self.u.insert(timer, None, f'<gadget name="uhcShipsRing" type="gadget" transparent="" size1024="{rect(f)}" z="22" background="ui\\uhc\\ring"/>')
        for k in range(5):
            self.u.insert(timer, None, f'<gadget name="uhcShipsBar{k}" type="gadget" transparent="" size1024="{OFF}" z="23" background="ui\\uhc\\ring_bar{"_side" * (k in (1, 3))}"/>')
        number = self.place(m, "shipsDisplay", b, textfont=BIG_NAME[0], textfontsize=str(BIG_NAME[1]))
        self.u.insert(number, None, f'<gadget name="uhcShipsIcon" type="gadget" transparent="" size1024="{rect(s["boat"])}" z="18" background="ui\\uhc\\cost_shipment"/>')
        # the DLL gives the filter's button its pictures in a layout that has this gadget
        self.u.insert(panel, None, f'<gadget name="uhcMapButtons" type="gadget" transparent="" size1024="{OFF}"/>')
        # the DLL gives the age bar the picture of the player's age in a layout that has this gadget
        self.u.insert(panel, None, f'<gadget name="uhcAgeBar" type="gadget" transparent="" size1024="{OFF}"/>')
        middle, off = s["wonder"][0], OFF.split()
        self.u.insert(panel, None, f'<gadget name="uhcPowersMiddle" type="gadget" transparent="" size1024="{middle - 12} 780 {middle + 12} 790"/>')
        # the game's notice in the middle of the screen ends there, over the wonder powers
        self.u.insert(panel, None, f'<gadget name="uhcNoticeBottom" type="gadget" transparent="" size1024="{off[0]} 588 {off[2]} 589"/>')
        y, h, w = s["banner"]
        self.place("uiarmybanners", "idleVillagerBanner", (0, y, w, y + h))
        k = 0
        while True:
            try:
                self.place("uiarmybanners", f"armyBanner-unfurled{k}", ((w + 9) * (k + 1), y, (w + 9) * (k + 1) + w, y + h))
            except SystemExit:
                break
            k += 1
        x, bottom = s["queue"]
        w, h = self.button[0], self.button[1] + 4
        q = "uiunittrainingpanelmin"
        self.place(q, "unitTrainingPanel", (x, bottom - 10 * h, x + w, bottom))
        self.place(q, "unitTrainingPanel-trainingPanel", (x, bottom - h, x + w, bottom))
        for i in range(10):
            self.place(q, f"unittrainpanel-unitButton{i}", (x, bottom - i * h - self.button[1], x + w, bottom - i * h))
        self.place(q, "queuedPop", (x, bottom, x + 120, bottom + 16))

    # ------------------------------------------------------------ the unit panel
    def unit(self):
        s, p = self.s, "uiunitselectionmin"
        n = "unitselectionpanel-"
        root = self.get(p, "unitselectionpanel")
        st, names, por, hp, col = (s[k] for k in ("stats", "names", "portrait", "hp", "columns"))
        whole = (st[0], names[1], col[2], 768)
        self.u.set_attr(root, "size1024", rect(whole))
        for name in ("showCommands", "showStats"):
            self.place(p, n + name, OFF)
        unit = self.get(p, n + "unit")
        for a in ("background", "texturecoords"):
            self.u.set_attr(unit, a, None)
        self.u.set_attr(unit, "size1024", rect(whole))
        self.place(p, n + "unitPortrait", por, z="110")
        for c in self.children(self.get(p, n + "unitPortrait")) + [self.get(p, "TrainTime"), self.get(p, "TrainTimeinfo")]:
            self.u.remove(c)
        # the strip of the names, two lines at each side of the selection's portraits: the unit's name over what acts on it,
        # its owner over what it holds or pays
        top, half_, low_ = names[1] + 5, names[1] + 21, names[3] - 1
        owner = names[2] - 24
        # with nothing in the second line, the first one is in the middle of the strip
        name_y = top - 1 + (0 if s.get("status") else 7)
        owner_y = top + (0 if s.get("amount") else 9)
        self.place(p, n + "unitTypeName", (names[0] + 6, name_y, names[0] + 185, name_y + 22), textcenterhoriz=None, textwrapon=None,
                   textfont=BIG_NAME[0], textfontsize=str(BIG_NAME[1]))
        self.place(p, n + "unitPlayerName", (names[0] + 235, owner_y, owner, owner_y + 16), textcenterhoriz=None, textwrapon=None, textjustifyright="")
        for name in ("unitHitPointsLabel", "unitResistsLabel", "unitResistsValue", "StackLabel0", "StackLabel1", "StackLabel2",
                     "unitPortraitCount", "unitPortraitCountBackground"):
            self.place(p, n + name, OFF)
        for c in self.children(self.get(p, n + "unitResistsValue")):
            self.u.remove(c)
        # wider than the bar: at 1024 x 768 a building's four figures are
        self.place(p, n + "unitHitPointsValue", (hp[0] - 5, hp[1], hp[2] + 5, hp[3]), z="112", textcenterhoriz="", textfont="NumbersFont", textfontsize="12", textwrapon=None)
        for colour in ("Green", "Yellow", "Red"):
            e = self.place(p, n + "unitHealthBar" + colour, hp)
            for c in self.children(e):
                self.u.remove(c)
        # a player's colour can be too dark to read on wood: the name is white and the DLL colours the square beside it
        c = (names[2] - 19, owner_y + 2, names[2] - 10, owner_y + 14)
        for x in (art(n + "uhcOwnerBoard", (c[0] - 3, c[1] - 4, c[2] + 3, c[3] + 4), 107, *BLACK),
                  f'<gadget name="{n}uhcOwnerColour" type="gadget" transparent="" size1024="{rect(c)}" z="108"/>'):
            self.u.insert(unit, None, x)
        # the names that the DLL writes when the big one has no room: at today's size, and, from five types on (nine
        # portraits leave 80 px at their left and 270 at their right), under the owner in either size
        low_line = (names[0] + 202 + (9 * self.button[0] + 8) // 2 + 4, half_ - 1, names[2] - 8, low_ + 1)
        for name, r, font, side in (("uhcNameSmall", (names[0] + 6, name_y, names[0] + 185, name_y + 22), NAME, ""), ("uhcNameAside", low_line, BIG_NAME, "r"),
                                    ("uhcNameAsideSmall", low_line, NAME, "r")):
            self.u.insert(unit, 0, text(n + name, r, 108, font=font[0], size=font[1], align=side))
        body_y = names[3]
        # a mine's amount, a trickle's rate or a gatherer's
        # one line that ends under the owner's name: the DLL writes the label and the value together, so that several
        # trickles fit
        for kind in ("Resource", "ResourceRate"):
            self.place(p, f"{n}unit{kind}Label", OFF)
            self.place(p, f"{n}unit{kind}Value", (names[2] - 235, half_, names[2] - 10, low_), textjustifyright="", textfont="StatText", textfontsize="12")
        # the frame: the woods, the ropes with their jute and knots, and the copper rods between the columns
        rope = (440, 500, 454, 729)
        deco = [
            art("uhcFrame-ropeStats", (st[2] - 3, st[1] + 5, st[2] + 2, 768), 106, SMALL, rope),
            art("uhcFrame-ropeNames", (names[0], names[3] - 2, names[2] - 4, names[3] + 2), 106, SMALL, (454, 530, 670, 536)),
        ] + self.panel("Unit", whole, 109, [
            ("uhcFrame-names", names, 104, PANEL, (8, 62, 345, 100), 512, True),
            ("uhcFrame-body", (names[0], names[3], names[2], 768), 104, PANEL, (8, 62, 345, 138), 512, True),
            ("uhcFrame-stats", st, 104, SMALL, (12, 463, 200, 729), 1024, True)], BIG) + [knot("Stats", st[2], st[1] + 4, 110), knot("Names", st[2], names[3], 110)]
        # its right end leaves room for a damage of four figures (WoL's explorers have 1050) on a 4:3 screen
        four = cells((col[0] - 2, names[3], col[2] - 10, 768), 4, 2)
        for k, r in enumerate(four[1:]):
            deco.append(art(f"uhcFrame-column{k}", (r[0] - 3, names[3] + 2, r[0], 768), 106, SMALL, (204, 14, 209, 226)))
        # special stats, from the bottom up; an eighth value (three resources, or two armor types) goes beside the second,
        # third or fourth one: the line of sight beside the population, else the train time beside the line of sight
        grid = [t for k in range(7) for t in pair(f"{n}uhcStat{k}", (st[0] + 7, 748 - 19 * k, st[2] - 4, 768 - 19 * k), 108)]
        for k in (1, 2, 3):
            grid += pair(f"{n}uhcStatSide{k}", (st[0] + 36, 748 - 19 * k, st[2], 768 - 19 * k), 108)
        grid.append(text(n + "uhcStatus", (names[0] + 6, top + 20, names[0] + 185, low_ + 1), 108, colour="255 220 90"))
        # the attack columns: a title and the damage in the first line, four traits, four multipliers; the DLL puts the
        # fifth and sixth multipliers in the traits that the attack does not have
        for c, r in enumerate(four):
            y = [r[1], r[1]] + [r[1] + 20 * k for k in range(1, 6)]
            left = r[0] + 1
            half = (left + r[2]) // 2 + 4
            grid.append(text(f"{n}uhcAttack{c}Name", (left, y[0], half - 1, y[2]), 108, font="StatAreaText"))
            # a title too long for that line, in two smaller ones: the Spanish "Cuerpo a cuerpo"
            grid.append(text(f"{n}uhcAttack{c}NameSmall", (left, y[0], half - 1, y[2]), 108, font="StatAreaText", size=8))
            # the values at the right may reach over the rod: on a 4:3 screen "0.75x" does
            end = r[2] + 8
            grid += pair(f"{n}uhcAttack{c}Damage", (half, y[1], end, y[2]), 108, colour="110 200 255")
            for i in range(4):
                x = (left, half) if i % 2 == 0 else (half, end)
                grid += pair(f"{n}uhcAttack{c}Trait{i}", (x[0], y[2 + i // 2], x[1], y[3 + i // 2]), 108, colour="150 235 130")
                grid += pair(f"{n}uhcAttack{c}Bonus{i}", (x[0], y[4 + i // 2], x[1], y[5 + i // 2]), 108, colour="255 180 80")
            # or the economy column of a unit with no attack there: its lines, as wide as the column
            for small, size in (("", {}), ("Small", {"size": 8})):
                grid.append(text(f"{n}uhcGather{c}Name{small}", (left, y[0], r[2] - 2, y[2]), 108, font="StatAreaText", **size))
            for i in range(4):
                grid += pair(f"{n}uhcGather{c}Line{i}", (left, y[2 + i], end, y[3 + i]), 108, colour="255 255 255")
        for x in reversed(deco + grid):
            self.u.insert(unit, 0, x)
        # the selection's portraits: the game centres them in buttonArea
        self.place(p, n + "stackQueue", names)
        self.place(p, n + "buttonArea", (names[0], names[1] + 4, names[0] + 404, names[3]))
        x, y = names[0] + 20, names[1] + 5 + (names[3] - names[1] - 6 - self.button[1]) // 2
        for i in range(9):
            self.place(p, f"{n}unitStackButton{i}", (x, y, x + self.button[0], y + self.button[1]))
        self.place(p, n + "unitStackButtonBig0", (x, y, x + self.button[0], y + self.button[1]))
        self.place(p, n + "unitStackButtonBigBackground", (x - 2, y - 2, x + self.button[0] + 2, y + self.button[1] + 2))

    # ------------------------------------------------------------ the grid and the wonder powers
    def right(self):
        s, c = self.s, "uicommandpanelnewmin"
        g, o = s["grid"], s["commands"]
        whole = (g[0], g[1], 1024, 768)
        root = self.place(c, "commandpanel2", whole)
        # the DLL's minUILayout does its work (the map to the bottom, nothing without a selection) only in a layout that
        # has this gadget
        self.u.insert(root, 0, f'<gadget name="uhcMinUILayout" type="gadget" transparent="" size1024="{OFF}"/>')
        main_, orders = self.place(c, "commandpanel2-main", g), self.place(c, "commandpanel2commands", o)
        for e in (main_, orders):
            for a in ("background", "texturecoords"):
                self.u.set_attr(e, a, None)
        # the board: the texture's grid, its seven bars at x 205 + 73 k and the ones across at y 7 + 73 k
        x1, x2 = g[0] + 4, g[2] - 4
        deco = self.panel("Grid", whole, 2, [("uhcFrame-GridBack", whole, 0, *BLACK, 1024, True),
                                             ("uhcFrame-GridBoard", (x1, g[1] + 3, x2, g[3] + 2), 1, SMALL, (203, 5, 645, 228), 1024, False)], BIG)
        deco += [art(f"uhcFrame-OrderRod{k}", (g[0] + 5 + 32 * k, o[1] + 2, g[0] + 7 + 32 * k, 768), 1, SMALL, (204, 14, 209, 74)) for k in range(1, 6)]
        deco += [art("uhcFrame-Orders", (o[0] + 8, o[1], o[2] - 8, o[1] + 4), 3, SMALL, (16, 308, 640, 318)),
                 knot("OrdersLeft", o[0] + 4, o[1] + 2, 4), knot("OrdersRight", o[2] - 4, o[1] + 2, 4)]
        for x in deco:
            self.u.insert(root, 0, x)
        bw, bh = self.button
        ow, oh = s["order"]
        # six columns 32 apart from rope to rope, rows 37 apart
        cols = [g[0] + 9 + 32 * k for k in range(6)]
        lines = [g[1] + 6 + 37 * k for k in range(3)]
        spots = [(x - (ow - bw) // 2, o[1] + 5) for x in cols]
        cw, ch = s["cell"]          # a picture of the grid fills its cell, from rod to rod
        ins = (bw - cw) // 2 + 1 if cw > bw else 0
        for i in range(3):
            for j in range(6):
                r = (cols[j] + ins, lines[i], cols[j] + ins + cw, lines[i] + ch)
                self.place(c, f"commandpanel2-button{i}{j}", r)
                self.place(c, f"ageOverlay2-button{i}{j}", (r[2] - 12, r[3] - 16, r[2], r[3]))
            self.place(c, f"commandpanel2-rowLabel{i}", OFF)
        self.place(c, "commandpanel2commands-Label", OFF)
        for j in range(6):
            self.place(c, f"commandpanel2commands-Button{j}", (*spots[j], spots[j][0] + ow, spots[j][1] + oh))
        # the big pictures: over whole cells, as wide as they are, and as tall as keeps WoL's proportions, in the middle
        for name, first, last, shape in (("bigbutton3", 0, 1, 108 / 68), ("bigbutton2", 2, 3, 108 / 68), ("nativepanel-Button0", 4, 5, 108 / 68),
                                         ("bighugebutton", 0, 5, 108 / 212)):
            x0, x1 = cols[first] + ins, cols[last] + ins + cw
            room = lines[2] + ch - lines[0]
            aside = round((room - (x1 - x0) * shape) / 2)
            y0, tall = lines[0] + aside, room - 2 * aside
            self.place(c, "commandpanel2" + ("" if name.startswith("native") else "-") + name, (x0, y0, x1, y0 + tall))
            if name.startswith("native"):
                self.place(c, "ageOverlay2-nativebutton", (x1 - 17, y0 + tall - 17, x1 - 1, y0 + tall - 1))
        # the wooden stat panel the game shows for a unit without buttons: all it says is in the unit panel
        self.place("uiunitstatpanel3min", "unitstatpanel3", OFF)
        self.place("uiunitstatpanel3min", "unitstatpanel3-back", OFF)
        # what a trading post site or a treasure says, in the grid's place: the title, then the portrait over the two
        # first columns and the text over the other four
        g, post = whole, g
        side = cols[1] + bw
        body = (cols[2], lines[0] + 25, g[2] - 7, g[3] - 5)
        for panel in ("SocketPanel2", "TreasurePanel"):
            holder = self.place(c, panel, g, z="7", background=None, texturecoords=None, backgroundcolor=None)
            for x in self.panel(panel, g, 7, [(f"uhcFrame-{panel}", g, 7, SITE, (0, 0, 329, 135.68), 512, False)],
                                BIG, own=True, thick=(3.7, 5.9)):
                self.u.insert(holder, 0, x)
            self.place(c, f"{panel}-portrait", (cols[0], body[1], side, body[1] + round((side - cols[0]) / 0.75)))
            self.place(c, f"{panel}-textUnitLabel", (g[0] + 5, g[1] + 9, g[2] - 5, body[1] - 1), textfont="StatText", textfontsize="12")
        self.place(c, "SocketPanel2-textDescription", body, textfont="StatText", textfontsize="12")
        self.place(c, "TreasurePanel-textTreasure", OFF)  # "Treasure:", what the title says already
        y = body[1]
        for name, tall in (("TreasureItem", 30), ("Guardian", 14), ("Guard0", 14), ("Guard1", 14), ("Guard2", 14)):
            self.place(c, f"TreasurePanel-text{name}", (body[0], y, body[2], y + tall), textfont="StatText", textfontsize="12")
            y += tall
        # what a building trains and holds, up to three rows on top of the grid: the game stacks them from there up
        # (FUN_009B821A). As tall as today's rows (38), with the grid's buttons in the grid's columns and no words
        g, q, h = post, "uitrainsandcontainsmin", 38
        for i in range(3):
            row = (g[0], g[1] - h * (2 - min(i, 1)), g[2], g[1] - h * (1 - min(i, 1)))
            if i == 0:
                self.place(q, "trainsandcontains", (row[0], g[1] - h, row[2], g[1]))
            holder = self.place(q, f"trainsandcontains-row{i}", row)
            for a in ("background", "texturecoords"):
                self.u.set_attr(holder, a, None)
            boards = [(f"uhcFrame-Queue{i}Back", row, 6, *BLACK, 1024, True),
                      (f"uhcFrame-Queue{i}Board", (g[0] + 4, row[1] + 3, g[2] - 4, row[3]), 7, SMALL, (203, 5, 645, 78), 1024, False)]
            extra = self.panel(f"Queue{i}", row, 9, boards, BIG, jute="plain")
            # under it is a round corner, the grid's or another row's: the square one again
            under = [((g[0], g[1], g[2], g[3]), *BLACK, 1024), ((g[0] + 4, g[1] + 3, g[2] - 4, g[1] + 116), SMALL, (203, 5, 645, 228), 1024),
                     ((g[0], g[1], g[0] + 5, g[1] + 57), SMALL, (0, 0, 9, 112), 1024), ((g[2] - 5, g[1], g[2], g[1] + 57), SMALL, (649, 0, 658, 112), 1024),
                     ((g[0], g[1], g[0] + 55, g[1] + 5), SMALL, (0, 1, 112, 10), 1024), ((g[2] - 55, g[1], g[2], g[1] + 5), SMALL, (546, 1, 658, 10), 1024)]
            for end, x in (("Left", g[0]), ("Right", g[2] - BIG[0])):
                spot = (x, g[1], x + BIG[0], g[1] + BIG[1])
                extra.append(art(f"uhcFrame-Queue{i}Under{end}", (x, row[3], x + BIG[0], row[3] + BIG[1]), 10, CORNERS,
                                 self.corners.tile(under, spot, "Top" + end, BIG, shape="fill"), Corners.SIDE))
            for x in extra:
                self.u.insert(holder, 0, x)
            self.place(q, f"trainsandcontains-rowLabel{i}", OFF)
            for j in range(6):
                self.place(q, f"trainsandcontains-button{i}{j}", (cols[j] + ins, row[1] + 5, cols[j] + ins + cw, row[1] + 5 + ch))
        # the panels of a trading post, on a trade route and on a native settlement: the grid's place, the portrait and
        # the name over its two first columns and the buttons in the other four
        for q, root, portrait, name in (("uitraderoutepanel2min", "traderoutepanel2", "TradeRoutePortrait", "CurrentLevel"),
                                        ("uinativecommandpanel2min", "nativecommandpanel2", "NativePortrait", "NativeName")):
            holder = self.place(q, root, g, background=None, texturecoords=None, backgroundcolor=None, z="7")
            for x in self.panel(root, g, 8, [(f"uhcFrame-{root}Board", g, 7, SMALL, (192, 5, 656, 228), 1024, False)], BIG, body=(*g[:3], g[3] + 2)):
                self.u.insert(holder, 0, x)
            wide = cols[1] + bw - cols[0]
            for end in ("Back", ""):
                self.place(q, f"{root}-{portrait}{end}", (cols[0], lines[0], cols[0] + wide, lines[0] + wide / 0.75))
            self.place(q, f"{root}-{name}", (g[0] + 4, lines[2] + 2, cols[2] - 3, g[3] - 3))
            for i in range(3):
                for j in range(4):
                    r = (cols[j + 2] + ins, lines[i], cols[j + 2] + ins + cw, lines[i] + ch)
                    self.place(q, f"{root}-button{i}{j}", r)
                    if root == "nativecommandpanel2":
                        self.place(q, f"ageOverlay2-button{i}{j}", (r[2] - 12, r[3] - 16, r[2], r[3]))
        w = "uiwonderpowerpanelmin"
        size, step = self.button, self.button[0] + 3
        # five places centred over the unit panel, one per power (in WoL's the first two are in the same one); the DLL
        # moves the row so that the powers there are stay centred on uhcPowersMiddle
        x, y = s["wonder"][0] - (5 * step - 3) // 2, s["wonder"][1]
        self.place(w, "uiwonderpowerpanel", (x, y, x + 5 * step, y + size[1]))
        for i in range(5):
            self.place(w, f"WonderPowerPanel-Button{i}", (x + i * step, y, x + i * step + size[0], y + size[1]))

    def run(self, folder):
        self.top(); self.left(); self.unit(); self.right()
        if self.other:                          # where the legacy version has the game's own gadgets
            self.other.run(os.path.join(os.path.dirname(os.path.dirname(folder)), "L", "data"))      # for its pictures only
            places = {}
            for name in MOVED:
                r = [self.u.rect(e) for d in self.other.docs.values() for e in d.gadgets() if (e.get("name") or "").lower() == name.lower()]
                if len(r) != 1:
                    raise SystemExit(f"legacy: {len(r)} gadgets {name}")
                places[name] = r[0]
            self.u.insert(self.get("uiminimappanelnewmin", "minimapPanel"), None, "".join(
                f'<gadget name="uhcLegacy-{name}" type="gadget" transparent="" hidden="" size1024="{rect(q)}"/>' for name, q in places.items()))
        os.makedirs(folder, exist_ok=True)
        for stem, d in self.docs.items():
            with open(os.path.join(folder, stem + ".xml"), "wb") as fh:
                fh.write(d.data())
        return self


# ---------------------------------------------------------------------------------- the scenes
def cell(gadget, icon, value):
    return {gadget + "Icon": {"background": icon}, gadget: {"text": value}}


ROWS = os.path.join(os.path.dirname(HERE), "minuirows.xml")
MOCKUP = {"ui\\uhc\\garrison": "ui\\cursors\\cursor_garrison", "ui\\uhc\\cost_shipment": "ui\\uhc\\cost_ships"}     # the pack's names of two pictures (make_pack.py)
COSTS = ("ships", "fame", "trade", "gold", "wood", "food")        # JTMaston's order, from the bottom up ("fame" is oil, "trade" export)
DAMAGE = {"siege": "siege", "ranged": "ranged", "hand": "attack"}
TARGETS = {"abstractcavalry": "cavalry", "abstractheavyinfantry": "heavy_infantry", "abstractinfantry": "infantry",
           "abstractvillager": "villager", "abstractartillery": "artillery", "building": "building", "ship": "ship",
           "guardian": "guardian", "huntable": "huntable", "abstractpet": "pet", "abstractwagon": "wagon",
           "abstractlightinfantry": "skirmisher", "mercenary": "informers", "hero": "inspiration"}


def num(v):
    return f"{v:.2f}".rstrip("0").rstrip(".")


def attack_cells(attacks, strings, targets):
    """{gadget: value} of the four columns: siege, ranged, hand, special; an attack whose column is taken goes to special."""
    slots, extra = {}, 0
    for a in attacks:
        k = {"siege": 0, "ranged": 1, "hand": 2}.get(a["type"], 3)
        if k in slots:
            k = 3
        if k in slots:
            extra += 1
            continue
        slots[k] = a
    out = {}
    for c in range(4):
        g = f"unitselectionpanel-uhcAttack{c}"
        a = slots.get(c)
        if not a:
            continue
        label = strings.get(a["label"], (a["name"],))[0] if a.get("label") else a["name"]
        title = ("Siege", "Ranged", "Hand")[c] if c < 3 else re.sub(r"\s*ATK$", "", label)
        out[g + "Name"] = {"text": title + (f" +{extra}" if c == 3 and extra else "")}
        out.update(cell(g + "Damage", STAT + DAMAGE.get(a["type"], "attack"), num(a["damage"])))
        traits = []
        if a["maxrange"] and a["type"] != "hand":
            traits.append(("range", num(a["maxrange"])))
        if a["rof"]:
            traits.append(("rof", num(a["rof"])))
        if a["area"]:
            traits.append(("area", num(a["area"])))
        for i, (t, v) in enumerate(traits[:4]):
            out.update(cell(f"{g}Trait{i}", STAT + t, v))
        bonuses = [(t, m) for t, m in a["bonuses"] if t.lower() in targets and m > 0.001 and m != 1]
        bonuses.sort(key=lambda b: -abs(b[1] - 1))
        # from the fifth on, the largest ones go up to the traits that this attack does not have
        free = [f"{g}Trait{i}" for i in (2, 3, 1) if i >= len(traits)][:max(0, len(bonuses) - 4)]
        for where, (t, m) in zip(free + [f"{g}Bonus{i}" for i in range(4)], bonuses):
            out.update(cell(where, targets[t.lower()], num(m) + "x"))
            if "Trait" in where:
                out[where]["colour"] = [255, 180, 80]
    return out


def unit_values(game, unitpanel, name, targets, gadgets, state=None):
    """What the DLL writes for a unit: the attack columns, and the column of values as ..\\minuirows.xml orders it.
    `gadgets`: the layout's names, lower case."""
    u = game.unit(name)
    att = unitpanel.attacks(u, game.tactics(u["tactics"]))
    if "Building" in u["types"]:
        att = [a for a in att if a["damage"]]
    out = attack_cells(att, game.strings, targets)
    with open(ROWS, encoding="utf-8") as fh:
        rows = unitpanel.read_rows(fh.read())
    sim = unitpanel.simulate(u, [], variant="min", gadgets={g: {"parent": None, "hidden": False} for g in gadgets}, strings=game.strings,
                             keys={unitpanel.catalog_key().lower(): []}, rows=rows, state=state)["gadgets"]
    for g in sum(unitpanel.column_cells(rows["column"]), []):
        v = sim.get(g.lower())
        if v and v["show"]:
            picture = sim[g.lower() + "icon"]["background"]
            out.update(cell(g, MOCKUP.get(picture, picture), v["text"]))
    return out, u


def square_costs(game, folder):
    """The cost pictures (32 x 16, two times wider than tall) fitted in a square, so that the square cells keep their shape."""
    import numpy as np
    from core.airepaint import resize
    from core.pngio import encode_png
    os.makedirs(folder, exist_ok=True)
    for name in COSTS + ("skill",):
        source = {"ships": "shipment", "skill": "resource_skill_64"}.get(name, "resource_" + name)
        a = game.texture("ui\\ingame\\" + source)[0].astype(np.float32)
        if name == "skill":        # the medal, on black: a building that gives experience shows its rate (a Church)
            a[:, :, 3] = np.clip((a[:, :, :3].max(2) - 24) * 4, 0, 255)
        ys, xs = np.nonzero(a[:, :, 3] > 24)
        a = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        k = 30 / max(a.shape[:2])
        h, w = max(1, round(a.shape[0] * k)), max(1, round(a.shape[1] * k))
        a[:, :, :3] *= a[:, :, 3:] / 255
        a = np.dstack([resize(a[:, :, :3], h, w), resize(np.repeat(a[:, :, 3:], 3, 2), h, w)[:, :, :1]])
        a[:, :, :3] *= 255 / np.maximum(a[:, :, 3:], 1)
        out = np.zeros((32, 32, 4), np.float32)
        y, x = (32 - h) // 2, (32 - w) // 2
        out[y:y + h, x:x + w] = a
        with open(os.path.join(folder, f"cost_{name}.png"), "wb") as fh:
            fh.write(encode_png(np.clip(out + 0.5, 0, 255).astype(np.uint8)))
    # the dancers' fire, cut from today's row of the resource panel: what is brighter than its board
    a = game.texture(SMALL)[0][535:566, 515:556, :3].astype(np.float32)
    light = np.clip((a.max(2) - 70) / 60, 0, 1)[..., None]
    k = 32 / 41
    alpha = np.clip(resize(np.repeat(light, 3, 2), round(31 * k), 32)[..., :1], 0, 1)
    rgb = resize(a * light, round(31 * k), 32) / np.maximum(alpha, 1e-3)
    out = np.zeros((32, 32, 4), np.float32)
    y = (32 - alpha.shape[0]) // 2
    out[y:y + alpha.shape[0]] = np.dstack([rgb, alpha * 255])
    with open(os.path.join(folder, "dance.png"), "wb") as fh:
        fh.write(encode_png(np.clip(out + 0.5, 0, 255).astype(np.uint8)))


# the age bar's colour in each age, JTMaston's: green, gold, coppery orange, red, metallic gray
AGES = [("Enlightenment Age", (70, 150, 60)), ("National Age", (205, 160, 35)), ("Capital Age", (200, 105, 50)),
        ("Industrial Age", (185, 45, 40)), ("Imperial Age", (150, 156, 166))]


def age_bars(game, folder, share=1.0):
    """The filling of the age bar, WoL's own with its shading, in the colour of each age."""
    import numpy as np
    from core.pngio import encode_png
    a = game.texture("ui\\ingame\\ingame_ui_02x_ypack")[0][311:347, 625:961]
    light = a[:, :, :3].max(2, keepdims=True).astype(np.float32) / a[:, :, :3].max()
    for k, (_age, colour) in enumerate(AGES):
        b = np.dstack([np.clip(light * colour, 0, 255), a[:, :, 3:]]).astype(np.uint8)
        b[:, round(b.shape[1] * share):] = 0        # the game cuts the bar itself; a picture has to come cut
        with open(os.path.join(folder, f"age_{k + 1}.png"), "wb") as fh:
            fh.write(encode_png(b))


# the shipments' bar, WoL's own bar (ui\\ingame\\ingame_ui_01) bent round the flag: from outside in, a light brass line, the dark groove
# with the green in it, and a dark line on the flag. In pixels of a 1920 x 1080 screen, where the flag's button is 64 x 42
RING = ((206, 192, 160), (120, 106, 78), (30, 22, 14))            # the lit brass, the brass in the shade, the groove
GREEN = ((176, 244, 140), (92, 222, 58), (38, 190, 16), (18, 150, 4), (8, 96, 0))      # across the bar: its sheen, the greens, its shadow
EDGE, RIM = 8, 2                                                   # how thick the whole bar is, and its brass line


def groove(w, h):
    """The empty bar, w x h pixels: brass outside, lighter above and at the left, a dark line inside and nothing over the flag."""
    import numpy as np
    y, x = np.mgrid[0:h, 0:w]
    depth = np.minimum(np.minimum(x, w - 1 - x), np.minimum(y, h - 1 - y))
    lit = np.minimum(x, y) <= np.minimum(w - 1 - x, h - 1 - y)
    out = np.zeros((h, w, 4), np.uint8)
    out[depth < EDGE] = (*RING[2], 255)
    for k, shade in ((0, 1), (1, .62)):                         # the brass line is round: its inner half darker
        for side, colour in ((lit, RING[0]), (~lit, RING[1])):
            out[(depth == k) & side] = (*(round(c * shade) for c in colour), 255)
    out[depth == EDGE - 1] = (8, 5, 3, 255)
    return out


def green(length, across):
    """A piece of the green, lying: its sheen above, brighter towards its end as in WoL's bar."""
    import numpy as np
    k = np.linspace(0, len(GREEN) - 1, across)
    c = np.stack([np.interp(k, range(len(GREEN)), [g[i] for g in GREEN]) for i in range(3)], 1)
    return np.repeat(np.dstack([c[:, None], np.full((across, 1), 255.)]), length, 1).round().astype(np.uint8)


def ring(file, share, size=(64, 42)):
    """The bar as the game will show it, filled clockwise from the top as far as the next shipment has come."""
    import numpy as np
    from core.pngio import encode_png
    w, h = size
    out, n, a = groove(w, h), EDGE - RIM - 1, RIM
    x1, y1, x2, y2 = a, a, w - a, h - a
    lie, stand = green(w, n), green(h, n).transpose(1, 0, 2)
    lengths = (x2 - w // 2, y2 - y1 - n, x2 - x1 - n, y2 - y1 - n, w // 2 - x1 - n)
    rest = round(share * sum(lengths))
    for i, whole in enumerate(lengths):
        k = min(rest, whole)
        rest -= k
        if k and i == 0:
            out[y1:y1 + n, w // 2:w // 2 + k] = lie[:, :k]
        elif k and i == 1:
            out[y1 + n:y1 + n + k, x2 - n:x2] = stand[:k]
        elif k and i == 2:
            out[y2 - n:y2, x2 - n - k:x2 - n] = lie[:, :k]
        elif k and i == 3:
            out[y2 - n - k:y2 - n, x1:x1 + n] = stand[:k]
        elif k:
            out[y1:y1 + n, x1 + n:x1 + n + k] = lie[:, :k]
    with open(file, "wb") as fh:
        fh.write(encode_png(out))


def ring_parts(folder):
    """For the game: the pieces' green, lying and standing. Here they stay outside the screen."""
    from core.pngio import encode_png
    for name, a in (("ring_bar", green(16, 16)), ("ring_bar_side", green(16, 16).transpose(1, 0, 2))):
        with open(os.path.join(folder, name + ".png"), "wb") as fh:
            fh.write(encode_png(a.copy()))


# every picture beside a number, as it is seen: 28 pixels on a 1920 x 1080 screen (JTMaston, 2026-12-27: one sharpness and one size,
# the colours as they are)
SEEN = 28


def looks(a):
    """(size, sharpness) of a 64 x 64 picture over the panel's wood, at the size it is seen."""
    import numpy as np
    from core.airepaint import resize
    b = np.dstack([resize(a[:, :, :3] * a[:, :, 3:] / 255, SEEN, SEEN), resize(np.repeat(a[:, :, 3:], 3, 2), SEEN, SEEN)[:, :, :1]])
    k = b[:, :, 3:] / 255
    light = (b[:, :, :3] + np.array([38, 14, 10]) * (1 - k)) @ np.array([.299, .587, .114])
    m = k[:, :, 0] > .35
    ys, xs = np.nonzero(m)
    box = ((ys.max() - ys.min() + 1) * (xs.max() - xs.min() + 1)) ** .5
    soft = np.pad(light, 1, "edge")
    soft = sum(soft[1 + dy:SEEN + 1 + dy, 1 + dx:SEEN + 1 + dx] * w for dy, v in ((-1, 1), (0, 2), (1, 1)) for dx, w in ((-1, v / 16), (0, v / 8), (1, v / 16)))
    return (box * m.sum() ** .5) ** .5, np.abs(light - soft)[m].mean() / (light[m].std() + 12)


def level_icons(folder):
    """One sharpness for all of them, the average: a soft one gets its light's edges back, a hard one loses some. Only the light changes,
    by the same amount in the three colours, so no palette does."""
    import glob
    import numpy as np
    from core.airepaint import resize
    from core.pngio import encode_png, read_png
    files = [f for p in ("ui/uhc/cost_*.png", "ui/uhc/dance.png", "ui/ingame/stat_icon_*.png", "WoL/ui/ingame/staticons/*.png", "ui/cursors/*.png",
                         "ui/minimap/*.png") for f in glob.glob(os.path.join(folder, p)) if "skill" not in f]
    pictures = {}
    for f in files:
        with open(f, "rb") as fh:
            a = np.asarray(read_png(fh.read())).astype(np.float32)
        if a.shape[0] != 64:
            b = a.copy()
            b[:, :, :3] *= b[:, :, 3:] / 255
            a = np.dstack([resize(b[:, :, :3], 64, 64), resize(np.repeat(b[:, :, 3:], 3, 2), 64, 64)[:, :, :1]])
            a[:, :, :3] *= 255 / np.maximum(a[:, :, 3:], 1)
        pictures[f] = a
    goal = float(np.mean([looks(a)[1] for a in pictures.values()]))
    t = np.arange(-8, 9)
    kernel = np.exp(-t ** 2 / (2 * 2.2 ** 2))
    kernel /= kernel.sum()

    def blur(q):
        for axis in (0, 1):
            q = np.apply_along_axis(lambda v: np.convolve(np.pad(v, 8, "edge"), kernel, "valid"), axis, q)
        return q
    for f, a in pictures.items():
        k = a[:, :, 3] / 255
        light = a[:, :, :3] @ np.array([.299, .587, .114])
        soft = blur(light * k) / np.maximum(blur(k), .05)
        detail = (light - soft) * (k > .05)

        def at(s):
            b = a.copy()
            b[:, :, :3] = np.clip(a[:, :, :3] + np.clip(s * detail, -70, 70)[..., None], 0, 255)
            return b
        lo, hi = -.35, 1.0
        for _ in range(14):
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if looks(at(mid))[1] < goal else (lo, mid)
        with open(f, "wb") as fh:
            fh.write(encode_png(np.clip(at((lo + hi) / 2) + .5, 0, 255).astype(np.uint8)))


def xp_letters(file, face="framd.ttf", tall=20):
    """Experience has no picture of its own: the letters XP in the values' typeface (StatText, Franklin Gothic Medium), as tall as the values
    beside them (JTMaston, 2026-12-27; it was the medal of the home city's points)."""
    from PIL import Image, ImageDraw, ImageFont
    k = 8
    whole = Image.new("RGBA", (SEEN * k, SEEN * k))
    d = ImageDraw.Draw(whole)
    font = ImageFont.truetype(os.path.join(os.environ.get("WINDIR", "C:\\Windows"), "Fonts", face), tall * k)
    at = SEEN * k // 2
    d.text((at + k, at + k), "XP", font=font, fill=(0, 0, 0, 160), anchor="mm")
    d.text((at, at), "XP", font=font, fill=(255, 255, 255, 255), anchor="mm", stroke_width=2, stroke_fill=(255, 255, 255, 255))
    whole.resize((64, 64), Image.LANCZOS).save(file)


# the pictures that stand together: their visible parts get the group's average size
GROUPS = [["ui\\ingame\\stat_icon_" + k for k in ("los", "speed", "traintime", "building")] + ["ui\\cursors\\cursor_garrison"]
          + ["ui\\uhc\\cost_" + k for k in COSTS],
          ["ui\\ingame\\stat_icon_" + k for k in ("siege", "ranged", "attack", "range", "rof", "area", "projectiles")],
          ["ui\\ingame\\stat_icon_" + k for k in ("villager", "heavy_infantry", "cavalry", "infantry", "artillery", "ship", "guardian", "huntable",
                                                "pet", "wagon", "skirmisher", "informers", "inspiration")]
          + ["WoL\\ui\\ingame\\staticons\\stat_icon_" + k for k in ("heavy_cavalry", "ranged", "standing_unit")] + ["ui\\minimap\\native_settlement_16x16"]]


def even_icons(game, folder):
    """The same pictures, not redrawn: each group's visible parts scaled to one size, in the middle of a square."""
    import numpy as np
    from core.airepaint import resize
    from core.pngio import encode_png
    from aoe3game import ddt
    here = os.path.dirname(HERE)

    def read(path):
        rel = path.replace("\\", "/")
        made = os.path.join(folder, rel + ".png")
        if "cost_" in rel and os.path.exists(made):
            from core.pngio import read_png
            with open(made, "rb") as fh:
                return read_png(fh.read())
        # the new icons as drawn, never the pack's own art: make_pack.py writes there what this function makes
        for source in (os.path.join(HERE, "samples", "icons"), os.path.join(os.path.dirname(here), "min-ui", "art")):
            file = os.path.join(source, rel + ".ddt")
            if os.path.exists(file):
                with open(file, "rb") as fh:
                    return ddt.decode(fh.read(), 0)
        return game.texture(path)[0]
    for group in [sum(GROUPS, [])]:           # one size for all of them (JTMaston, 2026-12-27)
        parts = {}
        for path in group:
            a = np.asarray(read(path)).astype(np.float32)
            whole = a.shape
            ys, xs = np.nonzero(a[:, :, 3] > 40)
            a = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
            parts[path] = (a, a.shape[1] / whole[1], a.shape[0] / whole[0])     # in cells: one of 24 x 16 fills a square too
        # how large a picture looks: between its box and what it fills of it
        seen = {path: ((w * h) ** .5 * (w * h * float((a[:, :, 3] > 90).mean())) ** .5) ** .5 for path, (a, w, h) in parts.items()}
        size = .80
        for path, (a, w, h) in parts.items():
            k = min(size / seen[path], 1 / max(w, h))
            tw, th = max(1, round(w * k * 64)), max(1, round(h * k * 64))
            a = a.copy()
            a[:, :, :3] *= a[:, :, 3:] / 255
            a = np.dstack([resize(a[:, :, :3], th, tw), resize(np.repeat(a[:, :, 3:], 3, 2), th, tw)[:, :, :1]])
            a[:, :, :3] *= 255 / np.maximum(a[:, :, 3:], 1)
            out = np.zeros((64, 64, 4), np.float32)
            y, x = (64 - th) // 2, (64 - tw) // 2
            out[y:y + th, x:x + tw] = a
            file = os.path.join(folder, path.replace("\\", "/") + ".png")
            os.makedirs(os.path.dirname(file), exist_ok=True)
            with open(file, "wb") as fh:
                fh.write(encode_png(np.clip(out + .5, 0, 255).astype(np.uint8)))


def dial_icons(folder):
    """The range's cross, the number of projectiles and the area's target as big as the dial of the rate of fire's clock, and in
    the same place (JTMaston): the dial is 48 of the picture's 64 pixels wide, its middle at 40. The first two have a black edge
    3 pixels wide in it; the target gets the same one, so the three colours are as wide too."""
    import numpy as np
    from core.airepaint import resize
    from core.pngio import encode_png, read_png
    for name in ("range", "projectiles", "area"):
        file = os.path.join(folder, "ui", "ingame", f"stat_icon_{name}.png")
        with open(file, "rb") as fh:
            a = np.asarray(read_png(fh.read())).astype(np.float32)
        ys, xs = np.nonzero(a[:, :, 3] > 40)
        a = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        a[:, :, :3] *= a[:, :, 3:] / 255
        edge = 3 if name == "area" else 0
        n = 48 - 2 * edge
        a = np.dstack([resize(a[:, :, :3], n, n), resize(np.repeat(a[:, :, 3:], 3, 2), n, n)[:, :, :1]])
        out = np.zeros((64, 64, 4), np.float32)
        out[16 + edge:64 - edge, 8 + edge:56 - edge] = a
        if edge:
            y, x = np.mgrid[0:64, 0:64] + .5
            far = np.hypot(x - 32, y - 40)
            ring = np.clip(np.minimum(24.5 - far, far - 19.5), 0, 1) * 255
            out[:, :, 3] = np.maximum(out[:, :, 3], ring)
        out[:, :, :3] *= 255 / np.maximum(out[:, :, 3:], 1)
        with open(file, "wb") as fh:
            fh.write(encode_png(np.clip(out + .5, 0, 255).astype(np.uint8)))


def menu_buttons(game, corners, folder):
    """The menu's buttons in the panels' dark wood with their rope and round corners: normal, under the mouse, pressed, disabled."""
    import numpy as np
    from core.airepaint import resize
    from core.pngio import encode_png
    a = corners.pixels(SMALL)[:, :, :3]
    w, h = 424, 88              # the part of a 512 x 128 picture that the layout shows (0.83 x 0.69); a button is 144 x 26 units
    out = np.zeros((128, 512, 4), np.float32)

    def put(crop, r):
        x1, y1, x2, y2 = (round(v * k) for v, k in zip(r, (w / 144, h / 26) * 2))
        out[y1:y2, x1:x2, :3] = resize(a[crop[1]:crop[3], crop[0]:crop[2]], y2 - y1, x2 - x1)
    out[:, :, 3] = 255
    put((565, 613, 670, 643), (0, 0, 144, 26))
    for y, crop in ((0, (236, 245)), (22, (308, 318))):
        put((16, crop[0], 316, crop[1]), (7, y, 137, y + 4))
    put((0, 247, 10, 284), (0, 4, 4, 22))
    put((650, 247, 658, 284), (140, 4, 144, 22))
    board, (cx, cy) = [((0, 0, 144, 26), SMALL, (565, 613, 670, 643), 1024)], LITTLE
    for end in ("TopLeft", "TopRight", "BottomLeft", "BottomRight"):
        x, y = (0 if "Left" in end else 144 - cx), (0 if "Top" in end else 26 - cy)
        x1, y1, x2, y2 = (round(v * k) for v, k in zip((x, y, x + cx, y + cy), (w / 144, h / 26) * 2))
        out[y1:y2, x1:x2] = corners.draw(board, (x, y, x + cx, y + cy), end, LITTLE, (x2 - x1, y2 - y1), jute="plain", thick=(4, 4))
    out[h:], out[:, w:] = out[h - 1:h], out[:, w - 1:w]        # what the game blends in at the shown part's edge
    os.makedirs(folder, exist_ok=True)
    for state, k in (("normal", 1.0), ("rollover", 1.6), ("clicked", 0.6), ("disabled", 0.8)):
        b = out.copy()
        b[:, :, :3] *= k
        if state == "disabled":
            b[:, :, :3] = b[:, :, :3].mean(2, keepdims=True)
        with open(os.path.join(folder, f"menu_{state}.png"), "wb") as fh:
            fh.write(encode_png(np.clip(b + 0.5, 0, 255).astype(np.uint8)))


# the pictures of the minimap's buttons in WoL's big minimap: file, x and y in it, the picture's outline, its size and its middle
# in pixels of a 1920 x 1080 screen (the outer corner of the left side is 0, 84)
MAP_ART = {
    "chat": ("buttons", 0, 0, (*((15.2 + 13.6 * math.cos(math.radians(t)), 15.2 + 9.3 * math.sin(math.radians(t))) for t in range(53, 381, 8)), (33.4, 26.6)), 1.0, (25, 39)),
    "flare": ("buttons", 128, 28, ((3, 1), (18, 1), (36, 26), (36, 32), (30, 32), (3, 16)), 1.05, (60, 66)),
    "tribute": ("buttons", 218, 30, ((3, 3), (28, 2), (27, 28), (0, 29), (0, 20), (6, 16)), 1.06, (59, 65.5)),
    "all": ("all", 24, 0, ((3, 9), (10, 2), (32, 2), (34, 13), (28, 14), (33, 28), (35, 42), (18, 42), (12, 37), (12, 32), (15, 30), (10, 21), (3, 19)), .88, (26, 40)),
    "military": ("military", 24, 0, ((3, 13), (10, 5), (30, 5), (32, 14), (28, 20), (33, 32), (14, 33), (10, 23), (3, 23)), 1.0, (26, 39)),
    "econ": ("econ", 18, 2, ((3, 6), (14, 6), (16, 3), (24, 3), (25, 8), (40, 17), (40, 28), (28, 32), (13, 25), (4, 17)), .88, (25.5, 39)),
}
LEFT_MAP, UPPER_MAP = ("chat", "flare"), ("chat", "all", "military", "econ")       # the others are at the right, and below
MAP_ROPE = 6.5           # how thick the rope is, in the same pixels: the 5 units of the other panels
MAP_JUTE = (20, 11, 9, 8, 9)      # how far from each corner it is jute, from the outer lower one clockwise


def map_buttons(game, corners, folder):
    """The buttons at the minimap's lower corners (chat and flare, filter and explorer) as the other panels: their red wood, WoL's
    rope around each pair and between its two buttons. The shape is WoL's own, and so are the pictures, from its big minimap,
    where they are sharper; on a 16:9 screen none is stretched. They keep WoL's own colours. The right pair mirrors the left one."""
    import numpy as np
    from core.pngio import encode_png
    n, s, (kx, ky) = 128, 4, (1.875, 1.40625)
    gx, gy = np.meshgrid((np.arange(n * s) + .5) / (n * s) * 64 * kx, (np.arange(n * s) + .5) / (n * s) * 64 * ky)
    # the pair's outline, clockwise from the outer lower corner: the map's circle is one in layout units
    curve = [((106 - 107 * np.cos(t)) * kx, (-46 + 107 * np.sin(t)) * ky) for t in np.linspace(np.arcsin(46 / 107), np.arccos(42.4 / 107), 60)]
    low, right = 60 * ky, 63.6 * kx
    corner = [((0, low), 13), ((0, 0), 8), (curve[0], 7), (curve[-1], 4), ((right, low), 5)]     # and how round each one is
    path = []

    def cut(a, b, far):
        d = np.hypot(b[0] - a[0], b[1] - a[1])
        return a[0] + (b[0] - a[0]) * far / d, a[1] + (b[1] - a[1]) * far / d
    ends = [((right, low), (0, 0)), ((0, low), curve[0]), ((0, 0), curve[6]), (curve[-7], (right, low)), (curve[-1], (0, low))]
    for (at, r), (before, after) in zip(corner, ends):
        a, b = cut(at, before, r), cut(at, after, r)
        t = np.linspace(0, 1, 24)[:, None]
        path.append((1 - t) ** 2 * np.array(a) + 2 * t * (1 - t) * np.array(at) + t ** 2 * np.array(b))
        if at is curve[0]:
            path.append(np.array([p for p in curve if np.hypot(p[0] - at[0], p[1] - at[1]) > r and np.hypot(p[0] - curve[-1][0], p[1] - curve[-1][1]) > 4]))
    path = np.vstack(path + [path[0][:1]])
    far = np.r_[0, np.cumsum(np.hypot(*np.diff(path, axis=0).T))]                  # the outline, a point each quarter of a pixel
    along = np.arange(0, far[-1], .25)
    line = np.c_[np.interp(along, far, path[:, 0]), np.interp(along, far, path[:, 1])]
    inside, near, where = np.zeros(gx.shape, bool), np.full(gx.shape, 1e9), np.zeros(gx.shape)
    for (x1, y1), (x2, y2) in zip(path, path[1:]):                                 # even and odd crossings
        if y1 != y2:
            inside ^= ((y1 > gy) != (y2 > gy)) & (gx < (x2 - x1) * (gy - y1) / (y2 - y1) + x1)
    for k in range(0, len(line), 2):
        d = np.hypot(gx - line[k, 0], gy - line[k, 1])
        closer = d < near
        near, where = np.where(closer, d, near), np.where(closer, along[k], where)
    # the rope between the two buttons, from the middle of the curve to the corner
    top = min(curve, key=lambda p: abs(p[0] / kx + p[1] / ky - 60))
    size = np.hypot(top[0], low - top[1])
    ux, uy = -top[0] / size, (low - top[1]) / size
    run, side = (gx - top[0]) * ux + (gy - top[1]) * uy, (gx - top[0]) * uy - (gy - top[1]) * ux       # side < 0: towards the chat

    def rope(u, v, jute=None):
        """WoL's black rope, and its jute one where `jute` is 1, as at the corners of the other panels."""
        v = 1 + np.clip(v, 0, 1) * 9
        black = corners.look(SMALL, 130 + np.abs((u % 800) - 400), v)
        return black if jute is None else black * (1 - jute[..., None]) + corners.look(SMALL, 14 + np.abs((u % 170) - 85), v) * jute[..., None]
    wood = corners.look(SMALL, 150 + gx, 560 + gy)
    shade = np.clip((near - MAP_ROPE) / 5, 0, 1) * np.clip((np.abs(side) - MAP_ROPE / 2) / 5, 0, 1)
    wood = wood * (.55 + .45 * shade)[..., None]                                    # the rope's shadow on the wood
    turns = [along[np.argmin(np.hypot(line[:, 0] - x, line[:, 1] - y))] for (x, y), _r in corner]
    from_turn = [np.abs((where - t + far[-1] / 2) % far[-1] - far[-1] / 2) - reach for t, reach in zip(turns, MAP_JUTE)]
    jute = np.clip(.5 - np.min(from_turn, axis=0) / 2, 0, 1)
    ropes = np.where((near < MAP_ROPE)[..., None], rope(where, near / MAP_ROPE, jute), rope(run, side / MAP_ROPE + .5))
    is_rope = (near < MAP_ROPE) | (np.abs(side) < MAP_ROPE / 2)
    # and the knot where they meet
    kx1, ky1 = gx - top[0] - 2.2 * ux, gy - top[1] - 2.2 * uy
    knotted = np.hypot(kx1, ky1) < 6.5
    ropes = np.where(knotted[..., None], corners.look(SMALL, 677.5 + kx1, 491.5 + ky1), ropes)
    is_rope |= knotted
    small = lambda a: a.reshape(n, s, n, s, -1).mean((1, 3))
    lit = {"normal": 1.15, "active": 2.3, "depressed": .6}
    os.makedirs(folder, exist_ok=True)
    for name, (source, px, py, outline, scale, at) in MAP_ART.items():
        whole = [np.asarray(game.texture(f"ui\\ingame\\ingame_minimap_{source}_{k}_ypack")[0]).astype(np.float32) for k in ("normal", "active")]
        a, b = (q[py:py + 46, px:px + 43] for q in whole)
        h, w = a.shape[:2]
        yy, xx = (np.mgrid[0:h * 4, 0:w * 4] + .5) / 4
        held = np.zeros(yy.shape, bool)
        for (x1, y1), (x2, y2) in zip(outline, outline[1:] + outline[:1]):
            if y1 != y2:
                held ^= ((y1 > yy) != (y2 > yy)) & (xx < (x2 - x1) * (yy - y1) / (y2 - y1) + x1)
        cover = held.reshape(h, 4, w, 4).mean((1, 3))
        held = cover > .02
        gain = (b - a)[:, :, :3].mean(2)                                            # the steel is lighter under the mouse, its picture is not
        solid = np.clip(((1 - gain / np.percentile(gain[held | (a[:, :, 3] > 250)], 80)) - .35) / .45, 0, 1) * held
        if name == "chat":          # white on white: its outline says more than the steel around it
            solid = cover
        steel = np.median(a[(a[:, :, 3] > 250) & (gain > np.percentile(gain, 60))][:, :3], 0)
        light = np.clip((a[:, :, :3] - steel * 1.05) / (255 - steel * 1.05), 0, 1) * 255 * held[..., None]
        flat = np.clip(a[:, :, :3] - (1 - solid[..., None]) * steel, 0, 255) * (solid > 0)[..., None]        # by its opacity
        ys, xs = np.nonzero(held)
        mx, my = (xs.min() + xs.max() + 1) / 2, (ys.min() + ys.max() + 1) / 2
        left, upper = name in LEFT_MAP, name in UPPER_MAP
        pad = lambda q: np.pad(q, ((8, 8), (8, 8), (0, 0)))
        flat, solid, light = pad(flat), pad(solid[..., None]), pad(light)

        def seen(q, x, y):
            q = np.concatenate([q] * (3 // q.shape[2]), 2)
            u, v = np.clip(x + 8 - .5, 0, q.shape[1] - 1.001), np.clip(y + 8 - .5, 0, q.shape[0] - 1.001)
            i, j = u.astype(int), v.astype(int)
            fx, fy = (u - i)[..., None], (v - j)[..., None]
            return (q[j, i] * (1 - fx) + q[j, i + 1] * fx) * (1 - fy) + (q[j + 1, i] * (1 - fx) + q[j + 1, i + 1] * fx) * fy
        mine = side < MAP_ROPE / 2 if upper else side > -MAP_ROPE / 2
        middle, sx = (at[0], gx[0]) if left else (64 * kx - at[0], 64 * kx - gx[0])
        cols, rows = np.abs(sx - middle) < 34, np.abs(gy[:, 0] - at[1]) < 34           # nothing of the picture is further away
        u, v = np.meshgrid((sx[cols] - middle) / scale + mx, (gy[rows, 0] - at[1]) / scale + my)
        put = lambda q, dx=0., dy=0.: seen(q, u - dx / scale, v - dy / scale)
        turns = [(math.cos(math.pi * k / 4), math.sin(math.pi * k / 4)) for k in range(8)]
        blur = lambda q, far, more: np.clip(np.mean([put(q, far * r * x, far * r * y) for x, y in turns for r in (.45, 1)], axis=0) * more, 0, 1)
        # so that it stands out from the wood: a thin black edge, and the wood darker behind it
        if name == "flare":                 # it is light: WoL's red glow with its white heart
            glow = np.clip(put(light), 0, 255) / 255
            behind = blur(light.max(2, keepdims=True) / 255, 4, 2.2)
        else:
            body = put(solid)
            colour = np.clip(put(flat) / np.maximum(body, .02) / 255, 0, 1)
            behind = blur(solid, 7, 1.6)
            edge = np.max([put(solid, 1.4 * x, 1.4 * y) for x, y in turns] + [body], axis=0)
        window = np.ix_(rows, cols)
        for state, k in lit.items():
            low = lambda q: np.roll(q, round(n * s / 64 / ky), 0) if state == "depressed" else q       # a pixel lower
            out = wood * k
            part = out[window] * (1 - .8 * low(behind))
            if name == "flare":
                part = 255 - (255 - np.clip(part, 0, 255)) * (1 - low(glow))
            else:
                part = part * (1 - .9 * low(edge))
                part = part * (1 - low(body)) + low(colour) * 255 * low(body)
            out[window] = part
            out = np.where(is_rope[..., None], ropes, out)
            shown = inside & mine
            alpha = small(shown.astype(np.float32))
            rgb = np.where(alpha > .02, small(out * shown[..., None]) / np.maximum(alpha, .02), 12.)
            picture = np.clip(np.dstack([rgb, alpha * 255]) + .5, 0, 255).astype(np.uint8)
            with open(os.path.join(folder, f"uhc_map_{name}_{state}.png"), "wb") as fh:
                fh.write(encode_png(picture if left else picture[:, ::-1]))


def targets_of(game):
    """{unit type: icon} of the multipliers: the pack's, then those of WoL's own cfg."""
    targets = {k: STAT + v for k, v in TARGETS.items()}
    args = game.keys()[0].get("attacktypeicons", [])
    targets.update({args[k].lower(): args[k + 2] for k in range(0, len(args) - 2, 3)})
    return targets


def fill(game, unit, civ, rects, orders):
    """What the DLL will write for a unit chosen by hand in aoe3-blender-tools' studio (a review's "fill"):
    {"gadgets", "over"}. `rects`: {gadget, lower case: its rectangle}; `orders`: the small row's entries."""
    from aoe3game import unitpanel
    n = "unitselectionpanel-"
    gadgets, u = unit_values(game, unitpanel, unit, targets_of(game), rects)
    if not any("uhcAttack" in k for k in gadgets):
        gadgets.update({f"uhcFrame-column{k}": {"show": False} for k in range(3)})
    gadgets[n + "unitPlayerName"] = {"text": f"Player 1 ({civ})" if civ else "Player 1", "colour": [255, 255, 255]}
    gadgets[n + "unitStackButtonBigBackground"] = {"show": False}
    samples = os.path.join(HERE, "samples").replace("\\", "/") + "/"
    over = [{"file": samples + "owner.png", "gadget": n + "uhcOwnerColour"}]
    big, band = rects.get((n + "unitStackButtonBig0").lower()), rects.get((n + "buttonArea").lower())
    portrait = u["portrait"] or u["icon"]
    if big and band and portrait:
        x = (band[0] + band[2] - big[2] + big[0]) / 2
        over.append({"texture": portrait, "rect": [x, big[1], x + big[2] - big[0], big[3]]})
    for i, e in enumerate(orders):
        wide = os.path.join(HERE, "samples", "orderwide_" + e["icon"].split("\\")[-1].lower() + ".png")
        if os.path.exists(wide):
            over.append({"file": wide.replace("\\", "/"), "gadget": f"commandpanel2commands-Button{i}"})
        elif e["icon"]:
            over.append({"texture": e["icon"], "gadget": f"commandpanel2commands-Button{i}"})
    return {"gadgets": gadgets, "over": over}


# the situations' names in the studio's review; the first ones have a button of their own
TITLES = {"01-nothing-selected": ("Nothing selected", "Nada seleccionado"), "02-soldier": ("One soldier", "Un soldado"),
          "04-villager": ("Villager", "Aldeano"), "07-nine-types": ("Group (9 types)", "Grupo (9 tipos)"),
          "05-building": ("Building", "Edificio"), "14-town-center-queue": ("Queue and contents", "Cola y contenido"),
          "03-hero-many-attacks": ("Hero, 4 attacks", "Héroe, 4 ataques"), "06-ship": ("Ship", "Barco"),
          "30-age": ("Age bar: age 1", "Barra de edad: edad 1"), "19-menu-open": ("Menu open", "Menú abierto"),
          "08-asian-wonder-powers": ("Asian, wonder powers", "Asiática, poderes de maravillas"), "09-native-resources": ("Native", "Nativa"),
          "15-gatherer": ("Gatherer's rate", "Ritmo de un recolector"), "16-three-costs": ("Three costs", "Tres costes"),
          "17-six-multipliers": ("Six multipliers", "Seis multiplicadores"), "18-two-armors": ("Two armors", "Dos armaduras"),
          "21-two-armors-ship": ("Ship with two armors", "Barco con dos armaduras"), "25-shipment-cost": ("A unit that costs a shipment", "Unidad que cuesta un envío"), "22-inventory": ("Building with an inventory", "Edificio con inventario"),
          "23-trickle": ("One trickle", "Un goteo"), "24-trickles": ("Three trickles", "Tres goteos"),
          "28-experience": ("Experience", "Experiencia"), "26-herdable": ("Herd animal", "Animal de rebaño"), "27-nursery": ("Nursery", "Criadero"),
          "31-age": ("Age bar: age 2", "Barra de edad: edad 2"), "32-age": ("Age bar: age 3", "Barra de edad: edad 3"),
          "33-age": ("Age bar: age 4", "Barra de edad: edad 4"), "34-age": ("Age bar: age 5", "Barra de edad: edad 5"),
          "20-long-name": ("Long name", "Nombre largo"), "13-nine-types-long-name": ("Group with a long name", "Grupo con nombre largo"),
          "10-before-great-war": ("Before the Great War", "Antes de la Gran Guerra"), "11-1024x768": ("1024 x 768 screen", "Pantalla de 1024 x 768"),
          "12-1366x768": ("1366 x 768 screen", "Pantalla de 1366 x 768")}
MAIN = 12


def scenes(version, sizes, build, game, unitpanel, base):
    samples = os.path.join(HERE, "samples").replace("\\", "/") + "/"
    targets = targets_of(game)
    names = {(e.get("name") or "").lower() for e in build.docs["uiunitselectionmin"].gadgets()}
    m = sizes["map"]
    cx = (m[0] + m[2]) / 2
    disc = {"file": samples + "minimap.png", "rect": [cx - 79.5, 556, cx + 79.5, 766.6], "round": True}
    hidden = {f"armyBanner-unfurled{k}": {"show": k in (0, 1)} for k in range(9)}
    none = {"unitselectionpanel": {"show": False}, "commandpanel2": {"show": False}}
    # the map's filter: the game gives this button its picture, one per filter
    base_g = {"minimapPanel-FilterToggle": {"background": "ui\\ingame\\uhc_map_all_normal"}, "idleVillagerBanner": {"show": True}, "titleBarPanel-text2": {"text": "1: Enlightenment Age"},
              "uimain-Score": {"background": EMPTY}, "uhcShipsRing": {"background": EMPTY}, "uhcShipsIcon": {"background": "ui\\uhc\\cost_ships"}, **hidden}
    for c in ("Eur", "Asi", "Nat"):
        base_g[f"SettlerCountDialog-defaultPanel{c}Min-preGW"] = {"show": False}
    texts = {"resource(food)": "1250", "resource(wood)": "840", "resource(gold)": "12500", "resource(fame)": "300", "resource(trade)": "620",
             "resource(ships)": "2", "numgatherers(food)": "18", "numgatherers(wood)": "12", "numgatherers(gold)": "10", "numgatherers(fame)": "4",
             "numgatherers(trade)": "0", "numdancers": "8", "dancequickvalue": "+15%", "totalpop": "87", "popcap": "110",
             "uhcvillagerpop": "45", "numidle(abstractvillager)": "6", "uhcmilitarypop": "42"}
    defaults = {"extra": ["uiarmybanners", "uiwonderpowerpanelmin"], "texts": texts, "gadgets": base_g, "moments": {"training": False},
                "under": [{"file": samples + "ground.jpg", "rect": [0, 0, 1024, 768]}]}
    banner = [{"file": f"icons/banner_{b}.png", "gadget": f"armyBanner-unfurled{k}", "crop": [0, 0, 32, 80]} for k, b in enumerate(("explorer", "infantry"))]
    f = sizes["flag"]
    small = banner + [disc, {"file": "icons/flag.png", "rect": list(f)}, {"file": "icons/ring.png", "rect": list(f)}]

    def orders(*names):
        return [{"file": f"{samples}orderwide_{w}.png", "gadget": f"commandpanel2commands-Button{i}"} for i, w in enumerate(names)]
    cmds = orders("garrison_out", "command_stop", "kill_unit", "command_patrol", "command_guard")
    n = "unitselectionpanel-"

    def portraits(names):
        """The portraits centred as the game does (0x4C8F49): two pixels between them, the first one big."""
        big = build.u.rect(build.get("uiunitselectionmin", n + "unitStackButtonBig0"))
        little = build.u.rect(build.get("uiunitselectionmin", n + "unitStackButton0"))
        band = build.u.rect(build.get("uiunitselectionmin", n + "buttonArea"))
        bw, lw = big[2] - big[0], little[2] - little[0]
        total = bw + (len(names) - 1) * (lw + 1)
        x, over, g = (band[0] + band[2] - total) / 2, [], {}
        for i, (name, count) in enumerate(names):
            r = [x, big[1], x + bw, big[3]] if i == 0 else [x, little[1], x + lw, little[3]]
            over.append((name, r, count))
            x = r[2] + 1
        return over
    out = []

    def add(name, unit=None, civ="Romanians", hp=None, stack=(), commands=True, garrison=0, **more):
        g, over = dict(more.pop("gadgets", {})), list(small) + more.pop("over", [])
        scene = {"name": f"{version}-{name}", **more}
        if unit is None:
            g.update(none)
        else:
            state = {"civ": civ, "hp": hp, "garrison": garrison}
            values, _u = unit_values(game, unitpanel, unit, targets, names, state)
            if not any("uhcAttack" in k for k in values):
                g.update({f"uhcFrame-column{k}": {"show": False} for k in range(3)})
            if any("uhcGather" in k for k in g):
                g = {k: v for k, v in g.items() if not k.startswith("uhcFrame-column")}
            g = {**values, **g}
            scene.update(unit=unit, state=state)
            stack = stack or ((unit, 1),)
            for i, (who, r, count) in enumerate(portraits(stack)):
                w = game.unit(who)
                over.append({"file": f"icons/{who}_portrait.png", "rect": r})
                need.add(who)
            g[n + "unitPlayerName"] = {"text": f"Player 1 ({civ})", "colour": [255, 255, 255]}
            over.append({"file": samples + "owner.png", "gadget": n + "uhcOwnerColour"})
            if commands:
                over += cmds
        g.update({n + "unitStackButtonBigBackground": {"show": False}})
        scene.update(gadgets=g, over=over)
        out.append(scene)
    need = set()
    queue = [{"file": f"icons/{w}.png", "gadget": f"unittrainpanel-unitButton{i}"}
             for i, w in enumerate(("Settler", "Musketeer", "Musketeer", "Falconet", "Escopetero"))]
    need.update(("Settler", "Musketeer", "Falconet", "Escopetero"))
    add("01-nothing-selected")
    add("02-soldier", "Escopetero", hp=78, gadgets=cell("unitselectionpanel-uhcAttack1Trait3", STAT + "projectiles", "4"))
    add("03-hero-many-attacks", "AFRICANmenelik", "Ethiopians", over=queue, moments={"training": True})

    def cells_of(names):
        need.update(names)
        return [{"file": f"icons/{w}.png", "gadget": f"commandpanel2-button{i // 6}{i % 6}"} for i, w in enumerate(names)]
    add("05-building", "Barracks", "British", commands=False, over=cells_of(["Pikeman", "Longbowman", "Musketeer"])
        + orders("panel_gather_point_economy01", "panel_gather_point_military01", "garrison_out", "town_bell", "kill_unit", "command_repair_stop"))
    def held(trains, holds):
        need.update(trains + holds)
        return [{"file": f"icons/{w}{'_portrait' * i}.png", "gadget": f"trainsandcontains-button{i}{j}"} for i, r in enumerate((trains, holds)) for j, w in enumerate(r)]
    town = orders("panel_gather_point_economy01", "panel_gather_point_military01", "garrison_out", "town_bell", "kill_unit", "command_repair_stop")
    shown = {"trainsandcontains": {"show": True}, "trainsandcontains-row0": {"show": True}, "trainsandcontains-row1": {"show": True},
             "trainsandcontains-row2": {"show": False}}
    add("14-town-center-queue", "TownCenter", "British", commands=False, garrison=3, extra=["uiarmybanners", "uiwonderpowerpanelmin", "uitrainsandcontainsmin"], gadgets=shown,
        over=cells_of(["Settler", "Explorer", "Musketeer"]) + town + held(["Settler", "Settler", "Settler", "Musketeer", "Musketeer"], ["Settler", "Pikeman", "Hussar"]))
    rate = {n + "unitResourceRateValue": {"show": True, "text": 'Gather rate: 0.84/s <icon="(16)(ui\\uhc\\cost_food)">'}}
    add("15-gatherer", "Settler", "British", gadgets=rate, over=cells_of(["TownCenter", "House", "Market", "Mill", "Barracks", "Stable", "Dock"]))
    add("16-three-costs", "AFRICANmamluk", "Egyptians")
    add("17-six-multipliers", "Choiquero", "Argentines")
    add("18-two-armors", "HonorGuard", "Hungarians")
    add("21-two-armors-ship", "Frigate", "British")

    add("25-shipment-cost", "Privateer", "British")

    def column(c, title, *lines):
        """What the DLL writes in an economy column: (resource or picture, text), the gatherers in green."""
        g = {f"{n}uhcGather{c}Name": {"text": title}}
        for i, (k, value) in enumerate(lines):
            at = f"{n}uhcGather{c}Line{i}"
            g.update(cell(at, k if "\\" in k else f"ui\\uhc\\cost_{k}", value))
            g[at]["colour"] = [150, 235, 130] if value.startswith("Gatherers") else [255, 255, 255]
        return g
    people = STAT + "villager"
    add("22-inventory", "WOLGuanera", "Peruvians", commands=False, over=town, gadgets={
        **column(0, "Inventory", ("gold", "640 / 1000 Coin"), (people, "Gatherers 3 / 10")), **column(1, "Autogather", ("gold", "0.5/s Coin"))})
    add("23-trickle", "Factory", "British", commands=False, over=town, gadgets=column(0, "Autogather", ("gold", "5.5/s Coin")))
    add("24-trickles", "Church", "Italians", commands=False, over=town,
        gadgets=column(0, "Autogather", ("food", "1.2/s Food"), ("wood", "0.8/s Wood"), ("gold", "0.5/s Coin")))
    add("28-experience", "Church", "British", commands=False, over=town,
        gadgets=column(0, "Autogather", ("skill", "1.5/s"), ("gold", "0.5/s Coin")))
    add("26-herdable", "Sheep", "British", commands=False, gadgets=column(0, "Inventory", ("food", "58 / 300 Food")))
    add("27-nursery", "LivestockPen", "British", commands=False, over=town, gadgets={
        **column(0, "Inventory", ("food", "Infinite Food"), (people, "Gatherers 0 / 10")),
        **column(1, "Nursery", (STAT + "inspiration", "6/10 Sheep"), ("food", "0.6/s Food"))})
    # the age bar while the player advances: a colour per age
    for k, (age, _c) in enumerate(AGES):
        add(f"3{k}-age", "Escopetero", moments={"ageup": True}, gadgets={"titleBarPanel-text2": {"text": f"{k + 1}: {age}"},
            "uimain-AgeAdvFG": {"background": f"ui\\uhc\\age_{k + 1}"}})
    add("19-menu-open", "Escopetero", gadgets={"mainGameMenu": {"show": True}})
    add("20-long-name", "Escopetero", gadgets={n + "unitTypeName": {"text": "Mapuche Ironwood Clubman"}})
    add("04-villager", "Settler", "British", over=cells_of(["TownCenter", "House", "Market", "Mill", "Barracks", "Stable", "Dock"]))
    add("06-ship", "Caravel", "Portuguese")
    nine = [(w, 1) for w in ("Escopetero", "Musketeer", "Settler", "Falconet", "AFRICANmenelik", "Hussar", "Dragoon", "Skirmisher", "Pikeman")]
    aside = lambda name, size="": {n + "unitTypeName": {"text": " "}, n + "uhcNameAside" + size: {"text": name}}
    add("07-nine-types", "Escopetero", stack=nine, gadgets=aside("Escopetero"))
    add("13-nine-types-long-name", "Escopetero", stack=nine, gadgets=aside("Mapuche Ironwood Clubman", "Small"))
    powers = ["ui\\abilities\\ability_good_fortune", "ui\\abilities\\ability_informers", "ui\\abilities\\ability_ceasefire", "WoL\\ui\\abilities\\golden_age\\golden_age_1"]
    wonder = {f"WonderPowerPanel-Button{i + 1}": {"show": True, "background": p} for i, p in enumerate(powers)}
    add("08-asian-wonder-powers", "Escopetero", "Chinese", culture="Asi", gadgets=wonder, over=queue, moments={"wonder": True, "training": True})
    add("09-native-resources", "Escopetero", "Lakota", culture="Nat", texts={"resource(food)": "12500", "resource(wood)": "18400", "resource(fame)": "10300"})
    pre = {}
    for c in ("Eur", "Asi", "Nat"):
        pre[f"SettlerCountDialog-defaultPanel{c}Min-preGW"] = {"show": True}
        pre[f"SettlerCountDialog-defaultPanel{c}Min-postGW"] = {"show": False}
    add("10-before-great-war", "Escopetero", gadgets=pre)
    add("11-1024x768", "Escopetero", size=[1024, 768])
    add("12-1366x768", "Escopetero", size=[1366, 768])
    menu_buttons(game, build.corners, os.path.join(base, "art", "ui", "uhc"))
    map_buttons(game, build.corners, os.path.join(base, "art", "ui", "ingame"))
    square_costs(game, os.path.join(base, "art", "ui", "uhc"))
    age_bars(game, os.path.join(base, "art", "ui", "uhc"), 0.6)
    even_icons(game, os.path.join(base, "art"))
    dial_icons(os.path.join(base, "art"))
    level_icons(os.path.join(base, "art"))
    xp_letters(os.path.join(base, "art", "ui", "uhc", "cost_skill.png"))
    build.corners.save(os.path.join(base, "art"))
    icons = os.path.join(base, "icons")
    os.makedirs(icons, exist_ok=True)
    import numpy as np
    from core.pngio import encode_png
    for who in sorted(need):
        u = game.unit(who)
        for end, first in (("", u["icon"]), ("_portrait", u["portrait"])):
            hit = (first and game.texture(first)) or game.texture(u["portrait"] or u["icon"])
            with open(os.path.join(icons, who + end + ".png"), "wb") as fh:
                fh.write(encode_png(hit[0]))
    ring(os.path.join(icons, "ring.png"), 0.7)
    ring_parts(os.path.join(base, "art", "ui", "uhc"))
    with open(os.path.join(icons, "flag.png"), "wb") as fh:     # the part of the picture that the flag's button shows
        fh.write(encode_png(game.texture("War of the Triple Alliance\\Buttons\\flag_romania_normal")[0][:48, :75]))
    for b in ("explorer", "infantry"):
        with open(os.path.join(icons, f"banner_{b}.png"), "wb") as fh:
            fh.write(encode_png(game.texture("ui\\banners\\banner_" + b)[0]))
    with open(os.path.join(base, f"scenes-{version}.json"), "w", encoding="utf-8") as fh:
        order = [f"{version}-{k}" for k in TITLES]
        out.sort(key=lambda s: order.index(s["name"]))
        for k, scene in enumerate(out):
            en, es = TITLES[scene["name"][len(version) + 1:]]
            scene.update(title={"en": en, "es": es}, main=k < MAIN)
        json.dump({"defaults": defaults, "free": {"over": small}, "scenes": out}, fh, indent=1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tools", required=True)
    ap.add_argument("--game", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    for p in ("", "tools", "aoe3_blender_tools"):
        sys.path.insert(0, os.path.join(a.tools, p))
    from aoe3game import uilayout, unitpanel
    import hud_shot
    game = hud_shot.Copy(a.game)
    corners = Corners(game)
    legacy = Build(uilayout, game, SIZES["L"], corners)
    for version, sizes in SIZES.items():
        b = Build(uilayout, game, sizes, corners, legacy).run(os.path.join(a.out, version, "data")) if version == "F" else legacy
        scenes(version, sizes, b, game, unitpanel, a.out)


if __name__ == "__main__":
    main()
