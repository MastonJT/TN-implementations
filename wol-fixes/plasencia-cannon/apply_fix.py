"""Install the Plasencia mountain gun's art, animations and tactics in a Wars of Liberty test copy."""
import argparse
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import sys
import tempfile


HERE = Path(__file__).resolve().parent
FILES = HERE / "files"
BACKUP = "plasencia-cannon-backup"
EXT_CFG = "engine-ext/engine-ext.cfg"
UNIT = "IMPlasenciaCannon"
# Each key line, and how many of its first words say what it is for: the same words with other values are the team's own and
# stop the pack. 0: a key that lists its units, so any line of it that has this one will do.
LINES = (
    ("moveStartAnimation IMPlasenciaCannon Bombard Bombard_push_start Bombard_push_stop combat Bombard_push_hurry blend", 2),
    ("keepModeChange IMPlasenciaCannon", 0),
    ("hitchBehind IMPlasenciaCannon 1.74 Bombard_lay", 2),
    ("towBend IMPlasenciaCannon", 0),
    ("fadeAttached IMPlasenciaCannon Bombard_unlimber Bone_mule 1 0 0.90 1.60", 4),
    ("fadeAttached IMPlasenciaCannon Bombard_lay Bone_mule 1 0 0.90 1.60", 4),
    ("fadeAttached IMPlasenciaCannon Bombard_limber Bone_mule 0 1 0.20 0.85", 4),
    ("modeCheer", 1),
)
# Lines earlier versions of the pack wrote and this one does not want: the gun turns on the spot and stands as close as the
# falconet does since 2026-12-31. A line of the file goes only when it says exactly this: one that lists other units too, or
# has other values, is the team's own and stays.
OLD_LINES = ("groupKeepsPace IMPlasenciaCannon inTow 2.5 2.1", "towTurn IMPlasenciaCannon 70 1.2")
PROTO = "data/protoy.xml"
TACTICS = "data/tactics/plasencia500.tactics"
OLD_ROF, NEW_ROF = 5.0, 6.0          # the culverin's; the shot and the reload are made for it
SPEEDS = {"MaxVelocity": (3.0, 4.0), "MaxRunVelocity": (5.0, 6.0)}  # the falconet's; its steps are made for them
OLD_TACTICS, NEW_TACTICS = "dynamitecannon.tactics", "plasencia500.tactics"


def encoding(raw):
    for bom, codec in ((b"\xff\xfe", "utf-16-le"), (b"\xfe\xff", "utf-16-be"),
                       (b"\xef\xbb\xbf", "utf-8")):
        if raw.startswith(bom):
            return bom, codec
    return b"", "utf-8"


def edit_xml(path, edit):
    raw = path.read_bytes()
    bom, codec = encoding(raw)
    text = raw[len(bom):].decode(codec)
    return bom + edit(text, "\r\n" if "\r\n" in text else "\n").encode(codec)


def set_unit(text, newline):
    """The unit's <Tactics> line pointed at the pack's file and its <ROF> made the culverin's and its speed the
    falconet's, unless the team has given it others since; every other byte of the table is kept."""
    units = list(re.finditer(rf'<Unit\b[^>]*\bname\s*=\s*"{UNIT}"[^>]*>.*?</Unit>', text, re.S | re.I))
    if len(units) != 1:
        raise ValueError(f"{PROTO} has {len(units)} units named {UNIT}; the pack needs exactly one")
    block = units[0].group()
    lines = re.findall(r"<Tactics>([^<]*)</Tactics>", block)
    if len(lines) != 1:
        raise ValueError(f"{UNIT} has {len(lines)} Tactics lines in {PROTO}")
    if lines[0].strip().lower() not in (OLD_TACTICS, NEW_TACTICS):
        raise ValueError(f"{UNIT} uses {lines[0].strip()} in {PROTO}, not {OLD_TACTICS}")
    block = block.replace(f"<Tactics>{lines[0]}</Tactics>", f"<Tactics>{NEW_TACTICS}</Tactics>")
    block = re.sub(r"(<ROF>)([^<]*)(</ROF>)", lambda m: f"{m[1]}{NEW_ROF:.6f}{m[3]}" if float(m[2]) == OLD_ROF else m[0], block)
    for tag, (old, new) in SPEEDS.items():
        block = re.sub(rf"(<{tag}>)([^<]*)(</{tag}>)", lambda m: f"{m[1]}{new:.4f}{m[3]}" if float(m[2]) == old else m[0], block)
    return text[:units[0].start()] + block + text[units[0].end():]


def desired_files(root):
    desired = {PROTO: edit_xml(root / PROTO, set_unit)}
    for path in sorted(FILES.rglob("*")):
        if path.is_file():
            rel = path.relative_to(FILES).as_posix()
            data = path.read_bytes()
            if (root / rel).exists() and (root / rel).read_bytes() != data:
                raise ValueError(f"{rel} already exists with different data")
            desired[rel] = data
    # Loose XML must win over any previously compiled copies.
    for rel in (PROTO, TACTICS):
        desired[rel + ".xmb"] = None
    return desired


def read_optional(path):
    return path.read_bytes() if path.is_file() else None


def plan_cfg(root, managed):
    rel = EXT_CFG if managed or (root / "engine-ext").is_dir() else "Startup/wol.cfg"
    old = read_optional(root / rel) or b""
    says = lambda line: re.split("//|#", line, maxsplit=1)[0].replace("=", " ", 1).lower().split()
    gone = [line.lower().split() for line in OLD_LINES]
    text = "".join(line for line in old.decode("latin-1").splitlines(keepends=True) if says(line) not in gone)
    there = [says(line) for line in text.splitlines()]
    missing = []
    for line, own in LINES:
        ours = line.lower().split()
        same = [w for w in there if w[:max(own, 1)] == ours[:max(own, 1)] and (own or UNIT.lower() in w[1:])]
        if own and any(w != ours for w in same):
            raise ValueError(f"{rel} already sets {' '.join(line.split()[:own])} with different arguments")
        if not same:
            missing.append(line)
    if not missing:
        return rel, text.encode("latin-1")
    newline = "\r\n" if "\r\n" in text or not text else "\n"
    return rel, (text.rstrip("\r\n") + (newline if text else "") + newline.join(missing) + newline).encode("latin-1")


def write_atomic(path, data):
    fd, name = tempfile.mkstemp(prefix=".pc-", dir=path.parent)
    tmp = Path(name)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(data)
        os.replace(tmp, path)
    finally:
        tmp.unlink(missing_ok=True)


def restore(root, backup, no_cfg=False):
    common = runpy.run_path(str(HERE.parent / "_common/zipfix.py"))
    path = backup / "manifest.json"
    if no_cfg and path.is_file():
        manifest = json.loads(path.read_text(encoding="utf-8"))
        groups = ("changed", "added", "removed")
        cfgs = {EXT_CFG, "Startup/wol.cfg"}
        if any(cfgs.intersection(manifest[key]) for key in groups):
            for key in groups:
                manifest[key] = [rel for rel in manifest[key] if rel not in cfgs]
            path = backup / "restore-without-cfg.json"
            write_atomic(path, json.dumps(manifest).encode("utf-8"))
    return common["restore"](root, backup, path)


def apply(root, backup, desired):
    before = {rel: read_optional(root / rel) for rel in desired}
    changed = {rel: data for rel, data in desired.items() if data != before[rel]}
    manifest = {"changed": [], "added": [], "removed": [], "folders": []}
    backup.mkdir()
    try:
        for rel, data in changed.items():
            original = before[rel]
            if original is None:
                manifest["added"].append(rel)
                parent = (root / rel).parent
                while not parent.exists():
                    folder = parent.relative_to(root).as_posix()
                    if folder not in manifest["folders"]:
                        manifest["folders"].append(folder)
                    parent = parent.parent
            else:
                saved = backup / rel
                saved.parent.mkdir(parents=True, exist_ok=True)
                saved.write_bytes(original)
                manifest["removed" if data is None else "changed"].append(rel)
        write_atomic(backup / "manifest.json", json.dumps(manifest, indent=1).encode("utf-8"))
    except Exception:
        shutil.rmtree(backup)
        raise
    try:
        for rel, data in changed.items():
            dst = root / rel
            if data is None:
                dst.unlink()
            else:
                dst.parent.mkdir(parents=True, exist_ok=True)
                write_atomic(dst, data)
    except OSError:
        restore(root, backup)
        raise
    print(f"applied Plasencia cannon; {len(changed)} files changed, backup in {backup}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--force", action="store_true")
    parser.add_argument("--no-cfg", action="store_true")
    operation = parser.add_mutually_exclusive_group()
    operation.add_argument("--check", action="store_true")
    operation.add_argument("--restore", action="store_true")
    args = parser.parse_args()
    root = args.folder.resolve()
    if any(part.lower() == "steamapps" for part in root.parts) and not args.force:
        raise ValueError("this is a Steam folder; work on a copy, or add --force")
    backup = root / BACKUP
    if args.restore:
        return restore(root, backup, no_cfg=args.no_cfg)
    if backup.exists() and not args.check:
        raise ValueError("already applied; run --restore first")
    desired = desired_files(root)
    if not args.no_cfg or not args.check:
        cfg = plan_cfg(root, managed=args.no_cfg)
        if not args.no_cfg:
            desired[cfg[0]] = cfg[1]
    if args.check:
        done = all(read_optional(root / rel) == data for rel, data in desired.items())
        print("Plasencia cannon: " + ("applied" if done else "not applied"))
        return 0 if done else 1
    apply(root, backup, desired)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError) as error:
        sys.exit(f"apply_fix: {error}")
