"""Combat keys, part B: veterancy, deaths, passive abilities, broadsides, and the modes and marches of the guns.

Orders are the ones a player gives: units selected by console, the pointer put on the target with a posted message (never the
real mouse) and uiWorkAtPointer, which is the right click. What mptest's state lacks (a path, a crate's wood, the projectiles
of a moment) is read from the game's memory by functions among the orders, and kept in run.seen."""
import re
import ctypes
import dataclasses
import math
import struct
import time

from mptest import Case


# --- reading the match ----------------------------------------------------------------------------

def seen(run):
    return run.__dict__.setdefault("seen", {})


def number(run, who):
    return run.me if who == "me" else run.op


def ids(run, proto, who, first=0, count=None):
    """IDs of the units that player had at the start, in the order of the map specs."""
    found = [u[0] for u in run.units(proto, number(run, who), "start")]
    return found[first:None if count is None else first + count]


def hp_of(run, uid, snap=-1):
    unit = run.at(snap)[0]["units"].get(uid)
    return max(unit[2], 0.0) if unit else 0.0


def lost(run, uid, snap=-1):
    return hp_of(run, uid, "start") - hp_of(run, uid, snap)


def living(run, proto, who, snap=-1):
    """Without the dead, which stay among the units with 0 hit points while their bodies lie there."""
    return [u for u in run.units(proto, number(run, who), snap) if u[3] > 0]


def way(run, uid, snap=-1):
    """Metres between where a unit began and where it is."""
    a, b = run.at("start")[0]["units"][uid], run.at(snap)[0]["units"].get(uid)
    return math.hypot(a[3] - b[3], a[5] - b[5]) if b else 0.0


def hooked(run, pattern, text):
    """The text and the "hook reached" line of both copies; without it the text goes too, to compare with the control."""
    a, b = run.logs(f"hook reached:.*(?:{pattern})")
    run.need(a and b, f"{text}; hook reached in {bool(a) + bool(b)} of 2 copies: {pattern}")
    return f"{text}; {a[0].strip()}"


def same_lines(run, key, pattern, ordered=True):
    """The lines a key logs for its decisions of the simulation, which must be the same ones in both copies."""
    a, b = [[re.sub(r" \([0-9]+ so far\)", "", line[line.index(key):]).rstrip() for line in lines] for lines in run.logs(f"{key}:.*(?:{pattern})")]
    if not ordered:
        a, b = sorted(a), sorted(b)
    run.need(a and b, f"{key}: {len(a)} and {len(b)} lines of what it did")
    k = next((k for k in range(min(len(a), len(b))) if a[k] != b[k]), None)
    run.need(k is None and len(a) == len(b), f"{key}: the copies logged other things: {len(a)} and {len(b)} lines"
             + (f", first {a[k]!r} / {b[k]!r}" if k is not None else ""))
    return a


def drawn(run, pattern):
    """For keys that only draw: lines in the log of "me", who looks at the unit. The other copy may draw nothing of it."""
    lines = run.logs(pattern)
    mine, other = lines[run.me - 1], lines[run.op - 1]
    run.need(mine, f"nothing in the log of the player who looks: {pattern}")
    return f"{mine[0].strip()} ({len(mine)} lines; {len(other)} in the other copy)"


def reader(copy):
    """The game's memory and its units by ID."""
    proc = copy.tb.process()
    return proc, {proc.u32(u + 0x10): u for u in copy.tb.D.units(proc)}


def place(proc, unit):
    return proc.f32(unit + 0x14), proc.f32(unit + 0x1C)


# --- giving orders --------------------------------------------------------------------------------

def pointer(aside):
    """The pointer in the middle of the view, where uiLookAtUnit puts a unit, or `aside` pixels to its right."""
    def put(run, copy):
        tb = copy.tb
        window, rc = tb.window(), tb.RECT()
        tb.user32.GetClientRect(window, ctypes.byref(rc))
        x = int(rc.right * tb.CROP_CENTRE[0]) + aside * rc.right // 1920
        y = int(rc.bottom * tb.CROP_CENTRE[1])
        tb.user32.PostMessageW(window, tb.WM_MOUSEMOVE, 0, y << 16 | x)
        return []
    return put


def click(target, aside=0):
    """A right click of the selected units on target(run): an enemy, or the ground beside a marker."""
    return lambda run, copy: [f"uiLookAtUnit({target(run)})", ("wait", 0.3), pointer(aside), ("wait", 0.3), "uiWorkAtPointer"]


def order(group, target, aside=0):
    return lambda run, copy: [*copy.tb.select_commands(group(run)), click(target, aside)]


def march(group, marker):
    """A move order: to the ground beside the CinematicBlock with that number."""
    return order(group, lambda run: ids(run, "CinematicBlock", "me")[marker], 60)


def command(group, *lines):
    """Console commands for a selection: the buttons of its panel."""
    return lambda run, copy: [*copy.tb.select_commands(group(run)), *lines]


def of(proto, first=0, count=None, who="me"):
    return lambda run: ids(run, proto, who, first, count)


def one(proto, k=0, who="op"):
    return lambda run: ids(run, proto, who)[k]


def stamp(name):
    def note(run, copy):
        seen(run).setdefault(name, []).append(copy.clock())
        return []
    return note


def follow(name, group, seconds):
    """run.seen[name] = {id: [(ms, x, z), ...]} while those seconds of the game go by."""
    def look(run, copy):
        proc, units = reader(copy)
        paths = {uid: [] for uid in group(run)}
        start = now = copy.clock()
        while now is not None and now < start + seconds * 1000:
            for uid, path in paths.items():
                if uid in units and (not path or path[-1][0] != now):
                    path.append((now, *place(proc, units[uid])))
            time.sleep(0.03)
            now = copy.clock()
        seen(run)[name] = paths
        return []
    return look


def leaves(name, group):
    """run.seen[name] = ms from now until the unit has moved, at most 6 s: how long an order just given waits."""
    def look(run, copy):
        proc, units = reader(copy)
        unit = units[group(run)[0]]
        x, z = place(proc, unit)
        start = now = copy.clock()
        while now is not None and now < start + 6000 and math.dist((x, z), place(proc, unit)) < 0.15:
            time.sleep(0.02)
            now = copy.clock()
        seen(run)[name] = (now or start) - start
        return []
    return look


def aside_of(path):
    """How far a path goes from the straight line between its ends."""
    (_, x0, z0), (_, x1, z1) = path[0], path[-1]
    length = math.hypot(x1 - x0, z1 - z0) or 1.0
    return max(abs((x - x0) * (z1 - z0) - (z - z0) * (x1 - x0)) / length for _, x, z in path)


# --- combat-b-kills -------------------------------------------------------------------------------

def kills_data(data):
    data.unit("Hussar", add='<VeterancyBonus kills="1" modifytype="MaxHP">3</VeterancyBonus>\r\n'
                            '<VeterancyBonus kills="2" modifytype="Damage">1.5</VeterancyBonus>')
    data.civ("British", lambda b: b.replace("</civ>", "<killSpawn>LivestockCamel 80, ypGoat 20</killSpawn>\r\n</civ>"))
    data.unit("Dragoon", add='<MovingAttack effect="pistolshot_right" sound="PistolShot"/>')


def veteran(run):
    top = max((u[3] for u in living(run, "Hussar", "me")), default=0.0)
    full = run.hp("Hussar", run.me, "start")
    text = run.need(top > full + 1, f"the Hussar with most hit points has {top:.0f}; all began with {full:.0f}")
    return f"{text}; {run.reached('killing blows')}"


def animals(run):
    made = {p: len(run.units(p, run.me)) for p in ("LivestockCamel", "ypGoat")}
    fallen = 12 - len(living(run, "Crossbowman", "op"))
    return run.need(sum(made.values()) > 0, f"{made} for the killer's player, {fallen} Crossbowmen dead")


def shot_on_the_way(run):
    hurt = sum(lost(run, u) for u in ids(run, "Settler", "op"))
    gone = max(way(run, u) for u in ids(run, "Dragoon", "me"))
    text = run.need(hurt > 0 and gone > 30, f"the Settlers they rode past lost {hurt:.0f} hit points; the Dragoons went {gone:.0f} m")
    return f"{text}; {len(same_lines(run, 'movingAttack', 'of player [0-9]+ fires'))} shots, the same in both logs"


KILLS = Case(
    "combat-b-kills",
    {"veterancyBonus": "veterancyBonus notext", "killSpawn": "killSpawn log", "movingAttack": "movingAttack log"},
    ["size=160",
     "p{me}=Hussar*4@0.18,0.67", "p{me}=Hussar*4@0.21,0.71", "p{op}=Crossbowman*12@0.37,0.82", "go{me}=4@0.37,0.82",
     # far from that fight: the Dragoons' way passes 6 m from the Settlers and ends 40 m beyond them
     "p{me}=Dragoon*3@0.47,0.14", "p{op}=Settler*3@0.695,0.255", "p{me}=CinematicBlock*1@0.875,0.44"],
    {"veterancyBonus": veteran, "killSpawn": animals, "movingAttack": shot_on_the_way},
    data=kills_data, orders=[(4, "me", march(of("Dragoon"), 0))], secs=32, snaps=(9, 16))


# --- combat-b-hurt --------------------------------------------------------------------------------

def hurt_data(data):
    data.unit("Halberdier", add="<DesperateFight/>")
    data.unit("Grenzer", add="<LowHitpointHeal/>")
    data.unit("Azap", add='<PassiveAbility name="Berserker" stat="Damage" below="0.5">1.5</PassiveAbility>')
    data.unit("Settler", drop=(r"<ProtoAction>\s*<Name>Build</Name>.*?</ProtoAction>",),
              add="<DetonationProtoAction>Build</DetonationProtoAction>\r\n<ProtoAction>\r\n<Name>Build</Name>\r\n"
                  "<Damage>1000.000000</Damage>\r\n<DamageType>Siege</DamageType>\r\n<DamageArea>6.000000</DamageArea>\r\n"
                  '<DamageFlags>GAIAEnemy</DamageFlags>\r\n<Rate type="Building">1.000000</Rate>\r\n</ProtoAction>')
    data.unit("Stable", add='<CivPartisan civ="French" count="3">Rodelero</CivPartisan>')
    data.unit("Barracks", add='<CivPartisan civ="British" count="2">Rodelero</CivPartisan>')
    data.civ("British", lambda b: b.replace("</civ>", '<PartisanNearby cooldown="60">20</PartisanNearby>\r\n</civ>'))


def house_of_the_hurt(pair, what):
    """The Houses of a pair: hurt units attack the first, whole ones the second, and the whole ones got their order first."""
    def check(run):
        hurt, whole = (lost(run, u) for u in ids(run, "House", "op", 2 * pair, 2))
        text = f"{what}: the House of the hurt ones lost {hurt:.0f}, that of the whole ones {whole:.0f}"
        run.need(whole > 0, f"{text}: the order did not arrive")
        return run.need(hurt > whole * 1.2, text)
    return check


def healed(run):
    hp, full = run.hp("Grenzer", run.me), run.hp("Grenzer", run.me, "start")
    return run.need(hp > full * 0.9, f"a Grenzer that a trigger left with {full - 225:.0f} of {full:.0f} has {hp:.0f}")


def blast(run):
    left = len(living(run, "WOLLineInfantry", "op"))
    before, after = len([u for u in run.units("Settler", run.me, "start") if u[3] > 0]), len(living(run, "Settler", "me"))
    return run.need(left < 4 and after < before, f"{4 - left} of the 4 enemies around the Settler died with it ({before} Settlers, then {after})")


def guerrilla(run):
    own, near = len(living(run, "Rodelero", "op")), len(living(run, "Rodelero", "me"))
    text = run.need(own == 3 and near == 2, f"{own} Rodeleros out of the French Stable (3 asked), {near} out of the British "
                                            "Barracks near the House that fell (2 asked)")
    return f"{text}; {run.reached('partisans')}"


HOUSES = ((0.36, 0.60), (0.36, 0.74), (0.52, 0.60), (0.52, 0.74))
HURT = Case(
    "combat-b-hurt",
    {"desperateFight": "desperateFight log", "lowHitpointHeal": "lowHitpointHeal log", "passiveAbilities": "passiveAbilities log",
     "detonationDeath": "detonationDeath log", "partisans": "partisans log"},
    ["size=160",
     *(f"p{{me}}={proto}*2@{x - 0.045:.3f},{z}" for proto, (x, z) in zip(("Halberdier", "Halberdier", "Azap", "Azap"), HOUSES)),
     *(f"p{{op}}=House*1@{x},{z}" for x, z in HOUSES),
     "p{me}=Grenzer*1@0.15,0.68", "p{me}=Settler*1@0.70,0.32", "p{op}=WOLLineInfantry*4@0.715,0.32", "p{op}=Stable*1@0.52,0.38",
     "p{me}=Barracks*1@0.15,0.46", "p{me}=House*1@0.15,0.56",
     "at3=Damage Unit;SrcObject=g0;DamageAmt=150.0", "at3=Damage Unit;SrcObject=g2;DamageAmt=110.0",
     "at8=Damage Unit;SrcObject=g8;DamageAmt=225.0", "at14=Damage Unit;SrcObject=g11;DamageAmt=2600.0",
     "at16=Damage Unit;SrcObject=g13;DamageAmt=1300.0", "at20=Damage Unit;SrcObject=g9;DamageAmt=500.0"],
    {"desperateFight": house_of_the_hurt(0, "Halberdiers at 25 %"), "lowHitpointHeal": healed,
     "passiveAbilities": house_of_the_hurt(1, "Azaps at 31 %"), "detonationDeath": blast, "partisans": guerrilla},
    data=hurt_data,
    orders=[(5, "me", [order(of("Halberdier", 2, 2), one("House", 1)), order(of("Halberdier", 0, 2), one("House", 0)),
                       order(of("Azap", 2, 2), one("House", 3)), order(of("Azap", 0, 2), one("House", 2))])],
    secs=32, snaps=(12, 22))


# --- combat-b-approach ----------------------------------------------------------------------------

def approached(run):
    hurt = sum(lost(run, u) for u in ids(run, "CoveredWagon", "op"))
    lines = same_lines(run, "attackOrderApproach", "t=")
    text = run.need(hurt > 0, f"the wagons out of range lost {hurt:.0f} hit points")
    return f"{text}; {len(lines)} decisions, the same in both logs; {run.reached('attackOrderApproach')}"


def cheered(run):
    fallen = 20 - len(living(run, "WOLScytheman", "op"))
    guns = sum(hp_of(run, u) > 0 for u in ids(run, "Falconet", "me", 0, 16))
    return f"{run.reached('modeCheer')}; {fallen} of 20 Scythemen dead, {guns} of 16 Falconets left"


APPROACH = Case(
    "combat-b-approach",
    {"attackOrderApproach": "attackOrderApproach log", "modeCheer": ""},
    ["size=200",
     *(f"p{{me}}=Falconet*4@{x},{z}" for x, z in ((0.21, 0.635), (0.24, 0.665), (0.27, 0.695), (0.30, 0.725))),
     *(f"p{{op}}=WOLScytheman*5@{x},{z}" for x, z in ((0.39, 0.49), (0.42, 0.52), (0.45, 0.55), (0.45, 0.49))),
     "go{op}=6@0.255,0.68",
     # these stand 30 m from the wagons, 4 m more than their range
     *(f"p{{me}}=Falconet*2@{x},{z}" for x, z in ((0.56, 0.22), (0.58, 0.24), (0.60, 0.26), (0.62, 0.28), (0.64, 0.30))),
     *(f"p{{op}}=CoveredWagon*1@{x},{z}" for x, z in ((0.685, 0.135), (0.705, 0.155), (0.725, 0.175))),
     "p{me}=Settler*1@0.755,0.205"],  # sees the wagons for whoever clicks on them
    {"attackOrderApproach": approached, "modeCheer": cheered},
    orders=[(2, "me", [command(of("Falconet"), 'unitSetTactic("Bombard")')]),
            *((t, "me", order(of("Falconet", 16), one("CoveredWagon", 1))) for t in (8, 13))],  # a click can miss the wagon
    secs=44, snaps=(12, 20))


# --- combat-b-group -------------------------------------------------------------------------------

def paced(run):
    paths = [p for name in ("corner 1", "corner 2", "corner 3") for p in seen(run)[name].values() if len(p) > 1]
    speed = sum(math.dist(p[0][1:], p[-1][1:]) / (p[-1][0] - p[0][0]) * 1000 for p in paths) / len(paths)
    text = f"{speed:.2f} m/s on average in the 4 s after each corner (compare with the control)"
    return hooked(run, "groupKeepsPace .0x4FBBED", hooked(run, "groupKeepsPace .0x4FB50F", text))


def retargeted(run):
    lines = same_lines(run, "handChargeRetarget", "new target")
    fallen = 20 - len(living(run, "Grenzer", "op"))
    return f"{len(lines)} new targets, the same in both logs; {fallen} of 20 Grenzers dead"


CAMELS = of("GatlingCamel")
GROUP = Case(
    "combat-b-group",
    {"groupKeepsPace": "groupKeepsPace GatlingCamel", "handChargeRetarget": "handChargeRetarget log"},
    ["size=200",
     *(f"p{{me}}=Hussar*5@{x},{z}" for x, z in ((0.60, 0.17), (0.64, 0.21), (0.57, 0.21), (0.61, 0.25))),
     *(f"p{{op}}=Grenzer*4@{x},{z}" for x, z in ((0.78, 0.35), (0.81, 0.38), (0.75, 0.38), (0.78, 0.41), (0.82, 0.34))),
     "go{me}=4@0.79,0.37",
     *(f"p{{me}}=GatlingCamel*3@{x},{z}" for x, z in ((0.20, 0.61), (0.235, 0.61), (0.27, 0.61))),
     *(f"p{{me}}=CinematicBlock*1@{x},{z}" for x, z in ((0.23, 0.79), (0.40, 0.79), (0.40, 0.61), (0.23, 0.61)))],
    {"groupKeepsPace": paced, "handChargeRetarget": retargeted},
    orders=[(3, "me", march(CAMELS, 0)),
            *((9 + 6 * k, "me", [march(CAMELS, k + 1), follow(f"corner {k + 1}", CAMELS, 4)]) for k in range(3))],
    secs=32, snaps=(8, 14))


# --- combat-b-cannon ------------------------------------------------------------------------------

def sent_away(run):
    gone = way(run, ids(run, "GatlingCamel", "me")[0])
    text = run.need(gone > 10, f"deployed, where its speed is 0, and sent 25 m away, the camel went {gone:.1f} m")
    return f"{text}; {run.reached('hitchToMove')}"


def kept(run):
    first, last = seen(run)["clicks"][0], seen(run)["clicks"][-1]
    end, gone = run.at(1)[0]["time"], way(run, ids(run, "Culverin", "me")[0], 1)
    stock = max(0.0, (end - last) / 1000 - 4) * 3.5  # it leaves a whole change after the last order
    text = f"orders from {first / 1000:.1f} to {last / 1000:.1f} s; at {end / 1000:.1f} s it had gone {gone:.1f} m, " \
           f"and {stock:.1f} m is the most when each one begins the change again"
    return f"{run.need(gone > stock + 6, text)}; {run.reached('keepModeChange time')}"


def curved(run):
    off = aside_of(seen(run)["turn"][ids(run, "xpHorseArtillery", "me")[0]])
    text = run.need(off > 2.5, f"sent back the way it came, it goes {off:.1f} m to the side of the straight line")
    return f"{text}; {run.reached('member step')}"


def backed(run):
    gone = way(run, ids(run, "Falconet", "me")[0])
    text = run.need(1.2 < gone < 3, f"deployed and hitched up on the spot, its position went back {gone:.2f} m (1.74 asked)")
    return f"{text}; {same_lines(run, 'hitchBehind', 'hitched up')[0]}"


CULVERIN, HORSE = of("Culverin"), of("xpHorseArtillery")
CANNON = Case(
    "combat-b-cannon",
    {"hitchToMove": "hitchToMove GatlingCamel", "keepModeChange": "keepModeChange Culverin",
     "towTurn": "towTurn xpHorseArtillery 70 2.33", "hitchBehind": "hitchBehind Falconet 1.74"},
    ["size=200",
     "p{me}=GatlingCamel*1@0.20,0.50", "p{me}=CinematicBlock*1@0.32,0.52",
     # two Houses 88 m from the Culverin, seen by a Settler
     "p{me}=Culverin*1@0.225,0.725", "p{op}=House*1@0.55,0.425", "p{op}=House*1@0.59,0.465", "p{me}=Settler*1@0.53,0.40",
     "p{me}=xpHorseArtillery*1@0.60,0.17", "p{me}=CinematicBlock*1@0.76,0.17", "p{me}=CinematicBlock*1@0.50,0.17",
     "p{me}=Falconet*1@0.45,0.80"],
    {"hitchToMove": sent_away, "keepModeChange": kept, "towTurn": curved, "hitchBehind": backed},
    orders=[(2, "me", [command(of(p), 'unitSetTactic("Bombard")') for p in ("GatlingCamel", "Culverin", "Falconet")]),
            (8, "me", [command(of("Falconet"), 'unitSetTactic("Limber")'), march(of("GatlingCamel"), 0)]),
            (12, "me", [order(CULVERIN, one("House", 0)), stamp("clicks"),
                        *(x for k in (1, 0, 1, 0) for x in (click(one("House", k)), stamp("clicks")))]),
            (24, "me", [march(HORSE, 1), ("wait", 2.5), march(HORSE, 2), follow("turn", HORSE, 5)])],
    secs=36, snaps=(11, 23),
    note="The Culverin's clicks must follow each other in less than 4 s, the length of its change.")


# --- combat-b-ships -------------------------------------------------------------------------------

def ships_data(data):
    for proto in ("Galleon", "Fluyt", "ypTekkousen", "Frigate"):  # nobody sinks, so what each one lost can be compared
        data.unit(proto, MaxHitpoints="6000.0000", InitialHitpoints="6000.0000")
    data.sub("data/tactics/galleon.tactics", r"(<name[^>]*>RangedAttack</name>)",
             lambda m: m[1] + "\r\n\t\t<BroadsideBothSides>1</BroadsideBothSides>")
    data.block("data/protoy.xml", r"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]Frigate['\"]>", "</Unit>",
               lambda b: b.replace("<Name>RangedAttack</Name>", "<Name>RangedAttack</Name>\r\n<BroadsideArc>15</BroadsideArc>"))


def more_guns(run):
    text = hooked(run, "broadsideMuzzleLimit .0x5033D5", f"the Tekkousen's target lost {lost(run, ids(run, 'Fluyt', 'op')[2]):.0f} "
                                                         "hit points (compare with the control)")
    return f"{text}; {same_lines(run, 'broadsideMuzzleLimit', '10 right and 10 left muzzle slots')[0]}"


def in_arc(run):
    lines = same_lines(run, "broadsideArc", "deg off the beam")
    held, hurt = sum("holds" in line for line in lines), lost(run, ids(run, "Fluyt", "op")[3])
    return run.need(hurt > 0, f"{held} times a cannon held its fire and {len(lines) - held} times it fired, the same in both logs; "
                              f"the target lost {hurt:.0f}")


def both_sides(run):
    a, b = (lost(run, u) for u in ids(run, "Fluyt", "op", 0, 2))
    text = run.need(min(a, b) > 50, f"the Fluyts on its two sides lost {a:.0f} and {b:.0f} hit points")
    return f"{text}; {run.reached('broadsideBothSides')}"


def hidden(run):
    sub = ids(run, "gwSubmarine", "me")[0]
    a = run.at("start")[0]["units"][sub]  # it does not move
    near = min((math.hypot(a[3] - u[4], a[5] - u[6]) for u in living(run, "Frigate", "op")), default=999.0)
    hp = hp_of(run, sub)
    text = run.need(hp > 999 and near < 30, f"the submarine has {hp:.0f} of 1000 hit points, an enemy Frigate {near:.0f} m away")
    return f"{text}; {run.reached('stealthTargeting footprint')}"


SHIPS = Case(
    "combat-b-ships",
    {"broadsideMuzzleLimit": "broadsideMuzzleLimit 11 ypTekkousen log", "broadsideArc": "broadsideArc log",
     "broadsideBothSides": "broadsideBothSides log", "stealthTargeting": ""},
    ["size=240", "sea=ceylon coast",
     "p{op}=Frigate*1@0.45,0.82", "p{op}=Frigate*1@0.49,0.86", "p{me}=gwSubmarine*1@0.23,0.625", "go{op}=12@0.30,0.70",
     "p{me}=Galleon*1@0.50,0.50", "p{op}=Fluyt*1@0.50,0.44", "p{op}=Fluyt*1@0.50,0.56",
     "p{me}=ypTekkousen*1@0.71,0.25", "p{op}=Fluyt*1@0.785,0.30",
     "p{me}=Frigate*1@0.79,0.58", "p{op}=Fluyt*1@0.79,0.67"],
    {"broadsideMuzzleLimit": more_guns, "broadsideArc": in_arc, "broadsideBothSides": both_sides, "stealthTargeting": hidden},
    data=ships_data, orders=[(3, "me", [command(of("gwSubmarine"), "unitToggleStealth()")])],
    secs=42, snaps=(10, 24), bare=True)


# --- combat-b-leftovers ---------------------------------------------------------------------------

def leftovers_data(data):
    data.unit("Deer", flags=("Doppled",))  # WoL's hunts lost it on 2026-12-08
    data.unit("CrateofWoodLarge", add="<InventoryByHitpoints/>", flags=("NonCollideable",))


def wood_in_crates(run, copy):
    """What every crate holds, read in this copy: [[unit+B4h]+94h]+4, one float per resource, each under its key."""
    proc, units = reader(copy)
    held = []
    for uid, unit in sorted(units.items()):
        if copy.tb.D.proto_name(proc, proc.u32(unit + 0x5C)) == "CrateofWoodLarge":
            inventory = proc.u32(proc.u32(unit + 0xB4) + 0x94)
            amounts = proc.u32(inventory + 4) if inventory else 0
            held.append(round(sum(struct.unpack("<f", struct.pack("<I", proc.u32(amounts + 4 * i) ^ proc.u32(0xC6DF14 + 4 * i)))[0]
                                  for i in range(3)), 1) if amounts else 0.0)
    seen(run)[f"crates {copy.letter}"] = sorted(held)
    return []


def crates(run):
    a, b = seen(run).get("crates A", []), seen(run).get("crates B", [])
    text = run.need(a == b and len(a) == 3 and a[0] < 200 < a[1] < 400 < a[2],
                    f"Houses at 1200, 600 and 300 of 1200 left crates of {a} and {b} (500 when whole)")
    return f"{text}; {run.reached('inventoryByHitpoints')}"


def no_ghosts(run):
    lines = same_lines(run, "noCorpseDopples", "view dead; no dopple", ordered=False)
    players = {p for p in (1, 2) if any(f"player {p}'s" in line for line in lines)}
    dead = sum(u[3] <= 0 for u in run.units("Deer", 0))
    text = run.need(players == {1, 2}, f"{len(lines)} dead Deer left no copy in the fog, for the players {sorted(players)}")
    return f"{text}; {dead} dead Deer; {run.reached('noCorpseDopples .0x49534D')}"


LEFTOVERS = Case(
    "combat-b-leftovers",
    {"noCorpseDopples": "noCorpseDopples Deer log", "inventoryByHitpoints": "inventoryByHitpoints log"},
    ["size=120",
     # each player's villager hunts a Deer (a trigger does not kill nature's, and a player gets none); then the watchers, and the spot goes into the fog
     "p0=Deer*3@0.29,0.67", "p{me}=Settler*1@0.33,0.70", "p{op}=Settler*1@0.25,0.70",
     "p{me}=House*1@0.67,0.33", "p{me}=House*1@0.75,0.33", "p{me}=House*1@0.67,0.25",
     "at4=Damage Unit;SrcObject=g4;DamageAmt=600.0", "at4=Damage Unit;SrcObject=g5;DamageAmt=900.0",
     "at2=Unit Work;SrcObject=g1;DstObject=g0.0", "at2=Unit Work;SrcObject=g2;DstObject=g0.1", "at16=Kill;SrcObject=g1", "at16=Kill;SrcObject=g2"],
    {"noCorpseDopples": no_ghosts, "inventoryByHitpoints": crates},
    data=leftovers_data,
    orders=[(9, "me", [command(of("House", k, 1), 'uiTransformSelectedUnit("CrateofWoodLarge")') for k in range(3)]),
            (17, "both", wood_in_crates)],
    secs=52, snaps=(14,))  # the dead watchers go on seeing for a while


# --- cases with packs: the control has neither the pack nor its keys ------------------------------

def boomerangs(run, copy):
    """The boomerangs in the air for 7 s: how many flights, and how many of them went toward the thrower."""
    proc, units = reader(copy)
    home = place(proc, units[ids(run, "WOLBoomerang", "me")[0]])
    flights, start = {}, copy.clock()
    while (copy.clock() or 1 << 40) < start + 7000:
        for unit in copy.tb.D.units(proc):
            if copy.tb.D.proto_name(proc, proc.u32(unit + 0x5C)) == "WOLBoomerangProjectile":
                flights.setdefault(proc.u32(unit + 0x10), []).append(math.dist(home, place(proc, unit)))
        time.sleep(0.02)
    seen(run)["flights"] = (len(flights), sum(f[-1] < f[0] - 2 for f in flights.values()))
    return []


def came_back(run):
    flights, back = seen(run)["flights"]
    # the wagon may be dead before the look at the air: then the catches in both logs tell
    caught = [len(lines) for lines in run.logs("caught its projectile")]
    text = run.need(back > 0 or min(caught) > 0,
                    f"{flights} boomerangs in the air in 7 s, {back} of them on the way back; {caught} catches in the logs")
    return f"{text}; {run.reached('returningProjectile launch creation')}"


def cart_fires(run):
    hurt = [lost(run, u, 0) for u in ids(run, "Jawan", "op")]
    text = run.reached("landBroadside")  # in the control the mod's own wagon fires too, its guns to the front
    return f"{run.need(max(hurt) > 0, f'its broadsides took {hurt} hit points in the first seconds')}; {text}"


def cart_both(run):
    for snap in range(len(run.snaps)):  # with one target it goes to the second when the first is dead
        soldiers = ids(run, "Jawan", "op")
        hurt = [lost(run, u, snap) for u in soldiers]
        if min(hurt) > 0 and all(hp_of(run, u, snap) > 0 for u in soldiers):
            return f"the soldiers on its two sides lost {hurt[0]:.0f} and {hurt[1]:.0f}, both alive; {run.reached('broadsideBothSides')}"
    return run.need(False, f"never both hurt and alive: they lost {[round(h) for h in hurt]} by the end")


CART = ["p{me}=WoLWarWagon*1@0.70,0.38", "p{op}=Jawan*1@0.62,0.38", "p{op}=Jawan*1@0.78,0.38"]
THROW_AND_CART = Case(
    "combat-b-throw-and-cart",
    {"returningProjectile": "returningProjectile log", "landBroadside": "landBroadside log", "broadsideBothSides": "broadsideBothSides log"},
    ["size=120", "p{me}=WOLBoomerang*1@0.30,0.67", "p{op}=CoveredWagon*1@0.385,0.67", *CART],
    {"returningProjectile": came_back, "landBroadside": cart_fires, "broadsideBothSides": cart_both},
    # one player looks at the thrower and the other elsewhere: the key reads the clip the thrower shows
    orders=[(2, "me", ["uiLookAtUnit({id:WOLBoomerang})"]), (15, "me", boomerangs)],
    secs=30, snaps=(5, 9, 13, 24, 27), packs=("boomerang", "carreta-blindada"),
    note="Many snapshots, to have a boomerang on its way back in one of them.")


def look_at(proto):
    """Also for the other player, whose units see it."""
    return lambda run, copy: [f"uiLookAtUnit({ids(run, proto, 'me')[0]})"]


CART_LOOKS = Case(
    "combat-b-cart-looks",
    {"broadsideSoundSet": "broadsideSoundSet log", "broadsideMuzzleEffect": "broadsideMuzzleEffect log", "broadsideAim": "broadsideAim log",
     "dmgPartBoneFix": "dmgPartBoneFix log"},
    # a damaged Market of a western civ has parts on bones its model lacks
    ["size=120", *CART, "p{me}=Market*1@0.40,0.65", "p{op}=Settler*1@0.33,0.72", "at14=Damage Unit;SrcObject=g3;DamageAmt=1500.0"],
    {"broadsideSoundSet": lambda run: drawn(run, r"broadsideSoundSet: unit \d+ .* fires"),
     "broadsideMuzzleEffect": lambda run: drawn(run, r"broadsideMuzzleEffect: unit \d+ .* fires"),
     "broadsideAim": lambda run: drawn(run, r"broadsideAim: .* unit \d+ fires at"),
     "dmgPartBoneFix": lambda run: drawn(run, "dmgPartBoneFix: bone .* reload skipped")},
    orders=[(2, "both", look_at("WoLWarWagon")), (13, "both", look_at("Market"))],
    secs=26, snaps=(6, 12, 18), modes=("mixed", "on"), packs=("carreta-blindada",),
    extra=["landBroadside", "broadsideBothSides"],
    note="The keys only draw, so with them in one copy alone the match must stay equal; the two keys of the match are in both.")


PANZER = of("Fahrpanzer")
CANNON_LOOKS = Case(
    "combat-b-cannon-looks",
    {"fadeAttached": "fadeAttached Fahrpanzer Bombard_unlimber Bone_horse 1 0 2.85 3.85\n"
                     "fadeAttached Fahrpanzer Bombard_limber Bone_horse 0 1 0 0.55",
     "hideInactiveMode": "hideInactiveMode Cohete Mussak"},
    ["size=120", "p{me}=Fahrpanzer*1@0.35,0.62", "p{me}=CinematicBlock*1@0.35,0.80", "p{me}=CinematicBlock*1@0.50,0.70",
     "p{me}=Cohete*1@0.66,0.36"],
    {"fadeAttached": lambda run: drawn(run, "hook reached: fadeAttached"),
     "hideInactiveMode": lambda run: drawn(run, "hook reached: hideInactiveMode")},
    orders=[(3, "me", [command(PANZER, 'unitSetTactic("Bombard")')]), (10, "me", [command(PANZER, 'unitSetTactic("Limber")')]),
            (17, "me", march(PANZER, 0)), (21, "me", march(PANZER, 1)), (27, "me", [command(of("Cohete"))])],
    secs=32, snaps=(9, 16, 20, 25), modes=("mixed", "on"), packs=("armoured-cannon", "shoulder-rockets"), packs_in_control=True,
    extra=["towTurn Fahrpanzer 70 2.33", "hitchToMove Fahrpanzer"],
    note="Only drawn, so one player may have them alone.")
TOW_BEND = dataclasses.replace(
    CANNON_LOOKS, name="combat-b-towbend", keys={"towBend": "towBend Fahrpanzer"},
    expect={"towBend": lambda run: drawn(run, "towBend: follows unit")}, modes=("on", "swap", "off"),
    note="Not a key of one screen: a change of pace takes a shared random number, and with towBend in one copy alone 7 of 11 matches "
         "went out of sync.")


# --- combat-b-movestart ---------------------------------------------------------------------------

def held_back(run):
    gun, other = seen(run)["gun leaves"], seen(run)["other leaves"]
    went = way(run, ids(run, "IMPlasenciaCannon", "me")[0])
    text = run.need(gun > other + 300 and went > 8, f"it leaves {gun} ms after the click, a Falconet {other} ms; it went {went:.1f} m")
    starts, orders = (run.logs(rf"moveStartAnimation: .*{what}")[run.me - 1] for what in ("playing", "submitting original move"))
    return f"{text}; {len(starts)} clips and {len(orders)} orders held, in the log of the player who clicked"


GUN = of("IMPlasenciaCannon")
MOVE_START = Case(
    "combat-b-movestart",
    {"moveStartAnimation": "moveStartAnimation IMPlasenciaCannon Bombard Bombard_push_start Bombard_push_stop combat "
                           "Bombard_push_hurry blend"},
    ["size=120", "p{me}=IMPlasenciaCannon*1@0.35,0.62", "p{me}=CinematicBlock*1@0.35,0.76", "p{me}=CinematicBlock*1@0.48,0.76",
     "p{me}=Falconet*1@0.66,0.36", "p{me}=CinematicBlock*1@0.78,0.36"],
    {"moveStartAnimation": held_back},
    orders=[(2, "me", [command(of(p), 'unitSetTactic("Bombard")') for p in ("IMPlasenciaCannon", "Falconet")]),
            (9, "me", [march(of("Falconet"), 2), leaves("other leaves", of("Falconet"))]),
            (14, "me", [march(GUN, 0), leaves("gun leaves", GUN)]),
            (22, "me", march(GUN, 1)), (24, "me", march(GUN, 0))],
    secs=44, snaps=(18, 21, 26, 34), packs=("plasencia-cannon",),
    note="Alone: the key holds a player's order back on his PC and sends it later. The last two orders come while it walks.")


CASES = [KILLS, HURT, APPROACH, GROUP, CANNON, SHIPS, LEFTOVERS, THROW_AND_CART, CART_LOOKS, CANNON_LOOKS, TOW_BEND, MOVE_START]
