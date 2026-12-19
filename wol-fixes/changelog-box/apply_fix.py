"""Gives the "latest changes" text of Wars of Liberty's home screen the look of the map descriptions: the same dark panel,
the same frame with its corners, the same fonts and the same gold title.

    python apply_fix.py <WoL folder>              apply (a backup goes to <WoL folder>\\changelog-box-backup\\ first)
    python apply_fix.py <WoL folder> --restore    put the box back as it was
    python apply_fix.py <WoL folder> --check      say what is applied, change nothing
    (a folder under steamapps is refused unless --force is given)
    --no-cfg (with any of them): leave every cfg file alone: the keys are neither written nor taken out, and --check does not
    report them (for a program that writes the cfg itself)

What it changes (README.txt has the why): three gadgets of data\\uipregamenew.xml, "Current version", "latest changes" and
"latest changes background", which get a thin scroll bar for a long text, with two pictures of ours. The texts stay WoL's
strings (5000040 and 5000041), and the rest of the file stays byte for byte. --restore puts back those three gadgets only, so
a change another pack made in the file since is kept.

The keys `sliderArt` (the thin bar; without it the game draws its own wide one) and `wheelScrollsText` (the mouse wheel) go in
engine-ext\\engine-ext.cfg when the folder has an engine-ext folder (our dinput8.dll beside WoL's own uhc.dll), else in
Startup\\wol.cfg (our UHC.dll in place of WoL's); the script picks the file.
"""
import json
import pathlib
import re
import shutil
import sys
from xml.etree import ElementTree

NO_CFG = "--no-cfg" in sys.argv
KEYS = ("sliderArt", "wheelScrollsText")
BACKUP = "changelog-box-backup"
LAYOUT = "data/uipregamenew.xml"
ART = ("art/ui/uhc/changelog_track.ddt", "art/ui/uhc/changelog_thumb.ddt")  # ours: the bar's line and its thumb
TITLE, TEXT, PANEL = "Current version", "latest changes", "latest changes background"

# The panel in the 1024 x 768 layout space. The frame's corners reach 32 further out on every side, so it stands
# 8 from the screen's right and bottom edges, and clear of the main menu's submenus (they end at 496).
LEFT, TOP, RIGHT, BOTTOM = 536, 376, 984, 728
PAD, TITLE_HEIGHT = 8, 56  # as in the map descriptions' box (uirmsetup.xml)
EDGE, CORNER = 8, 32
TEXT_RIGHT = RIGHT + 4  # the game keeps the last 20 units of the text for the bar: lines end at 968, the bar's line is at 974
Z = 1  # inside the main menu, whose submenus (10 and up) open over the box; WoL's box is at 100, over all of them
MENU = '<gadget name="MainMenu"'


def size(*rect):
    return 'size1024="%d %d %d %d"' % rect


def title_tag():
    return (f'<gadget name="{TITLE}" type="formatText" textfont="SPCLoadingTitle" textfontsize="40" textcentervert="" '
            f'textcolor="255 210 87" textcenterhoriz="" z="{Z + 2}" '
            f'{size(LEFT + PAD, TOP + PAD, RIGHT - PAD, TOP + PAD + TITLE_HEIGHT)}>')


def text_tag():
    return (f'<gadget name="{TEXT}" type="formatText" textmarkup="" formattextconvertuserlf="" '
            f'textfont="SPLoadingScreenText" textfontsize="14" textcolor="255 255 255" z="{Z + 1}" '
            f'{size(LEFT + PAD, TOP + 2 * PAD + TITLE_HEIGHT, TEXT_RIGHT, BOTTOM - PAD)} textscrollbar="">')


def bar_line():
    """The scroll bar: a thin line and a gold thumb, no arrows. The game gives a text's bar 20 units of width whatever the
    file says, so the pictures are mostly transparent, with the line near their left side: the bar looks thin, stands close
    to the text and is still easy to hit. barTrackArt and barThumbArt are read by the key sliderArt."""
    track, thumb = (art[len("art/"):-len(".ddt")].replace("/", "\\") for art in ART)
    return f'<vertscrollbar slidervertical="" barTrackArt="{track}" barThumbArt="{thumb}" z="{Z + 3}"/>'


def panel_tag():
    return (f'<gadget name="{PANEL}" type="gadget" {size(LEFT, TOP, RIGHT, BOTTOM)} '
            f'background="ui\\core_ui\\shaded_dark" z="{Z}">')


def frame_lines():
    """The frame's eight pieces, as the map descriptions' box has them."""
    out = []
    for name, art, rect, z, more in (
            ("BordersTop", "top", (LEFT, TOP - EDGE, RIGHT, TOP), 5, ""),
            ("BordersBottom", "bottom", (LEFT, BOTTOM, RIGHT, BOTTOM + EDGE), 5, ""),
            ("BordersLeft", "left", (LEFT - EDGE, TOP, LEFT, BOTTOM), 5, ' tilebackgroundvert=""'),
            ("BordersRight", "right", (RIGHT, TOP, RIGHT + EDGE, BOTTOM), 5, ' tilebackgroundvert=""'),
            ("BordersRightTop", "topright_corner", (RIGHT, TOP - CORNER, RIGHT + CORNER, TOP), 6, ' clampbackground=""'),
            ("BordersLeftTop", "topleft_corner", (LEFT - CORNER, TOP - CORNER, LEFT, TOP), 6, ' clampbackground=""'),
            ("BordersRightBottom", "bottomright_corner", (RIGHT, BOTTOM, RIGHT + CORNER, BOTTOM + CORNER), 6,
             ' clampbackground=""'),
            ("BordersLeftBottom", "bottomleft_corner", (LEFT - CORNER, BOTTOM, LEFT, BOTTOM + CORNER), 6,
             ' clampbackground=""')):
        out.append(f'<gadget name="{TEXT} {name}" type="gadget" background="ui\\core_ui\\faded_trim_{art}" {size(*rect)} '
                   f'z="{z}" transparent=""{more}/>')
    return out


def gadget(text, name):
    """(start, end, start tag, inside) of the gadget `name`, from its "<" to the end of its "</gadget>". None of the three
    holds another gadget in WoL's file; applied, the panel holds the frame, whose pieces close themselves."""
    tags = list(re.finditer(r'<gadget\s+name="%s"[^>]*>' % re.escape(name), text))
    if len(tags) != 1 or tags[0][0].endswith("/>"):
        sys.exit(f"apply_fix: {LAYOUT} has {len(tags)} usable gadgets named {name!r}, not one; nothing changed")
    end = text.index("</gadget>", tags[0].end())
    return tags[0].start(), end + len("</gadget>"), tags[0][0], text[tags[0].end():end]


def is_applied(text):
    return gadget(text, PANEL)[2] == panel_tag()


def moved(name):
    """The comment that keeps the place of a gadget that now stands inside the main menu."""
    return f"<!-- {name}: inside MainMenu -->"


def restyle(text):
    """The file with the three gadgets in the new look, as the first children of the main menu. The menu covers the whole
    screen and takes every click, so a scroll bar beside it, under it, never gets one."""
    newline = "\r\n" if "\r\n" in text else "\n"
    inside = {}
    for name in (TITLE, TEXT, PANEL):
        start, end, _, inside[name] = gadget(text, name)
        text = text[:start] + moved(name) + text[end:]
    if inside[PANEL].strip():
        sys.exit(f"apply_fix: {PANEL!r} holds something already; nothing changed")
    if text.count(MENU) != 1:
        sys.exit(f"apply_fix: {LAYOUT} has {text.count(MENU)} main menus, not one; nothing changed")
    lines = [title_tag() + inside[TITLE].strip() + "</gadget>",
             text_tag() + inside[TEXT].strip(), "\t" + bar_line(), "</gadget>",
             panel_tag(), *("\t" + line for line in frame_lines()), "</gadget>"]
    at = text.index(">", text.index(MENU)) + 1
    return text[:at] + "".join(f"{newline}\t\t{line}" for line in lines) + text[at:]


def unstyle(text, before):
    """The file with the three gadgets back in their places, as `before` has them."""
    first, last = text.index(title_tag()), gadget(text, PANEL)[1]
    text = text[:text[:first].rindex(">") + 1] + text[last:]
    for name, old in before.items():
        if text.count(moved(name)) != 1:
            sys.exit(f"apply_fix: the place of {name!r} in {LAYOUT} is gone; nothing changed")
        text = text.replace(moved(name), old)
    return text


def check_xml(text):
    try:
        ElementTree.fromstring(text)
    except ElementTree.ParseError as error:
        sys.exit(f"apply_fix: {LAYOUT} would not be valid XML ({error}); nothing changed")


def read(path):
    if not path.exists():
        sys.exit(f"apply_fix: {path} is missing: is this a Wars of Liberty folder?")
    return path.read_bytes().decode("latin-1")  # every byte comes back as it was


def cfg_rel(root):
    """The cfg the keys go in (see the top)."""
    return "engine-ext/engine-ext.cfg" if (root / "engine-ext").is_dir() else "Startup/wol.cfg"


def missing_keys(text):
    return [key for key in KEYS if not re.search(r"(?im)^[ \t]*%s\b" % key, text)]


def write_keys(root):
    """Adds the keys the cfg lacks, at its end. Returns (file, the text added), or None."""
    path = root / cfg_rel(root)
    text = path.read_bytes().decode("latin-1") if path.exists() else ""
    if text[:2] == "\xff\xfe":
        sys.exit(f"apply_fix: {path} is UTF-16, which the DLL does not read; nothing changed")
    keys = missing_keys(text)
    if not keys:
        return None
    added = ("" if not text or text.endswith("\n") else "\r\n") + "".join(key + "\r\n" for key in keys)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes((text + added).encode("latin-1"))
    print(f"{cfg_rel(root)}: {', '.join(keys)}")
    return [cfg_rel(root), added]


def remove_keys(root, rel, added):
    """Takes out what write_keys added, and the file when nothing else is left in it."""
    path = root / rel
    text = path.read_bytes().decode("latin-1") if path.exists() else ""
    if added not in text:
        print(f"{rel}: changed since; its keys are left as they are")
        return
    at = text.rindex(added)
    text = text[:at] + text[at + len(added):]
    if text:
        path.write_bytes(text.encode("latin-1"))
    else:
        path.unlink()


def apply(root):
    backup = root / BACKUP
    if (backup / "manifest.json").exists():
        sys.exit(f"apply_fix: already applied ({backup} exists); run --restore first")
    path = root / LAYOUT
    text = read(path)
    if is_applied(text):
        sys.exit("apply_fix: the box has the new look already; nothing changed")
    before = {}
    for name in (TITLE, TEXT, PANEL):
        start, end, _, _ = gadget(text, name)
        before[name] = text[start:end]
    out = restyle(text)
    check_xml(out)

    here = pathlib.Path(__file__).resolve().parent
    for art in ART:
        if not (here / art).exists():
            sys.exit(f"apply_fix: {art} is missing beside this script; nothing changed")
        if (root / art).exists():
            sys.exit(f"apply_fix: {root / art} exists already; nothing changed")

    (backup / "data").mkdir(parents=True)
    shutil.copy2(path, backup / LAYOUT)
    manifest = {"changed": [LAYOUT], "added": list(ART), "gadgets": before}
    (backup / "manifest.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    for art in ART:
        (root / art).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(here / art, root / art)
    path.write_bytes(out.encode("latin-1"))
    print("data\\uipregamenew.xml: the latest changes box has the look of the map descriptions")
    if not NO_CFG:
        manifest["cfg"] = write_keys(root)
        (backup / "manifest.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    print(f"applied; backup in {backup}")


def restore(root):
    backup = root / BACKUP
    if not (backup / "manifest.json").exists():
        sys.exit(f"apply_fix: no backup at {backup}")
    manifest = json.loads((backup / "manifest.json").read_text(encoding="utf-8"))
    path = root / LAYOUT
    text = read(path)
    if is_applied(text):
        text = unstyle(text, manifest["gadgets"])
        check_xml(text)
        path.write_bytes(text.encode("latin-1"))
    else:
        print("data\\uipregamenew.xml: the box does not have this pack's look any more; left as it is")
    for art in manifest["added"]:
        (root / art).unlink(missing_ok=True)
        if (root / art).parent.is_dir() and not any((root / art).parent.iterdir()):
            (root / art).parent.rmdir()
    if manifest.get("cfg") and not NO_CFG:
        remove_keys(root, *manifest["cfg"])
    shutil.rmtree(backup)
    print("restored")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    root = pathlib.Path(sys.argv[1])
    if "steamapps" in str(root).lower() and "--force" not in sys.argv:
        sys.exit("apply_fix: this is a Steam folder; work on a copy, or add --force to change it anyway")
    if "--restore" in sys.argv:
        restore(root)
    elif "--check" in sys.argv:
        done = is_applied(read(root / LAYOUT))
        print(f"data\\uipregamenew.xml: the latest changes box: {'applied' if done else 'not applied'}")
        if not NO_CFG:
            cfg = root / cfg_rel(root)
            missing = missing_keys(cfg.read_bytes().decode("latin-1") if cfg.exists() else "")
            print(f"{cfg_rel(root)}: {', '.join(missing) + ' missing' if missing else 'the keys are on'}")
            done = done and not missing
        sys.exit(0 if done else 1)
    else:
        apply(root)


if __name__ == "__main__":
    main()
