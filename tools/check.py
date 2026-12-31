"""The checks before a commit, in one command: they run at the same time and take about 5 seconds.

    python -I tools/check.py             only checks: exit code 1, and how to put it right, when something is stale
    python -I tools/check.py --fix       first writes the generated files, then checks
    python -I tools/check.py --no-dates  leaves guide_dates.py out: it needs the whole history, which a shallow clone
                                         (GitHub's runner) does not have

--fix runs the generators in this order, since each reads what the one before it wrote:
- porting_code.py: docs/porting-code/*.md from src/ (a new key goes in its PAGES);
- guide_dates.py: the dates of each feature in docs/modding-guide.md and docs/bug-fixes.md;
- modder-tool/make_catalog.py: the key catalog, the pack hashes and packs-index.json.

The checks are those three with --check, export_public.py --check, modder-tool/check.py --quick, anim_states.py (every unit of
our packs has its animations in every mode), and that no tracked file
keeps the conflict markers of a merge (README.md did, on 2026-12-19, and nothing saw it) and every picture and video the
.md files link is in the repo (two MP4s were not, the same day), and no feature keeps the world's bare address to know its
match by (src/worldref.h: it broke multiplayer matches by chance, 2026-12-30), and no home city of our packs has a path that
a match loses (all 19 of homecity-models were black in multiplayer until 2026-12-31). They read the files
in the working folder, not what is staged. tools/githooks runs this at every commit and merge
(git config core.hooksPath tools/githooks, once per clone) and .github/workflows/checks.yml at every pull request.
"""
import argparse
import concurrent.futures
import os
import pathlib
import posixpath
import re
import subprocess
import sys
import time
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
DATES = "tools/guide_dates.py"
GENERATORS = ["tools/porting_code.py", DATES, "tools/modder-tool/make_catalog.py"]
OTHERS = [["tools/export_public.py", "--check"], ["tools/modder-tool/check.py", "--quick"], ["tools/anim_states.py"]]


def run(command):
    env = dict(os.environ, GIT_OPTIONAL_LOCKS="0", PYTHONIOENCODING="utf-8")
    done = subprocess.run([sys.executable, "-I", *command], cwd=ROOT, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    return done.returncode, done.stdout.strip()


def conflict_markers():
    done = subprocess.run(["git", "grep", "-nIE", r"^(<{7}|>{7}) "], cwd=ROOT, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    return (0 if done.returncode == 1 else 1), done.stdout.strip()  # git grep gives 1 when nothing matches


def missing_media():
    listed = subprocess.run(["git", "-c", "core.quotePath=false", "ls-files", "--cached", "--others", "--exclude-standard"],
                            cwd=ROOT, stdout=subprocess.PIPE, text=True, encoding="utf-8", check=True)
    files = {f for f in listed.stdout.splitlines() if (ROOT / f).is_file()}
    missing = []
    for name in sorted(f for f in files if f.endswith(".md")):
        lines = (ROOT / name).read_text(encoding="utf-8", errors="replace").splitlines()
        for number, line in enumerate(lines, 1):
            for link in re.findall(r"\]\(([^()\s:#]+\.(?:gif|mp4|png|jpg))\)", line):
                if posixpath.normpath(posixpath.join(posixpath.dirname(name), link)) not in files:
                    missing.append(f"{name}:{number}: {link} is not in the repo")
    return (1 if missing else 0), "\n".join(missing)


def bare_worlds():
    """Statics and members that remember a world: `const char* g_world = nullptr;` where a uhc::WorldRef belongs."""
    kept = re.compile(r"^\s*(?:static )?(?:const )?(?:char|void)\* *(g_\w*[wW]orld\w*|previous|world) *= *nullptr;")
    found = []
    for path in sorted((ROOT / "src").rglob("*.cpp")):
        for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            hit = kept.match(line)
            if hit and hit[1] != "g_uhcCultureUiWorld":  # read by the .asm hooks, interface only
                found.append(f"{path.relative_to(ROOT).as_posix()}:{number}: {hit[1]} must be a uhc::WorldRef (src/worldref.h)")
    return (1 if found else 0), "\n".join(found)


def home_city_visuals():
    """The game keeps a match's home city without any "homecity\\" in the paths of its visuals (0x8548A0 takes every one out,
    0x85C9FE puts one back in front), so a path that has it again further on is lost, and the city is black in multiplayer.
    It looks for lower case only: ..\\WoL\\HomeCity\\ is safe."""
    lost = re.compile(rb"<((?:background|water)?visual|pathdata)>[^<]*\\homecity\\", re.I)
    found = []
    for path in sorted((ROOT / "wol-fixes").rglob("*")):
        if path.suffix == ".zip" and "originals" not in path.name:
            with zipfile.ZipFile(path) as z:
                files = [(f"{path.name}: {n}", z.read(n)) for n in z.namelist() if re.search(r"data[/\\]homecity[^/\\]*\.xml$", n, re.I)]
        elif re.fullmatch(r"homecity.*\.xml", path.name, re.I) and path.parent.name.lower() == "data":
            files = [(path.relative_to(ROOT).as_posix(), path.read_bytes())]
        else:
            continue
        for name, data in files:
            found += [f"{name}: <{m[1].decode()}> has \"homecity\\\" inside: write it HomeCity\\" for m in lost.finditer(data)
                      if b"\\homecity\\" in m[0]]
    return (1 if found else 0), "\n".join(found)


def main(argv):
    ap = argparse.ArgumentParser(description="The checks before a commit.")
    ap.add_argument("--fix", action="store_true", help="write the generated files first")
    ap.add_argument("--no-dates", action="store_true", help="leave guide_dates.py out")
    args = ap.parse_args(argv)
    t0 = time.time()
    generators = [g for g in GENERATORS if not (args.no_dates and g == DATES)]
    if args.fix:
        for script in generators:
            code, text = run([script])
            print(f"{script}: {text}")
            if code:
                print("check: stopped, the generator above failed")
                return 1
    checks = [[g, "--check"] for g in generators] + OTHERS
    with concurrent.futures.ThreadPoolExecutor(len(checks)) as pool:
        results = list(pool.map(run, checks))
    checks.append(["conflict markers of a merge"])
    results.append(conflict_markers())
    checks.append(["pictures and videos the docs link"])
    results.append(missing_media())
    checks.append(["matches known by a bare world address"])
    results.append(bare_worlds())
    checks.append(["home cities that a match would lose"])
    results.append(home_city_visuals())
    failed = stale = 0
    for command, (code, text) in zip(checks, results):
        if code:
            failed += 1
            stale += command[0] in generators
            print(f"FAILED {' '.join(command)}\n{text}\n")
    if stale and not args.fix:
        print("Generated files are out of date: run  python -I tools/check.py --fix  and add what it changes "
              "to the commit.")
    print(f"check: {len(checks) - failed} of {len(checks)} passed, {time.time() - t0:.1f} s")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
