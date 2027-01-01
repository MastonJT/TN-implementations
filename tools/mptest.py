"""Matches between copies of the game on this PC, to test the keys in multiplayer with no clicks of ours.

    python -I tools/mptest.py prepare [--pairs 1,2,3]     once per copy: own profile, nickname, GUID and home cities
    python -I tools/mptest.py clean [--pairs 1,2,3]       takes the edits and packs out and compares each copy with Steam's WoL
    python -I tools/mptest.py list [<theme>]              the cases, their keys, and the keys no case covers
    python -I tools/mptest.py check [<theme|case> ...]    without the game: names, data edits and map of each case
    python -I tools/mptest.py run <theme|case> ... [--pair N] [--mode on,swap,off,mixed] [--again]
    python -I tools/mptest.py run <theme|case> ... --pairs 1,2,3     the same, shared out among the pairs
    python -I tools/mptest.py rejudge [<theme|case> ...]  the verdicts of finished matches again, after a check was mended
    python -I tools/mptest.py results [--md <file>]       the verdict of every key, from the runs so far

A pair is two copies with their own loopback address (PAIRS); the first hosts and is player 1, the second joins and is
player 2. A run writes the case's keys, data and map in both, starts them, joins them, sends the orders, and at each moment
of `snaps` pauses the match and compares the two games: units (ID, proto, owner, hit points, position), resources,
population and techs. The game checks its own sync too, and ends the match when it fails ("out of sync").

The modes of a case:
  on     the keys on in both copies; "me" is player 1
  swap   the same with "me" as player 2: what the host did, the guest does
  off    the control: the same data, map and orders without the keys; what `expect` looks for must be absent
  mixed  only for keys that may differ between players: on in "me"'s copy alone; the match must stay in sync
  again  like `on`, and then the whole match a second time, the host in the same program and the guest in a fresh one: what a
         key keeps from the first match in the host's memory shows as a difference. Asked for by name; no case lists it
  restore  like `on` up to half of `secs` (or `save_at`); both save the match and close, start again, load it from the lobby and
         play the rest. The state right after the load must be the one that was saved. By name too
  reload  like `restore`, but the host stays in the same program: it leaves the match and loads it, the guest starts afresh. By name too

  drop   like `reload`, but the guest's program is killed in the middle of the match and the host saves it from the game's own
         "Unresponsive Player" window. Only beside WoL's DLL, whose window it is. By name too
  replay  like `on`; then both leave and play the recording each of them made, the guest in a fresh program. It must end at the
         moment the match did, with the same units and resources. By name too

Cases live in tools/mptest_cases/<theme>.py, as a list CASES of Case(...) (see the class). Results: rea/mp-tests/<case>/<mode>/.
A case that ends a match on purpose says so with `ends`. Exit code 1 when a run failed.
"""
import concurrent.futures as cf
import dataclasses
import importlib.util
import json
import os
import pathlib
import pickle
import queue
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
import traceback
import uuid
import zlib

TOOLS = pathlib.Path(__file__).resolve().parent
REPO = TOOLS.parent
sys.path[:0] = [str(TOOLS), str(TOOLS / "re"), str(REPO / "wol-fixes" / "_common")]
import debugger as D  # noqa: E402
import mapsums  # noqa: E402
import resources  # noqa: E402

PAIRS = {1: ("WoLObsA", "WoLObsB"), 2: ("WoLMpC", "WoLMpD"), 3: ("WoLMpE", "WoLMpF")}
STEAM = pathlib.Path(r"C:\Program Files (x86)\Steam\steamapps\common\Age Of Empires 3\Wars of Liberty")
OUT = REPO / "rea" / "mp-tests"
NEW_UI = "min-ui-revamp"        # the minimised interface every match plays with; see Case.new_ui
CASES_DIR = TOOLS / "mptest_cases"
# Every test map gets these unless its case says bare: without them the match ends when one side's units die.
KEEP = ["p1=TownCenter*1@0.23,0.23", "p2=TownCenter*1@0.77,0.77"]
TEST_MAP = "carolina"  # the official map that the test map replaces while a case runs
BASE = ["multipleInstances background", "xsErrorLog"]
ROW = 88                                    # from one player's row of the lobby to the next
READY = lambda row: (1226, 124 + ROW * row)  # noqa: E731


@dataclasses.dataclass
class Case:
    """One match that tests a few keys.

    name    unique, lower case with dashes, starting with its theme
    keys    {key: its line(s) in the cfg}, one entry per key tested; "" for the bare key. A pack under test goes here too,
            by its folder's name with its cfg lines (or "# none"), and in `packs`
    map     testbed.py map specs, with {me} and {op} for the two players' numbers, or the name of a real map
    expect  {key: function(run) -> evidence text}; it raises Missing (use run.need) when the effect is not there.
            The control must raise for every key; list in `same` the keys whose control shows nothing different
    data    function(data) that edits the copy's files through Data (undone after the case)
    orders  [(second, "me" | "op" | "both", [commands])]: console commands, ("click", x, y), or a function(run, copy)
            that returns such a list. {id:Proto} or {id:Proto:k} is the ID of "me"'s k-th unit of that proto
    """
    name: str
    keys: dict
    map: object
    expect: dict
    data: object = None
    orders: list = dataclasses.field(default_factory=list)
    secs: int = 40
    snaps: tuple = ()
    civs: tuple = ("British", "French")
    setup: str = "ext"      # ext: our dinput8.dll beside WoL's UHC.dll; uhc: our UHC.dll in its place
    extra: list = dataclasses.field(default_factory=list)  # cfg lines in every mode, the control included
    modes: tuple = ("on", "swap", "off")
    same: tuple = ()
    age: int = 0
    rules: int = 0          # lanAutoStart host rules=N (7 King of the Hill)
    ends: bool = False
    over: bool = False  # the match may be won before `secs`
    lobby: object = None    # function(run), with both in the lobby and before anybody is ready
    bare: bool = False      # no Town Center of ours at 0.23, 0.23 (player 1) and 0.77, 0.77 (player 2)
    cards: dict = dataclasses.field(default_factory=dict)  # {"me": [techs of the deck], "op": [...]}, of level 10 or less;
                            # without it the game makes the deck of data/homecity<civ>.xml
    unlocked: dict = dataclasses.field(default_factory=dict)  # {"me": [props of the home city], "op": [...]}: what each has bought in it
    packs: tuple = ()       # packs of wol-fixes/ applied in both copies (in `mixed`, in "me"'s alone), except in the control
    packs_in_control: bool = False  # the packs are part of the scene: the control and both copies of `mixed` keep them
    empty_crates: bool = True  # the crates that every player starts with hold 1 of their resource, not 100
    save_at: int = 0        # mode restore: the second of the save; 0 is half of `secs`
    seats: tuple = ("me", "op")  # who sits in each row of the lobby: "ai" for the computer, "obs" for an observer, and more names
                            # for more players. Each human is a copy; more than two take a second pair (--pair 2,3)
    teams: tuple = ()       # the team of each seat, 1 to 3; () leaves each his own
    old_ui: bool = False    # WoL's own minimised interface instead of the pack min-ui-revamp, for a case that needs it
    note: str = ""

    def new_ui(self):
        """The lines of the pack NEW_UI, which every match plays with, or None: the cases of the interface choose their own."""
        meta = json.loads((REPO / "wol-fixes" / NEW_UI / "pack.json").read_text(encoding="utf-8"))
        lines = [k["line"] for k in meta["keys"]]
        own = {x.split()[0].lower() for x in [*self.keys, *self.extra]}
        if self.old_ui or self.theme == "interface" or {NEW_UI, *meta["conflicts"]} & set(self.packs) or own & {x.split()[0].lower() for x in lines}:
            return None
        return lines


class Missing(Exception):
    """The effect a case looks for is not there."""


# --- one copy -------------------------------------------------------------------------------------

def load_testbed(bed):
    """testbed.py as a module of its own for this copy (it keeps its copy in a global)."""
    spec = importlib.util.spec_from_file_location(f"testbed_{bed.name}", TOOLS / "testbed.py")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    module.BED = bed
    return module


class Copy:
    def __init__(self, letter, pair, player, bed=None):
        self.letter, self.player = letter, player
        self.bed = bed or pathlib.Path(rf"C:\AoE3-UHC-{PAIRS[pair][player - 1]}")
        self.ip = f"127.0.0.{2 * pair + player - 1}"
        self.host_ip = f"127.0.0.{2 * pair}"
        if not (self.bed / "age3y.exe").is_file():
            sys.exit(f"mptest: no copy at {self.bed}")
        self.tb = load_testbed(self.bed)
        self.tb.GAME_ARGS = f'OverrideAddress="{self.ip}"'
        self.backup = self.bed / "_mptest-backup"

    # files
    def restore(self):
        """The copy's files as they were before the last case."""
        if self.backup.is_dir():
            for path in [p for p in self.backup.rglob("*") if p.is_file()]:
                rel = path.relative_to(self.backup)
                if rel.suffix == ".new":
                    (self.bed / rel.with_suffix("")).unlink(missing_ok=True)
                else:
                    shutil.copy2(path, self.bed / rel)
            shutil.rmtree(self.backup)

    def keep(self, rel):
        """Before a file changes: its original goes to the backup, once."""
        saved, live = self.backup / rel, self.bed / rel
        mark = saved.with_name(saved.name + ".new")
        if not saved.exists() and not mark.exists():
            saved.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(live, saved) if live.exists() else mark.write_bytes(b"")

    def setup(self, kind, lines, rules, drop=()):
        """The DLL and its cfg. `drop` (setup "uhc"): keys whose lines leave WoL's own cfg, where the first line of a key wins."""
        act = (f"lanAutoStart host rules={rules}" if rules else "lanAutoStart host") if self.player == 1 \
            else f"lanAutoStart join {self.host_ip}"
        cfg = [*BASE, f"perfExecFile {self.tb.exec_file(self.bed)}", act, *lines]
        own, off = self.bed / "engine-ext", self.bed / "engine-ext.off"
        build = REPO / os.environ.get("MPTEST_BUILD", "build") / "Release"  # a fix is tried from its own build folder
        if kind == "ext":
            if off.is_dir() and not own.is_dir():
                off.rename(own)
            own.mkdir(exist_ok=True)
            shutil.copy2(build / "dinput8.dll", self.bed / "dinput8.dll")
            shutil.copy2(STEAM / "uhc.dll", self.bed / "uhc.dll")
            shutil.copy2(STEAM / "Startup" / "wol.cfg", self.bed / "Startup" / "wol.cfg")
            (own / "engine-ext.cfg").write_text("\n".join(cfg) + "\n", encoding="utf-8")
        else:
            if own.is_dir():
                shutil.rmtree(off, ignore_errors=True)
                own.rename(off)
            (self.bed / "dinput8.dll").unlink(missing_ok=True)
            shutil.copy2(build / "UHC.dll", self.bed / "uhc.dll")
            wol = (STEAM / "Startup" / "wol.cfg").read_text(encoding="utf-8", errors="replace").rstrip("\n")
            wol = "\n".join(x for x in wol.splitlines() if not x.split() or x.split()[0].lower() not in drop)
            (self.bed / "Startup" / "wol.cfg").write_text(wol + "\n" + "\n".join(cfg) + "\n", encoding="utf-8")
        self.tb._PROFILES.pop(self.bed, None)
        self.tb.log_path(self.bed).unlink(missing_ok=True)

    def profile(self):
        return self.tb.my_games(self.bed) / "Users3" / "NewProfile3.xml"

    def edit_profile(self, settings, tags=(), section="MultiplayerGameSettings"):
        path = self.profile()
        text = path.read_bytes().decode("utf-16")
        i = text.index(f'<GameSettings Name="{section}"')
        j = text.index("</GameSettings>", i)
        part = text[i:j]
        for name, value in settings.items():
            part, n = re.subn(rf'(<Setting Name="{name}">)[^<]*(<)', lambda m: m[1] + str(value) + m[2], part)
            if n != 1:
                sys.exit(f"mptest: {path}: no setting {name}")
        text = text[:i] + part + text[j:]
        # "Allow WarChiefs civilizations" of the LAN screen: off, the lobby gives a native civilization's player another one.
        text = text.replace('<Setting Name="optionhostxpackcontentlangames">false<', '<Setting Name="optionhostxpackcontentlangames">true<')
        for tag, value in tags:
            text = re.sub(rf"<{tag}>[^<]*<", lambda m: f"<{tag}>{value}<", text, count=1)
        path.write_bytes(text.encode("utf-16"))

    def home_city(self, civ, cards=(), unlocked=()):
        """The file of a saved home city of this civilization, written anew: the game keeps its last deck in it."""
        folder, mine = self.tb.my_games(self.bed) / "Savegame", f"sp_MP{civ}_homecity.xml"
        civs = (self.bed / "data" / "civs.xml").read_text(encoding="utf-8", errors="replace")
        block = next((b for b in re.findall(r"<Civ>.*?</Civ>", civs, re.S | re.I)
                      if re.search(rf"<Name>{re.escape(civ)}</Name>", b, re.I)), None) or sys.exit(f"mptest: no civ {civ}")
        source = re.search(r"<HomeCityFilename>([^<]+)<", block, re.I)[1]
        text = HOME_CITY.format(file=source, civ=re.search(r"<Name>([^<]+)<", block, re.I)[1])
        if not cards and "<cards/>" in (self.bed / "data" / source).read_text(encoding="utf-8", errors="replace"):
            text = text.replace("<decks>\n", "<decks>\n<deck><name>Test</name><gameid>4</gameid><cards></cards></deck>\n")
        if cards:
            tree = (self.bed / "data" / "techtreey.xml").read_text(encoding="utf-8", errors="replace")
            ids = {n.lower(): (i, n) for n, i in re.findall(r"<Tech name\s*=\s*['\"]([^'\"]+)['\"][^>]*>(?:(?!</Tech>).)*?<DBID>(\d+)<",
                                                           tree, re.S | re.I)}
            own = [ids[c.lower()] for c in cards]
            deck = "".join(f'<card dbid ="{i}">{n}</card>' for i, n in own)
            text = text.replace("<decks>\n", f"<decks>\n<deck><name>Test</name><gameid>4</gameid><cards>{deck}</cards></deck>\n")
            text = text.replace("<activetechs>\n", "<activetechs>\n" + "".join(f'<tech dbid ="{i}">{n}</tech>\n' for i, n in own))
        text = text.replace("<activeprops>\n", "<activeprops>\n" + "".join(f'<prop enabled ="1">{p}</prop>\n' for p in unlocked))
        (folder / mine).write_text(text, encoding="utf-16")
        return mine

    # the game
    def log(self):
        path = self.tb.log_path(self.bed)
        return path.read_text(encoding="utf-8", errors="replace") if path.exists() else ""

    def proc(self):
        return self.tb.process()

    def clock(self):
        try:
            return self.tb.game_time(self.tb.process())
        except (OSError, SystemExit, TypeError):
            return None

    def exec(self, *commands):
        self.tb.run_commands(self.bed, list(commands), timeout=20)

    def shot(self, path):
        try:
            for _ in range(5):          # a picture taken between two paints is black, and then a small file
                self.tb.shot(str(path), 2)
                if pathlib.Path(path).stat().st_size > 60_000:
                    break
                time.sleep(0.4)
        except (SystemExit, OSError) as e:
            print(f"  no picture of {self.bed.name}: {e}")

    def close(self):
        self.tb._WATCHED.clear()
        self.tb.close(self.bed)

    def civ(self):
        """The name of the civilization its player really has."""
        proc = self.tb.process()
        player = proc.u32(proc.u32(D.world(proc) + 0x58) + 4 * self.player)
        civs = proc.u32(proc.u32(proc.u32(0xC66234) + 0x140) + 0x24)
        name = proc.u32(proc.u32(civs + 4 * proc.i32(proc.u32(player + 0x20))) + 4)
        return proc.read(name, 64).split(b"\0")[0].decode("latin-1")

    def state(self):
        """What the two games must agree on."""
        proc = self.tb.process()
        world = D.world(proc) if proc else 0
        if not world:
            return None
        units = {}
        for u in D.units(proc):
            x, y, z, fx, _, fz = struct.unpack("<6f", proc.read(u + 0x14, 24) or b"\0" * 24)
            shape = proc.u32(u + 0x58)  # +A8: the mode (Limber, Bombard...)
            units[proc.u32(u + 0x10)] = (D.proto_name(proc, proc.u32(u + 0x5C)), D.unit_player(proc, u),
                                         round(proc.f32(u + 0x64), 4), round(x, 4), round(y, 4), round(z, 4),
                                         round(fx, 3), round(fz, 3), proc.i32(shape + 0xA8) if shape else -1)
        res = {pid: [round(v, 3) for v in r] for pid, r, _ in resources.snapshot(proc) if r}
        roll = lambda v, n: ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF if n else v  # noqa: E731
        pop, techs = {}, {}
        for pid in res:
            player = proc.u32(proc.u32(world + 0x58) + 4 * pid)
            pop[pid] = [proc.u32(player + 0x70 + k) ^ roll(proc.u32(0xC6F890 + k), 2 * pid) for k in (0, 4)]
            tree = proc.u32(proc.u32(world + 0x7C) + 4 * pid)
            n = proc.i32(tree + 8) if tree else 0
            nodes = struct.unpack(f"<{n}I", proc.read(proc.u32(tree + 4), 4 * n)) if 0 < n < 20000 else ()
            techs[pid] = [i for i, e in enumerate(nodes) if e and proc.u32(proc.u32(e + 4)) & 2]  # bit 1: active
        return {"time": proc.u32(world + 0x108), "units": units, "res": res, "pop": pop, "techs": techs}


HOME_CITY = """<?xml version="1.0" encoding="UTF-16"?>

<savedhomecity version ="2">
\t<defaultdirectoryid>0</defaultdirectoryid>
\t<defaultfilename>{file}</defaultfilename>
\t<civ>{civ}</civ>
\t<hctype>HC</hctype>
\t<name>MP{civ}</name>
\t<heroname>Test</heroname>
\t<herodogname></herodogname>
\t<shipname></shipname>
\t<hcid></hcid>
\t<respec>1</respec>
\t<level>10</level>
\t<xp>146591</xp>
\t<skillpoints>9</skillpoints>
\t<xppercentage>0.329550</xppercentage>
\t<numpropunlocksearned>0</numpropunlocksearned>
\t<decks>
\t</decks>
\t<activetechs>
\t</activetechs>
\t<activeprops>
\t</activeprops>
</savedhomecity>
"""


# --- a case's data --------------------------------------------------------------------------------

class Data:
    """Edits the text files of a copy. Every method keeps the file's encoding and line ends, and stops when what it looks
    for is not there. Paths are relative to the copy, with forward slashes."""

    def __init__(self, copy):
        self.copy, self.bed, self.changed = copy, copy.bed, []

    def read(self, rel):
        raw = (self.bed / rel).read_bytes()
        if raw[:2] == b"\xff\xfe":
            return raw.decode("utf-16"), "utf-16"
        return raw.decode("utf-8", "surrogateescape"), "utf-8"

    def write(self, rel, text, encoding="utf-8"):
        self.write_bytes(rel, text.encode("utf-16") if encoding == "utf-16" else text.encode("utf-8", "surrogateescape"))

    def write_bytes(self, rel, raw):
        self.copy.keep(rel)
        path = self.bed / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(raw)
        if rel not in self.changed:
            self.changed.append(rel)

    def sub(self, rel, pattern, new, count=1):
        """A regular expression (DOTALL) replaced in the file; `new` is text or a function of the match."""
        text, enc = self.read(rel)
        out, n = re.subn(pattern, new if callable(new) else lambda m: new, text, count=count, flags=re.S)
        if not n:
            raise ValueError(f"{rel}: nothing matches {pattern[:90]!r}")
        self.write(rel, out, enc)

    def block(self, rel, opening, closing, change):
        """change(text of one block) -> its new text; the block starts at the regex `opening` and ends at `closing`."""
        text, enc = self.read(rel)
        m = re.search(opening + r".*?" + closing, text, re.S)
        if not m:
            raise ValueError(f"{rel}: no block {opening!r}")
        self.write(rel, text[:m.start()] + change(m[0]) + text[m.end():], enc)

    def unit(self, proto, add="", types=(), flags=(), drop=(), **values):
        """A unit of protoy.xml: XML added before </Unit>, unit types and flags added, tags dropped (regexes of whole
        elements), and simple tags set to a value: MaxHitpoints=200."""
        def change(b):
            for pattern in drop:
                b, n = re.subn(r"\s*" + pattern, "", b, flags=re.S)
                if not n:
                    raise ValueError(f"{proto}: nothing to drop for {pattern!r}")
            for tag, value in values.items():
                new = f"<{tag}>{value}</{tag}>"
                b, n = re.subn(rf"<{tag}(?: [^>]*)?>[^<]*</{tag}>", lambda m: new, b, count=1, flags=re.I)
                if not n:
                    b = b.replace("</Unit>", new + "\r\n</Unit>")
            more = "".join(f"<UnitType>{t}</UnitType>\r\n" for t in types) + "".join(f"<Flag>{f}</Flag>\r\n" for f in flags)
            return b.replace("</Unit>", more + (add + "\r\n" if add else "") + "</Unit>")
        self.block("data/protoy.xml", rf"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]{re.escape(proto)}['\"]>", "</Unit>", change)

    def empty_crates(self):
        """The match starts with crates beside each Town Center, and villagers that empty them: 100 to 300 of a resource that
        would count as the key's."""
        for crate in ("CrateofFood", "CrateofWood", "CrateofCoin"):
            self.block("data/protoy.xml", rf"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]{crate}['\"]>", "</Unit>",
                       lambda b: re.sub(r'(<InitialResource resourcetype="\w+">)[^<]*', r"\g<1>1.0000", b))

    def tech(self, name, effects="", status=None):
        """A tech of techtreey.xml: effects added to it."""
        def change(b):
            if status:
                b = re.sub(r"<Status>[^<]*<", f"<Status>{status}<", b, count=1)
            if effects:
                b = b.replace("</Effects>", effects + "\r\n</Effects>") if "</Effects>" in b else \
                    b.replace("</Tech>", f"<Effects>{effects}</Effects>\r\n</Tech>")
            return b
        self.block("data/techtreey.xml", rf"<Tech name\s*=\s*'{re.escape(name)}'[^>]*>", "</Tech>", change)

    def add_tech(self, name, effects, more=""):
        """A new tech at the end of techtreey.xml (so no other tech's index changes): start it with tech{me}=<name>."""
        dbid = 70000000 + zlib.crc32(name.encode()) % 1000000  # WoL's own end at 57,576,231
        xml = (f"<Tech name ='{name}' type ='Normal'>\r\n<DBID>{dbid}</DBID>\r\n<DisplayNameID>18914</DisplayNameID>\r\n"
               f"<Status>UNOBTAINABLE</Status>\r\n<ResearchPoints>0.0000</ResearchPoints>\r\n<Flag>Shadow</Flag>\r\n{more}"
               f"<Effects>{effects}</Effects>\r\n</Tech>\r\n")
        text, enc = self.read("data/techtreey.xml")
        i = text.rindex("</TechTree>")
        self.write("data/techtreey.xml", text[:i] + xml + text[i:], enc)

    def tactics(self, file, pattern, new, count=1):
        self.sub(f"data/tactics/{file}", pattern, new, count)

    def add_action(self, file, name, xml):
        """One more action in a tactics file of the mod, listed in each of its tactics."""
        text, enc = self.read(f"data/tactics/{file}")
        at = text.rindex("\n", 0, text.index("<tactic>")) + 1
        head, *parts = (text[:at] + f"\t<action>\r\n\t\t<name>{name}</name>\r\n\t\t{xml}\r\n\t</action>\r\n" + text[at:]).split("<tactic>")
        parts = [p.replace("<action>", f"<action>{name}</action>\r\n\t\t<action>", 1) for p in parts]
        self.write(f"data/tactics/{file}", "<tactic>".join([head, *parts]), enc)

    def civ(self, name, change):
        self.block("data/civs.xml", rf"<civ>\s*<name>{re.escape(name)}</name>", "</civ>", change)


# --- a match --------------------------------------------------------------------------------------

class Run:
    """What `expect` functions see."""

    def __init__(self, case, mode, copies, folder):
        self.case, self.mode, self.copies, self.folder = case, mode, copies, folder
        self.me, self.op = (2, 1) if mode == "swap" else (1, 2)
        self.snaps, self.diffs, self.oos = [], [], False
        self.first = None  # the states at second 1, before anything happens: snap="start" in units, hp and res

    def copy(self, who):
        return self.copies[(self.me if who == "me" else self.op) - 1]

    def fill(self, text):
        return text.replace("{me}", str(self.me)).replace("{op}", str(self.op))

    def units(self, proto=None, player=None, snap=-1, copy=0):
        """[(id, proto, player, hp, x, y, z)] of a snapshot (the last by default), in the order they were made."""
        s = self.at(snap)[copy]
        return [(i, *u) for i, u in sorted(s["units"].items())
                if (proto is None or u[0].lower() == proto.lower()) and (player is None or u[1] == player)]

    def at(self, snap):
        return self.first if snap == "start" else self.snaps[snap]

    def hp(self, proto, player, snap=-1):
        """The hit points of the first unit of that proto and player; 0 when none lives."""
        found = self.units(proto, player, snap)
        return found[0][3] if found else 0.0

    def res(self, player, name, snap=-1):
        """gold, wood, food, fame/oil, skill/faith, xp, ships or trade."""
        return self.at(snap)[0]["res"][player][next(i for i, n in enumerate(resources.NAMES) if name in (n, *n.split("/")))]

    def logs(self, pattern):
        """The lines of each copy's log that match: need() them in both when both must reach a hook."""
        return [[line for line in c.log().splitlines() if re.search(pattern, line)] for c in self.copies]

    def reached(self, pattern):
        """Evidence that a hook ran in both copies ("hook reached: ..." of the log)."""
        a, b = self.logs(r"hook reached:.*(?:" + pattern + ")")
        self.need(a and b, f"hook reached in {bool(a) + bool(b)} of 2 copies: {pattern}")
        return a[0].split("hook reached:")[1].strip()

    def seen(self, pattern, who="both"):
        """The first line of the log that matches, in the copy of the player with the key. In `mixed` the other copy must not
        have it; with both on, the other must have it too, unless only "me" does what the key needs."""
        logs = self.logs(pattern)
        mine, other = logs[self.me - 1], logs[self.op - 1]
        self.need(mine, f"not in the log of player {self.me}: {pattern}")
        if self.mode == "mixed":
            self.need(not other, f"in the log of player {self.op} too, who does not have the key: {pattern}")
        elif who == "both":
            self.need(other, f"only in the log of player {self.me}: {pattern}")
        return mine[0].strip()[:220]

    @staticmethod
    def need(truth, what):
        if not truth:
            raise Missing(what)
        return what

    def compare(self, states):
        for b in states[1:]:
            self.compare_two(states[0], b)

    def compare_two(self, a, b):
        t = a["time"] / 1000
        apart = abs(a["time"] - b["time"])
        if apart > (60 if t < 900 else 120):
            self.diffs.append(f"{t:.2f} s: the clocks differ ({a['time']} and {b['time']})")
        elif apart:                 # paused one step apart: what moves differs by that step, what exists does not
            a, b = ({**s, "units": {uid: u[:2] for uid, u in s["units"].items()}} for s in (a, b))
        # Late in a large match the game cuts its steps in pieces of about 14 ms, and a pause can catch the two copies one
        # piece apart, with the clocks equal or not: what moves is then some centimetres away, what is gathered a little less.
        # Seen in Levant from minute 17 with none of our keys on, no larger 8 minutes later; a match that breaks runs apart.
        late = t > (900 if len(self.copies) < 3 else 420)  # four copies on one PC come to it at 7 and a half minutes
        slack = 5 if late or apart else 0
        for uid in sorted(set(a["units"]) | set(b["units"])):
            x, y = a["units"].get(uid), b["units"].get(uid)
            if late and "Projectile" in (x or y)[0]:
                continue
            if late and x and y and x[:2] == y[:2] and all(abs(p - q) < m for p, q, m in zip(x[2:6], y[2:6], (30, .8, .8, .8))):
                continue
            if x != y:
                self.diffs.append(f"{t:.2f} s: unit {uid}: {x} / {y}")
        for pid in sorted(set(a["res"]) | set(b["res"])):
            if a["res"].get(pid) != b["res"].get(pid) and not (
                    slack and all(abs(p - q) < slack for p, q in zip(a["res"].get(pid, ()), b["res"].get(pid, ())))):
                self.diffs.append(f"{t:.2f} s: resources of player {pid}: {a['res'].get(pid)} / {b['res'].get(pid)}")
            if a["pop"].get(pid) != b["pop"].get(pid):
                self.diffs.append(f"{t:.2f} s: population of player {pid}: {a['pop'].get(pid)} / {b['pop'].get(pid)}")
            odd = set(a["techs"].get(pid, ())) ^ set(b["techs"].get(pid, ()))
            if odd:
                self.diffs.append(f"{t:.2f} s: techs of player {pid} active in one copy alone: {sorted(odd)[:12]}")


def both(copies, job):
    with cf.ThreadPoolExecutor(len(copies)) as pool:
        return [f.result() for f in [pool.submit(job, c) for c in copies]]


def udp():
    return subprocess.run("netstat -an -p UDP", capture_output=True, text=True).stdout


def light(copy, point):
    """The mean colour of the lobby's Ready light at this point."""
    w, h, px = copy.tb.client_pixels()
    x, y = point[0] * w // 1920, point[1] * h // 1080
    at = [4 * ((y + dy) * w + x + dx) for dy in range(-6, 7, 2) for dx in range(-6, 7, 2)]
    return [sum(px[i + k] for i in at) / len(at) for k in range(3)]


def settled(copies, seconds=25):
    """Waits until the players' rows stand still: the flags arrive after the players, and a change of flag takes back Ready."""
    def rows(copy):
        w, h, px = copy.tb.client_pixels()
        return bytes(px[4 * (y * w + x) + 1] >> 3 for y in range(h * 70 // 1080, h * 260 // 1080, 6)
                     for x in range(w * 40 // 1920, w * 1000 // 1920, 9))
    last, since, end = None, time.time(), time.time() + seconds
    while time.time() < end:
        now = [rows(c) for c in copies]
        if last is None or any(sum(a != b for a, b in zip(x, y)) > len(x) // 100 for x, y in zip(now, last)):
            last, since = now, time.time()
        elif time.time() - since > 2.5:
            return
        time.sleep(0.4)


def ready(copy, point, before):
    """One click on Ready, repeated only while the light stays as it was: a second click would take it back."""
    for _ in range(12):
        copy.tb.scaled_click(point)
        for _ in range(6):
            time.sleep(0.4)
            if copy.clock() or not same(light(copy, point), before):
                return
    raise RuntimeError(f"{copy.bed.name}: the Ready light does not change")


def same(a, b):
    return max(abs(x - y) for x, y in zip(a, b)) <= 20


def rejoin(run):
    """The match over, the host goes back to the menu and hosts again in the same program; the guest starts afresh."""
    a, b = run.copies
    run.first, run.snaps = None, []
    for k in [k for k in vars(run) if k not in BARE_RUN]:
        delattr(run, k)  # what the case sampled in the first match
    b.close()
    leave(a)
    join(run, lambda bed: a.exec("lanAutoStartAgain()"))


def leave(a):
    """From the match to the main menu, in the same program."""
    a.exec("leaveGame()")
    end = time.time() + 60
    while a.clock() is not None:
        if time.time() > end:
            raise RuntimeError("the host did not leave the first match")
        time.sleep(0.5)
    time.sleep(3)


SAVE = "mptest-saved"


def save_and_restore(run):
    """Both, paused at the same step after the last look, save the match, close and start again, and the host's lobby loads it."""
    saved, second = run.snaps[-1], min(c.clock() for c in run.copies) / 1000
    if run.mode == "drop":
        return drop(run, saved, second)
    for c in run.copies:
        folder = c.profile().parent.parent / "Savegame"
        for old in folder.glob(SAVE + "*"):
            old.unlink()
        c.exec(f'saveGame("{SAVE}")')
        end = time.time() + 20
        while not any(p.stat().st_size for p in folder.glob(SAVE + "*")):
            if time.time() > end:
                raise RuntimeError(f"{c.bed.name} saved nothing in {folder}")
            time.sleep(0.3)
    time.sleep(1)
    if run.mode == "reload":
        a, b = run.copies
        world = a.tb.D.world(a.proc())
        b.close()
        leave(a)
        load(run, saved, second, lambda bed: a.exec(f'lanAutoStartAgain("{SAVE}.age3Ysav")'))
        print(f"  the host's world was at {world:#x} and is at {a.tb.D.world(a.proc()):#x}", flush=True)
        return
    both(run.copies, lambda c: c.close())
    bed = run.copies[0].bed
    cfg = next(p for p in (bed / "engine-ext" / "engine-ext.cfg", bed / "Startup" / "wol.cfg") if p.is_file())
    text = cfg.read_text(encoding="utf-8")
    cfg.write_text(text.replace("lanAutoStart host", f"lanAutoStart host restore={SAVE}.age3Ysav", 1), encoding="utf-8")
    load(run, saved, second)


def drop(run, saved, second):
    """The guest's program dies; the host saves the match in the window that comes up, leaves, and hosts it again."""
    a, b = run.copies
    folder = a.profile().parent.parent / "Savegame"
    before = {p.name for p in folder.glob("unresponsive_recovery*.age3Ysav")}
    a.exec("pause(0)")
    time.sleep(1)
    subprocess.run(["taskkill", "/F", "/PID", str(b.proc().pid)], capture_output=True)
    since, made = time.time(), None
    while not made:
        time.sleep(4)
        if time.time() - since > 100:
            raise RuntimeError("the host saved nothing after the guest's program died")
        if time.time() - since > 20:
            a.tb.scaled_click((758, 1028))      # Save
            time.sleep(2)
            made = next((p for p in folder.glob("unresponsive_recovery*.age3Ysav") if p.name not in before and p.stat().st_size), None)
    a.shot(run.folder / "drop.png")
    print(f"  the guest died; {made.name} written {time.time() - since:.0f} s later, {made.stat().st_size} bytes", flush=True)
    time.sleep(2)
    a.tb.scaled_click((1152, 1028))             # Leave Game
    end = time.time() + 60
    while a.clock() is not None:
        if time.time() > end:
            raise RuntimeError("the host did not leave the match")
        time.sleep(0.5)
    time.sleep(4)
    b.close()
    load(run, saved, second, lambda bed: a.exec(f'lanAutoStartAgain("{made.name}")'))


def replay(run):
    """The match over and paused, each copy plays its own recording to the end, which must be the end of the match."""
    ends = run.snaps[-1]

    def one(copy, was):
        folder = copy.profile().parent.parent / "Savegame"
        leave(copy)
        name = max(folder.glob("Record Game*.age3Yrec"), key=lambda p: p.stat().st_mtime).name
        if copy is not run.copies[0]:
            copy.close()
            cfg = next(p for p in (copy.bed / "engine-ext" / "engine-ext.cfg", copy.bed / "Startup" / "wol.cfg") if p.is_file())
            cfg.write_text(re.sub(r"(?m)^lanAutoStart.*$", "", cfg.read_text(encoding="utf-8")), encoding="utf-8")
            copy.tb.launch(copy.bed)
        copy.exec(f'enterRecordGameMode("{name}")')
        end, last, since = time.time() + 90 + 1.5 * was["time"] / 1000, None, time.time()
        while time.time() < end:
            time.sleep(1)
            now = copy.clock()
            if now != last:
                last, since = now, time.time()
            elif now and time.time() - since > 6:
                break
        return copy.state()

    states = both(run.copies, lambda c: one(c, ends[run.copies.index(c)]))
    for copy, was, now in zip(run.copies, ends, states):
        if now is None:
            run.diffs.append(f"{copy.letter}: the recording did not play to its end (out of sync?)")
            continue
        print(f"  the recording of {copy.letter} stopped at {now['time']} ms; the match at {was['time']}", flush=True)
        known = len(run.diffs)
        # The game pays the experience of a match that is over, and the shipments it is worth, as the recording ends.
        was, now = ({**s, "res": {k: v[:5] + v[7:] for k, v in s["res"].items()}} for s in (was, now))
        run.compare_two(was, now)
        run.diffs[known:] = [f"{copy.letter}, match / recording: {d}" for d in run.diffs[known:]]


def load(run, saved, second, host=None):
    """Both into the saved match, which must be as it was."""
    run.loading = True
    try:
        join(run, host)
        run.loaded = True
        fine = snapshot(run)
    finally:
        del run.loading
        vars(run).pop("loaded", None)
    if not fine:
        return
    for was, now, c in zip(saved, run.snaps[-1], run.copies):
        # without the shots in the air and what lights up an attacker for a moment
        lasting = [{k for k, u in s["units"].items() if "Projectile" not in u[0] and "Revealer" not in u[0]} for s in (was, now)]
        gone, new = lasting[0] - lasting[1], lasting[1] - lasting[0]
        # in a fight units come and go while the match waits to be paused, so only a prompt look tells
        if len(gone) + len(new) > 2 + len(was["units"]) // 20 and now["time"] - was["time"] < 5000:
            run.diffs.append(f"{c.letter}: after the load {len(gone)} units are missing and {len(new)} are new")
    run.snaps.pop()             # the case's own looks keep their places
    print(f"  saved at {second:.1f} s, loaded and compared at {run.copies[0].clock() / 1000:.1f} s", flush=True)


def join(run, host=None):
    """Both games from nothing to a running match; `host` starts the first one another way."""
    a, *guests = run.copies
    seats, rows = run.case.seats, {}
    humans = [i for i, who in enumerate(seats) if who != "ai"]
    with cf.ThreadPoolExecutor(len(run.copies)) as pool:
        first = pool.submit(host or a.tb.launch, a.bed)
        end = time.time() + 60
        while f"{a.ip}:2299" not in udp() and time.time() < end and (host or not first.done()):
            time.sleep(0.5)
        later = []
        if "ai" in seats and not vars(run).get("loading"):  # a saved match has them in; else before a guest takes the row
            later.append(pool.submit(guests[0].tb.launch, guests[0].bed))
            time.sleep(6)               # its lobby is on screen a little after its port opens
            for row in (i for i, who in enumerate(seats) if who == "ai"):
                for point in ((630, 139 + ROW * row), *[(627, 606)] * 7, (330, 500)):
                    a.tb.scaled_click(point)
                    time.sleep(0.15 if point[1] == 606 else 0.7)
        for k, c in enumerate(guests):
            if k or not later:
                later.append(pool.submit(c.tb.launch, c.bed))
            if k + 1 < len(guests):  # one after another, so each gets the row of its number
                end = time.time() + 90
                while f"{c.ip}:2300" not in udp() and time.time() < end:
                    time.sleep(1)
        first.result(), [x.result() for x in later]
    end = time.time() + 60
    while time.time() < end:
        ports = udp()
        if all(f"{c.ip}:2300" in ports for c in run.copies):
            break
        time.sleep(1)
    else:
        raise RuntimeError("a copy did not join")
    settled(run.copies)
    if vars(run).get("loading"):        # each game saved its own camera: "Savefile doesn't match. Do you want to request it now?"
        for c in guests:
            c.tb.scaled_click((826, 536))
        time.sleep(6)
        settled(run.copies)
    if run.case.lobby:
        run.case.lobby(run)
        settled(run.copies)
    rows = dict(zip(run.copies, humans))
    for i, team in enumerate(run.case.teams):
        c = next((c for c, row in rows.items() if row == i), a)     # the host chooses for the computer
        for point in ((1062, 123 + ROW * i), (960, 127 + ROW * i + 38 * team)):
            c.tb.scaled_click(point)
            time.sleep(0.6)
    if run.case.teams:
        settled(run.copies)
    if "ai" in seats:
        for row in (i for i, who in enumerate(seats) if who == "ai"):
            a.tb.scaled_click(READY(row))
            time.sleep(0.3)
    lights = {c: (READY(row), light(c, READY(row))) for c, row in rows.items()}
    a.shot(run.folder / "lobby.png")
    for c in (*guests, a):
        ready(c, *lights[c])
    end, look = time.time() + 180, time.time() + 12
    while time.time() < end:
        if all((c.clock() or 0) > 200 for c in run.copies):
            return
        if time.time() > look and not any(c.clock() for c in run.copies):
            look = time.time() + 12
            for c in (*guests, a):  # somebody's Ready was taken back
                if same(light(c, lights[c][0]), lights[c][1]):
                    ready(c, *lights[c])
        time.sleep(0.3)
    raise RuntimeError("the match did not start")


def alive(run):
    """False when a game closed or its world went away (the out of sync message leaves the match)."""
    return all(c.clock() is not None for c in run.copies)


def still(run, seconds=0.4):
    """Whether every copy stands at the same moment."""
    before = [c.clock() for c in run.copies]
    time.sleep(seconds)
    return None not in before and len(set(before)) == 1 and before == [c.clock() for c in run.copies]


def snapshot(run, last=False, first=False):
    """Pauses the match (the pause is an order of the game: both stop at the same step) and compares."""
    a = run.copies[0]
    loaded = vars(run).get("loaded")
    if not (loaded and still(run, 1)):      # a match saved in a pause loads in it, and the order would end that pause
        a.exec("pause(1)")
    end, again = time.time() + 12, time.time() + 3
    while time.time() < end and not still(run):
        if loaded and time.time() > again:  # it was paused after all, and the order above let it go on
            a.exec("pause(1)")
            again = time.time() + 3
    states = both(run.copies, lambda c: c.state())
    if None in states:
        run.oos = True
        return False
    known = len(run.diffs)
    run.compare(states)
    if len(run.diffs) > known:
        # Read in the middle of a step, or while one copy was still catching up? A real difference is there a moment later too.
        a.exec("pause(0)")
        time.sleep(2)
        a.exec("pause(1)")
        end = time.time() + 12
        while time.time() < end and not still(run):
            pass
        again = both(run.copies, lambda c: c.state())
        if None in again:
            run.oos = True
            return False
        del run.diffs[known:]
        run.compare(again)
        states = again
    if first:
        run.first = states
    else:
        run.snaps.append(states)
    if not last:
        a.exec("pause(0)")
        if loaded:
            time.sleep(2)
            if still(run, 1):
                a.exec("pause(0)")
    return True


def orders(run, who, commands):
    if who == "all":
        sides = run.copies
    else:
        sides = [who] if isinstance(who, Copy) else [run.copy(w) for w in (("me", "op") if who == "both" else (who,))]
    for copy in sides:
        batch = []

        def flush():
            if batch:
                copy.exec(*batch)
                batch.clear()

        for c in (commands(run, copy) if callable(commands) else commands):
            if callable(c):
                flush()
                orders(run, copy, c)
            elif isinstance(c, tuple) and c[0] == "click":
                flush()
                copy.tb.scaled_click((c[1], c[2]))
                time.sleep(0.4)
            elif isinstance(c, tuple) and c[0] == "wait":
                flush()
                time.sleep(c[1])
            elif isinstance(c, tuple) and c[0] == "key":
                flush()
                copy.tb.posted_key(c[1])
                time.sleep(0.2)
            else:
                batch.append(ids(run, run.fill(c), copy))
        flush()


def ids(run, text, copy):
    def one(m):
        found = sorted(u for u, (proto, player, *_) in copy.state()["units"].items()
                       if proto.lower() == m[1].lower() and player == copy.player)
        k = int(m[2] or 0)
        if k >= len(found):
            raise RuntimeError(f"no unit {m[0]} for an order")
        return str(found[k])
    return re.sub(r"\{id:(\w+)(?::(\d+))?\}", one, text) if "{id:" in text else text


def play(run, start=0, stop=None):
    """The orders and looks of the case, or those after `start` and up to `stop`, where a last look leaves the match paused."""
    case = run.case
    todo = [(1, 0, None, None)] + [(t, 1, w, c) for t, w, c in case.orders] + [(t, 2, None, None) for t in case.snaps]
    todo = sorted(todo, key=lambda x: x[:2]) + [(case.secs, 3, None, None)]
    todo = [x for x in todo if start < x[0] and (stop is None or x[0] <= stop)]
    if stop:
        todo.append((stop, 4, None, None))
    stuck, last = time.time(), None
    for at, kind, who, commands in todo:
        while True:
            clocks = [c.clock() for c in run.copies]
            if None in clocks:
                run.oos = not case.ends
                return
            if clocks != last:
                last, stuck = clocks, time.time()
            elif case.over and run.snaps and time.time() - stuck > 20:
                return  # one side has won: the clocks stand and the match is judged as it was at the last look
            elif time.time() - stuck > 60:
                raise RuntimeError(f"the clocks stood at {clocks} for 60 s")
            if min(clocks) >= at * 1000:
                break
            time.sleep(0.15)
        if kind == 1:
            orders(run, who, commands)
        elif not snapshot(run, last=kind >= 3, first=kind == 0):
            return


def pack_script(copy, pack, *more):
    """Runs a pack's own installer on a copy; its --restore takes it out."""
    script = REPO / "wol-fixes" / pack / "apply_fix.py"
    p = subprocess.run([sys.executable, "-I", str(script), str(copy.bed), *more], capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError(f"{pack} {' '.join(more)}: {(p.stdout + p.stderr).strip()[-300:]}")
    marks = copy.bed / "_mptest-packs.txt"
    packs = marks.read_text(encoding="utf-8").split() if marks.exists() else []
    packs = [x for x in packs if x != pack] + ([pack] if "--restore" not in more else [])
    marks.write_text("\n".join(packs), encoding="utf-8")


def remove_packs(copy):
    marks = copy.bed / "_mptest-packs.txt"
    for pack in reversed(marks.read_text(encoding="utf-8").split() if marks.exists() else []):
        pack_script(copy, pack, "--restore")


def created(specs, bed):
    """In a match the trigger effect Unit Create makes nothing (seen on 2026-12-30: trUnitCreate runs, the unit never comes), so
    what a case creates by it is placed by the map: at second 1 or 2 as it is, later as a wagon that then changes its type.
    A unit the copy's data does not have (the control of a pack) is left out."""
    known = {n.lower() for n in re.findall(r"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]([^'\"]+)",
                                           (bed / "data" / "protoy.xml").read_text(encoding="utf-8", errors="replace"), re.I)} if bed else None
    out, late = [], []
    groups = sum(re.match(r"p\d=", s) is not None for s in specs)
    for spec in specs:
        m = re.fullmatch(r"at(\d+)=Unit Create(?: Multi)?;(.*)", spec)
        if not m:
            out.append(spec)
            continue
        got = dict(x.split("=", 1) for x in m[2].split(";"))
        if known is not None and got["ProtoName"].lower() not in known:
            continue
        soon, proto = int(m[1]) <= 2, got["ProtoName"]
        late.append(f"p{got['PlayerID']}={proto if soon else 'BankWagon'}*{got.get('Count', 1)}@{got['Location'][3:]}")
        if not soon:
            late.append(f"at{m[1]}=Change Unit Type;SrcObject=g{groups}.0;ProtoUnit={proto}")
        groups += 1
    return out + late


def test_map(case, me, bed=None):
    """The map's specs with the player numbers in place. A case thinks in a map of 80 m unless it says a size, but WoL lets no
    building stand nearer than 65 m to an enemy's first Town Center, so such a case is played in the middle of one of 120 m,
    at the same distances in metres."""
    specs = [s.replace("{me}", str(me)).replace("{op}", str(3 - me)) for s in case.map]
    if not any(s.startswith("size=") for s in specs):
        near = lambda m: m[1] + ",".join(f"{.5 + (float(v) - .5) * 80 / 120:.4f}" for v in m.group(2, 3))  # noqa: E731
        specs = ["size=120"] + [re.sub(r"(@|pt:)([0-9.]+),([0-9.]+)", near, s) for s in specs]
    return created(specs, bed) + ([] if case.bare else KEEP)


def prepare_case(case, mode, copies, me):
    """Files of both copies for this case and mode: the first copy gets the edits, the second the same bytes."""
    both(copies, lambda c: (c.restore(), remove_packs(c)))  # the reverse of the order they go in: packs, then the data's edits
    op = 3 - me
    for c in copies:
        on = mode in ("on", "swap", "again", "restore", "reload", "drop", "replay") or (mode == "mixed" and c.player == me)
        lines = [line for k, v in case.keys.items() for line in (v or k).split("\n")] if on else []
        lines += case.new_ui() or []
        # WoL's exe does not find its data without ignoreRegistryPath.
        drop = {k.lower() for k, v in case.keys.items() if v or not on} - {"ignoreregistrypath"}
        c.setup(case.setup, [*case.extra, *lines], case.rules, drop)
        c.edit_profile({"gamenumplayers": len(case.seats), "gamemapname": case.map if isinstance(case.map, str) else TEST_MAP,
                        "gamefilename": case.map if isinstance(case.map, str) else TEST_MAP, "gamestartingage": case.age,
                        "gamerestrictpause": "false", "gamerecordgame": "true", "gamecampaignshownhcnote": str("obs" in case.seats).lower(),
                        "gameallowcheats": "false", "gamestartwithtreaty": "false"},
                       [("LastSelectedSPHC", c.home_city(case.civs[c.player == op if c.player < 3 else (c.player - 1) % len(case.civs)], *(d.get("op" if c.player == op else "me", ()) for d in (case.cards, case.unlocked))))])
    if case.new_ui():
        both(copies, lambda c: pack_script(c, NEW_UI, "--no-cfg"))
    for pack in case.packs if mode != "off" or case.packs_in_control else ():
        for c in copies:
            if mode != "mixed" or c.player == me or case.packs_in_control:  # as the keys: in "me"'s copy alone
                pack_script(c, pack, "--no-cfg")
    first = Data(copies[0])
    if case.empty_crates and not (case.packs and mode == "mixed" and not case.packs_in_control):  # there the two copies' files differ
        first.empty_crates()
    if case.data:
        case.data(first)
    if not isinstance(case.map, str):
        for ext in ("xs", "xml"):
            copies[0].keep(f"RM4/{TEST_MAP}.{ext}")
            first.changed.append(f"RM4/{TEST_MAP}.{ext}")
        copies[0].tb.write_map(copies[0].bed, TEST_MAP, test_map(case, me, copies[0].bed))
        copies[0].keep(mapsums.LIST)
        mapsums.sync(copies[0].bed)
        first.changed.append(mapsums.LIST)
    for rel in first.changed:
        for c in copies[1:]:
            c.keep(rel)
            (c.bed / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(copies[0].bed / rel, c.bed / rel)


def asked_units(run):
    """{(proto, player): how many} of the test map's groups. What does not fit where it is asked is left out by the game."""
    out = {}
    for spec in test_map(run.case, run.me, run.copies[0].bed) if not isinstance(run.case.map, str) else ():
        m = re.fullmatch(r"p(\d)=(\w+)\*(\d+)@.*", spec)
        if m:
            out[m[2], int(m[1])] = out.get((m[2], int(m[1])), 0) + int(m[3])
    return out


def judge(run):
    """{key: (verdict, text)} of the mode just played."""
    out, control = {}, run.mode == "off"
    for key in run.case.keys:
        check = run.case.expect.get(key)
        if check is None:
            out[key] = ("no check", "")
            continue
        try:
            text = check(run)
            out[key] = (("same as with the key" if key in run.case.same else "FAILED: the control shows it too") if control
                        else "works", str(text))
        except Missing as e:
            out[key] = ("absent, as it must" if control else "FAILED: no effect", str(e))
        except Exception as e:  # noqa: BLE001  (a bad check must not lose the run)
            out[key] = ("the check itself failed", f"{type(e).__name__}: {e}")
    return out


def run_case(case, mode, pair):
    folder = OUT / case.name / mode
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    pairs = [int(x) for x in str(pair).split(",")]
    people = sum(who != "ai" for who in case.seats)
    if people > 2 * len(pairs):
        sys.exit(f"mptest: {case.name} needs {people} copies: --pair 2,3")
    copies = [Copy("ABCDEF"[2 * i + k], p, k + 1) for i, p in enumerate(pairs) for k in (0, 1)][:people]
    for c, row in zip(copies, [i for i, who in enumerate(case.seats) if who != "ai"]):
        c.player, c.host_ip = row + 1, copies[0].ip
    run = Run(case, mode, copies, folder)
    started, error, seen = time.time(), "", None
    try:
        both(copies, lambda c: c.close())
        prepare_case(case, mode, copies, run.me)
        join(run)
        for c in () if "randomcivlobby" in map(str.lower, case.keys) else copies:
            asked = case.civs[c.player == run.op if c.player < 3 else (c.player - 1) % len(case.civs)]
            if "obs" not in case.seats and c.civ().lower() != asked.lower():
                raise RuntimeError(f"player {c.player} plays {c.civ()}, not {asked}")
        if mode in ("restore", "reload", "drop"):
            half = case.save_at or case.secs // 2
            play(run, stop=half)
            if not run.oos and not run.diffs:
                looks = len(run.snaps)
                save_and_restore(run)
                run.snaps = run.snaps[:looks - 1]  # nor the look at the save, unless it was one of the case's
                play(run, start=half)
        else:
            play(run)
        if mode == "replay" and not run.oos and not run.diffs:
            seen = judge(run)
            replay(run)
        if mode == "again" and not run.oos and not run.diffs:
            rejoin(run)
            play(run)
    except (Exception, SystemExit) as e:  # noqa: BLE001
        error = f"{type(e).__name__}: {e}"
        (folder / "error.txt").write_text(traceback.format_exc(), encoding="utf-8")
    both(copies, lambda c: c.shot(folder / f"end-{c.letter}.png"))
    keys = seen or (judge(run) if run.snaps and not error else {})  # some checks read the running games
    both(copies, lambda c: c.close())
    if not seen and any(v[0] == "FAILED: no effect" for v in keys.values()):  # and some keys write their totals at exit
        keys.update({k: v for k, v in judge(run).items() if keys[k][0] == "FAILED: no effect" and v[0] == "works"})
    for c in copies:
        (folder / f"log-{c.letter}.txt").write_text(c.log(), encoding="utf-8")
    failed = sorted({line.strip() for c in copies for line in c.log().splitlines() if "FAILED" in line})
    asked, short = asked_units(run), []
    for (proto, player), n in asked.items():
        found = len(run.units(proto, player, "start")) if run.first else 0
        if run.first and found < n:
            short.append(f"{found} of {n} {proto} of player {player} on the map")
    result = {"case": case.name, "mode": mode, "setup": case.setup, "pair": pair, "when": time.strftime("%Y-%m-%d %H:%M"),
              "seconds": round(time.time() - started), "error": error, "out of sync": run.oos, "diffs": run.diffs[:40],
              "clock": run.snaps[-1][0]["time"] if run.snaps else None, "keys": keys, "log FAILED": failed[:20], "not placed": short}
    result["ok"] = not (error or run.oos or run.diffs or not run.snaps) and all(
        not v[0].startswith(("FAILED", "the check")) for v in keys.values())
    (folder / "result.json").write_text(json.dumps(result, indent=1, ensure_ascii=False), encoding="utf-8")
    (folder / "snaps.json").write_text(json.dumps([run.first, *run.snaps]), encoding="utf-8")
    (folder / "samples.pickle").write_bytes(pickle.dumps({k: v for k, v in vars(run).items() if k not in BARE_RUN}))
    print(f"{'ok  ' if result['ok'] else 'FAIL'} {case.name} [{mode}] {result['seconds']} s"
          + (f" | {error}" if error else "") + (" | OUT OF SYNC" if run.oos else "")
          + (f" | {len(run.diffs)} differences: {run.diffs[0]}" if run.diffs else ""), flush=True)
    for key, (verdict, text) in keys.items():
        print(f"       {key}: {verdict} | {text}", flush=True)
    for line in [*short, *(f"log: {x}" for x in failed[:6])]:
        print(f"       {line}", flush=True)
    return result["ok"]


BARE_RUN = ("case", "mode", "copies", "folder", "me", "op", "snaps", "diffs", "oos", "first")  # the rest a case sampled itself


class Finished:
    """A copy of a match that is over: its log. What a check would read in the running game is gone."""

    def __init__(self, folder, letter, player):
        self.letter, self.player, self.text = letter, player, (folder / f"log-{letter}.txt").read_text(encoding="utf-8")

    def log(self):
        return self.text


def rejudge(case, mode):
    """The verdicts of a finished match again, from its files, after a check was mended. A check that needs the running game
    keeps the verdict it gave then."""
    folder = OUT / case.name / mode
    if not (folder / "snaps.json").exists():
        return
    old = json.loads((folder / "result.json").read_text(encoding="utf-8"))
    states = json.loads((folder / "snaps.json").read_text(encoding="utf-8"))
    if old["error"] or not states[0] or set(old["keys"]) != set(case.keys):
        return
    for state in (s for pair in states for s in pair):
        for part in ("units", "res", "pop", "techs"):  # the first look has the units and the resources alone
            state[part] = {int(k): v for k, v in state.get(part, {}).items()}
    run = Run(case, mode, [Finished(folder, "ABCD"[k], k + 1) for k in range(len(states[0]))], folder)
    run.first, *run.snaps = states
    samples = folder / "samples.pickle"
    if samples.exists():
        vars(run).update(pickle.loads(samples.read_bytes()))
    mended = False
    if old["diffs"] and all(re.match(r"\d+\.\d\d s: ", d) for d in old["diffs"]):  # not those of a load or a recording
        for pair in states:
            run.compare(pair)
        mended = run.diffs[:40] != old["diffs"]
        old["diffs"] = run.diffs[:40]
    keys = {k: old["keys"][k] if v[0].startswith("the check") else list(v) for k, v in judge(run).items()}
    if not samples.exists():  # an older run: what a case sampled during the match is lost, so a check may miss it
        for k, v in keys.items():
            if old["keys"][k][0] == "works" and v[0] == "FAILED: no effect":
                print(f"kept {case.name} [{mode}] {k}: its samples were not saved")
                keys[k] = old["keys"][k]
    changed = {k: v for k, v in keys.items() if v[0] != old["keys"][k][0]}
    if keys == old["keys"] and not mended:
        return
    ok = not (old["out of sync"] or old["diffs"]) and all(not v[0].startswith(("FAILED", "the check")) for v in keys.values())
    old.update(keys=keys, ok=ok)
    old["judged again"] = time.strftime("%Y-%m-%d %H:%M")
    (folder / "result.json").write_text(json.dumps(old, indent=1, ensure_ascii=False), encoding="utf-8")
    if changed or mended:
        print(f"{'ok  ' if ok else 'FAIL'} {case.name} [{mode}]")
        for key, (verdict, text) in changed.items():
            print(f"       {key}: {verdict} | {text}")


# --- the cases ------------------------------------------------------------------------------------

def load_cases():
    out = {}
    for path in sorted(CASES_DIR.glob("*.py")):
        if path.name.startswith("_"):
            continue
        spec = importlib.util.spec_from_file_location(f"mptest_cases_{path.stem}", path)
        module = importlib.util.module_from_spec(spec)
        sys.modules.setdefault("mptest", sys.modules[__name__])
        spec.loader.exec_module(module)
        for case in module.CASES:
            if case.name in out:
                sys.exit(f"mptest: two cases are called {case.name}")
            case.theme = path.stem
            out[case.name] = case
    return out


def chosen(names, cases):
    out = []
    for name in names or cases:
        found = [c for c in cases.values() if name in (c.name, c.theme)]
        if not found:
            sys.exit(f"mptest: no case or theme {name}")
        out += [c for c in found if c not in out]
    return out


def catalog():
    data = json.loads((TOOLS / "modder-tool" / "modder_tool" / "catalog.json").read_text(encoding="utf-8"))
    return {k["key"]: k for k in data["keys"]}


def light_copy(theme):
    """A folder with the text data of the mod and nothing else, to check a theme's cases with no game copy."""
    bed = OUT / "_check" / theme
    if not (bed / "age3y.exe").is_file():
        for rel in ("data/tactics", "data/abilities", "data/placementrules", "Startup", "trigger3", "art/_none"):
            if (STEAM / rel).is_dir():
                shutil.copytree(STEAM / rel, bed / rel, dirs_exist_ok=True)
        (bed / "RM4").mkdir(parents=True, exist_ok=True)
        for path in [*(STEAM / "data").glob("*.xml"), *(STEAM / "RM4").glob("*.x*")]:
            shutil.copy2(path, bed / path.parent.name / path.name)
        shutil.copy2(STEAM / "age3y.exe", bed / "age3y.exe")
    return Copy("A", 1, 1, bed)


def check_case(case, copy):
    """The problems of a case that show without the game."""
    bad, known = [], {k.lower() for k in catalog()}
    bad += [f"unknown key {k}" for k in case.keys if k != "everything" and k.lower() not in known and not (REPO / "wol-fixes" / k).is_dir()]
    bad += [f"no pack {p}" for p in case.packs if not (REPO / "wol-fixes" / p / "apply_fix.py").is_file()]
    bad += [f"{k}: no check in expect" for k in case.keys if k not in case.expect]
    bad += [f"expect has {k}, which is not in keys" for k in case.expect if k not in case.keys]
    copy.restore()
    data = Data(copy)
    try:
        if case.data:
            case.data(data)
        for rel in data.changed:
            if rel.endswith((".xml", ".tactics")):
                well_formed(rel, data.read(rel)[0], bad)
        protos = set(re.findall(r"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]([^'\"]+)", data.read("data/protoy.xml")[0]))
        for pack in case.packs:         # the units that a pack adds
            for path in (REPO / "wol-fixes" / pack).rglob("*"):
                if path.suffix in (".xml", ".py", ".txt"):
                    protos |= set(re.findall(r"\w+", path.read_text(encoding="utf-8", errors="ignore")))
        if not isinstance(case.map, str):
            specs = test_map(case, 1)
            bad += [f"no proto {m[1]}" for s in specs if (m := re.match(r"p\d=(\w+)\*", s)) and m[1] not in protos]
            size = next((int(s[5:]) for s in specs if s.startswith("size=")))
            for s in specs:  # the map is a circle: outside it nothing is placed, and nothing fits on a Town Center
                m = re.match(r"(p\d=\w+)\*\d+@([0-9.]+),([0-9.]+)", s)
                if m and s not in KEEP:
                    x, z = float(m[2]), float(m[3])
                    if ((x - .5) ** 2 + (z - .5) ** 2) ** .5 > .46:
                        bad.append(f"{m[1]}: outside the round map (0.46 of its side from the middle at most)")
                    if not case.bare and min(abs(x - .23) + abs(z - .23), abs(x - .77) + abs(z - .77)) * size < 7:
                        bad.append(f"{m[1]}: on a Town Center of KEEP")
            copy.keep(f"RM4/{TEST_MAP}.xs"), copy.keep(f"RM4/{TEST_MAP}.xml")
            copy.tb.write_map(copy.bed, TEST_MAP, specs)
        elif not (copy.bed / "RM4" / f"{case.map}.xs").is_file():
            bad.append(f"no map {case.map}")
    except (Exception, SystemExit) as e:  # noqa: BLE001
        bad.append(f"{type(e).__name__}: {e}")
    copy.restore()
    return bad


def well_formed(rel, text, bad):
    import xml.etree.ElementTree as ET
    try:
        ET.fromstring(re.sub(r"^\ufeff?<\?xml[^>]*\?>", "", text).encode("utf-8", "replace"))
    except ET.ParseError as e:
        bad.append(f"{rel}: {e}")


def prepare(pairs):
    for pair in pairs:
        for player in (1, 2):
            c = Copy("AB"[player - 1], pair, player)
            c.restore()
            c.setup("ext", [], 0)
            c.tb.profile_isolate(c.bed)
            c.tb.profile_video(c.bed, True)
            path = c.profile()
            text = path.read_bytes().decode("utf-16")
            text = re.sub(r"<GUID>[^<]*<", f"<GUID>{{{str(uuid.uuid4()).upper()}}}<", text, count=1)
            text = re.sub(r'(<Setting Name="optionskirmishnickname">)[^<]*', rf"\g<1>Player{c.letter}{pair}", text)
            path.write_bytes(text.encode("utf-16"))
            print(f"{c.bed.name}: {c.ip}, {[c.home_city(v) for v in ('British', 'French')]}")


def results(argv):
    cases, runs = load_cases(), {}
    for path in OUT.glob("*/*/result.json"):
        if not path.parts[-3].startswith("_"):  # set aside by hand: runs that were not judged
            r = json.loads(path.read_text(encoding="utf-8"))
            runs[r["case"], r["mode"]] = r
    modes = {"on": "Both players", "swap": "Roles changed", "mixed": "One player only", "off": "Without it", "more": "Other runs"}
    words = {"works": "works", "absent, as it must": "no effect", "not in this copy, as it must": "no effect"}
    rows, notes = [], []
    for case in cases.values():
        if case.name.startswith(("probe", "harness")):
            continue
        more = [m for m in ("again", "restore", "reload", "drop", "replay") if (case.name, m) in runs]
        if case.note:
            notes.append((case.name, " ".join(case.note.split())))
        for key in case.keys:
            cells, seen = dict.fromkeys(modes, ""), ""
            for mode in (*case.modes, *more):
                r = runs.get((case.name, mode))
                verdict, found = r["keys"].get(key, ("", ""))[:2] if r else ("", "")
                sync = "not run" if not r else ("error" if r["error"] else "OUT OF SYNC" if r["out of sync"] else
                                                f"{len(r['diffs'])} differences" if r["diffs"] else "in step")
                text = sync + (f", {words.get(verdict, verdict)}" if verdict else "")
                if mode in more:
                    cells["more"] += ("; " if cells["more"] else "") + f"{mode}: {text}"
                else:
                    cells[mode] = text
                if verdict == "works" and (not seen or mode == "on"):
                    seen = re.sub(r"[A-Z]:\\[^|]*\\(?=AI4|RM4|engine-ext|Startup)", "", " ".join(found.split())).replace("|", "/")
            rows.append((key, {"ext": "beside WoL's", "uhc": "ours alone"}.get(case.setup, case.setup), case.name, *cells.values(),
                         seen if len(seen) < 180 else seen[:177] + "..."))
    rows.sort(key=lambda r: (r[0].lower(), r[2]))
    text = "| Key or pack | DLL | Case | " + " | ".join(modes.values()) + " | What was seen |\n" + "|---" * 9 + "|\n"
    text += "".join("| " + " | ".join((f"`{r[0]}`", *r[1:])) + " |\n" for r in rows)
    text += "\n## What each case plays\n\n" + "".join(f"- `{name}`: {note}\n" for name, note in sorted(notes))
    if argv and argv[0]:  # the file keeps what it says above the mark
        path, mark = pathlib.Path(argv[0]), "<!-- results: written by mptest.py results --md -->\n"
        head = path.read_text(encoding="utf-8").split(mark)[0] if path.is_file() else ""
        path.write_text(head + mark + "\n" + text, encoding="utf-8")
    else:
        sys.stdout.reconfigure(encoding="utf-8")
        print(text)


def clean(pairs):
    """The files the game reads in a match, against Steam's WoL: what a run that broke off left behind shows here."""
    def one(copy):
        copy.close()
        copy.restore()
        remove_packs(copy)
        odd = []
        for top in ("data", "RM4", "trigger3", "AI4", "art"):
            theirs = {p.relative_to(STEAM).as_posix().lower(): p for p in (STEAM / top).rglob("*") if p.is_file()}
            ours = {p.relative_to(copy.bed).as_posix().lower(): p for p in (copy.bed / top).rglob("*") if p.is_file()}
            for rel in sorted(set(theirs) | set(ours)):
                a, b = theirs.get(rel), ours.get(rel)
                if a is None or b is None:
                    odd.append(f"{'only in the copy' if a is None else 'missing'}: {rel}")
                elif a.stat().st_size != b.stat().st_size or (top != "art" and a.read_bytes() != b.read_bytes()):
                    odd.append(f"differs: {rel}")
        return [x for x in odd if not x.endswith("data/stringtabley.xml")]  # its string 42265 is the copy's own folder
    copies = [Copy("AB"[k - 1], pair, k) for pair in pairs for k in (1, 2)]
    bad = both(copies, one)
    for copy, odd in zip(copies, bad):
        print(f"{'ok  ' if not odd else 'ODD '} {copy.bed.name}" + "".join(f"\n       {x}" for x in odd[:12])
              + (f"\n       and {len(odd) - 12} more" if len(odd) > 12 else ""), flush=True)
    sys.exit(1 if any(bad) else 0)


def share_out(picked, opts, again):
    """Every match in a program of its own, on whichever pair is free. One line per match as it ends."""
    jobs = queue.Queue()
    for c in picked:
        for mode in (opts["--mode"].split(",") if opts["--mode"] else c.modes):
            jobs.put((c.name, mode))
    total, failed, began, launch = jobs.qsize(), [], time.time(), threading.Lock()

    def work(pair):
        while True:
            try:
                name, mode = jobs.get_nowait()
            except queue.Empty:
                return
            with launch:  # two games that start in the same second fight for the disk
                time.sleep(3)
            out = subprocess.run([sys.executable, "-I", __file__, "run", name, "--mode", mode, "--pair", str(pair),
                                  *(["--again"] if again else [])], capture_output=True, text=True, encoding="utf-8", errors="replace")
            text = "\n".join(x for x in out.stdout.splitlines() if x.startswith(("ok  ", "FAIL", "       ", "done ")))
            print(text or f"FAIL {name} [{mode}]: {(out.stderr or out.stdout)[-600:]}", flush=True)
            if out.returncode:
                failed.append(f"{name} [{mode}]")

    with cf.ThreadPoolExecutor() as pool:
        for job in [pool.submit(work, int(p)) for p in opts["--pairs"].split(",")]:
            job.result()
    print(f"mptest: {total} matches in {(time.time() - began) / 60:.1f} min, {len(failed)} failed: {', '.join(failed) or '-'}")
    sys.exit(1 if failed else 0)


def main(argv):
    if not argv or argv[0] not in ("prepare", "clean", "list", "check", "run", "rejudge", "results"):
        sys.exit(__doc__)
    sys.stdout.reconfigure(errors="replace")
    opts = {"--pair": "1", "--pairs": "1,2,3", "--mode": "", "--md": ""}
    names, rest = [], argv[1:]
    while rest:
        a = rest.pop(0)
        if a in opts:
            opts[a] = rest.pop(0)
        elif not a.startswith("-"):
            names.append(a)
        elif a != "--again":  # with no name a run plays every case: --help must not start them all
            sys.exit(f"mptest: no option {a}\n\n{__doc__}")
    if argv[0] == "prepare":
        return prepare([int(p) for p in opts["--pairs"].split(",")])
    if argv[0] == "clean":
        return clean([int(p) for p in opts["--pairs"].split(",")])
    if argv[0] == "results":
        return results([opts["--md"]])
    cases = load_cases()
    picked = chosen(names, cases)
    if argv[0] == "list":
        for c in picked:
            print(f"{c.name:34} {c.setup:4} {c.secs:4} s {','.join(c.modes):14} {', '.join(c.keys)}")
        covered = {k.lower() for c in cases.values() for k in c.keys}
        left = [k for k in catalog() if k.lower() not in covered]
        print(f"{len(picked)} cases; {len(left)} keys in no case: {', '.join(left)}")
        return
    if argv[0] == "check":
        failed = 0
        for c in picked:
            bad = check_case(c, light_copy(c.theme))
            failed += bool(bad)
            print(f"{'BAD ' if bad else 'ok  '} {c.name}" + "".join(f"\n       {b}" for b in bad))
        sys.exit(1 if failed else 0)
    if argv[0] == "rejudge":
        for c in picked:
            for mode in (*c.modes, "again", "restore", "reload", "drop", "replay"):
                rejudge(c, mode)
        return
    if "--pairs" in argv:
        return share_out(picked, opts, "--again" in argv)
    ok = True
    for c in picked:
        for mode in (opts["--mode"].split(",") if opts["--mode"] else c.modes):
            done = OUT / c.name / mode / "result.json"
            if done.exists() and "--again" not in argv and json.loads(done.read_text(encoding="utf-8"))["ok"]:
                print(f"done {c.name} [{mode}] (--again repeats it)")
                continue
            ok = run_case(c, mode, opts["--pair"]) and ok
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    sys.modules["mptest"] = sys.modules["__main__"]
    main(sys.argv[1:])
