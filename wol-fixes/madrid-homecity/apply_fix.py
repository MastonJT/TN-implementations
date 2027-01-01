"""The Spanish home city, from Seville to Madrid (test version of request #156). Only the Spanish
civilization gets a new city: its models are files of their own and only data\\homecityspanish.xml names them, so every civ
that shares Seville's cameras, props or buildings keeps them. The new townspeople are for every city with the game's European
townspeople.

    python apply_fix.py <WoL folder>              apply (a backup of every file it changes goes to
                                                  <WoL folder>\\madrid-homecity-backup\\ first)
    python apply_fix.py <WoL folder> --check      say what is applied, change nothing
    python apply_fix.py <WoL folder> --restore    put the backed-up files back, byte for byte, and delete the
                                                  files it added
    (a folder under steamapps is refused unless --force is given)

A mod that already carries an older version of this pack, with no backup folder of ours, gets this one over it: the old
files and entries go, the new ones come, and --restore brings the older version back.

Files it adds: art\\homecity\\WoL\\Spanish\\ (the models, their textures, the scene files and the cameras),
art\\homecity\\WoL\\western\\ (trams, carriages and townspeople, which any western city can use) and data\\homecity\\ (the scripts
that move them).
Files it changes: data\\homecityspanish.xml (the city's scene, walkable mesh, script, buildings and cameras, and what
the player can unlock), data\\homecityprops.xml (the new props), data\\homecityprotounits.xml (the three vehicles that
are unlocked and the townspeople), data\\homecitybritish.xml (what London can unlock) and the string tables (the city's name
and the new strings, 690970 to 690994 and 691001 to 691008, English).
"""
import fnmatch
import json
import pathlib
import re
import shutil
import sys
import unicodedata

HERE = pathlib.Path(__file__).resolve().parent
FILES = HERE / "files"
BACKUP = "madrid-homecity-backup"
ART = "WoL\\Spanish\\"                       # beside art\homecity
# Two places for the script: the middle of the city, where the clips of the vehicles begin, and one far behind the houses for
# those that are locked. They are guard places because no walker of Madrid goes to one.
PLACES = ("bone_main", "bone_shadowclip")
CITY, PROPS, PEOPLE = "data/homecityspanish.xml", "data/homecityprops.xml", "data/homecityprotounits.xml"
LONDON = "data/homecitybritish.xml"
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
    # 690995 to 691000 named the lamps of Berlin, Saint Petersburg and Amsterdam until 2026-12-30: do not use them again
    691001: "Electric Tram",
    691002: "An electric tram runs on the city's rails, under its iron poles and wires, instead of the one drawn by horses.",
    691003: "Hansom Cab",
    691004: "A light cab for two, with its driver high at the back, joins the carriages of the city.",
    691005: "Upper Class Kid",
    691006: "A child in a sailor suit joins the people of the city.",
    691007: "Lacquered Brougham",
    691008: "A closed carriage of lacquered wood joins the black one in the streets of the city.",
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
    ("Madrid_GuardAcademy", "Academy", "madrid_guardias_cuartel", 690989, 690990, OWN + "guardia", 0),
    ("Madrid_GuardPalace", "Market", "madrid_guardias_palacio", 690989, 690990, OWN + "guardia", 0),
)
WESTERN = "homecity\\WoL\\western\\"
# (prop and unit, building, model, script, name string, description string, icon). The unit itself is never seen: its script
# only tells data\\homecity\\madrid_city.xs, which moves every vehicle, that the player has unlocked it.
VEHICLES = (
    ("Western_ElectricTram", "ManufacturingPlant", "tram_electric", "western_electric", 691001, 691002, WESTERN + "western_icon_tram"),
    ("Western_BroughamWood", "ManufacturingPlant", "brougham_wood", "western_brougham", 691007, 691008, WESTERN + "western_icon_brougham"),
    ("Western_Hansom", "ManufacturingPlant", "hansom", "western_hansom", 691003, 691004, WESTERN + "western_icon_hansom"),
)
# Townspeople of every city with the culture group Europeans.
# the ones who change clothes: unit -> (the visual it must have today, the new one). Their names stay
UNITS = "homecity\\homecity_units\\"
DRESSED = {
    # the worker, in the peasant's place
    "PeasantMale": (UNITS + "peasant_class_male\\peasant_class_male.xml", "western_workman"),
    "MiddleClassMale": (UNITS + "middle_class_male\\middle_class_male.xml", "western_gentleman"),
    "MiddleClassFemale": (UNITS + "middle_class_female\\middle_class_female.xml", "western_lady"),
    "TechGuy": (UNITS + "tech_guy\\tech_guy.xml", "western_scholar"),
    # the worker again, in the place of the peasants who carry the crates of a shipment
    "FoodCrate": (UNITS + "peasant_class_male\\worker_food.xml", "western_carry_food"),
    "WoodCrate": (UNITS + "peasant_class_male\\worker_wood.xml", "western_carry_wood"),
    "GoldCrate": (UNITS + "peasant_class_male\\worker_gold.xml", "western_carry_gold"),
}
# the new ones: (unit, model, script, fewest, most, speed, only for European cities)
NEW_PEOPLE = (
    ("UpperClassKid", "western_sailor_kid", "citizen", 2, 4, "1.5", True),
    # London's musketeers. A unit apart from redmusketeer, which the home cities of Australia and Denmark have too
    ("ColdstreamGuard", "western_coldstream", "citizenbusy", 4, 5, "2.0", False),
)
# (prop and unit, building, name string, description string, icon, home city level)
WALKERS = (
    ("UpperClassKid", "Cathedral", 691005, 691006, WESTERN + "western_icon_sailor_kid", 0),
    ("ColdstreamGuard", "Academy", 444087, 444088, WESTERN + "western_icon_coldstream", 5),
)
WOL_STRINGS = {444087: "Musketeers", 444088: "Skilled soldiers wandering the city."}     # WoL's own, of redmusketeer: only read
IN_MADRID = ("UpperClassKid",)
IN_LONDON = ("redmusketeer", ("ColdstreamGuard", "UpperClassKid"))      # the musketeers of its list, and who stands there now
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
)
# what older versions of this pack had and this one does not: files, strings, and the names of its props and units
OLD_FILES = tuple("art/homecity/WoL/" + name for name in (
    "Spanish/madrid_brougham_red*", "Spanish/madrid_brougham_green*", "Spanish/madrid_farolas_berlin_*",
    "Spanish/madrid_farolas_petersburgo_*", "Spanish/madrid_farolas_amsterdam_*", "Spanish/madrid_farolas_fernandina_[67].gr2",
    "Spanish/madrid_icono_farolas_berlin.ddt", "Spanish/madrid_icono_farolas_petersburgo.ddt",
    "Spanish/madrid_icono_farolas_amsterdam.ddt", "Spanish/madrid_props_[56].gr2", "western/western_passenger_[35].*",
    "western/western_middle_class_*male_talk[bc].gr2", "western/western_upper_class_*male_*.gr2"))
OLD_STRINGS = range(690995, 691001)
OWN_NAME = r"(?:Madrid_\w+|Western_\w+|UpperClassKid|ColdstreamGuard)"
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


def swap(text, old, new, where):
    """once(), or nothing when an older version of this pack has put the new text there already."""
    return text if old not in text and text.count(new) == 1 else once(text, old, new, where)


def is_older(root):
    """Whether the folder carries an older version of this pack inside it, with no backup of ours."""
    return f"<visual>{ART}madrid_homecity.xml<" in read_text(root / CITY)[0]


def without_older(text, rel):
    """The text without the props, units and strings that an older version of this pack added to it."""
    if rel in (CITY, PROPS):                                        # the rows of a list: what can be unlocked, what goes together
        text = re.sub(rf"[ \t]*<prop(?: [^>]*)?>{OWN_NAME}</prop>\r?\n", "", text)
    if rel == CITY:
        text = re.sub(rf"[ \t]*<waypoint>\s*<bone>(?:{'|'.join(PLACES)})</bone>.*?</waypoint>\r?\n", "", text, flags=re.S)
    if rel in (PROPS, PEOPLE):
        for tag in ("prop", "protounit"):
            text = re.sub(rf"[ \t]*<{tag}>\s*<name>{OWN_NAME}</name>.*?</{tag}>\r?\n", "", text, flags=re.S)
    if rel in TABLES:
        text = re.sub(rf"[ \t]*<String _locID='(?:{'|'.join(map(str, (*STRINGS, *OLD_STRINGS)))})'>[^<]*</String>\r?\n", "", text)
    return text


def edit_city(text):
    where = CITY
    text = swap(text, "<visual>spanish\\spanish_homecity.xml<", f"<visual>{ART}madrid_homecity.xml<", where)
    text = swap(text, "<backgroundvisual>spanish\\spanish_background.xml<",
                f"<backgroundvisual>{ART}madrid_background.xml<", where)
    text = swap(text, "<pathdata>spanish\\pathable_area_object.gr2<", f"<pathdata>{ART}madrid_pathable.gr2<", where)
    text = swap(text, "<xsai>generic_city<", "<xsai>madrid_city<", where)
    for name, (old, new, title) in BUILDINGS.items():
        m = re.search(r"<building>\s*<name>%s</name>.*?</building>" % name, text, re.S)
        if m is None:
            sys.exit(f"apply_fix: {where} has no building {name}; nothing changed")
        block = m.group(0)
        visual = re.search(r"<file>([^<]+)</file>", block)
        if visual is None or (old and visual.group(1).lower() not in (old, f"{ART}{new}.xml".lower())):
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
    rows = nl.join(r for bone in PLACES for r in ("\t\t<waypoint>", f"\t\t\t<bone>{bone}</bone>",
                                                  "\t\t\t<guardarea>1</guardarea>", "\t\t</waypoint>")) + nl
    head = once(head, "\t</waypoints>", rows + "\t</waypoints>", where)
    rows = "".join(f"\t\t<prop>{p[0]}</prop>{nl}" for p in OBJECTS + VEHICLES)
    rows += "".join(f"\t\t<prop>{name}</prop>{nl}" for name in IN_MADRID)
    rows += "".join(f"\t\t<prop{'' if p[2] else ' active=%s1%s' % (chr(34), chr(34))}>{p[0]}</prop>{nl}" for p in LOOKS)
    return head + once(tail, "\t</obtainableprops>", rows + "\t</obtainableprops>", where)


def edit_london(text):
    nl = "\r\n" if "\r\n" in text else "\n"
    old, new = IN_LONDON
    if f"<prop>{old}</prop>" not in text and all(text.count(f"<prop>{name}</prop>") == 1 for name in new):
        return text
    return once(text, f"\t\t<prop>{old}</prop>{nl}", "".join(f"\t\t<prop>{name}</prop>{nl}" for name in new), LONDON)


def plain(text):
    """The spare name inside the prop, in ASCII: the game shows the string."""
    return unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode()


def edit_props(text):
    nl = "\r\n" if "\r\n" in text else "\n"
    out, words = [], {**STRINGS, **WOL_STRINGS}

    def prop(name, kind, string, described, icon, level, building, visual=None, variation=None):
        if f"<name>{name}</name>" in text:
            sys.exit(f"apply_fix: {PROPS} has a prop {name} already; nothing changed")
        rows = [f"<name>{name}</name>", f"<type>{kind}</type>", f"<displayname>{plain(words[string])}</displayname>",
                f"<displaynamestringid>{string}</displaynamestringid>",
                f"<description>{plain(words[described])}</description>",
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
    for name, building, _model, _script, string, described, icon in VEHICLES:
        prop(name, "Unit", string, described, icon, 0, building)
    for name, building, string, described, icon, level in WALKERS:
        prop(name, "Unit", string, described, icon, level, building)
    i = text.find("\t<exclusiveprops>")                            # the props come first, then the exclusive groups
    if i < 0:
        sys.exit(f"apply_fix: {PROPS} has no <exclusiveprops>; nothing changed")
    head, tail = text[:i], text[i:]
    for building, first in GROUPS.items():
        row = f"\t\t<prop>{first}</prop>{nl}"
        tail = once(tail, row, row + "".join(f"\t\t<prop>{p[0]}</prop>{nl}" for p in LOOKS if p[1] == building), PROPS)
    return head + nl.join(out) + nl + tail


def edit_people(text):
    nl = "\r\n" if "\r\n" in text else "\n"
    group = "<culturegroup>Europeans</culturegroup>"
    for name, (old, new) in DRESSED.items():                       # other culture groups have units of the same name
        blocks = [m for m in re.finditer(r"<protounit>.*?</protounit>", text, re.S)
                  if f"<name>{name}</name>" in m.group(0) and group in m.group(0)]
        if len(blocks) != 1:
            sys.exit(f"apply_fix: {PEOPLE} has {len(blocks)} European units {name}, not one; nothing changed")
        m = blocks[0]
        block = swap(m.group(0), f"<visual>{old}<", f"<visual>{WESTERN}{new}.xml<", f"{PEOPLE}, {name}")
        text = text[:m.start()] + block + text[m.end():]
    rows = ""
    for name, _building, model, script, *_ in VEHICLES:
        if f"<name>{name}</name>" in text:
            sys.exit(f"apply_fix: {PEOPLE} has a unit {name} already; nothing changed")
        rows += nl.join(("\t<protounit>", f"\t\t<name>{name}</name>", f"\t\t<visual>{WESTERN}{model}.xml</visual>",
                         f"\t\t<script>{script}</script>", "\t\t<mincount>1</mincount>", "\t\t<maxcount>1</maxcount>",
                         "\t\t<locked/>", "\t</protounit>", ""))
    for name, model, script, fewest, most, speed, european in NEW_PEOPLE:
        if f"<name>{name}</name>" in text:
            sys.exit(f"apply_fix: {PEOPLE} has a unit {name} already; nothing changed")
        rows += nl.join(("\t<protounit>", f"\t\t<name>{name}</name>", *([f"\t\t{group}"] if european else []),
                         f"\t\t<visual>{WESTERN}{model}.xml</visual>", f"\t\t<script>{script}</script>",
                         f"\t\t<mincount>{fewest}</mincount>", f"\t\t<maxcount>{most}</maxcount>",
                         "\t\t<locked/>", f"\t\t<maxwalkvelocity>{speed}</maxwalkvelocity>",
                         "\t\t<turnrate>360.0</turnrate>", "\t\t<minturnangle>45.0</minturnangle>", "\t</protounit>", ""))
    i = text.rindex("</")
    return text[:i] + rows + text[i:]


def has_string(text, number):
    return re.search(rf"_locID\s*=\s*['\"]{number}['\"]", text) is not None


def edit_strings(text, rel):
    taken = [i for i in STRINGS if has_string(text, i)]
    if taken:
        sys.exit(f"apply_fix: {rel} has the string {taken[0]} already; nothing changed")
    text, n = re.subn(rf"(_locID\s*=\s*['\"]{NAME_ID}['\"][^>]*>)({'|'.join(OLD_NAMES)})<", r"\g<1>Madrid<", text)
    if n != 1 and not re.search(rf"_locID\s*=\s*['\"]{NAME_ID}['\"][^>]*>Madrid<", text):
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
    for rel in (CITY, PROPS, PEOPLE, LONDON):
        if not (root / rel).exists():
            sys.exit(f"apply_fix: {root} has no {rel}: is this a Wars of Liberty folder?")
        if (root / (rel + ".xmb")).exists():
            sys.exit(f"apply_fix: {root / (rel + '.xmb')} exists: the game would read it instead of the edited XML")
    files, older = added_files(), is_older(root)
    there = [rel for _src, rel in files if (root / rel).exists()]
    if there and not older:
        sys.exit(f"apply_fix: {root / there[0]} exists already; nothing changed")
    gone = [p.relative_to(root).as_posix() for p in sorted((root / "art/homecity/WoL").rglob("*")) if older and p.is_file()
            and any(fnmatch.fnmatch(p.relative_to(root).as_posix().lower(), old.lower()) for old in OLD_FILES)]
    new = []                                # every edit first, so a file that is not WoL's own stops here
    for rel, edit in ((CITY, edit_city), (PROPS, edit_props), (PEOPLE, edit_people), (LONDON, edit_london)):
        text, encoding = read_text(root / rel)
        new.append((rel, edit(without_older(text, rel) if older else text), encoding))
    for rel in TABLES:
        if (root / rel).exists():
            text, encoding = read_text(root / rel)
            new.append((rel, edit_strings(without_older(text, rel) if older else text, rel), encoding))
    backup.mkdir()
    manifest = {"changed": [], "added": []}
    for rel in [rel for rel, _t, _e in new] + there + gone:
        (backup / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / rel, backup / rel)
        manifest["changed"].append(rel)
    manifest["added"] = [rel for _src, rel in files if rel not in there]
    folders = {p.as_posix() for _src, rel in files for p in pathlib.PurePosixPath(rel).parents}
    manifest["folders"] = sorted((f for f in folders if not (root / f).exists()), key=len, reverse=True)
    (backup / "manifest.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    for rel in gone:
        (root / rel).unlink()
    for src, rel in files:
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, root / rel)
    for rel, text, encoding in new:
        write_text(root / rel, text, encoding)
    over = f" over an older version ({len(there)} of its files replaced, {len(gone)} deleted)" if older else ""
    print(f"applied{over}: {len(files) - len(there)} files added, {len(new)} files changed; backup in {backup}")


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
    for folder in (root / f for f in manifest.get("folders", ["art/homecity/WoL/Spanish", "art/homecity/WoL"])):      # those it made, if empty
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
    print(f"{PROPS}: {sum(f'<name>{p[0]}</name>' in text for p in OBJECTS + LOOKS + VEHICLES + WALKERS)} of "
          f"{len(OBJECTS + LOOKS + VEHICLES + WALKERS)} props")
    text, _ = read_text(root / PEOPLE)
    print(f"{PEOPLE}: {sum(f'<name>{p[0]}</name>' in text for p in VEHICLES + NEW_PEOPLE)} of {len(VEHICLES + NEW_PEOPLE)} units, "
          f"{sum(f'>{WESTERN}{new}.xml<' in text for _old, new in DRESSED.values())} of {len(DRESSED)} in new clothes")
    text, _ = read_text(root / LONDON)
    print(f"{LONDON}: {sum(f'<prop>{name}</prop>' in text for name in IN_LONDON[1])} of {len(IN_LONDON[1])} new people to unlock")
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
