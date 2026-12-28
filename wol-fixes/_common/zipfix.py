"""The shared applier of the packs that only put files into a Wars of Liberty folder: the files of a fix zip, or a
folder of loose files, at their game paths, and (for the home city models) old copies taken out.

A pack's apply_fix.py loads this file (wol-fixes/_common/zipfix.py) and calls main(SPEC, __doc__):

    python apply_fix.py <WoL folder> [--variant NAME] [--force]   apply
    python apply_fix.py <WoL folder> --check                      fixed, original or other, file by file; exit
                                                                  code 0 only when all is applied
    python apply_fix.py <WoL folder> --restore                    put back every file byte for byte, delete the ones
                                                                  it added, and the folders it made
    (a folder under steamapps is refused unless --force is given; --no-cfg is accepted: these packs write no cfg)

SPEC (a dict in each pack's apply_fix.py):
    name        the pack's name
    backup      the backup folder in the WoL folder, e.g. "building-bones-backup"
    sources     what is installed: {"zip": "<file>.zip"} (its members at their game paths) or
                {"folder": "<folder of the pack>", "to": "<game folder>"}; a source may carry "variant": "<name>",
                and then only the sources of the chosen variant (--variant, default SPEC["default_variant"]) are used
    skip        zip members that are not game files (a README inside the zip)
    remove      a file of the pack listing "old path -> new path" lines: the old paths are taken out on apply
    edits       {path: function} for the game's XML files that the pack edits in place: the function takes the file's text
                and returns it edited, the same text when it already is, and raises ValueError when it does not find
                what it edits. The encoding and every other byte are kept, and a compiled copy (.xmb) is taken out
    if_present  the paths of edits that a folder may lack; any other one missing stops it
    originals   originals.json of the pack: {"targets": {path: SHA-256 of WoL's file, or null when WoL has none},
                "removes": {path: SHA-256}}

Apply checks every file first: a target must hold WoL's original bytes (or be absent where WoL has none) or the
fix's own bytes; a file to remove must hold WoL's bytes or be gone already. Anything else stops it, nothing
written ("other"), unless --force. An edit that does not fit stops it too, and --force does not change that. Then it copies each file it replaces or removes to <WoL folder>\\<backup>\\,
writes the fix, removes the old copies, and writes <backup>\\manifest.json ("changed", "added", "removed",
"folders", "variant"). --restore reads that manifest. Standard library only.
"""
import hashlib
import json
import pathlib
import re
import shutil
import sys
import zipfile


def sha(data):
    return hashlib.sha256(data).hexdigest()


def file_sha(path):
    return sha(path.read_bytes()) if path.is_file() else None


def norm(rel):
    return rel.replace("\\", "/").strip("/")


def one(pattern, text, what):
    """The only match of the pattern, for an edit."""
    found = list(re.finditer(pattern, text, re.S | re.I))
    if len(found) != 1:
        raise ValueError(f"{what}: found {len(found)} times, the pack needs exactly one")
    return found[0]


def set_values(unit, name, values):
    """A unit's text with {tag: (the game's value, the pack's)} set. A value that is neither is somebody else's: refused."""
    for tag, (old, new) in values.items():
        found = one(rf"<{tag}>([^<]*)</{tag}>", unit, f"<{tag}> of {name}")
        if float(found.group(1)) not in (old, float(new)):
            raise ValueError(f"{name} has <{tag}>{found.group(1)}, not {old:g}")
        unit = unit[:found.start(1)] + new + unit[found.end(1):]
    return unit


def edit_bytes(raw, edit):
    """The file's text edited, its byte order mark, encoding and every untouched byte kept."""
    bom, codec = next(((b, c) for b, c in ((b"\xff\xfe", "utf-16-le"), (b"\xfe\xff", "utf-16-be"), (b"\xef\xbb\xbf", "utf-8"))
                       if raw.startswith(b)), (b"", "utf-8"))
    return bom + edit(raw[len(bom):].decode(codec, errors="surrogateescape")).encode(codec, errors="surrogateescape")


class Fix:
    def __init__(self, here, spec, variant=None):
        self.here = pathlib.Path(here)
        self.spec = spec
        self.variant = variant or spec.get("default_variant")
        variants = {s.get("variant") for s in spec["sources"]} - {None}
        if variants and self.variant not in variants:
            raise SystemExit(f"apply_fix: --variant takes {' or '.join(sorted(variants))}")
        self.originals = json.loads((self.here / spec["originals"]).read_text(encoding="utf-8"))
        self.targets = {}  # game path -> (kind, source, member)
        for s in spec["sources"]:
            if s.get("variant") not in (None, self.variant):
                continue
            if "zip" in s:
                with zipfile.ZipFile(self.here / s["zip"]) as z:
                    for info in z.infolist():
                        if info.is_dir() or info.filename in spec.get("skip", ()):
                            continue
                        self.targets[norm(info.filename)] = ("zip", s["zip"], info.filename)
            else:
                base = self.here / s["folder"]
                for p in sorted(base.rglob("*")):
                    if p.is_file():
                        rel = norm(f"{s.get('to', '')}/{p.relative_to(base).as_posix()}")
                        self.targets[rel] = ("file", p, None)
        self.removes = {}
        if spec.get("remove"):
            for line in (self.here / spec["remove"]).read_text(encoding="utf-8").splitlines():
                if " -> " in line:
                    self.removes[norm(line.split(" -> ")[0].strip())] = True
        missing = [t for t in self.targets if t not in self.originals["targets"]]
        missing += [r for r in self.removes if r not in self.originals.get("removes", {})]
        if missing:
            raise SystemExit(f"apply_fix: originals.json does not list {missing[0]} (and {len(missing) - 1} more)")

    def data(self, rel):
        kind, src, member = self.targets[rel]
        if kind == "zip":
            with zipfile.ZipFile(self.here / src) as z:
                return z.read(member)
        return src.read_bytes()

    def fix_shas(self):
        out = {}
        zips = {}
        for rel, (kind, src, member) in self.targets.items():
            if kind == "zip":
                z = zips.get(src) or zips.setdefault(src, zipfile.ZipFile(self.here / src))
                out[rel] = sha(z.read(member))
            else:
                out[rel] = sha(src.read_bytes())
        for z in zips.values():
            z.close()
        return out

    def edited(self, root):
        """{path: (its bytes now, its bytes with the pack's edit)} for the files the pack edits in place."""
        out = {}
        for rel, edit in self.spec.get("edits", {}).items():
            if not (root / rel).is_file():
                if rel in self.spec.get("if_present", ()):
                    continue
                raise SystemExit(f"apply_fix: {rel} is missing; nothing changed")
            now = (root / rel).read_bytes()
            try:
                out[rel] = (now, edit_bytes(now, edit))
            except ValueError as error:
                raise SystemExit(f"apply_fix: {rel}: {error}; nothing changed")
        return out

    def states(self, root, fixed=None):
        """{path: "fixed" | "original" | "other"} for the targets, {path: "removed" | "original" | "other"} for
        the files to remove."""
        fixed = fixed or self.fix_shas()
        t, r = {}, {}
        for rel in self.targets:
            cur = file_sha(root / rel)
            want = self.originals["targets"][rel]
            t[rel] = "fixed" if cur == fixed[rel] else "original" if cur == want else "other"
        for rel in self.removes:
            cur = file_sha(root / rel)
            r[rel] = "removed" if cur is None else "original" if cur == self.originals["removes"][rel] else "other"
        return t, r


def option(args, name):
    return args[args.index(name) + 1] if name in args and args.index(name) + 1 < len(args) else None


def main(spec, doc, argv=None, here=None):
    args = list(sys.argv[1:] if argv is None else argv)
    here = pathlib.Path(here or pathlib.Path(sys.argv[0]).resolve().parent)
    if not args or args[0].startswith("--"):
        raise SystemExit(doc)
    root = pathlib.Path(args[0])
    force = "--force" in args
    if "steamapps" in str(root.resolve()).lower() and not force:
        raise SystemExit("apply_fix: this is a Steam folder; work on a copy, or add --force to change it anyway")
    if not (root / "data").is_dir():
        raise SystemExit(f"apply_fix: {root} has no data folder: is this a Wars of Liberty folder?")
    backup = root / spec["backup"]
    manifest_path = backup / "manifest.json"
    if "--restore" in args:
        return restore(root, backup, manifest_path)
    applied = json.loads(manifest_path.read_text(encoding="utf-8")) if manifest_path.exists() else None
    variant = option(args, "--variant") or (applied or {}).get("variant")
    fix = Fix(here, spec, variant)
    if "--check" in args:
        return check(root, fix, applied)
    if applied is not None:
        raise SystemExit(f"apply_fix: already applied ({backup} exists); run --restore first")
    fixed = fix.fix_shas()
    t, r = fix.states(root, fixed)
    other = [p for p, s in t.items() if s == "other"] + [p for p, s in r.items() if s == "other"]
    if other and not force:
        raise SystemExit("apply_fix: these files are not WoL's originals nor this pack's; nothing changed "
                         "(--force writes them anyway, with the same backup):\n  " + "\n  ".join(other[:12])
                         + (f"\n  ... and {len(other) - 12} more" if len(other) > 12 else ""))
    edited = {rel: new for rel, (now, new) in fix.edited(root).items() if new != now}
    compiled = [rel + ".xmb" for rel in spec.get("edits", {}) if (root / (rel + ".xmb")).is_file()]
    manifest = {"pack": spec["name"], "variant": fix.variant, "changed": [], "added": [], "removed": [],
                "folders": []}
    backup.mkdir(parents=True)
    for rel in fix.targets:
        p = root / rel
        if t[rel] == "fixed":
            continue
        if p.is_file():
            (backup / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p, backup / rel)
            manifest["changed"].append(rel)
        else:
            manifest["added"].append(rel)
            parent = p.parent
            made = []
            while not parent.exists():
                made.append(parent.relative_to(root).as_posix())
                parent = parent.parent
            manifest["folders"] += [m for m in made if m not in manifest["folders"]]
    for rel in edited:
        (backup / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / rel, backup / rel)
        manifest["changed"].append(rel)
    for rel in [*fix.removes, *compiled]:
        p = root / rel
        if p.is_file():
            (backup / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p, backup / rel)
            manifest["removed"].append(rel)
    manifest_path.write_text(json.dumps(manifest, indent=1), encoding="utf-8")  # before any write: restorable
    for rel in manifest["changed"] + manifest["added"]:
        p = root / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(edited[rel] if rel in edited else fix.data(rel))
    for rel in manifest["removed"]:
        (root / rel).unlink()
    already = sum(1 for s in t.values() if s == "fixed")
    print(f"applied {spec['name']}" + (f" ({fix.variant})" if fix.variant else "")
          + f": {len(manifest['changed'])} files replaced, {len(manifest['added'])} added"
          + (f", {len(manifest['removed'])} old copies removed" if manifest["removed"] else "")
          + (f", {already} already fixed" if already else "") + f"; backup in {backup}")
    return 0


def restore(root, backup, manifest_path):
    if not manifest_path.exists():
        raise SystemExit(f"apply_fix: no backup at {backup}")
    m = json.loads(manifest_path.read_text(encoding="utf-8"))
    for rel in m.get("added", []):
        (root / rel).unlink(missing_ok=True)
    for rel in m.get("changed", []) + m.get("removed", []):
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(backup / rel, root / rel)
    for rel in sorted(m.get("folders", []), key=lambda s: -s.count("/")):
        p = root / rel
        if p.is_dir() and not any(p.iterdir()):
            p.rmdir()
    shutil.rmtree(backup)
    print(f"restored: {len(m.get('changed', [])) + len(m.get('removed', []))} files put back, "
          f"{len(m.get('added', []))} removed")
    return 0


def check(root, fix, applied):
    t, r = fix.states(root)
    counts = {s: sum(1 for v in t.values() if v == s) for s in ("fixed", "original", "other")}
    print(f"fixed: {counts['fixed']} of {len(t)}" + (f" ({fix.variant})" if fix.variant else ""))
    if counts["other"]:
        print(f"other: {counts['other']} files are neither WoL's nor this pack's")
    if r:
        gone = sum(1 for v in r.values() if v == "removed")
        print(f"old copies removed: {gone} of {len(r)}")
    edits = [now == new for now, new in fix.edited(root).values()]
    if edits:
        print(f"edited: {sum(edits)} of {len(edits)}")
    print(f"backup: {'present (applied)' if applied is not None else 'none'}")
    done = counts["fixed"] == len(t) and all(v == "removed" for v in r.values()) and all(edits)
    raise SystemExit(0 if done else 1)


def make_originals(spec, here, wol, out=None):
    """Writes originals.json from a folder holding WoL's own files (used once, when a pack is made)."""
    here, wol = pathlib.Path(here), pathlib.Path(wol)
    spec = dict(spec, originals=None)
    targets, removes = {}, {}
    for s in spec["sources"]:
        if "zip" in s:
            with zipfile.ZipFile(here / s["zip"]) as z:
                names = [norm(i.filename) for i in z.infolist() if not i.is_dir() and i.filename not in spec.get("skip", ())]
        else:
            base = here / s["folder"]
            names = [norm(f"{s.get('to', '')}/{p.relative_to(base).as_posix()}") for p in base.rglob("*") if p.is_file()]
        for rel in names:
            targets[rel] = file_sha(wol / rel)
    if spec.get("remove"):
        for line in (here / spec["remove"]).read_text(encoding="utf-8").splitlines():
            if " -> " in line:
                rel = norm(line.split(" -> ")[0].strip())
                removes[rel] = file_sha(wol / rel)
    data = {"targets": dict(sorted(targets.items())), "removes": dict(sorted(removes.items()))}
    (pathlib.Path(out) if out else here / "originals.json").write_text(json.dumps(data, indent=1) + "\n",
                                                                       encoding="utf-8", newline="\n")
    return data
