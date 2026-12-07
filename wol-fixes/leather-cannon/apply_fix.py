"""Install the Cuban Leather Cannon in a Wars of Liberty test copy."""
import argparse
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import sys
import tempfile
import xml.etree.ElementTree as ET


HERE = Path(__file__).resolve().parent
FILES = HERE / "files"
BACKUP = "leather-cannon-backup"
EXT_CFG = "engine-ext/engine-ext.cfg"
KEY = "moveStartAnimation LeatherCannon Bombard Bombard_push_start Bombard_push_stop"
PROTO = "data/protoy.xml"
STRINGS = "data/stringtabley.xml"
TACTICS = "data/tactics/leather_cannon.tactics"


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


def fingerprint(node):
    return node.tag, node.attrib, (node.text or "").strip(), tuple(fingerprint(child) for child in node)


def insert_entries(text, tag, nodes, newline, indent):
    if not nodes:
        return text
    closing = list(re.finditer(rf"(?m)^[ \t]*</{tag}>", text))
    if len(closing) != 1:
        raise ValueError(f"could not locate the closing {tag} element")
    insertion = "".join(indent + ET.tostring(node, encoding="unicode").strip().replace("\n", newline)
                        + newline for node in nodes)
    i = closing[0].start()
    return text[:i] + insertion + text[i:]


def merge_protos(text, newline):
    root = ET.fromstring(text)
    current = root.findall("Unit")
    ids = {item.get("id") for item in current}
    dbids = {item.findtext("DBID") for item in current}
    pending = []
    for new in ET.parse(FILES / "data/merge/leather-cannon-protos.xml").getroot():
        name = new.attrib["name"]
        old = [item for item in current if item.get("name", "").casefold() == name.casefold()]
        if old:
            if len(old) != 1 or fingerprint(old[0]) != fingerprint(new):
                raise ValueError(f"{name} already exists with different data in {PROTO}")
        elif new.get("id") in ids or new.findtext("DBID") in dbids:
            raise ValueError(f"{name} has an occupied ID or DBID in {PROTO}")
        else:
            pending.append(new)
    return insert_entries(text, "Proto", pending, newline, "\t")


def merge_strings(text, newline):
    rows = ET.parse(FILES / "data/merge/leather-cannon-strings-en.xml").getroot()
    table = ET.fromstring(text)
    if not table.findall("Language"):
        raise ValueError("the string table has no Language elements")
    names = {row.attrib["_locID"]: (row.text or "").strip() for row in rows}
    legacy = [row for row in table.findall("String") if row.get("_locID") in names]
    if legacy:
        for row in legacy:
            key = row.attrib["_locID"]
            if (row.text or "").strip() != names[key]:
                raise ValueError(f"string ID {key} is already in use")
        # The manual test build appended its rows directly under StringTable.
        # Move those same values into Language where the installed table needs them.
        spans = [match.span() for match in re.finditer(r"<Language\b[^>]*>.*?</Language>", text, re.S)]
        pattern = r"""<String\b[^>]*\b_locID\s*=\s*['"](900009[123])['"][^>]*>[^<]*</String>"""
        text = re.sub(pattern, lambda match: match.group() if any(a <= match.start() < b for a, b in spans) else "",
                      text)

    def merge_language(match):
        block = match.group()
        current = ET.fromstring(block).findall("String")
        pending = []
        for new in rows:
            key = new.attrib["_locID"]
            old = [item for item in current if item.get("_locID") == key]
            if not old:
                pending.append(new)
            elif len(old) != 1 or (old[0].text or "").strip() != (new.text or "").strip():
                raise ValueError(f"string ID {key} is already in use")
        return insert_entries(block, "Language", pending, newline, "\t\t")

    return re.sub(r"<Language\b[^>]*>.*?</Language>", merge_language, text, flags=re.S)


def desired_files(root):
    translated = sorted((root / "translations").glob("*/stringtabley.xml"))
    tables = [STRINGS, *(p.relative_to(root).as_posix() for p in translated)]
    desired = {PROTO: edit_xml(root / PROTO, merge_protos)}
    for rel in tables:
        desired[rel] = edit_xml(root / rel, merge_strings)
    for path in sorted(FILES.rglob("*")):
        if path.is_file() and path.parent != FILES / "data/merge":
            rel = path.relative_to(FILES).as_posix()
            data = path.read_bytes()
            if (root / rel).exists() and (root / rel).read_bytes() != data:
                raise ValueError(f"{rel} already exists with different data")
            desired[rel] = data
    # Loose XML must win over any previously compiled copies.
    for rel in (PROTO, TACTICS, *tables):
        desired[rel + ".xmb"] = None
    return desired


def read_optional(path):
    return path.read_bytes() if path.is_file() else None


def plan_cfg(root, managed):
    rel = EXT_CFG if managed or (root / "engine-ext").is_dir() else "Startup/wol.cfg"
    old = read_optional(root / rel) or b""
    text = old.decode("latin-1")
    for line in text.splitlines():
        words = line.split("//", 1)[0].replace("=", " ", 1).lower().split()
        if words[:1] == ["movestartanimation"]:
            if words != KEY.lower().split():
                raise ValueError(f"{rel} already sets moveStartAnimation with different arguments")
            return rel, old
    newline = "\r\n" if "\r\n" in text or not text else "\n"
    return rel, (text.rstrip("\r\n") + (newline if text else "") + KEY + newline).encode("latin-1")


def write_atomic(path, data):
    fd, name = tempfile.mkstemp(prefix=".lc-", dir=path.parent)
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
    print(f"applied Cuban Leather Cannon; {len(changed)} files changed, backup in {backup}")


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
        print("Cuban Leather Cannon: " + ("applied" if done else "not applied"))
        return 0 if done else 1
    apply(root, backup, desired)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, ET.ParseError) as error:
        sys.exit(f"apply_fix: {error}")
