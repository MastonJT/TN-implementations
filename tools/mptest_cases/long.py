"""Long matches with everything on at once: every key of the other cases (setup "ext") and every pack that goes with the rest.

What they ask is one thing, whether the copies stay in step while a whole match goes on: the effects are the other cases' business.
long-ai has a computer player, long-2v2 four people, long-observers two people and two observers. The last two take two pairs."""
import json
import math
import pathlib
import random
import re
import runpy

from mptest import REPO, Case

HERE = pathlib.Path(__file__).resolve().parent
FIXES = REPO / "wol-fixes"
# Campaigns are for one player; the others give way to min-ui-revamp or to maps-koth, or are for the editor.
OUT = {"campaign", "campaign-historical", "min-ui", "oil-panel", "faith-panel", "maps", "maps-koth", "editor", "fonts", "immigrant-shipments", "_common"}
FIRST = ("homecity-models", "min-ui-revamp", "age-up-ui")  # as the modders' program orders them: pack.json asks for it
# Their lines in the other cases choose a scene: a civilization's deck, a map, a menu, a host.
NOT_HERE = {"lanautostart", "civdecksize", "trimdecks", "randomcost", "startingtc", "preloaddll", "rendereroption", "playericon",
            "randomcivlobby", "randommappick", "modelcachelimit", "editorsearch", "editorautosave", "xserrorlog", "multipleinstances",
            "scenariocivs", "kothtimer", "kothbaseprotection", "cheatlist", "dodgechance"}


def packs():
    names = sorted(p.parent.name for p in FIXES.glob("*/pack.json") if p.parent.name not in OUT | set(FIRST))
    return (*FIRST, *names)


def lines():
    """One line per key: the pack's when a pack brings it, else the first case's."""
    out = {}
    for pack in packs():
        meta = json.loads((FIXES / pack / "pack.json").read_text(encoding="utf-8"))
        on = {o["name"] for o in meta.get("options", ()) if o["default"] is True}
        for k in meta.get("keys", ()):
            if "when" not in k or k["when"] in on:
                out.setdefault(k["line"].split()[0].lower(), []).append(k["line"])
    brought = set(out)
    for path in sorted(HERE.glob("*.py")):
        if path.stem in ("long", "packs", "probe", "harness"):
            continue
        for case in runpy.run_path(str(path))["CASES"]:
            if case.setup != "ext":
                continue
            for key, text in case.keys.items():
                name = key.lower()
                if name in brought | NOT_HERE or name in out or key.startswith("interface-random") or (FIXES / key).is_dir():
                    continue
                kept = [x for x in (text or key).split("\n") if not x.startswith("#")]
                out[name] = [x.removesuffix(" log") for x in kept]
    return "\n".join(x for group in out.values() for x in dict.fromkeys(group))


def together(run):
    last = run.snaps[-1]
    run.need(all(s["units"] for s in last), "no units")
    players = sorted({u[1] for u in last[0]["units"].values()} - {0})
    counts = {p: sum(u[1] == p for u in last[0]["units"].values()) for p in players}
    techs = {p: len(last[0]["techs"].get(p, ())) - len(run.first[0]["techs"].get(p, ())) for p in players}
    bad = [line for c in run.copies for line in c.log().splitlines() if "FAILED" in line]
    return (f"{len(run.copies)} copies in step at {len(run.snaps)} looks up to {last[0]['time'] / 60000:.1f} min; units by player {counts}, "
            f"new techs {techs}; {len(bad)} FAILED lines")


def every(start, step, end, who, commands):
    return [(t, who, commands) for t in range(start, end, step)]


def near(units, here, wanted):
    """The ID of the nearest unit that `wanted` accepts, or None."""
    found = [(math.dist(u[3:6:2], here), i) for i, u in units.items() if u[2] > 0 and wanted(u)]
    return min(found)[1] if found else None


def right_click(copy, who, target):
    """A right click on the target with these units selected, as a player does it."""
    def to_middle(run, copy):
        copy.tb.hover(int(1920 * 0.499), int(1080 * 0.473))
        return [("wait", 0.3)]
    return [*copy.tb.select_commands(who, target), ("wait", 0.5), to_middle, "uiWorkAtPointer()"]


def gather(run, copy):
    """The villagers in fives to the nearest hunt, bushes, trees and mine."""
    units = copy.state()["units"]
    mine = sorted(i for i, u in units.items() if u[1] == copy.player and u[0] == "Settler" and u[2] > 0)
    out = []
    for k, word in enumerate(("Berry|Turkey|Deer|Bison|Elk|Pronghorn", "Tree", "Mine", "Deer|Turkey|Bison|Berry")):
        group = mine[5 * k:5 * k + 5]
        target = group and near(units, units[group[0]][3:6:2], lambda u: u[1] == 0 and re.search(word, u[0]))
        if target:
            out += right_click(copy, group, target)
    return out


def attack(run, copy):
    """Every soldier to the nearest enemy."""
    units = copy.state()["units"]
    foes = {u[1] for u in units.values()} - {0} - friends(run, copy.player)
    mine = sorted(i for i, u in units.items() if u[1] == copy.player and u[2] > 0 and u[0] in SOLDIERS)[:40]
    target = mine and near(units, units[mine[0]][3:6:2], lambda u: u[1] in foes)
    return right_click(copy, mine, target) if target else []


def friends(run, player):
    teams = run.case.teams or tuple(range(1, len(run.case.seats) + 1))
    return {i + 1 for i, t in enumerate(teams) if t == teams[player - 1]}


SOLDIERS = ("Musketeer", "Longbowman", "Skirmisher", "Hussar", "Pikeman", "Dragoon", "Falconet", "Explorer", "WOLLineInfantry", "Uhlan")
GROW = ['uiFindType("TownCenter")', 'trainInSelected("Settler", 5)']
LONG = 15 * 60
BATTLE = 10 * 60


def armies():
    """Four towns in the corners and an army before each, that go to meet in the middle, and once more every minute."""
    specs = ["size=200"]
    for p, (x, z) in enumerate(((.18, .18), (.82, .18), (.18, .82), (.82, .82)), 1):
        toward = lambda v, d: v + d * (1 if v < .5 else -1)  # noqa: E731
        specs += [f"p{p}=TownCenter*1@{x},{z}", f"p{p}=Barracks*1@{toward(x, .1):.2f},{z}", f"p{p}=Mill*1@{x},{toward(z, .1):.2f}",
                  f"p{p}=Skirmisher*8@{toward(x, .12):.2f},{toward(z, .12):.2f}", f"p{p}=Pikeman*8@{toward(x, .16):.2f},{toward(z, .16):.2f}",
                  f"p{p}=Hussar*6@{toward(x, .2):.2f},{toward(z, .12):.2f}", f"p{p}=Falconet*3@{toward(x, .06):.2f},{toward(z, .14):.2f}",
                  f"p{p}=Settler*8@{toward(x, .02):.2f},{toward(z, .06):.2f}"]
        specs += [f"at{t}=Grant Resources;PlayerID={p};ResName={r};Amount=3000" for t in (3, 180) for r in ("Food", "Gold", "Wood")]
    return specs


def titles(d):
    d.write("engine-ext/ageuptitles.xml", '<AgeUpTitles>\r\n  <Title age="1" civs="British" text="Appoint a Prime Minister"/>\r\n</AgeUpTitles>\r\n')


def dxvk(d):
    d.write_bytes("dxvk/d3d9.dll", pathlib.Path(r"C:\AoE3-UHC-WoLReal\dxvk\d3d9.dll").read_bytes())


def arizona(d):
    titles(d)
    runpy.run_path(str(HERE / "packs.py"))["observer_map"](d)


def sweep(run, copy):
    """The camera over units all over the map, so that each game loads the models of everything there."""
    units = sorted((copy.state() or {"units": {}})["units"])
    return [c for i in random.sample(units, min(len(units), 14)) for c in (f"uiLookAtUnit({i})", ("wait", 0.7))]


def cache(run):
    held = with_key(run, r"model cache holds")
    held = [max((int(n) for n in re.findall(r"model cache holds (\d+) MB", "\n".join(x))), default=0) for x in held]
    return run.need(min(held) > 30, f"{held} MB of models kept, over the game's 30, and no crash")


def with_key(run, pattern):
    """The lines in the logs of the copies that have the keys: one in `mixed`, else both."""
    return [x for c, x in zip(run.copies, run.logs(pattern)) if run.mode != "mixed" or c.player == run.me]


def said(pattern):
    def check(run):
        found = with_key(run, pattern)
        run.need(all(found), f"in the log of {sum(map(bool, found))} of {len(found)}: {pattern}")
        return found[0][-1][:150]
    return check


ARMY = ['uiFindType("Barracks")', 'trainInSelected("Pikeman", 5)', 'uiFindType("TownCenter")', 'trainInSelected("Settler", 5)']
CASES = [
    Case("long-ai", {"everything": lines()}, "carolina", {"everything": together}, packs=packs(), data=titles, modes=("on",), secs=LONG,
         snaps=tuple(range(60, LONG, 60)), seats=("me", "ai", "op"), teams=(1, 2, 1), civs=("British", "French", "French"),
         orders=[*every(5, 60, LONG, "both", GROW), *every(12, 120, LONG, "both", gather), *every(240, 120, LONG, "both", attack)],
         note="The computer grows, ages up and attacks two players who gather, train and answer."),
    Case("long-levant",
         {"modelCacheLimit": "modelCacheLimit 0 log", "dmgPartBoneFix": "dmgPartBoneFix log", "fastVertexFill": "fastVertexFill",
          "fastLastInLine": "fastLastInLine log", "bufferedFileReads": "bufferedFileReads 64 readahead", "rendererOption": "rendererOption vulkan log"},
         "NEWLevant",
         {"modelCacheLimit": cache, "dmgPartBoneFix": said("dmgPartBoneFix"), "fastVertexFill": said("hook reached: fastVertexFill"),
          "fastLastInLine": said("hook reached: fastLastInLine|fastLastInLine: applied"), "bufferedFileReads": said("bufferedFileReads"),
          "rendererOption": said("answered by DXVK")},
         packs=("maps",), packs_in_control=True, data=dxvk, modes=("on", "mixed"), secs=LONG, snaps=tuple(range(60, LONG, 60)), seats=("me", "ai", "ai", "ai", "op"),
         civs=("British", "French"),
         orders=[(4, "both", ["fog()", "blackmap()"]), *every(8, 60, LONG, "both", GROW), *every(14, 25, LONG, "both", sweep)],
         note="Every performance key at once where the 30 MB of models crashed the game: five players, the whole map shown, both cameras all over it."),
    Case("long-2v2", {"everything": lines()}, armies(), {"everything": together}, packs=packs(), data=titles, modes=("on",), secs=BATTLE, bare=True, over=True,
         snaps=tuple(range(30, BATTLE, 30)), seats=("me", "op", "p3", "p4"), teams=(1, 2, 1, 2), civs=("British", "French", "Germans", "Spanish"),
         orders=[*every(6, 45, BATTLE, "all", ARMY), *every(10, 30, BATTLE, "all", attack), *every(14, 60, BATTLE, "all", gather)],
         note="Four people. Needs two pairs: --pair 2,3."),
    Case("long-observers", {"everything": lines()}, "ESOC_Arizona", {"everything": together}, packs=packs(), modes=("on",), secs=BATTLE,
         data=arizona, snaps=tuple(range(30, BATTLE, 30)), seats=("me", "op", "obs", "obs2"), teams=(1, 2, 3, 3),
         civs=("British", "French"), orders=[*every(5, 60, BATTLE, "both", GROW), *every(12, 90, BATTLE, "both", gather)],
         note="Two people play and two observe. Needs two pairs: --pair 2,3."),
]
