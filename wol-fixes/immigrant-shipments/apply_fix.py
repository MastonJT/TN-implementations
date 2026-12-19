"""Sets up Wars of Liberty's immigrant colonies for the DLL key `researchLimit`: each unit shipment of a colony (its
IMShip* techs) can be sent once for every age-up the player took with that immigrant, from the age the unit is
unlocked in; a card that ships the colony gives at least one; the button shows the shipments left.

    python apply_fix.py <WoL folder>                apply (a backup of every file it changes goes to
                                                    <WoL folder>\\immigrant-shipments-backup\\ first)
    python apply_fix.py <WoL folder> --check        say what is applied, change nothing
    python apply_fix.py <WoL folder> --restore      put the backed-up files back
    python apply_fix.py <WoL folder> --dry-run      print what it would add, change nothing
    (a folder under steamapps is refused unless --force is given)
    --no-cfg (with any of them): leave every cfg file alone: the key is neither written nor backed up, --restore
    puts no cfg back and --check does not report it (for a program that writes the cfg itself)

What it changes (README.txt has the why), all read from the data, nothing by name but Mexico's San Patricio:
- data\\techtreey.xml:
  - the colonies: every unit of protoy.xml whose name ends in "Colony" and that has <Tech> rows named IMShip*; a
    shipment is such a tech that is not YPInfiniteTech (the Uruguayan copies stay infinite). Its age is the age
    of its TechStatus Active prerequisite (Colonialize II, Fortressize III, Industrialize IV, Imperialize V);
  - each shipment gets <Flag>ShowResearchLimit</Flag> (its button shows the shipments left);
  - each age-up (<Flag>AgeUpgrade</Flag> and a SetAge effect) of an immigrant gets one ResearchLimit effect
    (Absolute, 1) per shipment of that immigrant's colony whose age is at or below the age it reaches. The
    immigrant of an age-up: the colony that the wagons and workers it ships build or train, shared by the other
    age-ups of its wave name (LAItalianII, LAItalianIIIA, ... are the Italians, also those that ship no wagon);
  - each home city card (<Flag>HomeCity</Flag>) that ships a colony's wagon gets one ResearchLimit effect
    (Assign, 1: at least one) per shipment of that colony;
  - Age0Mexican: after its TechStatus active of AALatinAmericanStandardStartingTechs, IMShipSanPatricio
    unobtainable and IMShipSanPatricioUruguay obtainable, as Age0Uruguayans does: Mexico's San Patricio is
    the infinite one;
- engine-ext\\engine-ext.cfg when the folder has an engine-ext folder (our dinput8.dll beside WoL's own uhc.dll),
  else Startup\\wol.cfg (our UHC.dll in place of WoL's): the line `researchLimit` when the file has none.
Every line it adds carries the comment <!-- researchLimit -->, so --check finds them and a second apply adds none.
"""
import pathlib
import re
import shutil
import sys

NO_CFG = "--no-cfg" in sys.argv

BACKUP = "immigrant-shipments-backup"
TECHTREE = "data/techtreey.xml"
PROTO = "data/protoy.xml"
KEY = "researchLimit"
MARK = "<!-- researchLimit -->"
ADDED = "added.txt"  # in the backup: the files apply made (a cfg that was not there), deleted by --restore
FLAG = "ShowResearchLimit"
AGE_TECHS = {"colonialize": 1, "fortressize": 2, "industrialize": 3, "imperialize": 4}
MEXICO = "Age0Mexican"
MEXICO_AFTER = "AALatinAmericanStandardStartingTechs"
MEXICO_SWAP = (("unobtainable", "IMShipSanPatricio"), ("obtainable", "IMShipSanPatricioUruguay"))


def not_cfg_or_kept(rel):
    """--restore with --no-cfg leaves a cfg file as it is, even one an earlier apply without it backed up."""
    return not (NO_CFG and str(rel).lower().endswith(".cfg"))


def cfg_rel(root):
    return "engine-ext/engine-ext.cfg" if (root / "engine-ext").is_dir() else "Startup/wol.cfg"


# --- files ------------------------------------------------------------------------------------------------------

def read_text(path):
    raw = path.read_bytes()
    if raw[:2] == b"\xff\xfe":
        return raw[2:].decode("utf-16-le"), "utf-16"
    if raw[:3] == b"\xef\xbb\xbf":
        return raw[3:].decode("utf-8"), "utf-8-sig"
    try:
        return raw.decode("utf-8"), "utf-8"
    except UnicodeDecodeError:
        return raw.decode("cp1252"), "cp1252"


def write_text(path, text, encoding):
    if encoding == "utf-16":
        path.write_bytes(b"\xff\xfe" + text.encode("utf-16-le"))
    elif encoding == "utf-8-sig":
        path.write_bytes(b"\xef\xbb\xbf" + text.encode("utf-8"))
    else:
        path.write_bytes(text.encode(encoding))


def backup(root, rel):
    src = root / rel
    dst = root / BACKUP / rel
    if src.exists() and not dst.exists():
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)


# --- reading the data -------------------------------------------------------------------------------------------

TECH_RE = re.compile(r"(<Tech\s+name\s*=\s*['\"]([^'\"]+)['\"][^>]*>)(.*?)(</Tech>)", re.S)
COMMENT_RE = re.compile(r"<!--.*?-->", re.S)
UNIT_RE = re.compile(r"<Unit\s+id\s*=\s*['\"]\d+['\"]\s+name\s*=\s*['\"]([^'\"]+)['\"][^>]*>(.*?)</Unit>", re.S)


def live_techs(text):
    """The <Tech> matches outside XML comments: a marker written inside a comment would close it."""
    spans = [m.span() for m in COMMENT_RE.finditer(text)]
    return [m for m in TECH_RE.finditer(text) if not any(a < m.start() < b for a, b in spans)]


def flags(body):
    return {f.lower() for f in re.findall(r"<Flag>\s*(\w+)\s*</Flag>", body)}


def shipped_units(body):
    """The units a tech ships: its FreeHomeCityUnit effects (also ...IfTechObtainable) and their unittype."""
    out = []
    for m in re.finditer(r"<Effect\b[^>]*>", body):
        tag = m.group(0)
        if re.search(r"subtype\s*=\s*['\"]FreeHomeCityUnit", tag, re.I):
            unit = re.search(r"unittype\s*=\s*['\"](\w+)['\"]", tag)
            if unit:
                out.append(unit.group(1))
    return out


def read_data(proto_text, tree_text):
    techs = {m.group(2): m.group(3) for m in live_techs(tree_text)}
    units = dict(UNIT_RE.findall(proto_text))
    # Colonies and their shipments.
    colonies = {}
    for name, body in units.items():
        if not name.endswith("Colony"):
            continue
        rows = [t.strip() for t in re.findall(r"<Tech\b[^>]*>([^<]+)</Tech>", body)]
        ships = [t for t in rows if t.startswith("IMShip") and t in techs and "ypinfinitetech" not in flags(techs[t])]
        if ships:
            colonies[name] = list(dict.fromkeys(ships))
    # The units that build or train each colony (its wagons and workers).
    builders = {}
    for name, body in units.items():
        for colony in colonies:
            if re.search(rf"<(?:Train|Build)\b[^>]*>\s*{re.escape(colony)}\s*<", body):
                builders.setdefault(name, set()).add(colony)
    # Each shipment's age.
    ages = {}
    for ships in colonies.values():
        for ship in ships:
            age = 0
            for pre in re.findall(r"<TechStatus\s+status\s*=\s*['\"]Active['\"]\s*>\s*(\w+)\s*<", techs[ship], re.I):
                age = max(age, AGE_TECHS.get(pre.lower(), 0))
            ages[ship] = age
    return techs, colonies, builders, ages


WAVE_RE = re.compile(r"^(.+?)(?:II|III|IV|V)[A-Z]?$")


def plan(techs, colonies, builders, ages):
    """[(tech, [effect lines], note)] for the age-ups and cards, and the shipments to flag."""
    # Age-ups: reached age and the colonies their own shipments name.
    ageups = {}
    for name, body in techs.items():
        f = flags(body)
        set_age = re.search(r"<Effect\s+type\s*=\s*['\"]SetAge['\"]\s*>\s*Age(\d)\s*<", body, re.I)
        if "ageupgrade" not in f or not set_age:
            continue
        own = set()
        for unit in shipped_units(body):
            own |= builders.get(unit, set())
        ageups[name] = (int(set_age.group(1)), own)
    waves = {}
    for name, (_, own) in ageups.items():
        wave = WAVE_RE.match(name)
        if wave and own:
            waves.setdefault(wave.group(1), set()).update(own)
    out = []
    for name, (reached, own) in sorted(ageups.items()):
        wave = WAVE_RE.match(name)
        cols = own or (waves.get(wave.group(1), set()) if wave else set())
        if not cols:
            continue
        if len(cols) > 1:
            print(f"note: {name} ships more than one colony: {', '.join(sorted(cols))}")
        lines = []
        for colony in sorted(cols):
            for ship in colonies[colony]:
                if ages[ship] <= reached:
                    lines.append(effect(ship, "Absolute"))
        if lines:
            out.append((name, lines, f"age {reached + 1}, {', '.join(sorted(cols))}"))
    for name, body in sorted(techs.items()):
        if "homecity" not in flags(body):
            continue
        cols = set()
        for unit in shipped_units(body):
            cols |= builders.get(unit, set())
        if not cols:
            continue
        lines = [effect(ship, "Assign") for colony in sorted(cols) for ship in colonies[colony]]
        out.append((name, lines, f"card, {', '.join(sorted(cols))}"))
    ships = sorted({s for v in colonies.values() for s in v})
    return out, ships


def effect(tech, relativity):
    return (f"<Effect type ='Data' amount ='1.00' subtype ='ResearchLimit' relativity ='{relativity}'>"
            f"<Target type ='Tech'>{tech}</Target></Effect>")


# --- writing ----------------------------------------------------------------------------------------------------

def edit_tree(text, additions, ships):
    """The techtree with the lines added; counts of what was added."""
    by_tech = {name: lines for name, lines, _ in additions}
    counts = {"effects": 0, "flags": 0, "mexico": 0}
    live = {m.start() for m in live_techs(text)}

    def one(m):
        if m.start() not in live:
            return m.group(0)
        head, name, body, tail = m.group(1), m.group(2), m.group(3), m.group(4)
        if MARK in body:
            return m.group(0)
        nl_m = re.search(r"(\r?\n)([ \t]*)<", body)
        nl, indent = (nl_m.group(1), nl_m.group(2)) if nl_m else ("\r\n", "\t\t")
        new = body
        if name in ships:
            flag = re.search(r"(\r?\n)([ \t]*)<Flag>", new)
            pos = flag.start() if flag else (re.search(r"(\r?\n)([ \t]*)<Effects>", new) or nl_m).start()
            new = new[:pos] + f"{nl}{indent}<Flag>{FLAG}</Flag> {MARK}" + new[pos:]
            counts["flags"] += 1
        lines = list(by_tech.get(name, []))
        if name == MEXICO:
            lines_mex = [f"<Effect type ='TechStatus' status ='{s}'>{t}</Effect>" for s, t in MEXICO_SWAP]
            after = re.search(rf"<Effect\b[^>]*status\s*=\s*['\"]active['\"][^>]*>\s*{MEXICO_AFTER}\s*</Effect>",
                              new, re.I)
            if after:
                eff_indent = re.search(r"([ \t]*)$", new[:after.start()]).group(1)
                add = "".join(f"{nl}{eff_indent}{line} {MARK}" for line in lines_mex)
                new = new[:after.end()] + add + new[after.end():]
                counts["mexico"] += 1
            else:
                print(f"note: {MEXICO} has no TechStatus active {MEXICO_AFTER}; San Patricio left as it is")
        if lines:
            close = new.rfind("</Effects>")
            if close < 0:
                print(f"note: {name} has no <Effects>; skipped")
            else:
                eff_indent = indent + "\t"
                add = "".join(f"{nl}{eff_indent}{line} {MARK}" for line in lines)
                # Before the line break that ends the last effect's line, so no byte of WoL's changes.
                pos = new.rfind("\n", 0, close)
                if pos < 0 or new[pos + 1:close].strip(" \t"):
                    new = new[:close] + add.lstrip("\r\n") + nl + indent + new[close:]
                else:
                    pos -= 1 if pos > 0 and new[pos - 1] == "\r" else 0
                    new = new[:pos] + add + new[pos:]
                counts["effects"] += len(lines)
        return head + new + tail

    return TECH_RE.sub(one, text), counts


# --- main -------------------------------------------------------------------------------------------------------

def load(root):
    proto, _ = read_text(root / PROTO)
    tree, enc = read_text(root / TECHTREE)
    techs, colonies, builders, ages = read_data(proto, tree)
    additions, ships = plan(techs, colonies, builders, ages)
    return tree, enc, colonies, ages, additions, ships


def report(colonies, ages, additions):
    names = {0: "I", 1: "II", 2: "III", 3: "IV", 4: "V"}
    for colony, ships in sorted(colonies.items()):
        print(f"{colony}: " + ", ".join(f"{s} (age {names[ages[s]]})" for s in ships))
    for name, lines, note in additions:
        print(f"  {name} ({note}): {len(lines)} ResearchLimit effects")


def apply(root, dry_run):
    tree, enc, colonies, ages, additions, ships = load(root)
    if dry_run:
        report(colonies, ages, additions)
        return
    if not ships:
        sys.exit("apply_fix: no immigrant colony of this data has IMShip* shipments (they came to WoL's data by "
                 "2026-12-09): nothing changed")
    new_tree, counts = edit_tree(tree, additions, set(ships))
    if new_tree != tree:
        backup(root, TECHTREE)
        write_text(root / TECHTREE, new_tree, enc)
    print(f"{TECHTREE}: {counts['effects']} ResearchLimit effects in {len(additions)} techs, "
          f"{counts['flags']} shipments flagged {FLAG}, Mexico's San Patricio swap: {counts['mexico']}"
          if new_tree != tree else f"{TECHTREE}: already applied")
    cfg_r = cfg_rel(root)
    cfg_path = root / cfg_r
    if NO_CFG:
        pass
    elif cfg_path.exists():
        cfg, cenc = read_text(cfg_path)
        if not re.search(rf"^\s*{KEY}\b", cfg, re.I | re.M):
            backup(root, cfg_r)
            nl = "\r\n" if "\r\n" in cfg else "\n"
            write_text(cfg_path, cfg.rstrip("\r\n") + nl + KEY + nl, cenc)
            print(f"{cfg_r}: added the line {KEY}")
    else:
        (root / BACKUP).mkdir(parents=True, exist_ok=True)
        with open(root / BACKUP / ADDED, "a", encoding="utf-8") as f:
            f.write(cfg_r + "\n")
        cfg_path.parent.mkdir(parents=True, exist_ok=True)
        write_text(cfg_path, KEY + "\r\n", "utf-8")
        print(f"{cfg_r}: new, with the line {KEY}")


def check(root):
    tree, _ = read_text(root / TECHTREE)
    effects = len(re.findall(r"subtype ='ResearchLimit'[^\n]*" + re.escape(MARK), tree))
    flagged = len(re.findall(rf"<Flag>{FLAG}</Flag> " + re.escape(MARK), tree))
    print(f"{TECHTREE}: {'applied' if effects else 'not applied'} ({effects} ResearchLimit effects, "
          f"{flagged} shipments flagged)")
    if not NO_CFG:
        cfg = root / cfg_rel(root)
        text = read_text(cfg)[0] if cfg.exists() else ""
        has = re.search(rf"^\s*{KEY}\b", text, re.I | re.M)
        print(f"{cfg_rel(root)}: {'present' if has else 'missing'} {KEY}")


def restore(root):
    saved = root / BACKUP
    if not saved.exists():
        print("nothing to restore")
        return
    added = saved / ADDED
    if added.exists():
        for rel in filter(not_cfg_or_kept, added.read_text(encoding="utf-8").split()):
            (root / rel).unlink(missing_ok=True)
            print(f"deleted {rel}")
        added.unlink()
    for path in sorted(saved.rglob("*")):
        if path.is_file() and not_cfg_or_kept(path):
            rel = path.relative_to(saved)
            shutil.copy2(path, root / rel)
            print(f"restored {rel.as_posix()}")
    shutil.rmtree(saved)


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    if len(args) != 1:
        sys.exit(__doc__)
    root = pathlib.Path(args[0])
    if not (root / TECHTREE).exists() or not (root / PROTO).exists():
        sys.exit(f"apply_fix: {root}: no {TECHTREE} or {PROTO}")
    if "steamapps" in str(root.resolve()).lower() and "--force" not in argv:
        sys.exit("apply_fix: refusing a folder under steamapps (pass --force to allow it)")
    if "--restore" in argv:
        restore(root)
    elif "--check" in argv:
        check(root)
    else:
        apply(root, "--dry-run" in argv)


if __name__ == "__main__":
    main(sys.argv[1:])
