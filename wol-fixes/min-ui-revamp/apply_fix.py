"""Installs the new minimized interface (WoL request #150) in a Wars of Liberty folder: the layouts of its panels, the
rows file of the DLL key `minUIStats`, the icons, and the cfg lines it needs.

    python apply_fix.py <WoL folder>              apply (a backup of every file it replaces goes to
                                                  <WoL folder>\\min-ui-revamp-backup\\ first)
    python apply_fix.py <WoL folder> --restore    put the backed-up files back, byte for byte, and delete the files
                                                  it added
    python apply_fix.py <WoL folder> --check      compare each file byte for byte with the pack, change nothing
    --force: also on a folder under steamapps, and over a layout that is not WoL's own
    --no-cfg (with any of them): leave every cfg file alone (for a program that writes the cfg itself)

What it writes (README.txt has the why):
- data\\*.xml: the layouts in this pack's data folder. Apply refuses, writing nothing, when one of them is neither
  WoL's own (originals.json) nor the pack's: another pack or a hand edit changed it;
- engine-ext\\minuirows.xml when the folder has an engine-ext folder (our dinput8.dll beside WoL's own uhc.dll), else
  data\\uhc\\minuirows.xml (our UHC.dll in place of WoL's);
- art\\...: the icons of this pack's art folder;
- data\\options.xml: a CheckBox field OptionLegacyMinUI, "Legacy UI", after "Enable Minimized UI" (UI Options): the other
  arrangement, off until the player ticks it. Only that field is written and taken out: what another tool added stays;
- engine-ext\\engine-ext.cfg (engine-ext folder) or else Startup\\wol.cfg: the lines of KEYS it lacks.
"""
import hashlib
import json
import pathlib
import re
import shutil
import sys

NO_CFG = "--no-cfg" in sys.argv


def not_cfg_or_kept(rel):
    """--restore with --no-cfg leaves a cfg file as it is, even one an earlier apply without it backed up."""
    return not (NO_CFG and str(rel).lower().endswith(".cfg"))


HERE = pathlib.Path(__file__).resolve().parent
BACKUP = "min-ui-revamp-backup"
FILES = {"data/uhc/minuirows.xml": "minuirows.xml"}  # target in the WoL folder -> source in this folder
for _folder, _kind in (("data", "*.xml"), ("art", "*.ddt")):
    for _p in sorted((HERE / _folder).rglob(_kind)):
        FILES[_p.relative_to(HERE).as_posix()] = _p.relative_to(HERE).as_posix()
WOL_CFG = "Startup/wol.cfg"
OPTIONS = "data/options.xml"
FIELD_NAME = "OptionLegacyMinUI"
AFTER = "OptionMinimizedUI"
FIELD = ("CheckBox", f"<name>{FIELD_NAME}</name>", "<label>Legacy UI</label>",
         "<tooltip>With the minimized UI: the resources stand beside the minimap, with the population and the home city over "
         "them, as they used to. Takes effect at once.</tooltip>")
MENU_LINE = "menuOptions legacyMinUI"
KEYS = ["minUIStats", "multiplierDecimals", "minUILayout", MENU_LINE] + [  # techGadgets: the resource bar without oil before the Great War
    f"techGadgets GreatWarizeALL SettlerCountDialog-{kind}Panel{culture}Min-postGW SettlerCountDialog-{kind}Panel{culture}Min-preGW"
    for kind in ("default", "advanced") for culture in ("Eur", "Asi", "Nat")]


def engine_ext(root):
    """Our dinput8.dll beside WoL's own uhc.dll (an engine-ext folder): it reads engine-ext\\engine-ext.cfg and its data
    files from engine-ext\\, never Startup\\wol.cfg or data\\uhc\\ (those are for our UHC.dll in place of WoL's)."""
    return (root / "engine-ext").is_dir()


def cfg_rel(root):
    return "engine-ext/engine-ext.cfg" if engine_ext(root) else WOL_CFG


def files(root):
    """FILES with the rows file where the DLL of this folder reads it."""
    if not engine_ext(root):
        return dict(FILES)
    return {("engine-ext/minuirows.xml" if rel == "data/uhc/minuirows.xml" else rel): src for rel, src in FILES.items()}


def edit_text(path, change):
    """The file with its text changed, its encoding and its line ends kept. False when the change is nothing."""
    raw = path.read_bytes()
    enc = "utf-16" if raw[:2] == b"\xff\xfe" else "utf-8-sig" if raw[:3] == b"\xef\xbb\xbf" else "latin-1"
    text = raw.decode(enc)
    new = change(text)
    if new != text:
        path.write_bytes(b"\xff\xfe" + new.encode("utf-16-le") if enc == "utf-16" else new.encode(enc))
    return new != text


def has_field(text):
    return re.search(r"<name>\s*%s\s*</name>" % FIELD_NAME, text, re.I) is not None


def add_field(text):
    """options.xml with the field after AFTER's, in that field's own indentation and line ends (with others the game
    leaves it out, without an error). As it is when it has the field, or has no AFTER."""
    m = re.search(r"<name>\s*%s\s*</name>" % AFTER, text, re.I)
    if m is None or has_field(text):
        return text
    start = text.rfind("\n", 0, text.rfind("<field>", 0, m.start())) + 1
    indent = re.match(r"[ \t]*", text[start:]).group(0)
    eol = text.index("\n", text.index("</field>", m.end())) + 1
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = [indent + "<field>"] + [indent + "\t" + line for line in FIELD] + [indent + "</field>"]
    return text[:eol] + newline.join(lines) + newline + text[eol:]


def take_field(text):
    m = re.search(r"<name>\s*%s\s*</name>" % FIELD_NAME, text, re.I)
    if m is None:
        return text
    start = text.rfind("\n", 0, text.rfind("<field>", 0, m.start())) + 1
    return text[:start] + text[text.index("\n", text.index("</field>", m.end())) + 1:]


def missing_keys(text):
    """The lines of KEYS a cfg lacks. A key with one line counts whatever its values; techGadgets needs each line, and
    menuOptions its key on any of its lines."""
    lines = [line.split("#")[0].split() for line in text.splitlines()]
    first = {line[0].lower() for line in lines if line}
    whole = {" ".join(line).lower() for line in lines}
    menu = {word.lower() for line in lines if line and line[0].lower() == "menuoptions" for word in line[1:]}
    return [k for k in KEYS if (k.split()[1].lower() not in menu if k == MENU_LINE else
                                k.lower() not in whole if " " in k else k.lower() not in first)]


def not_ours(root):
    """The layouts that are neither WoL's own nor the pack's (null in originals.json: WoL has none)."""
    originals = json.loads((HERE / "originals.json").read_text(encoding="utf-8"))["targets"]
    bad = []
    for rel, want in originals.items():
        target = root / rel
        have = hashlib.sha256(target.read_bytes()).hexdigest() if target.exists() else None
        if have != want and have != hashlib.sha256((HERE / rel).read_bytes()).hexdigest():
            bad.append(rel)
    return bad


def apply(root):
    backup = root / BACKUP
    if (backup / "manifest.json").exists():
        print(f"already applied ({backup} exists); run --restore first")
        return 1
    bad = [] if "--force" in sys.argv else not_ours(root)
    if bad:
        print("refused, nothing changed: these files are not WoL's own (another pack or a hand edit changed them; "
              "--force writes them anyway, with a backup):\n  " + "\n  ".join(bad))
        return 1
    manifest = {"changed": [], "added": []}
    for rel, src in files(root).items():
        target = root / rel
        if target.exists():
            (backup / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(target, backup / rel)
            manifest["changed"].append(rel)
        else:
            manifest["added"].append(rel)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(HERE / src, target)
        print(f"wrote {rel}")
    options = root / OPTIONS
    if options.exists() and edit_text(options, add_field):
        manifest["field"] = True
        print(f"{OPTIONS}: the Legacy UI check box, after {AFTER}")
    elif not options.exists() or not has_field(options.read_text("latin-1")):
        print(f"{OPTIONS}: no {AFTER} field, so no Legacy UI check box")
    CFG = cfg_rel(root)
    cfg = root / CFG
    text = cfg.read_bytes().decode("latin-1") if cfg.exists() else ""
    keys = [] if NO_CFG else missing_keys(text)
    if keys:
        if cfg.exists():
            (backup / CFG).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(cfg, backup / CFG)
            manifest["changed"].append(CFG)
        else:
            manifest["added"].append(CFG)
        newline = "\r\n" if "\r\n" in text or not text else "\n"
        cfg.write_bytes((text + ("" if text.endswith(("\n", "\r")) or not text else newline) + newline.join(keys) + newline)
                        .encode("latin-1"))
        print(f"added {len(keys)} lines to {CFG}")
    backup.mkdir(exist_ok=True)
    (backup / "manifest.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    print(f"done; backup in {backup}")
    return 0


def restore(root):
    backup = root / BACKUP
    manifest_path = backup / "manifest.json"
    if not manifest_path.exists():
        print(f"nothing to restore ({manifest_path} not found)")
        return 1
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    for rel in filter(not_cfg_or_kept, manifest["added"]):
        (root / rel).unlink(missing_ok=True)
        print(f"deleted {rel}")
    for rel in filter(not_cfg_or_kept, manifest["changed"]):
        shutil.copy2(backup / rel, root / rel)
        print(f"restored {rel}")
    if manifest.get("field") and (root / OPTIONS).exists() and edit_text(root / OPTIONS, take_field):
        print(f"{OPTIONS}: the Legacy UI check box taken out")
    shutil.rmtree(backup)
    return 0


def check(root):
    for rel, src in files(root).items():
        target = root / rel
        state = "missing" if not target.exists() else (
            "applied" if target.read_bytes() == (HERE / src).read_bytes() else "differs")
        print(f"{state:8} {rel}")
    options = root / OPTIONS
    print(f"{'applied' if options.exists() and has_field(options.read_text('latin-1')) else 'missing':8} {OPTIONS}: {FIELD_NAME}")
    CFG = cfg_rel(root)
    cfg = root / CFG
    if not NO_CFG:
        lacks = missing_keys(cfg.read_bytes().decode("latin-1") if cfg.exists() else "")
        for key in KEYS:
            print(f"{'missing' if key in lacks else 'applied':8} {CFG}: {key}")
    print(f"backup: {'yes' if (root / BACKUP / 'manifest.json').exists() else 'no'}")
    return 0


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 1:
        print(__doc__)
        return 2
    root = pathlib.Path(args[0]).resolve()
    if "steamapps" in str(root).lower() and "--force" not in sys.argv:
        print("refused: a folder under steamapps (add --force if you mean it)")
        return 2
    if not (root / WOL_CFG).exists():
        print(f"not a WoL folder: {root / WOL_CFG} not found")
        return 2
    if "--restore" in sys.argv:
        return restore(root)
    if "--check" in sys.argv:
        return check(root)
    return apply(root)


if __name__ == "__main__":
    sys.exit(main())
