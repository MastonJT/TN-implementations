"""Write the dates of docs/modding-guide.md and docs/bug-fixes.md from git: run it after every test
video or new key. The feature sections of docs/bug-fixes.md (from "## Bug fixes" on) follow the same
rules as the guide's, and the guide's "Latest changes" lists both documents.

Usage: python -I tools/guide_dates.py [--check]

Each feature section of "5. Feature reference" (a "#### key" heading) starts with one line in italics
that says in plain words what the feature does. It is written by hand, and a section without it is an
error. Under that line the section gets:
- the day, date and time its key was added: the first commit whose src/features.h names the key;
- the same for its latest test video: the newest commit of docs/media/<key>-wol*.mp4 or
  docs/media/<key>-<suffix>-wol*.mp4. A video counts for the longest key of the section headings
  (or video name of VIDEO_ALIASES) that its name before "-wol" equals or starts with, followed by
  "-".

A key or a video that is not committed yet counts as "now", so run this before the commit that adds it. A date
already written that is less than an hour (KEEP) from git's stays as it is: the commit comes some minutes after this
run, and would otherwise need a second commit for the new time. During a merge, the commits of the branch being merged
count too.

"## Latest changes" lists every section, newest first. Its table holds the latest change of each
section: a new test video counts as new.

What each row says comes from the index tables of section 5: the first sentence of "What it does",
and "In-game status". --check only reports what would change. This script is never exported.
"""
import datetime
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
GUIDE = ROOT / "docs" / "modding-guide.md"
FIXES = ROOT / "docs" / "bug-fixes.md"
FIXES_FIRST = "## Bug fixes"  # its feature sections run from this heading to the end
SECTION_5, SECTION_6 = "## 5. Feature reference", "## 6. Editing the game data"
LATEST = "## Latest changes"
NEXT_AFTER_LATEST = "## Adding these features to WoL"

STAMP = "%A %Y-%m-%d %H:%M"  # Thursday 2026-10-29 13:19
KEEP = datetime.timedelta(hours=1)

# A key whose video is not named after it (its own videos count too).
VIDEO_ALIASES = {"dodgeanyunit": "dodge", "dodgechance": "dodge", "overhealsources": "overhealhitpointbars",
                 "overhealdecay": "overhealhitpointbars",
                 "attacktypeicons": "multiplierdecimals", "turretarc": "gatlingcamel"}


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, check=True).stdout.decode("utf-8", "replace")


def stamp(when):
    return when.strftime(STAMP)


def kept(when, written):
    """The date already written (or None) while it is less than KEEP from git's, else git's."""
    if written is None or when is None or stamp(when) == written:
        return when
    old = datetime.datetime.strptime(written, STAMP)
    return old if abs(when - old) < KEEP else when


def heads():
    """HEAD, and while a merge is being made the commits it merges. Git runs pre-merge-commit before it writes
    MERGE_HEAD, and names them only in the environment (GITHEAD_<commit>)."""
    path = ROOT / git("rev-parse", "--git-path", "MERGE_HEAD").strip()
    merged = path.read_text().split() if path.exists() else []
    merged += [k[len("GITHEAD_"):] for k in os.environ if re.fullmatch(r"GITHEAD_[0-9A-Fa-f]{40,64}", k)]
    return ["HEAD", *dict.fromkeys(m.lower() for m in merged)]


def names_in(text):
    """The lowercase keys a src/features.h names."""
    return [key.strip() for name in re.findall(r'"([a-z0-9_/ ]+)"', text.lower()) for key in name.split("/")]


def key_added_dates(commits, now):
    """Lowercase key -> the date of the first commit whose src/features.h names it, or now."""
    added = {}
    log = git("log", "--reverse", "--format=%H %aI", *commits, "--", "src/features.h")
    for line in log.splitlines():
        commit, when = line.split(" ", 1)
        when = datetime.datetime.fromisoformat(when).replace(tzinfo=None)
        for key in names_in(git("show", f"{commit}:src/features.h")):
            added.setdefault(key, when)
    for key in names_in((ROOT / "src" / "features.h").read_text(encoding="utf-8", errors="replace")):
        added.setdefault(key, now)
    return added


def video_key(stem, known):
    """The longest known name (lowercase) that the stem equals or starts with followed by "-"."""
    stem = stem.lower()
    matches = [k for k in known if stem == k or stem.startswith(k + "-")]
    return max(matches, key=len) if matches else None


def uncommitted_videos(commits):
    """The videos on disk that are new or changed against every one of the commits."""
    changed = [set(git("diff", "--name-only", "--no-renames", "--diff-filter=AM", c, "--", "docs/media").splitlines())
               for c in commits]
    untracked = git("ls-files", "--others", "--exclude-standard", "--", "docs/media").splitlines()
    return set.intersection(*changed) | set(untracked)


def video_dates(known, commits, now):
    """Known key or video name (lowercase) -> the date of its newest test video."""
    dates = {}
    log = git("log", "--format=@%aI", "--name-only", "--diff-filter=AM", *commits, "--",
              "docs/media/*-wol*.mp4")
    when = None
    for line in log.splitlines():
        if line.startswith("@"):
            when = datetime.datetime.fromisoformat(line[1:]).replace(tzinfo=None)
        elif line:
            key = video_key(pathlib.Path(line).name.split("-wol")[0], known)
            if key is not None:
                dates.setdefault(key, when)  # the log is newest first
    for path in uncommitted_videos(commits):
        match = re.search(r"([^/\s]+?)-wol[^/\s]*\.mp4", path)
        key = video_key(match.group(1), known) if match else None
        if key is not None:
            dates[key] = now
    return dates


def section_keys(heading):
    return [k for k in re.split(r",\s*|\s+and\s+", heading) if k]


def index_rows(text):
    """Key -> (what it does, status), from the tables of section 5."""
    rows = {}
    for line in text.split("\n"):
        cells = [c.strip() for c in line.strip().strip("|").split(" | ")]
        keys = re.findall(r"`([^`]+)`", cells[0]) if line.startswith("| [`") else []
        for key in keys:
            rows.setdefault(key, (cells[1], cells[3] if len(cells) > 3 else ""))
    return rows


def first_sentence(text):
    match = re.match(r"(.+?[.])(\s|$)", text)
    return match.group(1) if match else text


def anchor(heading):
    return "#" + re.sub(r"[^\w\- ]", "", heading.lower()).replace(" ", "-")


def known_keys(*bodies):
    known = {k.lower() for body in bodies for part in re.split(r"(?m)^(?=#### )", body)[1:]
             for k in section_keys(part.split("\n", 1)[0][5:].strip())}
    return known | set(VIDEO_ALIASES.values())


def update(text, fixes):
    """The guide and docs/bug-fixes.md with their dates rewritten; Latest changes lists both."""
    start, end = text.index(SECTION_5), text.index(SECTION_6)
    fstart = fixes.index(FIXES_FIRST)
    known = known_keys(text[start:end], fixes[fstart:])
    commits, now = heads(), datetime.datetime.now()
    added_dates, videos = key_added_dates(commits, now), video_dates(known, commits, now)
    text, entries = sections(text, start, end, "", added_dates, videos)
    fixes, more = sections(fixes, fstart, len(fixes), "bug-fixes.md", added_dates, videos)
    entries += more
    return latest(text, entries), fixes


def sections(text, start, end, prefix, added_dates, videos):
    """Rewrite the dates of the "#### " sections in text[start:end]; the text and the Latest entries."""
    body = text[start:end]
    parts = re.split(r"(?m)^(?=#### )", body)
    rows = index_rows(body)
    entries = []
    out = [parts[0]]
    for part in parts[1:]:
        # A group heading after the section's text belongs to the next section.
        heading, rest = part.split("\n", 1)
        heading = heading[5:].strip()
        keys = section_keys(heading)
        found = [added_dates[k.lower()] for k in keys if k.lower() in added_dates]
        if not found:
            sys.exit(f"guide_dates: src/features.h does not name {heading}, nor did any commit of it")
        added = min(found)
        names = {n for k in keys for n in (k.lower(), VIDEO_ALIASES.get(k.lower(), k.lower()))}
        filmed = [videos[s] for s in names if s in videos]
        filmed = max(filmed) if filmed else None
        summary = re.match(r"\A\n?(\*[^*\n][^\n]*\*)\n", rest)
        if summary is None:
            sys.exit(f"guide_dates: {heading} has no one-line description under its heading")
        old = re.match(r"\n*\*\*Added:\*\* ([^\n·]+?)(?: · \*\*Filmed in WoL:\*\* ([^\n]+?))?\n", rest[summary.end():])
        if old is not None:
            added, filmed = kept(added, old.group(1)), kept(filmed, old.group(2))
        rest = re.sub(r"\A\n?(\*\*Added:\*\*[^\n]*\n)+", "", rest[summary.end():])
        rest = rest.lstrip("\n")
        if filmed is not None:
            lines = f"**Added:** {stamp(added)} · **Filmed in WoL:** {stamp(filmed)}\n"
        else:
            lines = f"**Added:** {stamp(added)}\n"
        out.append(f"#### {heading}\n\n{summary.group(1)}\n\n{lines}\n{rest}")
        what, status = next((rows[k] for k in keys if k in rows), ("", ""))
        link = ", ".join(f"[`{k}`]({prefix}{anchor(heading)})" for k in keys)
        entries.append((added, filmed, link, first_sentence(what), status))
    return text[:start] + "".join(out) + text[end:], entries


def latest(text, entries):
    """The guide's "## Latest changes" table from the entries of both documents."""
    rows_out = []
    for added, filmed, link, what, status in sorted(entries, key=lambda e: e[1] or e[0], reverse=True):
        if filmed is not None and filmed > added:
            rows_out.append(f"| {stamp(filmed)} | {link} | Filmed in WoL, with a control. {what} | {status} |")
        else:
            rows_out.append(f"| {stamp(added)} | {link} | Added. {what} | {status} |")
    block = "\n".join([
        LATEST, "",
        "Every feature, newest first, with the day, date and time of its latest change (the commit's",
        "local time). The details are in the feature's section, under its heading; the bug fixes and the",
        "performance keys are in [Bug fixes and performance](bug-fixes.md).", "",
        "A new test video counts as a change: a feature filmed again in WoL moves back to the top.", "",
        "| Date and time | Key | What changed | Status |", "|---|---|---|---|", *rows_out, "", "",
    ])
    first, last = text.index(LATEST), text.index(NEXT_AFTER_LATEST)
    return text[:first] + block + text[last:]


def read(path):
    raw = path.read_bytes()
    return raw.decode("utf-8").replace("\r\n", "\n"), b"\r\n" in raw


def main(argv):
    text, crlf = read(GUIDE)
    fixes, fixes_crlf = read(FIXES)
    new, new_fixes = update(text, fixes)
    if new == text and new_fixes == fixes:
        print("guide_dates: nothing to change")
        return
    if "--check" in argv:
        sys.exit("guide_dates: the dates of the guide are out of date")
    GUIDE.write_bytes((new.replace("\n", "\r\n") if crlf else new).encode("utf-8"))
    FIXES.write_bytes((new_fixes.replace("\n", "\r\n") if fixes_crlf else new_fixes).encode("utf-8"))
    print("guide_dates: docs/modding-guide.md and docs/bug-fixes.md updated")


if __name__ == "__main__":
    main(sys.argv[1:])
