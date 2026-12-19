"""The checks before a commit, in one command: they run at the same time and take about 5 seconds.

    python -I tools/check.py             only checks: exit code 1, and how to put it right, when something is stale
    python -I tools/check.py --fix       first writes the generated files, then checks
    python -I tools/check.py --no-dates  leaves guide_dates.py out: it needs the whole history, which a shallow clone
                                         (GitHub's runner) does not have

--fix runs the generators in this order, since each reads what the one before it wrote:
- porting_code.py: docs/porting-code/*.md from src/ (a new key goes in its PAGES);
- guide_dates.py: the dates of each feature in docs/modding-guide.md and docs/bug-fixes.md;
- modder-tool/make_catalog.py: the key catalog, the pack hashes and packs-index.json.

The checks are those three with --check, export_public.py --check and modder-tool/check.py --quick. They read the files
in the working folder, not what is staged. tools/githooks runs this at every commit and merge
(git config core.hooksPath tools/githooks, once per clone) and .github/workflows/checks.yml at every pull request.
"""
import argparse
import concurrent.futures
import os
import pathlib
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parents[1]
DATES = "tools/guide_dates.py"
GENERATORS = ["tools/porting_code.py", DATES, "tools/modder-tool/make_catalog.py"]
OTHERS = [["tools/export_public.py", "--check"], ["tools/modder-tool/check.py", "--quick"]]


def run(command):
    env = dict(os.environ, GIT_OPTIONAL_LOCKS="0", PYTHONIOENCODING="utf-8")
    done = subprocess.run([sys.executable, "-I", *command], cwd=ROOT, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    return done.returncode, done.stdout.strip()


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
