"""Keeps Engine Ext Manager in step with the project: every key and every pack must work in it.

    python -I tools/modder-tool/check.py [--quick] [--source C:\\AoE3-UHC-WoLReal] [--pack NAME ...] [--keep]

It exits with 1 and names each problem when:
- a key of kFeatures is missing from kHandledKeys (src/features.h);
- catalog.json is out of date against examples/Startup/uhc.cfg, kHandledKeys (src/features.h) or the guide's
  tables, or a key of kHandledKeys is neither in the catalog nor on the allow list (ALLOWED: keys for measuring and a
  second name);
- a pack.json's "hashes" or packs-index.json no longer match the files (make_catalog.py writes them), or a pack
  folder, catalog.json or the index is not stored byte for byte (-text in .gitattributes);
- a wol-fixes/<name>/ folder has an apply_fix.py and no pack.json, a pack.json lists a file that is not there, or
  its fields, options or keys are malformed;
- a pack whose script writes a cfg (it names a .cfg file in its code) does not take --no-cfg, or pack.json's
  no_cfg_flag disagrees;
- a key's #### heading in the guides is missing or the theme table points elsewhere (make_catalog.py), a pack's
  "readme" is not in its folder, or a pack that replaces whole files has no MANUAL.md or an out-of-date one
  (make_manual.py);
- (not with --quick) a pack fails the round trip on a scratch copy of the game files the packs read: --check says
  not applied, apply with its default options and --no-cfg, --check says applied, --restore, and every file is
  byte for byte what it was (the cfg too). The copy is made from --source, which is only read (default
  C:\\AoE3-UHC-WoLReal), into a temporary folder that is deleted at the end (--keep keeps it). A pack.json may carry
  "check_skip": "<reason>" for a pack that needs more than that copy; the reason is printed. "check_needs": {"file",
  "text", "why"} skips it only while that file of --source lacks the text (older WoL data), and prints why.
--quick is for the list before every commit; the full run is for before a release (make_release.py runs it).
"""
import ast
import hashlib
import json
import os
import pathlib
import re
import shutil
import sys
import tempfile
import time

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
import make_catalog  # noqa: E402
from modder_tool import packs as packsmod  # noqa: E402

# Keys of kHandledKeys that the program does not offer, on purpose.
ALLOWED = {"perfstats": "for measuring (docs/performance.md)", "perfexecfile": "for measuring",
           "perffilelog": "for measuring", "perfautoexec": "for measuring", "perfhomecityspeed": "for measuring", "progresspiedemo": "a test of the pie",
           "enabletechrenameeffect": "a second name of techRenameEffect"}
OPTION_TYPES = {"flag", "number", "integer", "choice", "text", "folder"}
KEY_MODES = {"single", "multi", "merge"}
# The game files the packs read or change: what the scratch copy holds.
COPY_FOLDERS = ["data", "Startup", "translations", "RM3/triggers", "RM4", "art/ui/ingame", "art/effects",
                "art/War of the Triple Alliance/Buildingsets/Delta/Discovery/maturing"]
COPY_FILES = ["AI4/aiWoLMain.xs", "FONTS/fonts3.xml",
              "art/War of the Triple Alliance/Units/Delta/Balkans/villagers/bulgarian.xml",
              "art/War of the Triple Alliance/Units/Delta/Zulu/villager/villager.xml",
              "art/War of the Triple Alliance/Units/Delta/Italians/Villagers/merchant.xml",
              "art/War of the Triple Alliance/units/african slave/africanslave.xml",
              "art/War of the Triple Alliance/Units/convict_labourer.xml",
              "art/WoL/units/infantry/boomerang/boomerang.xml"]
COPY_XML_TREES = ["art/WoL/units/explorers/europeans", "art/WoL/units/villagers",
                  "art/WoL/units/cavalry/chasseur_a_cheval", "art/WoL/units/cavalry_ranged"]


def feature_keys():
    """The keys of kFeatures (src/features.h), in lowercase; a name such as "a/b" is two keys."""
    src = (ROOT / "src" / "features.h").read_text(encoding="utf-8")
    return [k.lower() for name in re.findall(r'\{"([^"]+)",\s*Apply', src) for k in re.split(r"[/ ]", name)]


def check_catalog(problems):
    keys = make_catalog.handled_keys()
    for k in feature_keys():
        if k not in keys:
            problems.append(f"key {k}: in kFeatures but not in kHandledKeys (src/features.h): the log calls it not "
                            "implemented and the program does not offer it; add it there")
    cfg, _ = make_catalog.parse_cfg(set(keys))
    for k in keys:
        if k not in cfg and k not in ALLOWED and k not in make_catalog.ALIASES:
            problems.append(f"key {k}: in kHandledKeys (src/features.h) but not in examples/Startup/uhc.cfg; "
                            "document it there (the catalog comes from it)")
    for k in set(make_catalog.EXCLUDED) | set(make_catalog.ALIASES):
        if k not in ALLOWED:
            problems.append(f"key {k}: make_catalog.py leaves it out, but it is not on check.py's allow list")
    if any(p.startswith("key ") for p in problems):
        return
    fresh = make_catalog.build()
    for p in make_catalog.PROBLEMS:
        problems.append(f"key {p}")
    import make_manual
    try:
        make_manual.main(["--check"])
    except SystemExit as e:
        if e.code:
            problems.append(str(e.code))
    path = HERE / "modder_tool" / "catalog.json"
    on_disk = json.loads(path.read_text(encoding="utf-8")) if path.exists() else {"keys": []}
    if json.dumps(fresh, sort_keys=True) != json.dumps(on_disk, sort_keys=True):
        new = {e["key"] for e in fresh["keys"]}
        old = {e["key"] for e in on_disk.get("keys", [])}
        detail = []
        if new - old:
            detail.append("missing from catalog.json: " + ", ".join(sorted(new - old)))
        if old - new:
            detail.append("in catalog.json but no longer in the sources: " + ", ".join(sorted(old - new)))
        if not detail:
            detail.append("descriptions, groups or examples changed")
        problems.append("catalog.json is out of date (" + "; ".join(detail) + "); run "
                        "python -I tools/modder-tool/make_catalog.py")
    for path in make_catalog.stale():
        if path.endswith("catalog.json"):
            continue  # said above
        what = "its hashes no longer match the files" if path.endswith("pack.json") else             "it no longer matches the pack.json files"
        problems.append(f"{path} is out of date ({what}); run "
                        "python -I tools/modder-tool/make_catalog.py")


def check_attributes(fixes, problems):
    """Every file the program downloads must be stored byte for byte (-text in .gitattributes): GitHub serves the
    bytes git stores, and their SHA-256 is taken from the working folder."""
    import subprocess
    paths = ["tools/modder-tool/packs-index.json", "tools/modder-tool/modder_tool/catalog.json"]
    paths += [f"wol-fixes/{p.parent.name}/pack.json" for p in sorted(fixes.glob("*/pack.json"))]
    try:
        r = subprocess.run(["git", "-C", str(ROOT), "check-attr", "text", "--"] + paths, capture_output=True,
                           text=True)
    except OSError:
        return  # no git: nothing to check
    if r.returncode:
        return
    for line in r.stdout.splitlines():
        path, _, value = line.rpartition(": ")
        path = path.rsplit(": text", 1)[0]
        if value.strip() != "unset":
            folder = path.rsplit("/", 1)[0] if path.startswith("wol-fixes/") else path
            problems.append(f"{folder}: not stored byte for byte; add the line \"/{folder}{'/**' if path.startswith('wol-fixes/') else ''} -text\" "
                            "to .gitattributes (GitHub would serve other bytes than the hashes say)")


def code_strings(script):
    """The string constants of a script, its docstrings left out."""
    tree = ast.parse(script.read_text(encoding="utf-8"))
    docs = set()
    for node in ast.walk(tree):
        if isinstance(node, (ast.Module, ast.FunctionDef, ast.ClassDef)) and node.body and \
                isinstance(node.body[0], ast.Expr) and isinstance(node.body[0].value, ast.Constant):
            docs.add(id(node.body[0].value))
    return [n.value for n in ast.walk(tree) if isinstance(n, ast.Constant) and isinstance(n.value, str)
            and id(n) not in docs]


def check_packs(fixes, problems, notes):
    found = {}
    for folder in sorted(p for p in fixes.iterdir() if p.is_dir()):
        if not (folder / "apply_fix.py").exists():
            continue
        name = folder.name
        if not (folder / "pack.json").exists():
            problems.append(f"pack {name}: has an apply_fix.py but no pack.json (see wol-fixes/README.md, "
                            "\"The pack contract\")")
            continue
        try:
            p = packsmod.Pack(folder)
        except (ValueError, KeyError) as e:
            problems.append(f"pack {name}: pack.json does not load: {e}")
            continue
        m = p.meta
        for field in ("name", "title", "description", "version", "files", "options", "keys"):
            if field not in m:
                problems.append(f"pack {name}: pack.json has no \"{field}\"")
        if m.get("name") != name:
            problems.append(f"pack {name}: pack.json's name is {m.get('name')!r}, not the folder's")
        for rel in p.missing_files():
            problems.append(f"pack {name}: pack.json lists {rel}, which is not in the folder")
        if "apply_fix.py" not in m.get("files", []):
            problems.append(f"pack {name}: pack.json's files do not list apply_fix.py")
        if not (m.get("backup") or m.get("backup_marker") or m.get("requires_external")):
            problems.append(f"pack {name}: pack.json gives no backup folder (\"backup\") to read its status from")
        names = [o.get("name") for o in m.get("options", [])]
        for o in m.get("options", []):
            what = f"pack {name}: option {o.get('name')!r}"
            if o.get("type") not in OPTION_TYPES:
                problems.append(f"{what}: type {o.get('type')!r} is not one of {', '.join(sorted(OPTION_TYPES))}")
            if not o.get("label"):
                problems.append(f"{what}: no label")
            if o.get("type") == "choice" and o.get("default") not in o.get("choices", []):
                problems.append(f"{what}: its default is not one of its choices")
            if o.get("requires") and o["requires"] not in names:
                problems.append(f"{what}: requires {o['requires']!r}, which is not an option")
            if o.get("arg") and not str(o["arg"]).startswith("--"):
                problems.append(f"{what}: arg {o['arg']!r} does not start with --")
        for k in m.get("keys", []):
            words = str(k.get("line", "")).split()
            if not words:
                problems.append(f"pack {name}: a key with no line")
            if k.get("mode", "single") not in KEY_MODES:
                problems.append(f"pack {name}: key {words[:1]}: mode {k.get('mode')!r}")
            if k.get("when") and k["when"] not in names:
                problems.append(f"pack {name}: key {words[:1]}: when {k['when']!r} is not an option")
        for dep in m.get("depends", []) + m.get("conflicts", []):
            if not (fixes / dep / "pack.json").exists():
                problems.append(f"pack {name}: depends on or conflicts with {dep}, which is not a pack")
        if not m.get("requires_external"):
            bad = p.validate(p.defaults())
            if bad:
                problems.append(f"pack {name}: its default options are not valid: {'; '.join(bad)}")
        strings = code_strings(p.script)
        writes_cfg = any(s.lower().endswith(".cfg") or s.lower().endswith(".cfg\"") for s in strings)
        takes_flag = "--no-cfg" in strings
        if writes_cfg and not takes_flag:
            problems.append(f"pack {name}: its script names a cfg file but does not take --no-cfg (the program "
                            "writes the keys itself and must be able to keep the script off the cfg)")
        if bool(m.get("no_cfg_flag")) != takes_flag:
            problems.append(f"pack {name}: pack.json no_cfg_flag is {bool(m.get('no_cfg_flag'))}, but the script "
                            f"{'takes' if takes_flag else 'does not take'} --no-cfg")
        if m.get("keys") and not takes_flag and writes_cfg:
            pass  # reported above
        if not m.get("readme"):
            problems.append(f"pack {name}: no README (README.md, LEEME-README.txt or README.txt; make_catalog.py "
                            "writes \"readme\")")
        elif not (folder / m["readme"]).is_file():
            problems.append(f"pack {name}: \"readme\" names {m['readme']}, which is not in the folder")
        whole = m.get("replaces_whole_files", [])
        if whole and not (folder / "MANUAL.md").is_file():
            problems.append(f"pack {name}: it replaces whole files but has no MANUAL.md (tools/modder-tool/"
                            "make_manual.py)")
        for field in ("edits", "replaces_whole_files"):
            v = m.get(field, [])
            if not isinstance(v, list) or not all(isinstance(x, str) and x and "\\" not in x for x in v):
                problems.append(f"pack {name}: \"{field}\" is a list of game paths with / (data/techtreey.xml)")
        if whole:
            orig = folder / "originals.json"
            targets = json.loads(orig.read_text(encoding="utf-8")).get("targets", {}) if orig.exists() else None
            for rel in whole if targets is not None else []:
                if rel not in targets:
                    problems.append(f"pack {name}: replaces_whole_files names {rel}, which it does not install")
                elif targets[rel] is None:
                    problems.append(f"pack {name}: replaces_whole_files names {rel}, which WoL does not have (the "
                                    "pack adds it: nothing is replaced)")
            if targets is None:
                notes.append(f"pack {name}: replaces_whole_files is checked only by the round trip (no originals.json)")
        need = m.get("check_needs")
        if need is not None and (not isinstance(need, dict) or sorted(need) != ["file", "text", "why"]):
            problems.append(f"pack {name}: \"check_needs\" is not {{\"file\", \"text\", \"why\"}}")
        if m.get("check_skip"):
            notes.append(f"pack {name}: round trip skipped: {m['check_skip']}")
        found[name] = p
    return found


def make_copy(source, target, template):
    for rel in COPY_FOLDERS:
        if (source / rel).is_dir():
            shutil.copytree(source / rel, target / rel, dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns("*.bar") if rel == "data" else None)
    for rel in COPY_FILES:
        if (source / rel).is_file():
            (target / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source / rel, target / rel)
    for rel in COPY_XML_TREES:
        for p in (source / rel).rglob("*.xml") if (source / rel).is_dir() else []:
            q = target / p.relative_to(source)
            q.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p, q)
    for orig in sorted((ROOT / "wol-fixes").glob("*/originals.json")):  # the file packs (zipfix): what they touch
        data = json.loads(orig.read_text(encoding="utf-8"))
        for rel in list(data.get("targets", {})) + list(data.get("removes", {})):
            if (source / rel).is_file() and not (target / rel).exists():
                (target / rel).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source / rel, target / rel)
    dmg = ROOT / "wol-fixes" / "art-dmg-bones-20261123" / "manifest.json"
    if dmg.exists():
        for rel in json.loads(dmg.read_text(encoding="utf-8"))["files"]:
            if (source / rel).is_file():
                (target / rel).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source / rel, target / rel)
    (target / "engine-ext").mkdir(exist_ok=True)
    (target / "engine-ext" / "engine-ext.cfg").write_bytes(template)


def snapshot(root):
    """{relative path: (size, mtime_ns, sha256)}."""
    out = {}
    for d, _, files in os.walk(root):
        for n in files:
            p = os.path.join(d, n)
            st = os.stat(p)
            out[os.path.relpath(p, root)] = (st.st_size, st.st_mtime_ns, None)
    return out


def digest(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def differences(root, before):
    """Files added, removed, or whose bytes changed since `before` (a changed size or time is hashed again)."""
    now = snapshot(root)
    out = sorted(set(now) ^ set(before))
    for rel in set(now) & set(before):
        if now[rel][:2] != before[rel][:2]:
            old = before[rel][2]
            if old is None or digest(os.path.join(root, rel)) != old:
                out.append(rel)
    return out


def has_text(path, text):
    """Whether a data file (UTF-8 or UTF-16) holds the text."""
    raw = path.read_bytes() if path.is_file() else b""
    return text.encode("utf-8") in raw or text.encode("utf-16-le") in raw


def shared_files(found, touched):
    """A pack that installs whole files goes before the ones that edit them, and the program knows it by the two lists alone."""
    out = []
    for name, p in found.items():
        orig = p.folder / "originals.json"
        if not p.replaces_whole or not orig.exists():
            continue
        whole = {rel.lower() for rel, was in json.loads(orig.read_text(encoding="utf-8")).get("targets", {}).items() if was}
        for other, files in touched.items():
            if other == name or other in p.requires_applied or name in found[other].requires_applied:
                continue  # one goes on top of the other: `requires_applied` gives the order
            for rel in sorted(files & whole):
                for q, field in ((p, "replaces_whole_files"), (found[other], "edits")):
                    if rel not in {x.lower() for x in q.meta.get(field, [])}:
                        out.append(f"pack {q.name}: {rel} is replaced whole by {name} and changed by {other}: list it in \"{field}\"")
    return out


def round_trips(found, source, keep, problems, notes, only):
    template = b"# engine-ext.cfg written by check.py\r\n#bufferedFileReads 64\r\n"
    work = pathlib.Path(tempfile.mkdtemp(prefix="engine-ext-check-"))
    try:
        t0 = time.time()
        make_copy(source, work, template)
        before = snapshot(work)
        for rel, (size, mtime, _) in list(before.items()):  # the bytes of every file, once
            before[rel] = (size, mtime, digest(work / rel))
        notes.append(f"scratch copy: {len(before)} files from {source} in {time.time() - t0:.0f} s")
        touched = {}  # pack: the files of the game that it changed
        for name, p in found.items():
            if only and name not in only:
                continue
            if p.external:
                notes.append(f"pack {name}: round trip skipped: it needs {p.external} (console only)")
                continue
            if p.meta.get("check_skip"):
                continue
            need = p.meta.get("check_needs")
            if need and not has_text(source / need["file"], need["text"]):
                notes.append(f"pack {name}: NOT TESTED, round trip skipped: {source} lacks {need['text']} in "
                             f"{need['file']}: {need['why']}")
                continue
            t1 = time.time()
            under = []
            for need in p.meta.get("requires_applied", []):  # applied first, removed after
                r0 = found[need].apply(work, found[need].defaults())
                if not r0.ok:
                    problems.append(f"pack {name}: could not apply {need} first: {r0.message}")
                under.append(found[need])
            mid = before if not under else snapshot(work)  # the game as this pack finds it
            st, _ = p.status(work)
            if st != "not applied":
                problems.append(f"pack {name}: --check says {st!r} on a game where it is not applied")
            r = p.apply(work, p.defaults())
            if not r.ok:
                problems.append(f"pack {name}: apply with --no-cfg failed: {r.message or r.output[-200:]}")
            else:
                st, _ = p.status(work)
                if st != "applied":
                    problems.append(f"pack {name}: after apply, --check says {st!r}, not 'applied'")
                # the data files it changed must be in its pack.json: "edits", or "replaces_whole_files" (the
                # program names them in the warning of a pack that replaces them whole)
                changed = {rel.replace(os.sep, "/") for rel in differences(work, mid) if rel in mid}
                data = {rel for rel in changed if rel.startswith("data/")}
                touched[name] = {rel.lower() for rel in changed}
                declared = {rel for f in ("edits", "replaces_whole_files") for rel in p.meta.get(f, [])}
                for rel in sorted(data - declared):
                    problems.append(f"pack {name}: it changes {rel}, which its pack.json does not list in \"edits\" "
                                    "(or \"replaces_whole_files\")")
                for rel in sorted(rel for rel in declared if rel.lower() not in touched[name]):
                    notes.append(f"pack {name}: lists {rel}, which it did not change with its default options")
                if snapshot(work).get(os.path.join("engine-ext", "engine-ext.cfg"), (0, 0))[:2] != \
                        before[os.path.join("engine-ext", "engine-ext.cfg")][:2]:
                    problems.append(f"pack {name}: apply with --no-cfg changed engine-ext.cfg")
                rr = p.restore(work)
                if not rr.ok:
                    problems.append(f"pack {name}: --restore failed: {rr.message or rr.output[-200:]}")
            for u in reversed(under):
                ru = u.restore(work)
                if not ru.ok:
                    problems.append(f"pack {name}: --restore of {u.name} after it failed: {ru.message}")
            left = differences(work, before)
            if left:
                problems.append(f"pack {name}: after --restore, {len(left)} file(s) differ: {', '.join(left[:4])}")
                shutil.rmtree(work)
                work.mkdir()
                make_copy(source, work, template)
                before = {rel: (*v[:2], digest(work / rel)) for rel, v in snapshot(work).items()}
            notes.append(f"pack {name}: round trip {time.time() - t1:.1f} s")
        problems += shared_files(found, touched)
    finally:
        if keep:
            notes.append(f"scratch copy kept: {work}")
        else:
            shutil.rmtree(work, ignore_errors=True)


def main(argv):
    t0 = time.time()
    quick = "--quick" in argv
    keep = "--keep" in argv
    source = pathlib.Path(argv[argv.index("--source") + 1]) if "--source" in argv else pathlib.Path(
        r"C:\AoE3-UHC-WoLReal")
    only = [argv[i + 1] for i, a in enumerate(argv) if a == "--pack"]
    problems, notes = [], []
    check_catalog(problems)
    check_attributes(ROOT / "wol-fixes", problems)
    found = check_packs(ROOT / "wol-fixes", problems, notes)
    if not quick:
        if not (source / "data" / "protoy.xml").exists():
            problems.append(f"no game data at {source} (give --source <a WoL folder to read from>)")
        else:
            round_trips(found, source, keep, problems, notes, only)
    for n in notes:
        print(n)
    for p in problems:
        print(f"PROBLEM: {p}")
    print(f"check.py{' --quick' if quick else ''}: {len(found)} packs, {len(problems)} problem(s), "
          f"{time.time() - t0:.1f} s")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
