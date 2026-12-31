"""Combat keys, first half: shots, guns, snares and auras, bounties, abilities, combat fixes and hit effects.

Every map is 240 m wide, so that each key has a place of its own, out of sight of the others and 46 m or more from both Town
Centers (they shoot 32 m), and every building 65 m or more: places are written in metres from the middle. Targets are wagons with many hit points: they have
no attack and stand still, so what they lose is what the key does. A wagon type is used once per match and player, so
`run.hp(type, player)` is that wagon.
"""
import itertools
import math
import pathlib
import re
import runpy
import struct

import mptest
from mptest import REPO, Case, D

# aoe3-blender-tools is beside this repo, or beside the main folder when this is a worktree.
BLENDER_TOOLS = next((p for p in (REPO.parent / "aoe3-blender-tools" / "tools", pathlib.Path.home() / "OneDrive/Documents/GitHub/aoe3-blender-tools/tools")
                      if (p / "xmbedit.py").is_file()), REPO)

SIZE = 240
FULL = 20000  # hit points of every wagon and building that only takes hits
WAGONS = ("ypShrineWagon", "FactoryWagon", "BankWagon", "CoveredWagon", "FortWagon", "OutpostWagon", "ypMarketWagon", "FarmTravois")


# --- the map --------------------------------------------------------------------------------------

class Field:
    """Map specs with places in metres from the middle (x to the east, z to the north)."""

    def __init__(self):
        self.specs, self.groups = [f"size={SIZE}"], 0

    @staticmethod
    def at(x, z):
        return f"{.5 + x / SIZE:.4f},{.5 + z / SIZE:.4f}"

    def put(self, who, proto, count, x, z):
        """A group placed by the map, up to 2 m off; returns its name for the trigger effects."""
        side = "0" if who == "gaia" else "{" + who + "}"
        self.specs.append(f"p{side}={proto}*{count}@{self.at(x, z)}")
        self.groups += 1
        return f"g{self.groups - 1}"

    def make(self, who, proto, x, z):
        """One unit or finished building exactly there, at second 1: no trigger effect can name it afterwards."""
        self.specs.append(f"at1=Unit Create;PlayerID={{{who}}};ProtoName={proto};ScenName=Default;Location=pt:{self.at(x, z)};Heading=0")

    def tech(self, who, name):
        self.specs.append(f"tech{{{who}}}={name}")

    def effect(self, second, name, **params):
        self.specs.append(f"at{second}={name}" + "".join(f";{k}={v}" for k, v in params.items()))

    def move(self, second, group, x, z, attack=False):
        self.effect(second, "Move To Point", SrcObject=group, DstPoint=f"pt:{self.at(x, z)}", AttackMove=str(attack).lower())


# --- data -----------------------------------------------------------------------------------------

def pa(data, proto, actions, tags):
    """Tags after the <Name> of these ProtoActions of one unit."""
    def change(block):
        for action in actions.split():
            block, n = re.subn(rf"(<Name>{action}</Name>)", lambda m: m[1] + tags, block, count=1)
            if not n:
                raise ValueError(f"{proto} has no ProtoAction {action}")
        return block
    data.block("data/protoy.xml", rf"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]{proto}['\"]>", "</Unit>", change)


def pa_value(data, proto, action, tag, value):
    """One value of a ProtoAction that is there already."""
    data.block("data/protoy.xml", rf"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]{proto}['\"]>", "</Unit>", lambda b: re.sub(
        rf"(<Name>{action}</Name>(?:(?!</ProtoAction>).)*?<{tag}>)[^<]*", lambda m: m[1] + str(value), b, count=1, flags=re.S))


def tough(data, *protos, hp=FULL):
    for proto in protos:
        data.unit(proto, MaxHitpoints=f"{hp}.0000", InitialHitpoints=f"{hp}.0000")


RANGED = "VolleyRangedAttack StaggerRangedAttack DefendRangedAttack"


# --- reading a run --------------------------------------------------------------------------------

def player(run, who):
    return 0 if who == "gaia" else getattr(run, who)


def living(run, proto, who, snap=-1):
    return [u for u in run.units(proto, player(run, who), snap) if u[3] > 0]


def lost(run, proto, who, snap=-1, full=FULL):
    """What the units of that proto lost, one number each. A wreck counts as all."""
    return [full - u[3] for u in run.units(proto, player(run, who), snap)] or [0.0]


def gap(a, b):
    return math.hypot(a[4] - b[4], a[6] - b[6])


def walked(run, proto, who, before, after):
    """The metres that the unit of that proto which went farthest is from where it was."""
    was = {u[0]: u for u in run.units(proto, player(run, who), before)}
    return max((gap(u, was[u[0]]) for u in run.units(proto, player(run, who), after) if u[0] in was), default=0.0)


def hook(run, text):
    return "hook " + run.reached(re.escape(text))


def in_both(run, pattern):
    a, b = run.logs(pattern)
    run.need(a and b, f"in {bool(a) + bool(b)} of 2 logs: {pattern}")
    return a[0].strip()[:200]


def one_side(pattern):
    """For a key that only shows or sounds: in the log of the player who has it, and in `mixed` only there."""
    return lambda run: run.seen(pattern)


# --- orders ---------------------------------------------------------------------------------------

def find(copy, proto, owner, k=0, dead=False):
    units = copy.state()["units"]
    found = sorted(i for i, u in units.items() if u[0].lower() == proto.lower() and u[1] == owner and (u[2] > 0 or dead))
    return found[k] if k < len(found) else None


def look(proto, who):
    """The camera on a unit of either player; nothing when there is none."""
    def order(run, copy):
        unit = find(copy, proto, player(run, who))
        return [f"uiLookAtUnit({unit})"] if unit is not None else []
    return order


def cast(record, caster, target, who="gaia"):
    """An ability by its button's command, then a click on its target, as a player does it. `record` is the
    ability's place in data/abilities/abilities.xml, comments left out."""
    def order(run, copy):
        mine, whom = find(copy, caster, copy.player), find(copy, target, player(run, who))
        if mine is None or whom is None:
            return []
        return ["uiClearSelection()", f"uiLookAtAndSelectUnit({mine})", f"ability({record}, {mine}, true)", f"uiLookAtUnit({whom})",
                ("wait", 0.5), ("click", 958, 511)]
    return order


def attack(attacker, target, who="gaia", k=0):
    """A right click's command on the target."""
    def order(run, copy):
        mine, whom = find(copy, attacker, copy.player, k), find(copy, target, player(run, who))
        if mine is None or whom is None:
            return []

        def to_middle(run, copy):
            rc = copy.tb.RECT()
            copy.tb.user32.GetClientRect(copy.tb.window(), copy.tb.ctypes.byref(rc))
            copy.tb.hover(int(rc.right * 0.499), int(rc.bottom * 0.473))
            return [("wait", 0.3)]
        return [*copy.tb.select_commands([mine], whom), ("wait", 0.5), to_middle, "uiWorkAtPointer()"]
    return order


def note_place(name, proto, who):
    """Keeps (clock, x, z) of the first unit of that proto."""
    def order(run, copy):
        state = copy.state()
        if state:
            row = next(((u[3], u[5]) for i, u in sorted(state["units"].items()) if u[0] == proto and u[1] == player(run, who)), None)
            if row:
                run.__dict__.setdefault(name, []).append((state["time"] / 1000, *row))
        return []
    return order


def bombard(proto, who):
    """The first gun of a player deploys: placed by the map it stands limbered, and then it does not fire."""
    def order(run, copy):
        gun = find(copy, proto, run.me if who == "me" else run.op)
        return [f"uiLookAtAndSelectUnit({gun})", 'unitSetTactic("Bombard")'] if gun is not None else []
    return order


def limber(proto):
    def order(run, copy):
        gun = find(copy, proto, copy.player)
        return [f"uiLookAtAndSelectUnit({gun})", 'unitSetTactic("Limber")'] if gun is not None else []
    return order


def note_hp(name, proto, who):
    """Keeps (clock, hit points of every unit of that proto) on the run, for what happens between two snapshots."""
    def order(run, copy):
        state = copy.state()
        if state:
            hps = [u[2] for i, u in sorted(state["units"].items()) if u[0] == proto and u[1] == player(run, who)]
            run.__dict__.setdefault(name, []).append((state["time"] / 1000, hps))
        return []
    return order


def note_units(name, proto, read):
    """Keeps read(proc, unit) of "me"'s first unit of that proto, from the memory of both games."""
    def order(run, copy):
        row = []
        for c in run.copies:
            proc = c.tb.process()
            units = [u for u in D.units(proc) if D.proto_name(proc, proc.u32(u + 0x5C)) == proto and D.unit_player(proc, u) == run.me]
            units.sort(key=lambda u: proc.u32(u + 0x10))
            row.append(read(proc, units[0]) if units else None)
        run.__dict__.setdefault(name, []).append(row)
        return []
    return order


# --- shots ----------------------------------------------------------------------------------------

POISON = """<?xml version="1.0" encoding="utf-8"?>
<tactics>
  <action>
    <name>Attaching</name>
    <type>Attack</type>
    <rate type="Unit">1.0</rate>
  </action>
  <tactic>Normal<action priority="100">Attaching</action></tactic>
</tactics>
"""
POISON_UNIT = """<Unit id ='6055515' name ='UHCMpPoison'>\r
<DBID>6055515</DBID>\r
<Lifespan>8.0000</Lifespan>\r
<Tactics>uhcmppoison.tactics</Tactics>\r
<ProtoAction>\r
<Name>Attaching</Name>\r
<Damage>4.000000</Damage>\r
<DamageType>Ranged</DamageType>\r
<ROF>1.000000</ROF>\r
<DamageFlags>GAIAEnemy</DamageFlags>\r
</ProtoAction>\r
</Unit>\r
"""


def still(data, *protos):
    """Targets that stay: a wagon that is shot at walks away, and then the loss measures its walk."""
    for proto in protos:
        data.unit(proto, MaxVelocity="0.0000", MaxRunVelocity="0.0000")


def shots_data(data):
    data.write("data/tactics/uhcmppoison.tactics", POISON)
    data.sub("data/protoy.xml", r"</Proto>\s*$", lambda m: POISON_UNIT + m[0])
    pa(data, "xpAenna", RANGED, "<AttachProtoUnit>UHCMpPoison</AttachProtoUnit><AttachMaxStacks>3</AttachMaxStacks>")
    pa(data, "Grenzer", RANGED, "<NumberOfShots>3</NumberOfShots><ShotInterval>0.4</ShotInterval>")
    tough(data, *WAGONS)
    still(data, *WAGONS)
    data.unit("FactoryWagon", add="<CanDodgeAttacks>1</CanDodgeAttacks>\r\n<DodgeChance>50</DodgeChance>")
    data.add_tech("UHCMpAccuracy", "".join(
        f"<Effect type ='Data' action ='{a}' amount ='0.05' subtype ='Accuracy' relativity ='Assign'>"
        f"<Target type ='ProtoUnit'>Crossbowman</Target></Effect>\r\n" for a in RANGED.split()))


def shots_map():
    f = Field()
    archers = f.put("me", "xpAenna", 4, -23, -72)
    f.put("op", "ypShrineWagon", 1, -9, -72)
    f.effect(14, "Destroy", SrcObject=archers)
    for wagon, x, z in (("FactoryWagon", 30, -72), ("BankWagon", 72, -72), ("CoveredWagon", 72, -24)):
        f.put("me", "WOLJaeger", 6, x - 7, z)
        f.put("op", wagon, 1, x + 7, z)
    f.put("me", "Skirmisher", 4, -38, -24)
    f.make("op", "FortWagon", -24, -24)
    for dz in (-2.4, 0, 2.4):
        f.make("op", "OutpostWagon", -21.4, -24 + dz)
    f.put("me", "Grenzer", 4, 17, -24)
    f.put("op", "ypMarketWagon", 1, 31, -24)
    f.put("me", "Crossbowman", 4, -29, 24)  # 11 m, well inside their range wherever the map puts them
    f.put("op", "FarmTravois", 1, -18, 24)
    f.put("op", "Crossbowman", 4, 18, 24)
    f.put("me", "FarmTravois", 1, 29, 24)
    f.tech("me", "UHCMpAccuracy")
    return f.specs


def poison(run):
    run.need(not living(run, "xpAenna", "me", 0), "an archer is still alive, so the wagon's loss proves nothing")
    a, b = run.hp("ypShrineWagon", run.op, 0), run.hp("ypShrineWagon", run.op, 1)
    text = run.need(a - b > 10, f"with every archer gone, the wagon lost {a - b:.1f} in 5 s ({FULL - b:.0f} in all)")
    return f"{text}; {hook(run, 'action tag (0x5FA11E)')}"


def rolls(run, name):
    """Every dodge roll about that unit type, in both logs: the same random numbers in the same order."""
    a, b = ([re.split(r"dodgeChance: ", line)[-1] for line in log] for log in run.logs(rf"dodgeChance: unit \d+ \({name}\)"))
    run.need(len(a) > 15 and a == b, f"{len(a)} and {len(b)} dodge rolls logged, {sum(x == y for x, y in zip(a, b))} of them equal")
    return f"the {len(a)} rolls are the same in both logs"


def dodged(wagon):
    def check(run):
        mine, plain = lost(run, wagon, "op")[0], lost(run, "CoveredWagon", "op")[0]
        text = run.need(plain > 100 and mine < .75 * plain, f"6 Jaeger took {mine:.0f} from the wagon that dodges half, {plain:.0f} from a plain one")
        return f"{text}; {rolls(run, wagon)}; {hook(run, 'dodge test (0x49ACE5)')}"
    return check


def spread(run):
    """A miss lands where it lands, so the other wagons are hit in some matches only: the misses are compared in the logs."""
    a, b = ([re.split(r"spreadAnyAccuracy: ", line)[-1].strip() for line in log] for log in run.logs(r"spreadAnyAccuracy: shot by unit \d+ .Skirmisher"))
    behind = lost(run, "OutpostWagon", "op")
    text = run.need(len(a) > 3 and a == b, f"{len(a)} and {len(b)} shots of the Skirmishers spread, {sum(x == y for x, y in zip(a, b))} of them equal; "
                                           f"the wagons beside the target lost {[round(x) for x in behind]}")
    return f"{text}; {hook(run, 'spreadAnyAccuracy')}"


def burst(run):
    x = lost(run, "ypMarketWagon", "op", 1)[0]
    text = run.need(x > 1300, f"4 Grenzer with bursts of 3 took {x:.0f} in 21 s (about 840 with single shots)")
    return f"{text}; {hook(run, 'numberOfShots reload (0x4976CB)')}"


def accuracy(run):
    mine, theirs = lost(run, "FarmTravois", "op")[0], lost(run, "FarmTravois", "me")[0]
    text = run.need(theirs > 100 and mine < .4 * theirs, f"4 Crossbowmen with the 0.05 tech took {mine:.0f}, the other player's 4 took {theirs:.0f}")
    return f"{text}; {hook(run, 'tech subtype apply (0x8F978D)')}"


# --- guns and buildings ---------------------------------------------------------------------------

def guns_data(data):
    pa(data, "WOLMercMaximGun", "CannonAttack", "<RetargetInAction>1</RetargetInAction>")
    pa(data, "Falconet", "CannonAttack", "<DirectionalAttack>40</DirectionalAttack><DirectionalWidth>4</DirectionalWidth>"
                                         "<DirectionalDamageFactor>0.3</DirectionalDamageFactor>")
    pa(data, "Blockhouse", "RangedAttack", '<ScaleByContainedUnits target="ROF"></ScaleByContainedUnits>')
    pa(data, "FortFrontier", "CannonAttack", "<MultiLaunchpoint>1</MultiLaunchpoint>")
    pa(data, "Humbaraci", RANGED, "<TargetLock>25</TargetLock>")
    data.unit("Humbaraci", LOS="40.0000")
    data.unit("House", add='<DamagePropagation range="25" mode="copy">0.5</DamagePropagation>')
    tough(data, *WAGONS, "House", "Bank")
    still(data, *(w for w in WAGONS if w != "FarmTravois"))
    tough(data, "WOLMercMaximGun", hp=3000)


def guns_map():
    f = Field()
    # A Falconet, its target 16 m away and three wagons 12 m behind that one, all in one line.
    f.make("me", "Falconet", -16, -72)
    f.make("op", "CoveredWagon", 0, -72)
    for dz in (-2.2, 0, 2.2):
        f.make("op", "BankWagon", 12, -72 + dz)
    # A Blockhouse with four settlers put inside.
    house = f.put("me", "Blockhouse", 1, 64, -72)
    crew = f.put("me", "Settler", 4, 57, -72)
    f.put("op", "FactoryWagon", 1, 79, -72)
    f.effect(4, "Unit Immediate Garrison", SrcObject=crew, DstObject=f"{house}.0")
    # A thrower and a wagon that walks away from it.
    f.make("me", "Humbaraci", -81, -20)
    leaver = f.put("op", "FarmTravois", 1, -72, -20)
    f.move(8, leaver, -51, -20)
    # Two machine guns and twelve men.
    f.put("me", "WOLMercMaximGun", 2, 62, -22)
    f.put("op", "WOLLandwehr", 6, 77, -26)
    f.put("op", "WOLLandwehr", 6, 77, -18)
    # Houses 12 m apart, the first one attacked.
    f.put("me", "Pikeman", 4, -52, 18)
    for x in (-44, -32, -20):
        f.make("op", "House", x, 18)
    # A fort with a building on each side of it, none at the same distance.
    f.make("me", "FortFrontier", -25, 70)
    for dx, dz in ((19, 0), (0, 19.5), (-20, 0), (0, -20.5)):
        f.make("op", "Bank", -25 + dx, 70 + dz)
    return f.specs


def pierced(run):
    behind = lost(run, "BankWagon", "op")
    text = run.need(max(behind) > 0, f"the three wagons 12 m behind the target ({lost(run, 'CoveredWagon', 'op')[0]:.0f}) lost {[round(x) for x in behind]}")
    return f"{text}; {hook(run, 'directionalAttack launch (0x4998A7)')}"


def crewed(run):
    x = lost(run, "FactoryWagon", "op", 1)[0] - lost(run, "FactoryWagon", "op", 0)[0]
    text = run.need(x > 280, f"the Blockhouse with 4 inside took {x:.0f} in 12 s (about 120 at its own rate)")
    return f"{text}; {hook(run, 'containedUnitsROF tag (0x5FEE0C)')}"


def stayed(run):
    """The walk of the thrower says little (it follows once the target is past the lock), so the decisions are read in the logs."""
    held, other = ([re.split(r"attackTargetLock: ", line)[-1].strip() for line in log] for log in run.logs(r"attackTargetLock: \d+ ms.*held"))
    far = [float(m[1]) for line in held if (m := re.search(r"at ([0-9.]+), range", line))]
    run.need(far and held == other, f"{len(held)} and {len(other)} times held")
    text = run.need(max(far) > 14, f"the target was held {len(held)} times, the same in both logs, up to {max(far):.1f} m away (range 12)")
    return f"{text}; {hook(run, 'attackTargetLock')}"


def next_target(run):
    """How long the two guns need for the twelve once the first has fallen."""
    rows = [(t, sum(hp > 0 for hp in hps)) for t, hps in getattr(run, "landwehr", ())]
    first = next((t for t, n in rows if n < 12), None)
    last = next((t for t, n in rows if n <= 1), None)
    run.need(first is not None, f"nobody fell: {rows[-1:]}")
    text = run.need(last is not None and last - first < 9, "from the first fallen of twelve to the eleventh: " + (
        f"{last - first:.1f} s" if last else f"over {rows[-1][0] - first:.0f} s, {rows[-1][1]} alive"))
    return f"{text}; {hook(run, 'retargetInAction (0x487838)')}"


def shared(run):
    hurt = lost(run, "House", "op")
    run.need(len(hurt) == 3, f"{len(hurt)} of 3 houses")
    text = run.need(min(hurt) > 0, f"the three houses, one of them attacked, lost {[round(x) for x in hurt]}")
    return f"{text}; {hook(run, 'TakeDamage (0x49B3D9)')}"


def all_round(run):
    hurt = lost(run, "Bank", "op")
    run.need(len(hurt) == 4, f"{len(hurt)} of 4 banks")
    text = run.need(sum(x > 0 for x in hurt) >= 2, f"the four banks around the fort lost {[round(x) for x in hurt]}")
    return f"{text}; {hook(run, 'multiLaunchpoint start override (0x4995C7)')}"


# --- snares, auras, reach -------------------------------------------------------------------------

SPEED_AURA = """<action>
<name>UHCMpSpeed</name>
<type>AutoRangedModify</type>
<persistent>1</persistent>
<maxrange>60</maxrange>
<modifyabstracttype>AbstractWagon</modifyabstracttype>
<modifytype>Speed</modifytype>
<modifymultiplier>1.5</modifymultiplier>
<modifyexclusive>1</modifyexclusive>
<forbidunittype>FarmTravois</forbidunittype>
</action>
"""
SHIELD_AURA = """<action>
<name>UHCMpShield</name>
<type>AutoRangedModify</type>
<persistent>1</persistent>
<maxrange>14</maxrange>
<modifyabstracttype>AbstractWagon</modifyabstracttype>
<modifytype>Shield</modifytype>
<modifymultiplier>0.25</modifymultiplier>
</action>
"""


def moves_data(data):
    tough(data, *WAGONS)
    still(data, "ypShrineWagon")
    tough(data, "Uhlan", "WOLLandwehr", "Pikeman", hp=5000)
    tough(data, "Envoy", hp=2000)
    data.unit("CoveredWagon", types=("CantBeSlowed",))
    pa(data, "Pikeman", "MeleeHandAttack", "<SnareFactor>0.3</SnareFactor><SnareDuration>6</SnareDuration>")
    for file, name, aura in (("surgeon", "UHCMpSpeed", SPEED_AURA), ("envoy", "UHCMpShield", SHIELD_AURA)):
        data.tactics(f"{file}.tactics", r"<tactics>", lambda m, a=aura: m[0] + "\r\n" + a.replace("\n", "\r\n"))
        data.tactics(f"{file}.tactics", r"(<tactic>\s*Normal)", lambda m, n=name: m[1] + f"<action>{n}</action>")


def moves_map():
    f = Field()

    def lane(x, z, who, wagon, chaser=None):
        """A wagon that walks 80 m to the east from 5 s on, with two chasers behind it."""
        group = f.put(who, wagon, 1, x, z)
        if chaser:
            f.put("me", chaser, 2, x - 4, z)
        f.move(5, group, x + 80, z)

    lane(-18, -78, "op", "CoveredWagon", "Uhlan")      # cannot be slowed
    lane(-22, -48, "op", "ypMarketWagon", "Uhlan")     # slowed as the game does it
    lane(-35, -18, "op", "FactoryWagon", "Pikeman")    # slowed by the tags
    men = f.put("op", "WOLLandwehr", 6, -35, 12)       # one group, one of them chased
    f.put("me", "Uhlan", 1, -40, 12)
    f.effect(5, "Move From Area", RefObject=f"{men}.0", UnitType="Unit", PlayerID="{op}", Radius="10.0",
             DstPoint=f"pt:{f.at(45, 12)}", AttackMove="false")
    lane(-52, 40, "op", "BankWagon")                   # walks alone: the measure
    lane(-52, 47, "me", "OutpostWagon")                # both under the surgeon's aura, which leaves the second one alone
    lane(-52, 53, "me", "FarmTravois")
    f.put("me", "Surgeon", 1, -12, 62)
    f.put("me", "Nowkar", 5, -92, 20)
    f.put("op", "ypShrineWagon", 1, -84, 20)
    f.put("op", "Outpost", 1, 98, -20)
    f.put("me", "CoveredWagon", 1, 87, -20)
    f.put("me", "Envoy", 1, 80, -20)
    return f.specs


def not_slowed(run):
    """The walk alone says little: a Uhlan that gets in front stops the wagon as well as a snare does."""
    free, slow = walked(run, "CoveredWagon", "op", "start", 0), walked(run, "ypMarketWagon", "op", "start", 0)
    a, b = (len(x) for x in run.logs("cantBeSlowed: proto [0-9]+ ignores a snare"))
    hurt = lost(run, "CoveredWagon", "op")[0]
    text = run.need(hurt > 0 and a == b and a > 1,
                    f"{a} and {b} snares of two Uhlans ignored in the two copies by the marked wagon, which lost {hurt:.0f} HP and walked {free:.1f} m; the plain one {slow:.1f} m")
    return f"{text}; {hook(run, 'cantBeSlowed (0x4DD201)')}"


def slower(run):
    own, stock = walked(run, "FactoryWagon", "op", "start", 0), walked(run, "ypMarketWagon", "op", "start", 0)
    text = run.need(own < .72 * stock, f"hit with a factor of 0.3 for 6 s a wagon walked {own:.1f} m, with the game's 0.65 for 3 s {stock:.1f} m")
    return f"{text}; {hook(run, 'snareValues (0x4DD207)')}"


def one_of_the_group(run):
    group, alone = walked(run, "WOLLandwehr", "op", "start", 0), walked(run, "BankWagon", "op", "start", 0)
    text = run.need(alone > 30 and group > .82 * alone, f"the first of a group with one man chased walked {group:.1f} m, a wagon of the same speed {alone:.1f} m")
    return f"{text}; {hook(run, 'snareOnlyHitUnit (0x4FD3FD)')}"


def left_alone(run):
    out, inside = walked(run, "FarmTravois", "me", "start", 0), walked(run, "OutpostWagon", "me", "start", 0)
    text = run.need(inside > 30 and out < .82 * inside, f"under an aura of 1.5 times the speed the forbidden wagon walked {out:.1f} m, the other {inside:.1f} m")
    return f"{text}; {hook(run, 'aura filter (0x9D0633)')}"


def closed_in(run):
    wagon, riders = run.units("ypShrineWagon", run.op), living(run, "Nowkar", "me")
    run.need(wagon and riders, "no wagon or no riders")
    far = sorted(gap(r, wagon[0]) for r in riders)
    middle = far[len(far) // 2]
    text = run.need(middle < 4.9, f"the {len(far)} riders with a reach of 4 m stand at {', '.join(f'{x:.1f}' for x in far)} m from the middle of the wagon (about 6 m at full reach)")
    return f"{text}; {hook(run, 'handReachCharge')}"


def shielded(run):
    """By each shared hit of the log: the Outpost also fires at the protector, so the totals say little."""
    a, b = ([tuple(map(float, re.search(r": ([0-9.]+) to it, ([0-9.]+) to carrier", line).groups())) for line in lines]
            for lines in run.logs(r"shieldAuras: unit [0-9]+ .CoveredWagon. hit by .* to carrier"))
    run.need(a and a == b, f"{len(a)} and {len(b)} shared hits in the two logs")
    wagon, envoy = lost(run, "CoveredWagon", "me")[0], lost(run, "Envoy", "me", full=2000)[0]
    own, paid = sum(x for x, _ in a), sum(y for _, y in a)
    text = run.need(all(abs(y / (x + y) - .25) < .01 for x, y in a) and wagon > own - 1 and envoy > paid - 1,
                    f"{len(a)} hits of the Outpost shared: {own:.1f} to the wagon (it lost {wagon:.1f}, also out of the 14 m), {paid:.1f} to its protector, a quarter of each")
    return f"{text}; {hook(run, 'shieldAuras scan (0x9D0443)')}"


# --- bounties and stockpiles ----------------------------------------------------------------------

def bounties_data(data):
    data.add_tech("UHCMpBounty", "<Effect type ='Data' amount ='30.00' subtype ='KillBounty' relativity ='Assign'>"
                                 "<Target type ='ProtoUnit'>Coureur</Target></Effect>\r\n")
    tough(data, "Coureur", hp=20)
    tough(data, "FortWagon", "CoveredWagon", hp=40)
    tough(data, "Barracks")
    data.unit("FortWagon", Bounty="0.0000", add='<Bounty resourcetype="Wood">30</Bounty>')
    data.unit("CoveredWagon", Bounty="5.0000", types=("TeamKillBounty",))
    data.unit("Pikeman", types=("AbstractCanPillage",))
    pa(data, "Pikeman", "BuildingAttack", "<PillageAmount>5</PillageAmount>")
    data.unit("gwMustardGas", Lifespan="10.0000")


def bounties_map():
    f = Field()
    f.tech("op", "UHCMpBounty")
    f.put("me", "WOLJaeger", 4, -31, -40)
    f.put("op", "Coureur", 4, -17, -40)
    f.put("me", "WOLJaeger", 4, 31, -40)
    f.put("op", "FortWagon", 2, 45, -36)
    f.put("op", "CoveredWagon", 1, 45, -46)
    f.put("me", "Pikeman", 4, -40, 40)
    f.put("op", "Barracks", 1, -31, 40)
    f.effect(1, "Grant Resources", PlayerID="{op}", ResName="gold", Amount=600)
    mill = f.put("me", "Mill", 1, -10, 80)
    gas = f.put("op", "gwMustardGas", 1, -10, 90)
    f.effect(3, "Unit Work", SrcObject=gas, DstObject=f"{mill}.0")  # some seeds put it too far away to attack by itself
    farmers = f.put("me", "Settler", 4, -10, 60)
    f.effect(16, "Unit Work", SrcObject=farmers, DstObject=f"{mill}.0")
    return f.specs


def tech_bounty(run):
    left, xp = len(living(run, "Coureur", "op")), run.res(run.me, "xp") - run.res(run.me, "xp", "start")
    run.need(left == 0, f"{left} of 4 villagers alive")
    text = run.need(xp > 100, f"four villagers whose player has the tech gave {xp:.0f} XP (30 each and 5 for a wagon; 45 in all without the tech)")
    return f"{text}; {hook(run, 'tech subtype apply (0x8F978D)')}"


def wood_bounty(run):
    left, wood = len(living(run, "FortWagon", "op")), run.res(run.me, "wood") - run.res(run.me, "wood", "start")
    run.need(left == 0, f"{left} of 2 wagons alive")
    text = run.need(abs(wood - 60) < 2, f"two wagons with a bounty of 30 wood gave {wood:.1f}")
    return f"{text}; {hook(run, 'resourceBounty (0x4D4E0C)')}"


def team_bounty(run):
    run.need(not living(run, "CoveredWagon", "op"), "the marked wagon is alive")
    return f"{in_both(run, r'teamKillBounty: proto .* XP to the killer')}; {hook(run, 'teamKillBounty (0x49BDAB)')}"


def pillage(run):
    mine, theirs = (run.res(p, "gold") - run.res(p, "gold", 0) for p in (run.me, run.op))
    text = run.need(mine > 30 and abs(mine + theirs) < 3, f"the attacker's gold {mine:+.1f}, the owner's {theirs:+.1f}")
    return f"{text}; {hook(run, 'pillageGold hit (0x49B73C)')}"


def mill_kept(run):
    food = run.res(run.me, "food") - run.res(run.me, "food", 1)
    text = run.need(food > 4, f"after the gas, four villagers sent to the Mill brought {food:.1f} food")
    return f"{text}; {hook(run, 'truckAttackResourceFix (0x9EC635)')}"


# --- two packs as they are shipped: an ability's six shots, a gun that turns on its mount ---------

def packs_map():
    f = Field()
    f.put("me", "Explorer", 1, -5, -60)
    f.put("gaia", "DLClegendarybeast1", 1, 5, -60)
    camel = f.put("me", "GatlingCamel", 1, -40, 10)
    f.move(3, camel, -20, 10)                     # it walks east, and its target is then 60 degrees to its left
    f.make("op", "Barracks", -11, 25.6)
    return f.specs


def turret_away_map():
    """The camel lies down with both players looking; one looks away, and then it rises, walks, turns back and is told to fire."""
    f = Field()
    camel = f.put("me", "GatlingCamelDeployed", 1, 0, 0)
    post = f.put("op", "Barracks", 1, 12, 9)
    f.move(20, camel, -14, 0)
    for second, x, z in ((23, 0, 3), (32, -14, 3), (35, 0, -3)):    # back on its steps, and the order to fire while it turns
        f.move(second, camel, x, z)
        f.effect(second + 1, "Unit Work", SrcObject=camel, DstObject=f"{post}.0")
    return f.specs


def turned_alike(run):
    # the gunner's step and the poses are only drawn
    turns = [[line for line in lines if "gunner" not in line and "pose" not in line] for lines in run.logs(r"turretArc: \d+ ms, .*turn")]
    run.need(turns[0], "it never turned to deploy")
    return run.need(turns[0] == turns[1], f"{len(turns[0])} lines of its turns, " + ("the same" if turns[0] == turns[1] else "other ones")
                    + " in the copy that looks and in the one that does not")


def six_shots(run):
    took = run.hp("DLClegendarybeast1", 0, 0) - run.hp("DLClegendarybeast1", 0, 1)
    text = run.need(took > 2000, f"one use of the ability took {took:.0f} from a beast of 5000 (750 with its first shot alone)")
    return f"{text}; {hook(run, 'powerShots (0x4B7766)')}"


def facing(proc, unit):
    """The unit's forward vector and place."""
    raw = proc.read(unit + 0x14, 24)
    return struct.unpack("<6f", raw) if raw else None


def gun_turned(run):
    rows = [r for r in getattr(run, "camel", ()) if None not in r]
    run.need(rows, "no camel")
    target = run.units("Barracks", run.op)
    run.need(target, "no target")
    off = []
    for x, _, z, fx, _, fz in rows[-1]:
        to = math.atan2(target[0][6] - z, target[0][4] - x)
        off.append(abs(math.degrees(math.atan2(math.sin(to - math.atan2(fz, fx)), math.cos(to - math.atan2(fz, fx))))))
    hurt = 2500 - target[0][3]
    run.need(hurt > 0, "the camel did not fire")
    run.need(abs(off[0] - off[1]) < .5, f"the camel faces another way in each game: {off[0]:.1f} and {off[1]:.1f} degrees off its target")
    text = run.need(off[0] > 20, f"firing ({hurt:.0f} taken), the camel's body points {off[0]:.0f} degrees away from its target")
    return f"{text}; {hook(run, 'turretArc')}"


# --- the keys that WoL's own DLL has: abilities ---------------------------------------------------

def abilities_data(data):
    tough(data, "Explorer", hp=5000)
    for action in ("VolleyRangedAttack", "HandAttack"):
        pa_value(data, "Explorer", action, "ROF", "8.000000")
    tough(data, "BankWagon", "CoveredWagon")
    data.unit("BankWagon", types=("Guardian",))
    data.unit("CoveredWagon", types=("Guardian",), MaxVelocity="3.0000")
    data.tactics("xpsiouxwarchief.tactics", r"(<type>ConvertGuardian</type>\s*<active>)0", lambda m: m[1] + "1")


def abilities_map():
    f = Field()
    f.put("me", "Explorer", 1, -4, -65)
    f.put("gaia", "DLClegendarybeast1", 1, 4, -65)
    f.put("me", "xpLakotaWarchief", 1, -6, 60)
    f.put("gaia", "BankWagon", 1, 6, 60)
    f.put("me", "ypMonkChinese", 1, -70, 0)
    f.put("me", "Envoy", 1, -42, -9)              # it sees the wagon that the monk does not see yet
    wagon = f.put("op", "CoveredWagon", 1, -42, 0)  # nature's units take no Move To Point
    f.move(15, wagon, 50, 0)
    return f.specs


def timer_kept(run):
    before, soon, late = (5000 - run.hp("DLClegendarybeast1", 0, s) for s in (0, 1, -1))
    run.need(before > 0, "the Explorer had not fired before the ability, so there was no wait to keep")
    # Whether the ability then waits, fires or is lost is not settled: here it waited or was lost, and with WoL's DLL, which writes the same bytes, it fired at once.
    text = f"an ability used in the middle of an 8 s wait: the beast had lost {soon:.0f} 3 s later and {late:.0f} at the end (750 is the ability's shot)"
    return run.need(all(run.logs("rofFix: applied")), f"{text}; the same bytes as WoL's own DLL writes at 0x9CECB4")


def stunned(run):
    rows = getattr(run, "wagon", [])
    steps = [(b[0] - a[0], ((a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2) ** .5) for a, b in zip(rows, rows[1:]) if b[0] > a[0]]
    start = next((i for i, (_, d) in enumerate(steps) if d > 1), len(steps))
    still = sum(s for s, d in steps[start:] if d < .2)
    run.need(sum(d for _, d in steps) > 4, f"the wagon hardly walked: {rows[:1]} {rows[-1:]}")
    hit = lost(run, "CoveredWagon", "op")[0]
    run.need(hit > 0, "the monk did not hit it")
    return run.need(still > .9, f"hit for {hit:.0f} while it walked away, the wagon stood still for {still:.1f} s of its walk")


def converted(run):
    mine, natures = len(run.units("BankWagon", run.me)), len(run.units("BankWagon", 0))
    return run.need(mine == 1 and not natures, f"a guardian that no treasure guards: {mine} of player {run.me}, {natures} of nature")


# --- the keys that WoL's own DLL has: armor, foundations, a fallen hero ---------------------------

def rules_data(data):
    tough(data, "HonorGuard", "CoveredWagon")
    tough(data, "Pikeman", "Falconet", hp=2000)
    tough(data, "Explorer", hp=100)
    pa_value(data, "Falconet", "CannonAttack", "DamageArea", "10.000000")


def rules_map():
    f = Field()
    f.put("me", "Pikeman", 1, -2, -75)
    f.put("op", "HonorGuard", 1, 2, -75)
    f.put("me", "Explorer", 1, -75, 30)
    shooters = f.put("op", "WOLJaeger", 6, -28, 30)
    f.move(8, shooters, -70, 30, attack=True)
    f.effect(1, "Grant Resources", PlayerID="{me}", ResName="gold", Amount=2000)
    f.effect(1, "Grant Resources", PlayerID="{op}", ResName="wood", Amount=1000)
    f.put("me", "Falconet", 2, 28, -10)
    f.put("me", "Halberdier", 2, 28, -22)
    f.put("op", "CoveredWagon", 1, 46, -10)
    builder = f.put("op", "Coureur", 1, 84, -10)
    f.effect(10, "Destroy", SrcObject=builder)    # the foundation stays as it was placed
    return f.specs


def place_house(run, copy):
    """A foundation 6 m beside the wagon, by a builder who is 38 m away."""
    who, wagon = find(copy, "Coureur", copy.player), find(copy, "CoveredWagon", copy.player)
    if who is None or wagon is None:
        return []
    return ["uiClearSelection()", f"uiLookAtAndSelectUnit({who})", 'tis("House")', f"uiLookAtUnit({wagon})", ("wait", 0.6), ("click", 1130, 511)]


def attack_house(run, copy):
    """Two Halberdiers on the foundation, with a right click's command."""
    house, tb = find(copy, "House", run.op, dead=True), copy.tb  # a foundation nobody has begun has 0 hit points
    men = [find(copy, "Halberdier", copy.player, k) for k in (0, 1)]
    if house is None or None in men:
        return []

    def to_middle(run, copy):
        rc = tb.RECT()
        tb.user32.GetClientRect(tb.window(), tb.ctypes.byref(rc))
        tb.hover(int(rc.right * 0.499), int(rc.bottom * 0.473))
        return [("wait", 0.4)]
    return [*tb.select_commands(men, house), ("wait", 0.6), to_middle, "uiWorkAtPointer()"]


def armored(run):
    rows = [hps[0] for _, hps in getattr(run, "guard", ()) if hps]
    drops = [a - b for a, b in zip(rows, rows[1:]) if a - b > .01]
    run.need(drops, f"the guard was not hit: {rows[-1:]}")
    one = min(drops)
    return run.need(abs(one - 40) < 1, f"a Pikeman's hit on a unit with two armors of 0.2 takes {one:.1f} (40 with its Hand armor, 50 without)")


def foundation(run):
    a, b = run.units("House", run.op, 0), run.units("House", run.op, -1)
    run.need(a, "no foundation was placed")
    wagon = lost(run, "CoveredWagon", "op")[0]
    run.need(wagon > 0, "the wagon beside it was not shot either")
    # A foundation nobody has begun has 0 hit points, so the first hit takes it off the map.
    text = run.need(b, f"the foundation under fire {'is still there' if b else 'is gone'}; the wagon beside it lost {wagon:.0f}")
    return f"{text}; {in_both(run, r'an unbuilt foundation. took no damage')}"


def tactic(proc, unit):
    """(the tactic its player chose, hit points, x, z)"""
    ai = proc.u32(unit + 0x58)
    return (proc.i32(ai + 0xA8) if ai else None), proc.f32(unit + 0x64), proc.f32(unit + 0x14), proc.f32(unit + 0x1C)


def tactic_kept(run):
    rows = [r for r in getattr(run, "hero", ()) if None not in r]
    run.need(len(rows) >= 3, f"{len(rows)} of 3 readings of the Explorer")
    before, down, up = rows[0], rows[1], rows[-1]
    run.need(before[0][0], f"the tactic was not changed before the fall: {before[0][0]}")
    moved = math.hypot(up[0][2] - down[0][2], up[0][3] - down[0][3])
    run.need(moved > 30, f"the Explorer was not ransomed: {moved:.0f} m from where it fell, {up[0][1]:.0f} hit points")
    run.need(up[0][0] == up[1][0], f"another tactic in each game: {up[0][0]} and {up[1][0]}")
    return run.need(up[0][0] == before[0][0], f"tactic {before[0][0]} before the fall, {down[0][0]} on the ground, {up[0][0]} once ransomed ({up[0][1]:.0f} hit points)")


# --- hit effects and sounds, for the player who has the key ---------------------------------------

def sounds_data(data):
    tough(data, "Settler", "ypMonkChinese", hp=5000)


def sounds_map():
    f = Field()
    f.tech("me", "YPDodge")
    f.put("me", "Settler", 4, 0, -4)
    f.put("me", "ypMonkChinese", 2, 0, 4)
    f.put("op", "WOLJaeger", 6, 13, -3)
    f.put("op", "WOLJaeger", 2, 5, 5)
    return f.specs


IMPACT = """<?xml version="1.0" encoding="utf-8"?>

<impacteffect metercount="5" meterlength="1.0">
	<shipmetal>
		<particleset>cannonball_impact_stone</particleset>
		<soundset>MeleeImpactMetal</soundset>
		<soundset>Explosion</soundset>
	</shipmetal>
	<wood fireexisttime="4500">
		<particleset>effects\\impacts\\cannonball_impact_wood.xml</particleset>
		<secondaryparticleset>cannonball_impact_grass_light</secondaryparticleset>
		<soundset>CannonImpactWood</soundset>
		<soundset>Explosion</soundset>
	</wood>
	<stone exiteffectspawnchance="0.0">
		<particleset>cannonball_impact_stone</particleset>
		<soundset>CannonImpactStone</soundset>
		<soundset>Explosion</soundset>
	</stone>
	<dirt>
		<particleset>cannonball_impact_dirt</particleset>
		<soundset>CannonImpactDirt</soundset>
		<soundset>Explosion</soundset>
	</dirt>
</impacteffect>
"""


def impacts_data(data):
    tough(data, "Mahalla", "FortWagon")
    data.unit("FortWagon", ImpactType="ShipMetal")
    # Compiled, as the films had it: the game reads the .xmb of an impact effect before its .xml.
    tool = runpy.run_path(str(BLENDER_TOOLS / "xmbedit.py"))
    data.write_bytes("art/effects/impacts/uhcmpcannon.impacteffect.xmb", tool["wrap"](tool["encode"](*tool["from_xml"](IMPACT.encode())), False))
    data.tactics("falconet.tactics", r"<impacteffect>[^<]*<", r"<impacteffect>effects\impacts\uhcmpcannon<")
    # The Mahalla's impact bones are 100 times too big; its points say stone, whose effect does not hang on the bone,
    # so they become wood (impactBoneFix) and ShipMetal (customImpactTypes) by turns.
    for model in ("1A", "1B", "1C", "2A", "2B", "2C", "4A", "4B", "4C"):
        rel = f"art/WoL/buildings/ME/mahalla/mahalla{model}.dmg"
        path = data.bed / rel
        text = (path if path.is_file() else mptest.STEAM / rel).read_bytes().decode("utf-8", "surrogateescape")
        turn = itertools.cycle(("wood", "ShipMetal"))
        data.write(rel, re.sub('impacttype="stone"', lambda m: f'impacttype="{next(turn)}"', text))


def impacts_map():
    f = Field()
    f.put("me", "Falconet", 1, -18, -12)
    f.put("op", "Mahalla", 1, 2, -12)
    f.put("me", "Falconet", 1, -18, 12)
    f.put("op", "FortWagon", 1, 2, 12)
    return f.specs


CASES = [
    Case("combat-a-shots",
         {"damageOverTime": "damageOverTime log",
          "dodgeAnyUnit": "dodgeAnyUnit AbstractDodge log",
          "dodgeChance": "dodgeChance BankWagon 50 notech ranged log",
          "spreadAnyAccuracy": "spreadAnyAccuracy Skirmisher log",
          "numberOfShots": "numberOfShots log",
          "accuracyTechs": "accuracyTechs log"},
         shots_map(),
         {"damageOverTime": poison, "dodgeAnyUnit": dodged("FactoryWagon"), "dodgeChance": dodged("BankWagon"),
          "spreadAnyAccuracy": spread, "numberOfShots": burst, "accuracyTechs": accuracy},
         data=shots_data, secs=32, snaps=(16, 21),
         note="All the keys here draw from the match's random numbers or fire at their own times: the poison is an attachment "
              "that outlives its archers (destroyed at 14 s), the dodge rolls are compared one by one between the two logs."),
    Case("combat-a-guns",
         {"retargetInAction": "retargetInAction log",
          "directionalAttack": "directionalAttack log",
          "containedUnitsROF": "containedUnitsROF log",
          "multiLaunchpoint": "multiLaunchpoint log",
          "damagePropagation": "damagePropagation log",
          "attackTargetLock": "attackTargetLock log"},
         guns_map(),
         {"retargetInAction": next_target, "directionalAttack": pierced, "containedUnitsROF": crewed, "multiLaunchpoint": all_round,
          "damagePropagation": shared, "attackTargetLock": stayed},
         data=guns_data, civs=("Ethiopians", "French"), secs=34, snaps=(8, 20),
         orders=[(2, "me", bombard("Falconet", "me")), (3, "me", look("FortFrontier", "me")), *((t, "me", note_hp("landwehr", "WOLLandwehr", "op")) for t in range(4, 34))],
         note="Only the fort's owner has it on the screen: multiLaunchpoint reads the launch points of the unit's visual, "
              "which must not depend on what a player looks at. FortFrontier has its six points with the Ethiopians' model."),
    Case("combat-a-moves",
         {"cantBeSlowed": "cantBeSlowed log",
          "snareValues": "snareValues strongest log",
          "snareOnlyHitUnit": "snareOnlyHitUnit log",
          "auraStacking": "auraStacking log",
          "handReachCharge": "handReachCharge 2.5 1.75 log",
          "shieldAuras": "shieldAuras log"},
         moves_map(),
         {"cantBeSlowed": not_slowed, "snareValues": slower, "snareOnlyHitUnit": one_of_the_group, "auraStacking": left_alone,
          "handReachCharge": closed_in, "shieldAuras": shielded},
         data=moves_data, secs=26, snaps=(17,),
         note="Walks from 5 s to 17 s. handReachCharge keeps its half second windows by the address of the attack "
              "(src/features/handcharge.cpp, g_tracks): a difference between the two games would come from there first."),
    Case("combat-a-bounties",
         {"killBountyTechs": "killBountyTechs log",
          "resourceBounty": "resourceBounty log",
          "teamKillBounty": "teamKillBounty log",
          "pillageGold": "pillageGold log",
          "truckAttackResourceFix": "truckAttackResourceFix log"},
         bounties_map(),
         {"killBountyTechs": tech_bounty, "resourceBounty": wood_bounty, "teamKillBounty": team_bounty, "pillageGold": pillage,
          "truckAttackResourceFix": mill_kept},
         data=bounties_data, secs=38, snaps=(6, 18),
         note="teamKillBounty only shows that its hook runs the same in both games: with one player in each team the bounty "
              "goes to the killer alone, as without the key. The whole test needs an ally."),
    Case("combat-a-packs",
         {"powerShots": "powerShots log",
          "turretArc": r"turretArc GatlingCamel art\WoL\units\cavalry_ranged\gatling_camel\gatling_camel_A55.aim log"},
         packs_map(),
         {"powerShots": six_shots, "turretArc": gun_turned},
         packs=("gatling-camel", "hammer-fanning"), packs_in_control=True, secs=24, snaps=(4, 11),
         orders=[(5, "me", cast(99, "Explorer", "DLClegendarybeast1")),
                 *((t, "me", note_units("camel", "GatlingCamel", facing)) for t in (18, 22))],
         note="The packs as they are shipped, in the control too: without the keys the ability fires one shot and the camel "
              "turns its whole body."),
    Case("combat-a-turret-away",
         {"turretArc": r"turretArc GatlingCamelDeployed art\WoL\units\cavalry_ranged\gatling_camel\gatling_camel_B55.aim log"},
         turret_away_map(), {"turretArc": turned_alike}, packs=("gatling-camel",), packs_in_control=True, secs=44, snaps=(24, 26, 30, 36, 38),
         modes=("on", "swap"),
         orders=[(2, "both", look("GatlingCamelDeployed", "me")), (4, "me", bombard("GatlingCamelDeployed", "me")),
                 (12, "op", ["uiLookAtUnit({id:TownCenter})"]), (15, "me", limber("GatlingCamelDeployed"))],
         note="One player looks at the camel and the other elsewhere: what it does must not come from what a screen draws."),
    Case("combat-a-abilities",
         {"rofFix": "rofFix", "stunMovingTargetFix": "stunMovingTargetFix", "removeConversionRestriction": "removeConversionRestriction"},
         abilities_map(),
         {"rofFix": timer_kept, "stunMovingTargetFix": stunned, "removeConversionRestriction": converted},
         data=abilities_data, setup="uhc", secs=42, snaps=(10, 14),
         orders=[(1.5, "me", attack("Explorer", "DLClegendarybeast1")), (4, "me", attack("Explorer", "DLClegendarybeast1")),
                 (11, "me", cast(99, "Explorer", "DLClegendarybeast1")), (14.5, "me", cast(116, "xpLakotaWarchief", "BankWagon")),
                 (17, "me", cast(70, "ypMonkChinese", "CoveredWagon", "op")),
                 *((t, "op", note_place("wagon", "CoveredWagon", "op")) for t in range(18, 41))],
         note="None of the three was ever seen to work in single player: a failure here may be the scene, not the key."),
    Case("combat-a-rules",
         {"multiarmor": "multiarmor", "noDamageOnUnbuiltFoundations": "noDamageOnUnbuiltFoundations", "fallenHeroTacticsFix": "fallenHeroTacticsFix"},
         rules_map(),
         {"multiarmor": armored, "noDamageOnUnbuiltFoundations": foundation, "fallenHeroTacticsFix": tactic_kept},
         data=rules_data, setup="uhc", secs=38, snaps=(12,),
         orders=[(2, "me", ["uiClearSelection()", "uiLookAtAndSelectUnit({id:Explorer})", 'unitSetTactic("Melee")']),
                 (4, "op", place_house), (13, "me", attack_house), (16, "me", attack("Falconet", "CoveredWagon", "op")),
                 (6, "me", note_units("hero", "Explorer", tactic)), (26, "me", note_units("hero", "Explorer", tactic)),
                 (28, "me", ["uiClearSelection()", "uiLookAtAndSelectUnit({id:TownCenter})", "ransomExplorer()"]),
                 (34, "me", note_units("hero", "Explorer", tactic)),
                 *((t, "me", note_hp("guard", "HonorGuard", "op")) for t in range(3, 24))],
         note="The game resets the tactic when the hero gets up or is ransomed (0x6AAE6D, 0x7D8F07), not when it falls."),
    Case("combat-a-sounds",
         {"dodgeSoundSet": "dodgeSoundSet Settler PowerCriticalStrike", "criticalSoundSet": "criticalSoundSet ypMonkChinese PowerEvade"},
         sounds_map(),
         {"dodgeSoundSet": one_side(r"\(Settler\) plays sound set PowerCriticalStrike"),
          "criticalSoundSet": one_side(r"\(ypMonkChinese\) plays sound set PowerEvade")},
         data=sounds_data, extra=["dodgeAnyUnit Settler log"], modes=("on", "mixed"), secs=35,
         orders=[(2, "both", look("Settler", "me"))],
         note="Sound only, so one player may have the keys alone. The dodge itself (dodgeAnyUnit) is a rule and is on in both."),
    Case("combat-a-impacts",
         {"customImpactTypes": "customImpactTypes ShipMetal log", "impactBoneFix": "impactBoneFix log"},
         impacts_map(),
         {"customImpactTypes": one_side(r"customImpactTypes: first impact of type ShipMetal"),
          "impactBoneFix": one_side(r"impactBoneFix: a dummy bone of type \d+ had an axis of length")},
         data=impacts_data, modes=("on", "mixed"), secs=30, orders=[(3, "me", attack("Falconet", "Mahalla", "op")), (5, "me", attack("Falconet", "FortWagon", "op", k=1)),
                 (9, "both", look("Mahalla", "op")), (18, "both", look("FortWagon", "op"))],
         note="Drawing and sound only, so one player may have the keys alone; both have the same data and art."),
]
