"""The Spanish home city, from Seville to Madrid (test version of request #156). Only the Spanish civilization
changes: the new models are files of their own and only data\\homecityspanish.xml names them, so every civ that
shares Seville's cameras, props or buildings keeps them.

    python apply_fix.py <WoL folder>              apply (a backup of every file it changes goes to
                                                  <WoL folder>\\madrid-homecity-backup\\ first)
    python apply_fix.py <WoL folder> --check      say what is applied, change nothing
    python apply_fix.py <WoL folder> --restore    put the backed-up files back, byte for byte, and delete the
                                                  files it added
    (a folder under steamapps is refused unless --force is given)

Files it adds: art\\homecity\\WoL\\Spanish\\ (the models, their textures, the scene files and the cameras).
Files it changes: data\\homecityspanish.xml (the city's scene, walkable mesh, buildings and cameras, and what the
player can unlock), data\\homecityprops.xml (the new props) and the string tables (the city's name and the
new strings, 690970 to 691000, English).
"""
import json
import pathlib
import re
import shutil
import sys
import unicodedata

HERE = pathlib.Path(__file__).resolve().parent
FILES = HERE / "files"
BACKUP = "madrid-homecity-backup"
FOLDER = "art/homecity/WoL/Spanish"
ART = "WoL\\Spanish\\"                       # beside art\homecity
CITY, PROPS = "data/homecityspanish.xml", "data/homecityprops.xml"
TABLES = ("data/stringtabley.xml", "translations/_originals/stringtabley.xml", "translations/ES-LA/stringtabley.xml")
NAME_ID = 36890                             # the city's name: only homecityspanish.xml uses it
OLD_NAMES = ("Seville", "Sevilla")
STRINGS = {
    690970: "Rojigualda Bunting",
    690971: "The citizens show their national pride by dressing the city in red and yellow.",
    690972: "Ermita de la Virgen del Puerto",
    690973: "The left hermitage takes exposed brick walls and a dark slate roof.",
    690974: "Ermita de San Isidro",
    690975: "The right hermitage takes white walls and Spanish shingle roofs.",
    # the tabs' names: the stock strings are shared with other civs, so Madrid has its own
    690976: "Palacio Real",
    690977: "Cuartel de la Monta\u00f1a",
    690978: "Ermitas de San Antonio",
    690979: "Puerta de San Vicente",
    690980: "Estaci\u00f3n del Norte",
    690981: "The North Station in its own pale stone, with red brick on the side wing.",
    690982: "Estaci\u00f3n del Mediod\u00eda",
    690983: "The station takes the red brick and the zinc roofs of the Mediod\u00eda Station, at Atocha.",
    690984: "Estaci\u00f3n de Delicias",
    690985: "The station takes the brick and the dark iron of the Delicias Station.",
    690986: "The Monta\u00f1a barracks in dark red brick and granite.",
    690987: "Cuartel de Montele\u00f3n",
    690988: "The barracks take the pale brick and the granite gate of the Montele\u00f3n artillery park.",
    690989: "Royal Guards",
    690990: "Two halberdiers of the Royal Guard keep watch at the gate.",
    690991: "Madrid Street Lamps",
    690992: "The single green lanterns of the streets of Madrid.",
    690993: "Fernandinas",
    690994: "Tall cast iron street lamps with an ornate foot, named after King Fernando VII.",
    690995: "Berlin Street Lamps",
    690996: "Street lamps with two lanterns, as in Berlin.",
    690997: "Saint Petersburg Street Lamps",
    690998: "Street lamps with a wide lantern and scrolled arms, as in Saint Petersburg.",
    690999: "Amsterdam Street Lamps",
    691000: "Slender street lamps with a pointed lantern, as in Amsterdam.",
}
# building in homecityspanish.xml: (the visual it must have today or None, the new visual, the new camera, its name)
BUILDINGS = {
    "Market": ("spanish\\spanish_tradecenter.xml", "madrid_palacio", 690976),
    "Academy": (None, "madrid_cuartel", 690977),
    "Cathedral": ("spanish\\spanish_cathedral.xml", "madrid_ermitas", 690978),
    "ManufacturingPlant": (None, "madrid_puerta", 690979),
    "Dock": (None, "madrid_estacion", 690980),
}
# Seville's own props and colours: they stand where its buildings were
DROP = ("Spanish_AcadProp", "Church_RiderStatueProp", "Spanish_CathProp", "Spanish_NWCTProp", "Spn_FactProp",
        "Spn_DockProp", "Spanish_NWTCTexture", "Spanish_AcademyTexture", "Spanish_ManuPlantTexture",
        "Spanish_CathedralTexture", "Spanish_DockTexture")
ICONS = "homecity\\home_city_props\\icons\\"
OWN = "homecity\\WoL\\Spanish\\madrid_icono_"
# (prop, building, model, name string, description string, icon, home city level)
OBJECTS = (
    ("Madrid_NWTCProp01", "Market", "madrid_palacio_banderas", 690970, 690971, ICONS + "bunting", 5),
    ("Madrid_AcadProp01", "Academy", "madrid_cuartel_banderas", 690970, 690971, ICONS + "bunting", 5),
    ("Madrid_CathProp01", "Cathedral", "madrid_ermitas_banderas", 690970, 690971, ICONS + "bunting", 5),
    ("Madrid_FactProp01", "ManufacturingPlant", "madrid_puerta_banderas", 690970, 690971, ICONS + "bunting", 5),
    ("Madrid_DockProp01", "Dock", "madrid_estacion_banderas", 690970, 690971, ICONS + "bunting", 5),
    ("Madrid_ErmitaPuerto", "Cathedral", "madrid_ermita_puerto", 690972, 690973, OWN + "puerto", 0),
    ("Madrid_ErmitaIsidro", "Cathedral", "madrid_ermita_isidro", 690974, 690975, OWN + "isidro", 0),
    ("Madrid_GuardAcademy", "Academy", "madrid_guardias_cuartel", 690989, 690990, ICONS + "beefeater", 0),
    ("Madrid_GuardPalace", "Market", "madrid_guardias_palacio", 690989, 690990, ICONS + "beefeater", 0),
)
# (prop, building, variation, name string, description string, icon): one of a building's looks at a time. 1 to 7 are the
# numbers of Seville's looks, which a saved city may still have on: the scene files draw them as Madrid's own (0).
LOOKS = (
    ("Madrid_DockTexture0", "Dock", 0, 690980, 690981, OWN + "norte"),
    ("Madrid_DockTexture1", "Dock", 8, 690982, 690983, OWN + "mediodia"),
    ("Madrid_DockTexture2", "Dock", 9, 690984, 690985, OWN + "delicias"),
    ("Madrid_AcademyTexture0", "Academy", 0, 690977, 690986, OWN + "montana"),
    ("Madrid_AcademyTexture1", "Academy", 8, 690987, 690988, OWN + "monteleon"),
    ("Madrid_CathLamps0", "Cathedral", 0, 690991, 690992, OWN + "farolas_hoy"),
    ("Madrid_CathLamps1", "Cathedral", 8, 690993, 690994, OWN + "farolas_fernandina"),
    ("Madrid_CathLamps2", "Cathedral", 9, 690995, 690996, OWN + "farolas_berlin"),
    ("Madrid_CathLamps3", "Cathedral", 10, 690997, 690998, OWN + "farolas_petersburgo"),
    ("Madrid_CathLamps4", "Cathedral", 11, 690999, 691000, OWN + "farolas_amsterdam"),
)
# the group of Seville's looks each of them joins: turning one of Madrid's on turns Seville's off
GROUPS = {"Dock": "Spanish_DockTexture0", "Academy": "Spanish_AcademyTexture0", "Cathedral": "Spanish_CathedralTexture0"}


def read_text(path):
    raw = path.read_bytes()
    if raw[:2] == b"\xff\xfe":
        return raw[2:].decode("utf-16-le"), "utf-16"
    if raw[:3] == b"\xef\xbb\xbf":
        return raw[3:].decode("utf-8"), "utf-8-sig"
    try:
        return raw.decode("utf-8"), "utf-8"
    except UnicodeDecodeError:
        return raw.decode("latin-1"), "latin-1"


def write_text(path, text, encoding):
    head = {"utf-16": b"\xff\xfe", "utf-8-sig": b"\xef\xbb\xbf"}.get(encoding, b"")
    path.write_bytes(head + text.encode({"utf-16": "utf-16-le", "utf-8-sig": "utf-8"}.get(encoding, encoding)))


def added_files():
    """(source, relative destination) of every file the pack adds."""
    return [(src, src.relative_to(FILES).as_posix()) for src in sorted(FILES.rglob("*")) if src.is_file()]


def once(text, old, new, where):
    if text.count(old) != 1:
        sys.exit(f"apply_fix: {where}: expected {old.strip()[:80]!r} once, found it {text.count(old)} times; "
                 "nothing changed")
    return text.replace(old, new)


def edit_city(text):
    where = CITY
    text = once(text, "<visual>spanish\\spanish_homecity.xml<", f"<visual>{ART}madrid_homecity.xml<", where)
    text = once(text, "<backgroundvisual>spanish\\spanish_background.xml<",
                f"<backgroundvisual>{ART}madrid_background.xml<", where)
    text = once(text, "<pathdata>spanish\\pathable_area_object.gr2<", f"<pathdata>{ART}madrid_pathable.gr2<", where)
    for name, (old, new, title) in BUILDINGS.items():
        m = re.search(r"<building>\s*<name>%s</name>.*?</building>" % name, text, re.S)
        if m is None:
            sys.exit(f"apply_fix: {where} has no building {name}; nothing changed")
        block = m.group(0)
        visual = re.search(r"<file>([^<]+)</file>", block)
        if visual is None or (old and visual.group(1).lower() != old):
            sys.exit(f"apply_fix: {where}: {name} does not have WoL's own visual; nothing changed")
        block = once(block, visual.group(0), f"<file>{ART}{new}.xml</file>", f"{where}, {name}")
        for tag, camera in (("camera", new), ("widescreencamera", new + "_wide")):
            block, n = re.subn(rf"<{tag}>[^<]+<", lambda _m: f"<{tag}>{ART}{camera}.cam<", block, count=1)
            if n != 1:
                sys.exit(f"apply_fix: {where}: {name} has no <{tag}>; nothing changed")
        block, n = re.subn(r"<displaynamestringid>\d+<", f"<displaynamestringid>{title}<", block, count=1)
        if n != 1:
            sys.exit(f"apply_fix: {where}: {name} has no <displaynamestringid>; nothing changed")
        text = text[:m.start()] + block + text[m.end():]
    i = text.index("<obtainableprops>")
    head, tail = text[:i], text[i:]
    for row in re.findall(r"[ \t]*<prop[^>]*>[^<]+</prop>\r?\n", tail):
        if re.search(r">(%s)" % "|".join(DROP), row):
            tail = once(tail, row, "", where)
    nl = "\r\n" if "\r\n" in text else "\n"
    rows = "".join(f"\t\t<prop>{p[0]}</prop>{nl}" for p in OBJECTS)
    rows += "".join(f"\t\t<prop{'' if p[2] else ' active=%s1%s' % (chr(34), chr(34))}>{p[0]}</prop>{nl}" for p in LOOKS)
    return head + once(tail, "\t</obtainableprops>", rows + "\t</obtainableprops>", where)


def plain(text):
    """The spare name inside the prop, in ASCII: the game shows the string."""
    return unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode()


def edit_props(text):
    nl = "\r\n" if "\r\n" in text else "\n"
    out = []

    def prop(name, kind, string, described, icon, level, building, visual=None, variation=None):
        if f"<name>{name}</name>" in text:
            sys.exit(f"apply_fix: {PROPS} has a prop {name} already; nothing changed")
        rows = [f"<name>{name}</name>", f"<type>{kind}</type>", f"<displayname>{plain(STRINGS[string])}</displayname>",
                f"<displaynamestringid>{string}</displaynamestringid>",
                f"<description>{plain(STRINGS[described])}</description>",
                f"<descriptionstringid>{described}</descriptionstringid>", f"<levelprereq>{level}</levelprereq>"]
        if visual:
            rows.append(f"<visual>homecity\\{ART}{visual}.xml</visual>")
        rows += ["<position>"] + (["\t<bone>bone_madrid</bone>"] if visual else [])
        rows += [f"\t<building>{building}</building>", "</position>"]
        if variation is not None:
            rows.append(f"<variationid>{variation}</variationid>")
        out.extend(["\t<prop>", *("\t\t" + r for r in rows), f"\t\t<icon>{icon}</icon>", "\t</prop>"])

    for name, building, model, string, described, icon, level in OBJECTS:
        prop(name, "Object", string, described, icon, level, building, visual=model)
    for name, building, variation, string, described, icon in LOOKS:
        prop(name, "ReplaceVisual", string, described, icon, 0, building, variation=variation)
    i = text.find("\t<exclusiveprops>")                            # the props come first, then the exclusive groups
    if i < 0:
        sys.exit(f"apply_fix: {PROPS} has no <exclusiveprops>; nothing changed")
    head, tail = text[:i], text[i:]
    for building, first in GROUPS.items():
        row = f"\t\t<prop>{first}</prop>{nl}"
        tail = once(tail, row, row + "".join(f"\t\t<prop>{p[0]}</prop>{nl}" for p in LOOKS if p[1] == building), PROPS)
    return head + nl.join(out) + nl + tail


def has_string(text, number):
    return re.search(rf"_locID\s*=\s*['\"]{number}['\"]", text) is not None


def edit_strings(text, rel):
    taken = [i for i in STRINGS if has_string(text, i)]
    if taken:
        sys.exit(f"apply_fix: {rel} has the string {taken[0]} already; nothing changed")
    text, n = re.subn(rf"(_locID\s*=\s*['\"]{NAME_ID}['\"][^>]*>)({'|'.join(OLD_NAMES)})<", r"\g<1>Madrid<", text)
    if n != 1:
        print(f"  {rel}: the city's name (string {NAME_ID}) is not Seville there, left as it is")
    nl = "\r\n" if "\r\n" in text else "\n"
    add = "".join(f"\t\t<String _locID='{i}'>{s}</String>{nl}" for i, s in STRINGS.items())
    marker = text.find("<!-- DON'T WRITE STRINGS DOWN HERE -->")
    i = text.rfind("\n", 0, marker) + 1 if marker >= 0 else text.rindex("\t</Language>")
    return text[:i] + add + text[i:]


def apply(root):
    backup = root / BACKUP
    if (backup / "manifest.json").exists():
        sys.exit(f"apply_fix: already applied ({backup} exists); run --restore first")
    for rel in (CITY, PROPS):
        if not (root / rel).exists():
            sys.exit(f"apply_fix: {root} has no {rel}: is this a Wars of Liberty folder?")
        if (root / (rel + ".xmb")).exists():
            sys.exit(f"apply_fix: {root / (rel + '.xmb')} exists: the game would read it instead of the edited XML")
    files = added_files()
    for _src, rel in files:
        if (root / rel).exists():
            sys.exit(f"apply_fix: {root / rel} exists already; nothing changed")
    new = []                                # every edit first, so a file that is not WoL's own stops here
    for rel, edit in ((CITY, edit_city), (PROPS, edit_props)):
        text, encoding = read_text(root / rel)
        new.append((rel, edit(text), encoding))
    for rel in TABLES:
        if (root / rel).exists():
            text, encoding = read_text(root / rel)
            new.append((rel, edit_strings(text, rel), encoding))
    backup.mkdir()
    manifest = {"changed": [], "added": []}
    for rel, _t, _e in new:
        (backup / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / rel, backup / rel)
        manifest["changed"].append(rel)
    manifest["added"] = [rel for _src, rel in files]
    (backup / "manifest.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    for src, rel in files:
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, root / rel)
    for rel, text, encoding in new:
        write_text(root / rel, text, encoding)
    print(f"applied: {len(files)} files added, {len(new)} files changed; backup in {backup}")


def restore(root):
    backup = root / BACKUP
    manifest_path = backup / "manifest.json"
    if not manifest_path.exists():
        sys.exit(f"apply_fix: no backup at {backup}")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    for rel in manifest["added"]:
        (root / rel).unlink(missing_ok=True)
    for rel in manifest["changed"]:
        shutil.copy2(backup / rel, root / rel)
    for folder in (root / FOLDER, (root / FOLDER).parent):       # only the folders it leaves empty
        if folder.exists() and not any(folder.iterdir()):
            folder.rmdir()
    shutil.rmtree(backup)
    print("restored")


def check(root):
    present = [rel for _s, rel in added_files() if (root / rel).exists()]
    print(f"files: {len(present)} of {len(added_files())} present")
    text, _ = read_text(root / CITY)
    print(f"{CITY}: {'Madrid' if ART + 'madrid_homecity.xml' in text else 'as WoL ships it'}")
    text, _ = read_text(root / PROPS)
    print(f"{PROPS}: {sum(f'<name>{p[0]}</name>' in text for p in OBJECTS + LOOKS)} of {len(OBJECTS + LOOKS)} props")
    for rel in TABLES:
        if (root / rel).exists():
            text, _ = read_text(root / rel)
            print(f"{rel}: {sum(has_string(text, i) for i in STRINGS)} of {len(STRINGS)} strings")
    print(f"backup {BACKUP}: {'yes' if (root / BACKUP / 'manifest.json').exists() else 'no'}")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    root = pathlib.Path(sys.argv[1])
    if "steamapps" in str(root).lower() and "--force" not in sys.argv:
        sys.exit("apply_fix: this is a Steam folder; work on a copy, or add --force to change it anyway")
    if "--restore" in sys.argv:
        restore(root)
    elif "--check" in sys.argv:
        check(root)
    else:
        apply(root)


if __name__ == "__main__":
    main()
