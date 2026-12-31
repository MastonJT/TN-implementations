"""Writes what Engine Ext Manager downloads from the repository at a release's tag:
- modder_tool/catalog.json: every key of the DLL, with its group, its description and its example arguments;
- in every wol-fixes/<pack>/pack.json, "hashes": the SHA-256 of each file the pack ships (its "files", a folder
  entry with every file in it, pack.json itself left out) and "size", their total;
- packs-index.json: the path and the SHA-256 of catalog.json and of every pack.json. The program reads the index
  first (from raw.githubusercontent.com at the release's tag, over HTTPS: that pinned tag is the trust root), then
  checks each pack.json against it and each pack file against its pack.json.

    python -I tools/modder-tool/make_catalog.py [--check]

The files are hashed as they are in the working folder: .gitattributes stores them byte for byte (-text), so the
bytes GitHub serves are these. Run it after any change to a key's documentation or to a pack's files.

Sources (all in this repository):
- examples/Startup/uhc.cfg: each key's comment (the lines above it in its paragraph) and the example line;
- src/features.h, kHandledKeys: the full list of keys; the run fails if one of them is neither in the example cfg
  nor a known exception (EXCLUDED, ALIASES);
- docs/modding-guide.md and docs/bug-fixes.md: the group of each key, from the table of its theme;
- CMakeLists.txt: the version.
--check compares with the catalog.json on disk and fails when it is out of date.

Known exceptions of the example cfg, handled here:
- several keys under one comment (rofFix, stunMovingTargetFix, ...): each gets the shared comment;
- the titles (# --- Paths ---): only a fallback group, since one title (New keys) holds most keys;
- a key on several lines (dodgeChance): one entry, every line kept as an example;
- the arguments of the example lines are examples, not defaults: they are kept as "example", and an
  Options tab line starts with no arguments.
"""
import functools
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = pathlib.Path(__file__).resolve().parent / "modder_tool" / "catalog.json"
INDEX = pathlib.Path(__file__).resolve().parent / "packs-index.json"

# Keys for measuring, documented only in docs/performance.md: never offered.
EXCLUDED = {"perfstats", "perfautoexec", "perfexecfile", "perfhomecityspeed", "perffilelog", "progresspiedemo"}
# Second names of a key: read by the DLL, offered under the main name.
ALIASES = {"enabletechrenameeffect": "techRenameEffect"}
# The Options tab's "Recommended" button: local performance keys that change no game rule.
RECOMMENDED = {"bufferedFileReads": "64", "fastVertexFill": "", "fastLastInLine": "", "modelCacheLimit": "0"}
# Keys that only the dinput8.dll build reads.
DINPUT8_ONLY = {"preloaddll"}
# The Options tab shows these in a group of their own.
OWN_GROUPS = {"rendereroption": "Vulkan", "modelcachelimit": "Performance"}  # the preset sits together
GROUP_ORDER = ["Recommended", "Performance", "Vulkan", "Bug fixes", "Game files and startup",
               "Population, decks and limits", "New data and scripting", "Civs", "Healing and hit points", "Combat",
               "Gathering and farms", "Buildings and training", "Techs and transforms", "Interface"]
TITLE_GROUPS = {"Paths": "Game files and startup", "Limits": "Population, decks and limits",
                "Home city, politicians and revolutions": "Civs", "Units": "Combat"}


def handled_keys():
    src = (ROOT / "src" / "features.h").read_text(encoding="utf-8")
    m = re.search(r"kHandledKeys\[\]\s*=\s*\{(.*?)\};", src, re.S)
    if not m:
        sys.exit("make_catalog: no kHandledKeys in src/features.h")
    return re.findall(r'"([^"]+)"', m.group(1))


def version():
    m = re.search(r"project\(UHC VERSION (\d+\.\d+\.\d+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"))
    return m.group(1) if m else "0.0.0"


def themes():
    """{lowercase key: (group, guide file, anchor)} from the theme tables of the two guides."""
    out = {}
    for name in ("modding-guide.md", "bug-fixes.md"):
        top = theme = None
        for line in (ROOT / "docs" / name).read_text(encoding="utf-8").splitlines():
            m = re.match(r"^## (.+)", line)
            if m:
                top, theme = m.group(1).strip(), None
            m = re.match(r"^### (.+)", line)
            if m:
                theme = m.group(1).strip()
            m = re.match(r"^\|\s*(\[[^|]*)\|", line)
            if not m or not top:
                continue
            cell = m.group(1)
            anchor = re.search(r"\]\(([^)]*)\)", cell)
            if name == "bug-fixes.md":
                group = "Performance" if top == "Performance" else "Bug fixes"
            elif theme:
                group = theme
            else:
                continue
            for key in re.findall(r"`([A-Za-z0-9]+)`", cell):
                out.setdefault(key.lower(), (group, name, anchor.group(1) if anchor else ""))
    return out


# The keys with a measurement section in docs/performance.md (a second link, "perf"): the start of its heading.
PERF = {"bufferedfilereads": "bufferedFileReads A/B", "fastvertexfill": "fastVertexFill in WoL",
        "fastlastinline": "fastLastInLine and the AI fix", "rendereroption": "rendererOption: DXVK from the options menu"}
PROBLEMS = []  # headings that are missing or disagree with the theme tables; --check fails on them


def _pack(name, **more):
    return dict({"kind": "pack", "pack": name}, **more)


# What a key needs beyond its cfg line that we ship, and what the program does about it (catalog "needs"):
# - pack: Save offers to apply the pack ("refuse": Save refuses without it; "optional": only shown, with a link and
#   a shortcut); "values": the pack's options the key asks for;
# - art: the release's art folder (the Art folder box ticks itself, ART_KEYS in app.py);
# - options-field: entries of data\\options.xml, added and removed field by field on Save (manager.field_plan);
# - dxvk: the dxvk folder (the Vulkan box copies it);
# - manual: what the modder adds by hand; "link" names the page ("docs": the key's Docs link).
# Every key whose guide row names something we ship must be here (check.py, SHIPPED below); the other keys need only
# their own data, and their Docs link says what.
NEEDS = {
    "rendererOption": [{"kind": "options-field", "fields": ["OptionRenderer"]}, {"kind": "dxvk"}],
    "menuOptions": [{"kind": "options-field", "fields": "named"},
                    _pack("options-menu", optional=True, why="the Show Range Rings box, for displayedRange"),
                    _pack("control-groups", optional=True, why="the Overlapping Control Groups box, for overlappingGroups"),
                    _pack("filled-decals", optional=True, why="the Player Color Circles box, for filledDecals"),
                    _pack("min-ui-revamp", optional=True, why="the Legacy UI box, for legacyMinUI")],
    "overlappingGroups": [_pack("control-groups", optional=True, why="its switch in the options menu, off at the start")],
    "filledDecals": [_pack("filled-decals", why="the filled pictures of the circles, and its switch in the options menu")],
    "displayedRange": [{"kind": "art"}, _pack("options-menu", optional=True, why="its switch in the options menu")],
    "veterancyBonus": [{"kind": "art"}],
    "overhealHitpointBars": [{"kind": "art"}],
    "nurseryFactor": [{"kind": "art"}],
    "cardCountBadges": [{"kind": "art"}],
    "commandPages": [{"kind": "art"}, _pack("command-column", why="the seventh column in WoL's own interfaces"),
                     _pack("min-ui-revamp", optional=True, why="the new minimised interface, which has the seventh column")],
    "sliderArt": [_pack("changelog-box", optional=True, why="the latest changes box, whose thin scroll bar uses it")],
    "wheelScrollsText": [_pack("changelog-box", optional=True, why="a text with a scroll bar on the home screen")],
    "multiLaunchpoint": [{"kind": "art"}],
    "faithResource": [_pack("faith", refuse=True)],
    "minUIStats": [_pack("min-ui")],
    "minUILayout": [_pack("min-ui-revamp")],
    "legacyMinUI": [_pack("min-ui-revamp", why="both arrangements, and its switch in the options menu")],
    "editorSearch": [_pack("editor")],
    "selectFattened": [_pack("select-fattened")],
    "cultureUI": [_pack("culture-ui")],
    "ageUpTitles": [{"kind": "manual", "link": "docs",
                     "why": "data\\uhc\\ageuptitles.xml (engine-ext\\ageuptitles.xml with dinput8.dll) with your titles; "
                            "the Docs page has an example to copy"}],
    "modelCacheLimit": [_pack("art-dmg-bones-20261123", optional=True, why="the data fix of the same crashes")],
    "dmgPartBoneFix": [_pack("art-dmg-bones-20261123", optional=True, why="fixes the data itself")],
    "powerShots": [_pack("hammer-fanning")],
    "turretArc": [_pack("gatling-camel", optional=True, why="a unit that uses it"),
                  _pack("zamburak", optional=True, why="a unit that uses it")],
    "partisans": [_pack("guerrilla")],
    "researchOnTheMove": [_pack("research-on-the-move")],
    "politicianEnablesTech": [_pack("politician-ui")],
    "researchLimit": [_pack("immigrant-shipments")],
    "transformChecks": [_pack("special-transforms")],
    "autoScout": [_pack("auto-scout")],
    "returningProjectile": [_pack("boomerang", optional=True, why="the boomerang thrower with its projectile and its way back"),
                            {"kind": "manual", "link": "docs",
                             "why": "for other units, the <ReturnProjectile> tag on the attack and a projectile proto"}],
    "moveStartAnimation": [_pack("leather-cannon", optional=True, why="the example cannon and both rammer clips"),
                           _pack("plasencia-cannon", optional=True,
                                 why="the Plasencia gun with its start and stop clips"),
                           {"kind": "manual", "link": "docs",
                            "why": "for other units, the one-shot clip and its entry in the unit's anim file"}],
    "groupKeepsPace": [_pack("gatling-camel", optional=True, why="a unit that uses it"),
                       _pack("zamburak", optional=True, why="a unit that uses it"),
                       _pack("armoured-cannon", optional=True, why="a unit that uses it"),
                       _pack("shoulder-rockets", optional=True, why="two units that use it"),
                       _pack("cuetero-fire-lance", optional=True, why="two units that use it"),
                       _pack("leather-cannon", optional=True, why="a unit that uses it"),
                       _pack("carreta-blindada", optional=True, why="a unit that uses it")],
    "keepModeChange": [_pack("armoured-cannon", optional=True, why="a unit that uses it"),
                       _pack("plasencia-cannon", optional=True, why="a unit that uses it"),
                       _pack("gatling-camel", optional=True, why="a unit that uses it"),
                       _pack("zamburak", optional=True, why="a unit that uses it")],
    "modeCheer": [_pack("gatling-camel", optional=True, why="a unit that uses it"),
                  _pack("zamburak", optional=True, why="a unit that uses it"),
                  _pack("armoured-cannon", optional=True, why="a unit that uses it"),
                  _pack("plasencia-cannon", optional=True, why="a unit that uses it"),
                  {"kind": "manual", "link": "docs",
                   "why": "for other units, the animation <Mode>_cheer in the unit's anim file"}],
    "hideInactiveMode": [_pack("shoulder-rockets", optional=True, why="two units with one mode, not active"),
                         _pack("cuetero-fire-lance", optional=True, why="two units with one mode, not active"),
                         {"kind": "manual", "link": "docs",
                          "why": "for other units, <active>0</active> in the tactic"}],
    "fadeAttached": [_pack("armoured-cannon", optional=True, why="a cannon whose horse goes off and comes back"),
                     _pack("plasencia-cannon", optional=True, why="a gun whose mule goes off and comes back"),
                     {"kind": "manual", "link": "docs",
                      "why": "for other units, an <attach> in the clip"}],
    "hitchBehind": [_pack("plasencia-cannon", optional=True, why="the Plasencia Mountain Gun, whose clip is made for it"),
                    {"kind": "manual", "link": "docs",
                     "why": "for other units, a clip of the change to Limber that leaves the gun still and turns its root bone at the end"}],
    "hitchToMove": [_pack("armoured-cannon", optional=True, why="the Armoured Cannon, which cannot move while deployed"),
                    {"kind": "manual", "link": "docs",
                     "why": "for other units, a tactic named Limber and a <speedmodifier> of 0 in the deployed one"}],
    "towTurn": [_pack("armoured-cannon", optional=True, why="the Armoured Cannon, whose horse turns in a curve"),
                _pack("carreta-blindada", optional=True, why="the armoured cart, whose horse turns in a curve"),
                {"kind": "manual", "link": "docs",
                 "why": "for other units, how far ahead of the unit its team stands, and the two clips if you want them"}],
    "towBend": [_pack("armoured-cannon", optional=True, why="the Armoured Cannon, whose carriage bends"),
                _pack("plasencia-cannon", optional=True, why="the Plasencia Mountain Gun, which bends"),
                _pack("carreta-blindada", optional=True, why="the armoured cart, which bends"),
                {"kind": "manual", "link": "docs",
                 "why": "for other units, the <linksection> entries in the unit's anim file"}],
    "landBroadside": [_pack("carreta-blindada", optional=True, why="the war wagon that fires from its sides"),
                      {"kind": "manual", "link": "docs",
                       "why": "for other units, a BroadsideAttack action and MuzzleR / MuzzleL points on the model"}],
    "broadsideMuzzleEffect": [_pack("carreta-blindada", optional=True, why="a unit that uses it (a musket flash)"),
                              {"kind": "manual", "link": "docs",
                               "why": "for other units, the <BroadsideMuzzleEffect> tag on the attack"}],
    "broadsideAim": [_pack("carreta-blindada", optional=True, why="the war wagon whose rifles turn to the enemy"),
                     {"kind": "manual", "link": "docs",
                      "why": "for other units, the <BroadsideAim> tag on a BroadsideAttack action (with landBroadside when the unit is not a "
                             "ship) and a model with bone_aim_* bones, a man and his muzzle point on each"}],
    "techGadgets": [_pack("oil-panel")],
    "incomeRates": [_pack("oil-panel", values={"rates": True})],
    "herdWalkAwayFix": [_pack("me-herdables", optional=True, why="for the nomads' herds")],
    "gatherBoth": [{"kind": "manual", "link": "docs", "why": "AbstractGatherBoth and an <InitialResource> per resource on the building in protoy.xml; for a pen, its tactic switch removed"}],
    "roundRobinTrain": [{"kind": "manual", "link": "docs", "why": "the <RoundRobinBlockTrain> tags in data\\civs.xml"}],
    "increasingTrainBlocks": [{"kind": "manual", "link": "docs",
                               "why": "the <IncreasingBlockTrain> tags in data\\civs.xml, and a BlockTrainCount "
                                      "effect for a reset"}],
    "trainTimeIncrease": [{"kind": "manual", "link": "docs", "why": "the <TrainTimeIncrease> tags in data\\protoy.xml"}],
    "civNotDeleteable": [{"kind": "manual", "link": "docs", "why": "the <NotDeleteable> tags in data\\civs.xml"}],
    "nextBuildFree": [{"kind": "manual", "link": "docs", "why": "the NextBuildIsFree effect in data\\techtreey.xml, its unit type on the buildings and the icons art\\ui\\uhc\\freebuild\\free_*.ddt"}],
    "playerIcon": [{"kind": "manual", "link": "docs", "why": "data\\avatar_*.xml and the icons; "
                                                            "tools/make_avatar_table.py lists WoL's own"}],
    "lobbyDecks": [_pack("lobby-decks", refuse=True)],
    "homeCityRename": [_pack("homecity-rename", refuse=True)],
}
# A guide row that names one of these needs something we ship.
SHIPPED = re.compile(r"wol-fixes/|options\.xml|`art[\\/]|art\\ui\\uhc|art/effects|tools/rings|dxvk|"
                     r"make_avatar_table", re.I)


@functools.lru_cache(maxsize=None)
def guide_needs():
    """{lowercase key: the guide's "WoL also needs" text} from the theme tables."""
    out = {}
    for name in ("modding-guide.md", "bug-fixes.md"):
        hdr = None
        for line in (ROOT / "docs" / name).read_text(encoding="utf-8").splitlines():
            if line.startswith("| Key |"):
                hdr = [c.strip() for c in line.strip("|").split("|")]
                continue
            if hdr and line.startswith("| ["):
                cells = [c.strip() for c in re.split(r"(?<!\\)\|", line.strip().strip("|"))]
                if "WoL also needs" in hdr and len(cells) >= len(hdr):
                    for key in re.findall(r"`([A-Za-z0-9]+)`", cells[0]):
                        out.setdefault(key.lower(), cells[hdr.index("WoL also needs")])
            elif hdr and not line.startswith("|"):
                hdr = None
    return out


def needs_for(key, packs_folder):
    """The key's needs (NEEDS), checked: a pack that is a pack, a guide row that names what we ship covered."""
    needs = NEEDS.get(key, [])
    for n in needs:
        if n["kind"] == "pack" and not (packs_folder / n["pack"] / "pack.json").is_file():
            PROBLEMS.append(f"{key}: NEEDS names the pack {n['pack']}, which is not in wol-fixes/")
        if n["kind"] == "manual" and not n.get("link"):
            PROBLEMS.append(f"{key}: a manual need without a link")
    text = guide_needs().get(key.lower(), "")
    if SHIPPED.search(text) and not needs:
        PROBLEMS.append(f"{key}: its guide row names something we ship ({SHIPPED.search(text).group(0)}), but "
                        "make_catalog.py's NEEDS neither handles it nor marks it manual with a link")
    return needs


def slug(text):
    """The anchor GitHub gives a heading: its text without Markdown, lower case, only letters, digits, _ - and spaces,
    the spaces made hyphens."""
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)  # a link: its text
    text = text.replace("`", "").replace("*", "")
    return re.sub(r"[^\w\- ]", "", text.strip().lower()).replace(" ", "-")


def headings(name):
    """[(level, text, anchor)] of a doc, in order; a repeated anchor gets -1, -2 as on GitHub; code blocks skipped."""
    out, seen, fenced = [], {}, False
    for line in (ROOT / "docs" / name).read_text(encoding="utf-8").splitlines():
        if line.startswith("```"):
            fenced = not fenced
            continue
        m = re.match(r"^(#{1,6})\s+(.+?)\s*#*\s*$", line)
        if fenced or not m:
            continue
        a = slug(m.group(2))
        n = seen.get(a, 0)
        seen[a] = n + 1
        out.append((len(m.group(1)), m.group(2), a if n == 0 else f"{a}-{n}"))
    return out


def key_heading(key, name, cache={}):
    """The anchor of the #### heading of a doc that names the key, or None."""
    if name not in cache:
        cache[name] = headings(name)
    for level, text, anchor in cache[name]:
        if level == 4 and re.search(r"(?<![A-Za-z0-9])" + re.escape(key) + r"(?![A-Za-z0-9])", text, re.I):
            return anchor
    return None


def perf_anchor(key):
    want = PERF.get(key.lower())
    if not want:
        return ""
    for level, text, anchor in headings("performance.md"):
        if text.startswith(want):
            return "performance.md#" + anchor
    PROBLEMS.append(f"{key}: no heading of docs/performance.md starts with {want!r}")
    return ""


def first_sentence(text, limit=170):
    """The first sentence (a full stop followed by a space ends it), cut at a word near `limit` characters."""
    s = re.split(r"(?<=[.!?])\s+(?=[A-Z<\"(])", text.strip(), maxsplit=1)[0]
    if len(s) > limit:
        s = s[:limit].rsplit(" ", 1)[0].rstrip(",;:") + "..."
    return s if s.endswith((".", "!", "?", "...")) else s + "."


def simulation(text):
    t = text.lower()
    if re.search(r"every player needs|changes the simulation|changes combat|changes the data", t):
        return True
    if re.search(r"local only|display only|does not change the simulation|players may set it differently|"
                 r"no effect on the game|changes nothing in the game", t):
        return False
    return None


def parse_cfg(keys):
    """{lowercase key: {...}} from the example cfg."""
    lines = (ROOT / "examples" / "Startup" / "uhc.cfg").read_text(encoding="utf-8").splitlines()
    out, title, comment, last_was_key = {}, None, [], False
    exceptions = {"shared": [], "repeated": [], "titles": []}
    for n, raw in enumerate(lines, 1):
        s = raw.strip()
        if not s:
            comment, last_was_key = [], False
            continue
        m = re.match(r"^# --- (.+?) -+$", s)
        if m:
            title, comment = m.group(1), []
            exceptions["titles"].append(title)
            continue
        active = not s.startswith("#")
        body = s if active else s[1:]
        first = body.split()[0].split("=")[0] if body.split() else ""
        is_key = first.lower() in keys and (active or not s.startswith("# "))
        if not is_key:
            if last_was_key:  # a comment after a key line, in the same paragraph: the next key's own
                comment = []
            comment.append(s.lstrip("#").strip())
            last_was_key = False
            continue
        key = first.lower()
        example = body.split("//")[0].strip()[len(first):].strip()
        text = " ".join(comment).strip()
        if key in out:
            out[key]["examples"].append(example)
            exceptions["repeated"].append(out[key]["key"])
        else:
            out[key] = {"key": first, "description": text, "examples": [example], "title": title, "line": n,
                        "example_active": active}
            if last_was_key:
                exceptions["shared"].append(first)
        last_was_key = True
    return out, exceptions


def guide_link(key, guide, anchor):
    """docs/<guide>#<anchor> from the key's #### heading; the theme table's link must point at that heading."""
    if not guide:
        PROBLEMS.append(f"{key}: in no theme table of docs/modding-guide.md or docs/bug-fixes.md")
        return ""
    found = key_heading(key, guide)
    if found is None:
        PROBLEMS.append(f"{key}: docs/{guide} has no #### heading that names it")
        return ""
    if anchor and anchor != "#" + found:
        PROBLEMS.append(f"{key}: the theme table of docs/{guide} links {anchor}, but its heading is #{found}")
    return f"{guide}#{found}"


def build():
    PROBLEMS.clear()
    keys = handled_keys()
    cfg, exceptions = parse_cfg(set(keys))
    groups = themes()
    missing = [k for k in keys if k not in cfg and k not in EXCLUDED and k not in ALIASES]
    if missing:
        sys.exit(f"make_catalog: keys of kHandledKeys missing from examples/Startup/uhc.cfg: {', '.join(missing)}")
    entries = []
    for k in keys:
        if k in EXCLUDED or k in ALIASES:
            continue
        c = cfg[k]
        group, guide, anchor = groups.get(k, (None, None, ""))
        group = OWN_GROUPS.get(k) or group or TITLE_GROUPS.get(c["title"], "Other")
        text = c["description"]
        entries.append({
            "key": c["key"],
            "group": group,
            "summary": first_sentence(text) if text else "",
            "description": text,
            "example": [e for e in c["examples"] if e],
            "recommended": c["key"] in RECOMMENDED,
            "recommended_args": RECOMMENDED.get(c["key"]),
            "dinput8_only": k in DINPUT8_ONLY,
            "simulation": simulation(text),
            "guide": guide_link(c["key"], guide, anchor),
            "perf": perf_anchor(c["key"]),
            "needs": needs_for(c["key"], ROOT / "wol-fixes"),
            "aliases": [a for a, main in ALIASES.items() if main.lower() == k],
        })
    order = {g: i for i, g in enumerate(GROUP_ORDER)}
    entries.sort(key=lambda e: (order.get(e["group"], 99), e["group"]))
    stats = {
        "handled_keys": len(keys),
        "in_catalog": len(entries),
        "excluded": sorted(EXCLUDED),
        "aliases": ALIASES,
        "shared_comments": exceptions["shared"],
        "repeated": sorted(set(exceptions["repeated"])),
        "titles": exceptions["titles"],
        "group_from_title": sorted(e["key"] for e in entries if groups.get(e["key"].lower()) is None
                                   and e["key"].lower() not in OWN_GROUPS),
        "no_description": sorted(e["key"] for e in entries if not e["description"]),
    }
    return {"version": version(), "groups": [g for g in GROUP_ORDER if any(e["group"] == g for e in entries)]
            + sorted({e["group"] for e in entries} - set(GROUP_ORDER)),
            "keys": entries, "stats": stats}


def sha256(data):
    import hashlib
    return hashlib.sha256(data).hexdigest()


def pack_files(folder, entries):
    """{relative posix path: Path} of a pack.json "files" list (pack.json itself left out, never __pycache__)."""
    out = {}
    for entry in entries:
        if entry == "pack.json":
            continue
        p = folder / entry.rstrip("/")
        if p.is_dir():
            for q in sorted(p.rglob("*")):
                if q.is_file() and "__pycache__" not in q.parts:
                    out[q.relative_to(folder).as_posix()] = q
        elif p.is_file():
            out[entry] = p
    return out


def pack_jsons():
    """{pack name: (path of its pack.json, the pack.json text with its hashes as they should be)}."""
    out = {}
    for pj in sorted((ROOT / "wol-fixes").glob("*/pack.json")):
        meta = json.loads(pj.read_text(encoding="utf-8"))
        files = pack_files(pj.parent, meta.get("files", []))
        meta["version"] = version()  # the repository's: the release a pack comes with
        readme = next((n for n in ("README.md", "LEEME-README.txt", "README.txt") if (pj.parent / n).is_file()), None)
        if readme:
            meta["readme"] = readme  # its page on GitHub, linked from the Packs tab
        if (pj.parent / "MANUAL.md").is_file():
            meta["manual"] = "MANUAL.md"  # how to make its changes by hand (make_manual.py)
        meta["hashes"] = {rel: sha256(p.read_bytes()) for rel, p in files.items()}
        meta["size"] = sum(p.stat().st_size for p in files.values())
        out[meta.get("name", pj.parent.name)] = (pj, json.dumps(meta, indent=1, ensure_ascii=False) + "\n")
    return out


def index_text(catalog_bytes, packs):
    index = {"contract": 1,
             "catalog": {"path": "tools/modder-tool/modder_tool/catalog.json", "sha256": sha256(catalog_bytes)},
             "packs": {name: {"path": pj.relative_to(ROOT).as_posix(), "sha256": sha256(text.encode("utf-8"))}
                       for name, (pj, text) in packs.items()}}
    return json.dumps(index, indent=1) + "\n"


def stale():
    """What differs between the files on disk and what this script would write (paths, [] when up to date)."""
    out = []
    text = json.dumps(build(), indent=1, ensure_ascii=False) + "\n"
    if not OUT.exists() or OUT.read_bytes() != text.encode("utf-8"):
        out.append("tools/modder-tool/modder_tool/catalog.json")
    packs = pack_jsons()
    for name, (pj, want) in packs.items():
        if pj.read_bytes() != want.encode("utf-8"):
            out.append(pj.relative_to(ROOT).as_posix())
    if not INDEX.exists() or INDEX.read_bytes() != index_text(text.encode("utf-8"), packs).encode("utf-8"):
        out.append("tools/modder-tool/packs-index.json")
    return out


def main():
    data = build()
    text = json.dumps(data, indent=1, ensure_ascii=False) + "\n"
    if PROBLEMS:
        sys.exit("make_catalog: the guides' headings:\n  " + "\n  ".join(PROBLEMS))
    if "--check" in sys.argv:
        bad = stale()
        if bad:
            sys.exit("make_catalog: out of date: " + ", ".join(bad) + "; run tools/modder-tool/make_catalog.py")
        print("catalog.json, the pack hashes and packs-index.json are up to date")
        return
    OUT.write_bytes(text.encode("utf-8"))
    packs = pack_jsons()
    for pj, want in packs.values():
        if pj.read_bytes() != want.encode("utf-8"):
            pj.write_bytes(want.encode("utf-8"))
    INDEX.write_bytes(index_text(text.encode("utf-8"), packs).encode("utf-8"))
    print(f"{len(packs)} pack.json hashed ({sum(len(json.loads(t)['hashes']) for _, t in packs.values())} files), "
          "packs-index.json written")
    s = data["stats"]
    print(f"{s['in_catalog']} keys of {s['handled_keys']} ({len(s['excluded'])} excluded, {len(s['aliases'])} alias); "
          f"shared comments {len(s['shared_comments'])}, repeated {s['repeated']}, "
          f"group from a title {len(s['group_from_title'])}, no description {s['no_description']}")


if __name__ == "__main__":
    main()
