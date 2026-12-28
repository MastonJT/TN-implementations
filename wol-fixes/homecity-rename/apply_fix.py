"""Adds the rename dialog of the Home City screen to Wars of Liberty, for the DLL key `homeCityRename`: a button in the
home city options panel opens it, and it changes the names of the home city and its heroes.

    python apply_fix.py <WoL folder>              apply (a backup of every file it changes goes to
                                                  <WoL folder>\\homecity-rename-backup\\ first)
    python apply_fix.py <WoL folder> --restore    take the files out again and put the backed-up ones back
    python apply_fix.py <WoL folder> --check      say what is applied, change nothing
    (a folder under steamapps is refused unless --force is given)
    --no-cfg (with any of them): leave every cfg file alone: the line is neither written nor backed up, --restore
    puts no cfg back and --check does not report it (for a program that writes the cfg itself)

What it changes (README.txt has the why):
- data\\uiHomeCityRename.xml and data\\uiHomeCityRenameButton.xml: two new layouts, the dialog and its button. No file of
  the game or of WoL is changed;
- engine-ext\\engine-ext.cfg when the folder has an engine-ext folder (our dinput8.dll beside WoL's own uhc.dll), else
  Startup\\wol.cfg (our UHC.dll in place of WoL's): a line `homeCityRename` when the file has none.
"""
import json
import pathlib
import re
import shutil
import sys

NO_CFG = "--no-cfg" in sys.argv
HERE = pathlib.Path(__file__).resolve().parent
BACKUP = "homecity-rename-backup"
FILES = ["data/uiHomeCityRename.xml", "data/uiHomeCityRenameButton.xml"]
KEY = "homeCityRename"


def cfg_rel(root):
    """The cfg the key goes in: engine-ext\\engine-ext.cfg when the folder has an engine-ext folder (our dinput8.dll
    beside WoL's own uhc.dll), else Startup\\wol.cfg (our UHC.dll in place of WoL's)."""
    return "engine-ext/engine-ext.cfg" if (root / "engine-ext").is_dir() else "Startup/wol.cfg"


def read_text(path):
    raw = path.read_bytes()
    if raw[:2] == b"\xff\xfe":
        return raw[2:].decode("utf-16-le"), "utf-16"
    if raw[:3] == b"\xef\xbb\xbf":
        return raw[3:].decode("utf-8", errors="surrogateescape"), "utf-8-sig"
    return raw.decode("utf-8", errors="surrogateescape"), "utf-8"


def write_text(path, text, encoding):
    if encoding == "utf-16":
        path.write_bytes(b"\xff\xfe" + text.encode("utf-16-le"))
    else:
        bom = b"\xef\xbb\xbf" if encoding == "utf-8-sig" else b""
        path.write_bytes(bom + text.encode("utf-8", errors="surrogateescape"))


def has_key(text):
    return re.search(rf"(?im)^[ \t]*{KEY}\b", text) is not None


def apply(root):
    backup = root / BACKUP
    if (backup / "manifest.json").exists():
        sys.exit(f"apply_fix: already applied ({backup} exists); run --restore first")
    if not (root / "data").is_dir():
        sys.exit(f"apply_fix: {root / 'data'} is missing: is this a Wars of Liberty folder?")
    backup.mkdir(exist_ok=True)
    manifest = {"changed": [], "added": []}
    rel = cfg_rel(root)
    for name in FILES + ([] if NO_CFG else [rel]):
        if (root / name).exists():
            (backup / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(root / name, backup / name)
            manifest["changed"].append(name)
        else:
            manifest["added"].append(name)
    # The manifest goes first: --restore can then undo an apply that stopped half way.
    (backup / "manifest.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    for name in FILES:
        shutil.copyfile(HERE / "files" / name, root / name)
        print(f"{name}: written")
    if not NO_CFG:
        path = root / rel
        cfg, encoding = read_text(path) if path.exists() else ("", "utf-8")
        if has_key(cfg):
            print(f"{rel}: has a {KEY} line already")
        else:
            newline = "\r\n" if "\r\n" in cfg or not cfg else "\n"
            path.parent.mkdir(parents=True, exist_ok=True)
            write_text(path, (cfg.rstrip("\r\n") + newline if cfg else "") + KEY + newline, encoding)
            print(f"{rel}: added `{KEY}`")
    print(f"applied; backup in {backup}")


def restore(root):
    backup = root / BACKUP
    if not (backup / "manifest.json").exists():
        sys.exit(f"apply_fix: no backup at {backup}")
    manifest = json.loads((backup / "manifest.json").read_text(encoding="utf-8"))

    def kept(name):  # --restore with --no-cfg leaves a cfg as it is, even one an apply without it backed up
        return NO_CFG and name.lower().endswith(".cfg")

    for name in manifest["added"]:
        if not kept(name):
            (root / name).unlink(missing_ok=True)
    for name in manifest["changed"]:
        if not kept(name):
            shutil.copy2(backup / name, root / name)
    shutil.rmtree(backup)
    print("restored")


def check(root):
    for name in FILES:
        path = root / name
        state = "missing" if not path.is_file() else (
            "present" if path.read_bytes() == (HERE / "files" / name).read_bytes() else "present, changed by hand")
        print(f"{name}: {state}")
    if NO_CFG:
        return
    rel = cfg_rel(root)
    cfg = read_text(root / rel)[0] if (root / rel).exists() else ""
    print(f"{rel}: {'a' if has_key(cfg) else 'no'} {KEY} line")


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
