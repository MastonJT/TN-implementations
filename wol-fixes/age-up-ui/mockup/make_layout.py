"""Builds the three age-up windows (JTMaston, 2026-12-24) from WoL's CURRENT ones, their pictures and the scenes that draw them.

    <aoe3-blender-tools>\\venv\\Scripts\\python -I make_layout.py --tools <aoe3-blender-tools> --game <WoL copy> --out <folder> [--title stone|wood]

Writes <out>\\data (the layout files), <out>\\art (the pictures) and, for aoe3-blender-tools' tools\\hud_shot.py, one folder a
scene in <out>\\scenes with the window as the game places it for that many candidates, before and after. The copy is only
read. Every rectangle is in the game's 1024 x 768 layout space, whole numbers, and the window's middle is x = 512.

The containers are one picture each, put together from WoL's own card (ui\\ingame\\politician_panel) at one scale: its
corners, its ropes laid again and again and never stretched, and its outer corners bent round as in the new minimized UI.

What the game moves by itself in the European window (FUN_00819AFF, FUN_0081A022; nothing in the other two):
- the dialog takes the rectangle Size1..4Politicians and goes with all it holds to the middle of Size4Politicians;
- Politician0 goes to OrigPositionPolitician0, or to that middle when it is the only one;
- the two buttons go back to their place in the layout; TitleParent is centred: the buttons' container hangs from it.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PX = (1.875, 1.40625)                                    # a unit on a 1920 x 1080 screen
CARD, STONE = "ui\\ingame\\politician_panel", "ui\\ingame\\ingame_ui_postgame_topbar"
ART = "ui\\ingame\\uhc_ageup"                          # the picture made here, with every container, SHEET pixels a side
SHEET = 1024
ROUND = 18                                               # a round corner in pixels at 1920 x 1080, as the new minimized UI's
NAME = ("TeamText", "16")                                # a third bigger than ChatOutline 12, the same letter
FILES = {"Eur": "uipoliticianEuropeandlg", "Nat": "uipoliticianNativedlg", "Asi": "uipoliticianAsiandlg"}

# 11 pixels at 1920 x 1080 between the containers, across (6) and down (8). A portrait is 192 x 396 in its picture and a
# wonder's is square: both keep that shape (WoL's native ones are a third wider than they are)
# The European window: title, cards and buttons one under the other. A revolution fills the place of the name with its flag,
# which has a frame of its own: that place stays inside the ropes
# On a screen 768 pixels high a line of a name is 21 pixels and the game shows a second one only from 43: no name's place is less
EUR = dict(card=(228, 356), head=56, xs=(47, 281, 515, 749), y=125, title=(352, 61, 672, 117), foot=(281, 489, 743, 545),
           accept=(341, 501, 503, 533), cancel=(521, 501, 683, 533),
           name=(7, 6, 221, 50), portrait=(11, 64, 112, 342), cost=(120, 64, 220, 136), text=(120, 140, 220, 342))
# The same with a fifth place (request #62), for when WoL has a fifth candidate: make_pack.py --five. The game takes Size4 for four
# candidates and for five, so four of them stand to the left in this one
FIVE = dict(EUR, card=(194, 356), xs=(15, 215, 415, 615, 815), name=(7, 6, 187, 50), portrait=(11, 64, 91, 284),
            cost=(97, 64, 188, 136), text=(97, 140, 188, 342))
# The native one and the Asian one: three over two, the title in the middle of the free place
LOW = dict(card=(214, 228), head=42, name=(0, -1, 214, 43), title=(405, 353, 619, 431), foot=(281, 514, 743, 568),
           accept=(341, 525, 503, 557), cancel=(521, 525, 683, 557),
           places=((405, 42), (625, 42), (185, 278), (625, 278), (185, 42)))
NAT = dict(LOW, portrait=(10, 48, 72, 218), cost=(80, 52, 204, 120), text=(80, 126, 204, 219))
# a wonder's text can take six lines on a screen 768 pixels high, 16 pixels each: 97 for all of them
ASI = dict(LOW, portrait=(10, 48, 64, 120), cost=(72, 52, 204, 120), text=(12, 122, 204, 219))
AIR = {"Eur": (7, 9), "Nat": (6, 8), "Asi": (6, 8)}      # how far inside the card the chosen one's green and the grey stay


def rect(r):
    return " ".join(str(int(v)) for v in r)


def at(origin, r):
    return (origin[0] + r[0], origin[1] + r[1], origin[0] + r[2], origin[1] + r[3])


def pixels(w, h):
    return round(w * PX[0]), round(h * PX[1])


# ---------------------------------------------------------------------------------- the pictures
class Art:
    def __init__(self, game):
        import numpy as np
        from PIL import Image
        self.np, self.Image = np, Image
        self.card = self.read(game, CARD)[:, :456]
        self.stone = np.hstack([self.read(game, STONE + end) for end in ("_left", "", "_right")])

    def read(self, game, tex):
        return self.np.asarray(game.texture(tex)[0])[..., :3]

    def fit(self, a, w, h):
        return self.np.asarray(self.Image.fromarray(a).resize((max(w, 1), max(h, 1)), self.Image.LANCZOS)) if w > 0 and h > 0 else None

    def lay(self, a, w, h, s, along):
        """A rope's straight piece at the scale s, laid again and again to fill w x h, every second one turned round."""
        np = self.np
        one = self.fit(a, round(a.shape[1] * s) if along == "x" else w, round(a.shape[0] * s) if along == "y" else h)
        axis, need = (1, w) if along == "x" else (0, h)
        row = [one, np.flip(one, axis)] * (need // (2 * one.shape[axis]) + 1)
        return np.concatenate(row, axis).take(range(need), axis)

    def slices(self, src, xs, ys, size, s, ropes):
        """src cut at xs and ys: the outer pieces at the scale s, the middle ones stretched, and in them the ropes laid.
        ropes: [(first, last pixel of src, "x" or "y")]."""
        np, (w, h) = self.np, size

        def ends(cuts, whole):
            """The first cuts from the start, the last ones from the end: the longest gap between them is the free one."""
            gaps = [b - a for a, b in zip(cuts, cuts[1:])]
            free = gaps.index(max(gaps))
            return [round(c * s) if k <= free else whole - round((cuts[-1] - c) * s) for k, c in enumerate(cuts)]
        dx, dy = ends(xs, w), ends(ys, h)
        out = np.zeros((h, w, 3), np.uint8)
        for y1, y2, v1, v2 in zip(dy, dy[1:], ys, ys[1:]):
            for x1, x2, u1, u2 in zip(dx, dx[1:], xs, xs[1:]):
                out[y1:y2, x1:x2] = self.fit(src[v1:v2, u1:u2], x2 - x1, y2 - y1)
        for a, b, along in ropes:
            if along == "x":                                     # a rope across, between the two copper bands
                k = max(i for i, v in enumerate(ys) if v <= a)
                y1 = dy[k] + round((a - ys[k]) * s) if b < ys[-1] else h - round((b - a) * s)
                n = round((b - a) * s)
                m = max(range(len(xs) - 1), key=lambda i: xs[i + 1] - xs[i])
                out[y1:y1 + n, dx[m]:dx[m + 1]] = self.lay(src[a:b, xs[m]:xs[m + 1]], dx[m + 1] - dx[m], n, s, "x")
            else:
                x1 = round(a * s) if a < src.shape[1] / 2 else w - round((src.shape[1] - a) * s)
                n = round((b - a) * s)
                m = max(range(len(ys) - 1), key=lambda i: ys[i + 1] - ys[i])
                out[dy[m]:dy[m + 1], x1:x1 + n] = self.lay(src[ys[m]:ys[m + 1], a:b], n, dy[m + 1] - dy[m], s, "y")
        return out

    def rounded(self, a, thick, radius=ROUND):
        """a with its outer corners round: the edge, thick pixels deep, bent around them and nothing outside."""
        np, n, k = self.np, radius, 4
        h, w = a.shape[:2]
        out = np.dstack([a, np.full((h, w), 255, np.uint8)]).astype(np.float32)
        g = (np.arange(n * k) + .5) / k                          # from the corner inwards, in pixels
        for flip_y in (0, 1):
            for flip_x in (0, 1):
                view = a[::-1] if flip_y else a
                view = (view[:, ::-1] if flip_x else view).astype(np.float32)
                x, y = np.meshgrid(g, g)
                dx, dy = n - x, n - y
                far, turn = np.hypot(dx, dy), np.arctan2(dy, dx) / (np.pi / 2)      # turn: 0 at the side, 1 at the top
                deep = np.clip(n - far, 0, n)                    # how deep under the round edge
                half = np.pi / 2 * n

                def look(u, v):
                    return view[np.clip(v, 0, 4 * n).astype(int), np.clip(u, 0, 4 * n).astype(int)]
                top = look(np.abs(n - (1 - turn) * half * .9), deep)
                side = look(deep, np.abs(n - turn * half * .9))
                mid = np.clip((turn - .35) / .3, 0, 1)[..., None]
                rgb = np.where((deep < thick)[..., None], top * mid + side * (1 - mid), look(x, y))
                inside = (far <= n).astype(np.float32)
                small = lambda q: q.reshape(n, k, n, k, -1).mean((1, 3))
                alpha = small(inside)
                part = np.dstack([np.where(alpha > .02, small(rgb * inside[..., None]) / np.maximum(alpha, .02), 12.), alpha * 255])
                part = part[::-1] if flip_y else part
                part = part[:, ::-1] if flip_x else part
                out[h - n if flip_y else 0:h if flip_y else n, w - n if flip_x else 0:w if flip_x else n] = part
        return np.clip(out + .5, 0, 255).astype(np.uint8)

    def card_picture(self, size, head):
        """WoL's card: its title board head pixels tall, everything at the scale that this gives."""
        s = head / 97
        a = self.slices(self.card, (0, 146, 310, 456), (0, 97, 190, 362, 512), size, s,
                        ((0, 13, "x"), (84, 97, "x"), (499, 512, "x"), (0, 13, "y"), (442, 456, "y")))
        return self.rounded(a, 13 * s)

    def board(self, size):
        """The card's title board alone: the red wood between ropes, with the crossed ropes at its ends."""
        s = size[1] / 97
        return self.rounded(self.slices(self.card[:97], (0, 146, 310, 456), (0, 97), size, s, ((0, 13, "x"), (84, 97, "x"))), 13 * s)

    def slab(self, size):
        """The title's grey stone with its thin edge."""
        s = min(1.25, size[1] / 64)
        a = self.stone
        np, (w, h) = self.np, size
        n = round(8 * s)
        middle = self.lay(self.fit(a[8:56, 32:288], round(256 * s), h - 2 * n), w, h - 2 * n, 1, "x")
        out = np.zeros((h, w, 3), np.uint8)
        out[n:h - n] = middle
        out[:n], out[h - n:] = self.lay(a[:8, 32:288], w, n, s, "x"), self.lay(a[56:, 32:288], w, n, s, "x")
        side = self.lay(a[8:56, :8], n, h, s, "y"), self.lay(a[8:56, -8:], n, h, s, "y")
        y, x = np.mgrid[0:h, 0:n]
        for k, piece in enumerate(side):                         # the side's edge, up to the corner's diagonal
            deep = x if k == 0 else n - 1 - x
            use = (deep <= np.minimum(y, h - 1 - y))[..., None]
            part = out[:, :n] if k == 0 else out[:, w - n:]
            part[:] = np.where(use, piece, part)
        return self.rounded(out, 4 * s)


def sheet(game, title="stone", five=False):
    """The picture of all the containers (an RGBA array), and where each one is in it: {name: texturecoords}."""
    a, eur = Art(game), FIVE if five else EUR
    np = a.np
    size = lambda r: pixels(r[2] - r[0], r[3] - r[1])
    slab = a.slab if title == "stone" else a.board
    out, where = np.zeros((SHEET, SHEET, 4), np.uint8), {}
    out[..., :3] = 12
    for name, p, (x, y) in (("Eur", a.card_picture(pixels(*eur["card"]), pixels(0, eur["head"])[1]), (8, 8)),
                            ("Low", a.card_picture(pixels(*LOW["card"]), pixels(0, LOW["head"])[1]), (456, 8)),
                            ("TitleLow", slab(size(LOW["title"])), (456, 340)), ("FootEur", a.board(size(EUR["foot"])), (8, 524)),
                            ("FootLow", a.board(size(LOW["foot"])), (8, 616)), ("TitleEur", slab(size(EUR["title"])), (8, 704))):
        h, w = p.shape[:2]
        assert x + w <= SHEET and y + h <= SHEET and not out[y:y + h, x:x + w, 3].any(), name
        out[y:y + h, x:x + w] = p
        where[name] = " ".join(f"{v / SHEET:.8g}" for v in (x, y, x + w, y + h))
    return out, where


# ---------------------------------------------------------------------------------- the layouts
class Window:
    def __init__(self, uilayout, game, kind, five=False):
        self.u, self.kind, self.five = uilayout, kind, five and kind == "Eur"
        self.doc = uilayout.parse(game.layout(FILES[kind])[0])
        if self.five:                                            # a fifth place, a copy of the fourth
            last = self.get("Politician3")
            copy = re.sub(r"(Politician|PoliticianButton|PoliticianHilightPositive)3\"", r'\g<1>4"', last.text().replace("-Poli3", "-Poli4"))
            uilayout.insert(last.parent, last.index_in_parent() + 1, copy)

    def get(self, name, must=True):
        e = self.u.find(self.doc, "PoliticianDlg" + ("-" + name if name else ""))
        e = (e[0] if e else None) if isinstance(e, (list, tuple)) else e
        if e is None and must:
            raise SystemExit(f"{FILES[self.kind]}: no gadget PoliticianDlg-{name}")
        return e

    def set(self, name, **attrs):
        e = self.get(name)
        for k, v in attrs.items():
            self.u.set_attr(e, k, rect(v) if isinstance(v, tuple) else v)
        return e

    def container(self, parent, name, r, z, art, index=0):
        self.u.insert(self.get(parent), index, f'<gadget name="{name}" type="gadget" size1024="{rect(r)}" z="{z}" background="{ART}" texturecoords="{art}"/>')

    def restyle(self, where):
        """JTMaston's changes, over WoL's own file."""
        s = FIVE if self.five else {"Eur": EUR, "Nat": NAT, "Asi": ASI}[self.kind]
        w, h = s["card"]
        # no outer container: neither its board nor its frame. The window keeps its rectangle, which stops the mouse
        self.set("", background=None, tilebackgroundhoriz=None, tilebackgroundvert=None, backgroundalpha=None)
        for k in range(11):
            e = self.get(f"Border{k}", False)
            if e is not None:
                self.u.remove(e)
        # the title and the buttons in a container each. The buttons are over theirs
        foot, title = s["foot"], s["title"]
        for name in ("TitleLeft", "TitleCenter", "TitleRight"):
            e = self.get(name, False)
            if e is not None:
                self.u.remove(e)
        low = self.kind != "Eur"
        self.set("TitleParent", size1024=title)
        self.container("TitleParent", "uhcAgeUpTitle", title, 3, where["TitleLow" if low else "TitleEur"])
        self.container("TitleParent", "uhcAgeUpFooter", foot, 2, where["FootLow" if low else "FootEur"])
        if low:
            mid = (title[1] + title[3]) // 2
            self.set("Title", size1024=(title[0], mid - 25, title[2], mid + 1))
            self.set("Title2", size1024=(title[0], mid - 1, title[2], mid + 25))
        else:
            self.set("Title", size1024=title)
        self.set("AcceptButton", size1024=s["accept"], z="6")
        self.set("CancelButton", size1024=s["cancel"], z="6")
        places = s["places"] if low else tuple((x, s["y"]) for x in s["xs"])
        ax, ay = AIR[self.kind]
        for n, (x, y) in enumerate(places):
            p = (x, y)
            self.set(f"Politician{n}", size1024=at(p, (0, 0, w, h)), background=ART, backgroundalpha=None,
                     texturecoords=where["Low" if low else "Eur"])
            self.set(f"PoliticianButton{n}", size1024=at(p, (0, 0, w, h)))
            self.set(f"PoliticianHilightPositive{n}", size1024=at(p, (ax, s["head"], w - ax, h - ay)))
            if low:
                self.set(f"PoliticianUnavailable{n}", size1024=at(p, (3, 4, w - 3, h - 4)))
            self.set(f"Poli{n}Name", size1024=at(p, s["name"]), textfont=NAME[0], textfontsize=NAME[1])
            for part in ("Portrait", "Cost", "Description"):
                self.set(f"Poli{n}{part}", size1024=at(p, s["text" if part == "Description" else part.lower()]))
        if not low:
            top, bottom = title[1], foot[3]
            x1, end = s["xs"][0], lambda n: s["xs"][n - 1] + w
            self.set("", size1024=(x1, top, s["xs"][-1] + w, bottom))
            self.set("OrigPositionPolitician0", size1024=at((x1, s["y"]), (0, 0, w, h)))
            self.set("Size1Politicians", size1024=(x1, top, x1 + foot[2] - foot[0], bottom))
            for n in (2, 3, 4):
                self.set(f"Size{n}Politicians", size1024=(x1, top, s["xs"][-1] + w if n == 4 else end(n), bottom))
        else:
            # the window's rectangle: what its containers take
            self.set("", size1024=(min(x for x, _y in places), min(y for _x, y in places), max(x for x, _y in places) + w, foot[3]))
        return self

    # ------------------------------------------------------------ the window as the game shows it
    def move(self, e, dx, dy):
        for q in (e, *e.walk()):
            if q.name_lower == "gadget" and q.get("size1024"):
                r = self.u.rect(q)
                self.u.set_attr(q, "size1024", rect((r[0] + dx, r[1] + dy, r[2] + dx, r[3] + dy)))

    def shown(self, n):
        """The European window with n candidates: what FUN_0081A022 and FUN_00819AFF do to it."""
        u, dlg = self.u, self.get("")
        size, whole = u.rect(self.get(f"Size{n}Politicians")), u.rect(self.get("Size4Politicians"))
        cx, cy = (whole[0] + whole[2]) / 2, (whole[1] + whole[3]) / 2
        dx, dy = round(cx - (size[0] + size[2]) / 2), round(cy - (size[1] + size[3]) / 2)
        buttons = {b: u.rect(self.get(b)) for b in ("AcceptButton", "CancelButton")}
        # setting the dialog's rectangle moves what it holds only when its corner moves, and Size1..4 share theirs
        was = u.rect(dlg)
        for c in dlg.elements():
            self.move(c, dx + size[0] - was[0], dy + size[1] - was[1])
        size = (size[0] + dx, size[1] + dy, size[2] + dx, size[3] + dy)
        self.set("", size1024=size)
        for b, r in buttons.items():
            self.set(b, size1024=tuple(r))
        t = u.rect(self.get("TitleParent"))
        self.move(self.get("TitleParent"), round(cx - (t[0] + t[2]) / 2), 0)
        t = u.rect(self.get("TitleParent"))
        if n == 1:
            p = u.rect(self.get("Politician0"))
            self.move(self.get("Politician0"), round(cx - (p[0] + p[2]) / 2), round(cy - (p[1] + p[3]) / 2))
        for k in range(n, 5):
            if self.get(f"Politician{k}", False) is not None:
                u.remove(self.get(f"Politician{k}"))
        if self.get("Border0", False) is not None:                # the old frame around the new rectangle
            x1, y1, x2, y2 = size
            for k, r in enumerate(((x1, y1, x1 + 32, y1 + 32), (x1 + 32, y1, t[0], y1 + 8), (t[0] - 32, y1, t[0], y1 + 32),
                                   (t[2], y1, t[2] + 32, y1 + 32), (t[2] + 32, y1, x2 - 32, y1 + 8), (x2 - 32, y1, x2, y1 + 32),
                                   (x1, y1 + 32, x1 + 8, y2 - 32), (x2 - 8, y1 + 32, x2, y2 - 32), (x1, y2 - 32, x1 + 32, y2),
                                   (x1 + 32, y2 - 8, x2 - 32, y2), (x2 - 32, y2 - 32, x2, y2))):
                self.set(f"Border{k}", size1024=r)
        return self

    def write(self, folder):
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, FILES[self.kind] + ".xml"), "wb") as fh:
            fh.write(self.doc.data())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tools", required=True)
    ap.add_argument("--game", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--title", choices=("stone", "wood"), default="stone")
    a = ap.parse_args()
    for p in ("", "tools", "aoe3_blender_tools"):
        sys.path.insert(0, os.path.join(a.tools, p))
    from aoe3game import uilayout
    import hud_shot
    game = hud_shot.Copy(a.game)
    from core.pngio import encode_png
    picture, where = sheet(game, a.title)
    file = os.path.join(a.out, "art", *ART.split("\\")) + ".png"
    os.makedirs(os.path.dirname(file), exist_ok=True)
    with open(file, "wb") as fh:
        fh.write(encode_png(picture))
    for kind in FILES:
        Window(uilayout, game, kind).restyle(where).write(os.path.join(a.out, "data"))
    sys.path.insert(0, HERE)
    import scenes
    scenes.write_scenes(sys.modules[__name__], uilayout, game, where, a.out)


if __name__ == "__main__":
    main()
