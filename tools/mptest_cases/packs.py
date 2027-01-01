"""The packs of wol-fixes/, two players.

Two kinds of match:
- a pack of the match (units, buildings, maps, techs): both players must have it. Modes on, swap, off; the check looks for what
  the pack does to the units, and must not find it in the control;
- a pack of one player's screen: on in one copy alone (`mixed`) and in both. The two copies then have different interface files,
  and the match must stay equal.

A pack that only changes how things look has no proof in the match: its check says that the pack was in both copies and that
its things were on the map, and what to look at in end-A.png and end-B.png. "works" means no more than that there.

19 packs edit data\\protoy.xml, so no two of them share a match (packs of one match touch different files).

Without a case: campaign and campaign-historical (single player), fonts (needs Pillow and fontTools; only text on screen) and
immigrant-shipments (its techs are not in WoL's public data, so it does not apply).
"""
import importlib.util
import json
import math

import mapsums
from mptest import REPO, STEAM, Case

FIXES = REPO / "wol-fixes"
MARKS = {"trigger-names": "RM4/triggers/triggerLoader.xs.names-orig"}  # the only pack without a backup folder


def cfg(pack, *more):
    """The pack's own cfg lines (pack.json), without the ones of options that are off unless asked, and `more`."""
    meta = json.loads((FIXES / pack / "pack.json").read_text(encoding="utf-8"))
    on = {o["name"] for o in meta["options"] if o["default"] is True}
    return "\n".join([*(k["line"] for k in meta.get("keys", ()) if "when" not in k or k["when"] in on), *more]) or "# none"


# --- evidence -------------------------------------------------------------------------------------

def there(run, pack):
    """The pack is in the copies that must have it, and in `mixed` not in the other one."""
    mark = MARKS.get(pack) or json.loads((FIXES / pack / "pack.json").read_text(encoding="utf-8"))["backup"]
    have = {c.player: (c.bed / mark).exists() for c in run.copies}
    run.need(have[run.me], f"{pack} is not in the copy of player {run.me}")
    if run.mode == "mixed":
        run.need(not have[run.op], f"{pack} is in both copies: mptest.py must put the packs in player {run.me}'s copy alone in mixed")
        return f"in the copy of player {run.me} alone"
    run.need(have[run.op], f"{pack} is not in the copy of player {run.op}")
    return "in both copies"


def look(pack, what, *protos):
    """For a pack that only changes how things look: no number of the match shows it."""
    def check(run):
        where = there(run, pack)
        for proto in protos:
            run.need(run.units(proto, snap="start"), f"no {proto} on the map")
        return f"{where}; on screen only, look at the pictures: {what}"
    return check


def cities(pack, what):
    """For a pack of home cities, in a match that ends with both players looking at their own: neither may be black. The share
    of black in the picture above the cards is 0.05 with the city there and 0.58 or more without (2026-12-31). For months nobody
    looked: `homecity-models` was only opened from the menu, and in a match its cities were gone."""
    def check(run):
        from PIL import Image
        where, black = there(run, pack), {}
        for c in run.copies:
            picture = Image.open(run.folder / f"end-{c.letter}.png").convert("L")
            w, h = picture.size
            tones = picture.crop((0, int(h * .12), w, int(h * .62))).histogram()
            black[c.letter] = sum(tones[:9]) / sum(tones)
        run.need(max(black.values()) < .3, f"a home city is black in the match: {black}")
        return f"{where}; both cities on the screen ({', '.join(f'{v:.0%}' for v in black.values())} black): {what}"
    return check


def city_picture(second):
    """An order: a picture of the copy's home city, without the panels below."""
    def take(run, copy):
        copy.exec(*(f'gadgetUnreal("{g}")' for g in ("homeCityPanel-customizationPanel", "hcTabPanel", "homeCityPanelMain")))
        copy.shot(run.folder / f"city-{second:03}-{copy.letter}.png")
        return []
    return take


def screen(pack, pattern, who="both"):
    """For a pack of one player's screen whose key writes a line when it draws."""
    return lambda run: f"{there(run, pack)}; {run.seen(pattern, who)}"


def pace(run, proto, first=0, last=1):
    """The mean speed of "me"'s units of that proto between two pictures, in metres a second."""
    a = {u[0]: u for u in run.units(proto, run.me, first)}
    pairs = [(a[u[0]], u) for u in run.units(proto, run.me, last) if u[0] in a]
    run.need(pairs, f"no {proto} of player {run.me} alive in both pictures")
    seconds = (run.at(last)[0]["time"] - run.at(first)[0]["time"]) / 1000
    return sum(math.dist((u[4], u[6]), (v[4], v[6])) for u, v in pairs) / len(pairs) / seconds


def walked(run, proto, first="start", last=-1, player=None):
    """How far the player's first unit of that proto is from where it was."""
    a = run.units(proto, player or run.me, first)
    run.need(a, f"no {proto} of player {player or run.me}")
    b = next((u for u in run.units(proto, player or run.me, last) if u[0] == a[0][0]), None)
    run.need(b, f"the {proto} is dead")
    return math.dist((a[0][4], a[0][6]), (b[4], b[6]))


def lost(run, player, *protos, snap=-1):
    """Hit points the player's units of these protos have lost since second 1, the dead ones included."""
    now = {u[0]: u[3] for u in run.units(None, player, snap)}
    return sum(u[3] - now.get(u[0], 0) for p in protos for u in run.units(p, player, "start"))


def marches(proto, least=0.0, most=99.0):
    """The unit walks at the pack's pace and then fires at the enemy infantry."""
    def check(run):
        v = pace(run, proto)
        run.need(least <= v <= most, f"{proto} walks at {v:.2f} m/s, not {least} to {most}")
        hurt = lost(run, run.op, "WOLLineInfantry")
        run.need(hurt > 0, f"{proto} hurts nobody")
        return f"{proto} walks at {v:.2f} m/s and the enemy lost {hurt:.0f} hit points"
    return check


# --- orders ---------------------------------------------------------------------------------------

def own(proto, *commands, first=1):
    """Selects "me"'s first units of a proto, one by one, and gives each the commands; nothing when there is none (the control
    has no unit that a pack adds)."""
    def order(run, copy):
        mine = sorted(i for i, u in copy.state()["units"].items() if u[0] == proto and u[1] == copy.player)
        return [c for i in mine[:first] for c in (f"uiLookAtAndSelectUnit({i})", *commands)]
    return order


def research(tech, proto):
    """researchByID on "me"'s unit, as a click on its button."""
    return lambda run, copy: [f"researchByID({copy.tb.tech_indices(copy.bed)[tech.lower()]}, {{id:{proto}}}, {copy.player})"]


def fan(run, copy):
    """The Explorer's Hammer Fanning on the nearest guardian: the button, then a posted click on the guardian. 99 is the
    record of PowerRevolverSharpshooter in abilities.xml, from 0 and without the comments."""
    units = copy.state()["units"]
    hero = next(i for i, u in sorted(units.items()) if u[0] == "Explorer" and u[1] == copy.player)
    foe = min((i for i, u in units.items() if u[0] == "OutlawPistol"),
              key=lambda i: math.dist(units[i][3:6], units[hero][3:6]))
    return [f"uiLookAtAndSelectUnit({hero})", f"ability(99, {hero}, true)", f"uiLookAtUnit({foe})", ("wait", 0.4), ("click", 958, 511)]


TOWN_CENTER = 'uiFindType("TownCenter")'
def age_up(run, copy):
    """What the age-up button of the player's own Town Center runs. The hotkey's uiPoliticianUIInSelected opened nothing here."""
    return [f"uiPoliticianUI({{id:TownCenter}}, {copy.player}, false)"]


AGE_UP = [TOWN_CENTER, ("wait", 1), age_up]


# --- maps -----------------------------------------------------------------------------------------

def march(*groups, start=3):
    """"me"'s groups walk 75 m, far from both Town Centers, to where six infantry wait; those come to meet them at 22 s."""
    return ["size=120", *groups, "p{op}=WOLLineInfantry*6@0.78,0.22", f"go{{me}}={start}@0.65,0.35", "go{op}=22@0.4,0.6"]


FIGHT = ["size=120", "go{me}=6@0.65,0.35",  # both players with cavalry, infantry, an explorer and villagers, for the panels
         "p{me}=Hussar*6@0.35,0.65", "p{me}=Pikeman*4@0.29,0.7", "p{me}=Explorer*1@0.3,0.6", "p{me}=Settler*4@0.42,0.76",
         "p{op}=Hussar*4@0.65,0.35", "p{op}=Pikeman*6@0.71,0.3", "p{op}=Explorer*1@0.7,0.4", "p{op}=Settler*4@0.58,0.24"]
GREAT_WAR = [f"at12=Set Tech Status;PlayerID={p};TechID=tech:GreatWarizeALL;Status=2" for p in ("{me}", "{op}")]


# --- checks of one pack ---------------------------------------------------------------------------

def in_bombard(run):
    slow = {p: pace(run, p) for p in ("Cohete", "Mussak")}
    run.need(min(slow.values()) > 2.2, "after the old Bombard order they walk at "
             + " and ".join(f"{v:.2f} m/s ({p})" for p, v in slow.items()))
    modes = {u[8] for snap in run.snaps for u in snap[0]["units"].values() if u[0] in slow}
    run.need(modes == {0}, f"they change between modes {sorted(modes)}: WoL's own load up to walk and deploy to fire")
    return ("one mode: the Bombard order changes nothing, " + ", ".join(f"{p} {v:.2f} m/s" for p, v in slow.items())
            + f"; the enemy lost {lost(run, run.op, 'WOLLineInfantry'):.0f} hit points")


def new_unit(proto, count, hook=""):
    """A unit that the pack adds: it is made, walks and fires."""
    def check(run):
        n = len(run.units(proto, run.me, 0))
        run.need(n >= count, f"{n} of {count} {proto} made")
        text = f"{n} {proto}, {pace(run, proto):.2f} m/s, the enemy lost {lost(run, run.op, 'WOLLineInfantry'):.0f} hit points"
        return text + (f"; {run.reached(hook)}" if hook else "")
    return check


def comes_back(run):
    hook = run.reached("returningProjectile")
    flying = max(len(run.units("WOLBoomerangProjectile", snap=i)) for i in range(len(run.snaps)))
    hurt = lost(run, run.op, "CoveredWagon", "WOLRegular")
    run.need(hurt > 0, "the boomerangs hurt nobody")
    return f"{hook}; the enemy lost {hurt:.0f} hit points; {flying} boomerangs in the air in the best picture"


def both_sides(run):
    """The wagon's two broadsides at once: the envoys on each side of it are hurt in the first 10 s. WoL's own fires at one."""
    left = [u[3] for u in run.units("Envoy", run.op, 0)]
    whole = [u[3] for u in run.units("Envoy", run.op, "start")]
    hurt = [a - b for a, b in zip(whole, left)] if len(left) == len(whole) else []
    run.need(len(hurt) == 2 and min(hurt) >= 10, f"envoys at {left} of {whole} at 10 s: it fires to one side at a time")
    return f"both envoys hurt at 10 s ({hurt[0]:.0f} and {hurt[1]:.0f} hit points); {run.reached('broadsideBothSides')}"


def scouts(run):
    far = max(walked(run, "Envoy", last=i) for i in range(len(run.snaps)))
    ravens = [max(walked(run, "WOLraven", last=i, player=p) for i in range(len(run.snaps))) for p in (run.me, run.op)]
    run.need(far >= 15, f"the envoy went {far:.0f} m from its place after the AutoScout order")
    return f"the envoy went {far:.0f} m by itself, the two ravens {ravens[0]:.0f} and {ravens[1]:.0f} m; {run.reached('autoScout')}"


def guerrilla(run):
    run.need(not run.units("Barracks", run.me) and not run.units("Stable", run.me), "a building still stands")
    n = max(len(run.units("Rodelero", run.me, i)) for i in range(len(run.snaps)))
    run.need(n >= 2, f"both buildings fell and {n} Rodeleros came out")
    return f"{n} Rodeleros came out of the Barracks and the Stable; {run.reached('partisans')}"


def fanned(run):
    dead = 6 - sum(u[3] > 0 for u in run.units("OutlawPistol", 0, 0))  # a body lies there with no hit points
    run.need(dead >= 4, f"{dead} of 6 guardians dead after one use")
    return f"{dead} of 6 guardians dead after one use; {run.reached('powerShots')}"


def council(run):
    """The card HCNativeLore is researched in the Wise Woman: one Ship is paid, and it counts for the civ's limit."""
    before, after = (run.res(run.me, "ships", i) for i in (0, 1))
    run.need(before - after >= 0.9, f"Ships {before:.2f} before and {after:.2f} after the order: nothing was paid")
    return f"Ships {before:.2f} -> {after:.2f}; {run.reached('homeCityTechsInUnits')}; {run.seen('shipTechLimit: .* 1 of 10')}"


def walks_and_researches(run):
    paid = 5 - run.res(run.me, "ships", 0)
    went = walked(run, "MapucheWarchief", 0)
    run.need(paid > 0.5, f"the Warchief researches nothing ({paid:.2f} Ships paid)")
    run.need(went > 10, f"he went {went:.1f} m with a research in his queue")
    return f"with {paid:.0f} Ship paid and the research in his queue he walked {went:.1f} m"


def herd(run):
    """The sheep follow the nomad. herdWalkAwayFix itself is not seen here: a sheep takes minutes to fatten."""
    nomad = run.units("Nomad", run.me)[0]
    run.need(walked(run, "Nomad") > 30, "the nomad did not walk")
    near = [math.dist((u[4], u[6]), (nomad[4], nomad[6])) for u in run.units("Sheep", run.me)]
    run.need(near and max(near) < 16, f"the nomad walked away and the sheep are {', '.join(f'{d:.0f}' for d in near)} m from him")
    return f"{len(near)} sheep followed the nomad for {walked(run, 'Nomad'):.0f} m, {min(near):.0f} to {max(near):.0f} m from him"


def matures(run):
    n = len(run.units("AFRICANaskariMATURING", run.me, 0))
    run.need(n, "the youth did not become a maturing Askari")
    paid = run.res(run.me, "food", "start") + 1000 - run.res(run.me, "food", 0)  # the trigger gave 1000 in between
    return f"the button made {n} maturing Askari for {paid:.0f} food; Askaris at the end: {len(run.units('AFRICANaskari', run.me))}"


def prays(run):
    gained = {p: run.res(p, "skill/faith") - run.res(p, "skill/faith", 0) for p in (run.me, run.op)}
    run.need(gained[run.me] > 8 and gained[run.op] > 4, f"faith gained in 20 s: {gained[run.me]:.1f} and {gained[run.op]:.1f}")
    return f"faith in 20 s: {gained[run.me]:.1f} with 4 villagers and {gained[run.op]:.1f} with 2"


def tents(run):
    names = ("WoLCubanTentStable", "WoLCubanTentBarracks", "WoLCubanTentHouse")
    made = {n: run.units(n, run.me, 0) for n in names}
    run.need(all(made.values()), f"made: {[n for n in names if made[n]]}")
    left = {n: run.hp(n, run.me) for n in names}
    run.need(any(left[n] < made[n][0][3] for n in names), "the cannons hurt none of them")
    trained = sum(len(run.units(p, run.me)) for p in ("Llanero", "Jinete", "Escopetero", "WOLPardo"))
    return "hit points " + ", ".join(f"{n[12:]} {made[n][0][3]:.0f} -> {left[n]:.0f}" for n in names) + f"; {trained} units trained in them"


def hill(run):
    found = run.units("ypKingsHill", snap="start")
    run.need(found, "no King's Hill on the map")
    return f"the hill stands at {found[0][4]:.1f}, {found[0][6]:.1f} in both games"


# --- the observer's maps, which have no apply_fix.py ----------------------------------------------

ARIZONA = "RM4/ESOC_Arizona.xs"


def observer_map(d):
    """ESOC_Arizona as wol-fixes/observer/observer_maps.py writes it, and the maps' sums. Steam's folder is only read."""
    spec = importlib.util.spec_from_file_location("observer_maps", FIXES / "observer" / "observer_maps.py")
    maps = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(maps)
    new = maps.patch((d.bed / ARIZONA).read_bytes(), maps.Data(STEAM.parent / "bin", d.bed), False, {}, True)
    d.copy.keep(ARIZONA)
    (d.bed / ARIZONA).write_bytes(new)
    d.copy.keep(mapsums.LIST)
    mapsums.sync(d.bed)
    d.changed += [ARIZONA, mapsums.LIST]


def observer(run):
    for c in run.copies:
        run.need(b"if (rmIsObserverMode() == true)" in (c.bed / ARIZONA).read_bytes(), f"{c.bed.name} has WoL's own map")
        wrong = mapsums.updated((c.bed / mapsums.LIST).read_bytes(), c.bed / "RM4")[1]
        run.need(not wrong, f"{c.bed.name}: wrong sums of {wrong[:4]}")
    return "the repaired map and its sum in both copies; two players and nobody observing"


# --- the matches ----------------------------------------------------------------------------------

ONE_SCREEN = ("mixed", "on")

CASES = [
    # Cannons and rockets: the pace is the pack's, then they fire.
    Case("packs-armoured-cannon", {"armoured-cannon": cfg("armoured-cannon")}, march("p{me}=Fahrpanzer*3@0.2,0.8"),
         {"armoured-cannon": marches("Fahrpanzer", least=3.5)}, packs=("armoured-cannon",), snaps=(10, 15), secs=45,
         note="4 m/s in tow, WoL's 3. hitchToMove, towTurn and groupKeepsPace choose where units go: every player needs pack and keys."),

    Case("packs-plasencia-cannon", {"plasencia-cannon": cfg("plasencia-cannon")}, march("p{me}=IMPlasenciaCannon*3@0.2,0.8"),
         {"plasencia-cannon": marches("IMPlasenciaCannon", least=3.5)}, packs=("plasencia-cannon",), snaps=(10, 15), secs=45,
         note="4 m/s in tow, WoL's 3. Every player needs pack and keys."),

    Case("packs-cuetero-fire-lance", {"cuetero-fire-lance": cfg("cuetero-fire-lance")},
         march("p{me}=WOLCuetero*3@0.2,0.8", "p{me}=WOLFireLance*3@0.28,0.86"),
         {"cuetero-fire-lance": lambda run: marches("WOLCuetero", 2, 3.45)(run) + "; " + marches("WOLFireLance", 2, 3.45)(run)},
         packs=("cuetero-fire-lance",), snaps=(10, 15), secs=45, note="3 m/s as light artillery, WoL's 4."),

    Case("packs-shoulder-rockets", {"shoulder-rockets": cfg("shoulder-rockets")},
         march("p{me}=Cohete*1@0.2,0.8", "p{me}=Mussak*1@0.27,0.86", start=9),
         {"shoulder-rockets": in_bombard}, packs=("shoulder-rockets",), snaps=(14, 19), secs=48,
         orders=[(3, "me", [own("Cohete", 'unitSetTactic("Bombard")'), own("Mussak", 'unitSetTactic("Bombard")')])],
         note="The pack leaves one mode, so the old Bombard order of a hotkey must do nothing; WoL's own change to Limber to walk and back to fire."),

    Case("packs-leather-cannon", {"leather-cannon": cfg("leather-cannon")},
         [*march("p{me}=Pikeman*1@0.2,0.8", start=4),
          "at1=Unit Create Multi;PlayerID={me};ProtoName=LeatherCannon;Location=pt:0.25,0.85;Count=3;Heading=0"],
         {"leather-cannon": new_unit("LeatherCannon", 3)}, packs=("leather-cannon",), snaps=(10, 15), secs=48,
         note="A unit WoL does not have, made by trigger: without the pack nothing appears."),

    Case("packs-gatling-camel", {"gatling-camel": cfg("gatling-camel")},
         [*march("p{me}=GatlingCamel*2@0.2,0.8", start=4),
          "at1=Unit Create Multi;PlayerID={me};ProtoName=GatlingCamelDeployed;Location=pt:0.26,0.86;Count=2;Heading=0"],
         {"gatling-camel": new_unit("GatlingCamelDeployed", 2, "turretArc")}, packs=("gatling-camel",), snaps=(8, 12), secs=50,
         orders=[(36, "me", [own("GatlingCamelDeployed", 'unitSetTactic("Bombard")', first=2)]),
                 (43, "me", [own("GatlingCamelDeployed", 'unitSetTactic("Limber")', first=2)])],
         note="turretArc turns the gun instead of the unit and decides when it fires: a rule of the match. The aim files are art, and "
              "every player needs the same ones."),

    Case("packs-zamburak", {"zamburak": cfg("zamburak")}, march("p{me}=MEZamburak*2@0.2,0.8", start=9),
         {"zamburak": marches("MEZamburak", 5.5, 7.3)}, packs=("zamburak",), snaps=(14, 19), secs=48,
         orders=[(3, "me", [own("MEZamburak", 'unitSetTactic("Bombard")', first=2)])],
         note="In Bombard it walks at 2 m/s; WoL's own has no such mode and goes on at 5."),

    # Other units.
    Case("packs-carreta-blindada", {"carreta-blindada": cfg("carreta-blindada")},
         ["size=120", "p{me}=WoLWarWagon*1@0.5,0.5", "p{op}=Envoy*1@0.43,0.43", "p{op}=Envoy*1@0.57,0.57",
          "p{op}=WOLLineInfantry*6@0.28,0.72", "go{me}=16@0.36,0.64"],
         {"carreta-blindada": both_sides}, packs=("carreta-blindada",), snaps=(10, 22), secs=46,
         orders=[(28, "me", [own("WoLWarWagon", 'unitSetTactic("Melee")')])],
         note="Its broadside is a volley per side from muzzle points of the model: an art file with other points fires differently, so "
              "every player needs the same art too. From 16 s it goes to six infantry, to turn, walk and take damage, and at 28 s it "
              "takes the Melee stance, which fires through a clip with another flash."),

    Case("packs-boomerang", {"boomerang": cfg("boomerang")},
         ["size=120", "p{me}=WOLBoomerang*4@0.45,0.55", "p{op}=CoveredWagon*1@0.52,0.48", "p{op}=WOLRegular*3@0.6,0.4",
          "go{op}=12@0.45,0.55"],
         {"boomerang": comes_back}, packs=("boomerang",), snaps=(5, 7, 9, 11), secs=32,
         note="The way back is a second projectile that does no damage: the match shows it only while it flies, hence four pictures."),

    Case("packs-dismount", {"dismount": cfg("dismount")}, march("p{me}=ChasseuraCheval*3@0.2,0.8", start=9),
         {"dismount": marches("ChasseuraCheval", 2.5, 4.9)}, packs=("dismount",), snaps=(13, 17), secs=48,
         orders=[(3, "me", [own("ChasseuraCheval", 'unitSetTactic("Dismounted")', first=3)]),
                 (40, "me", [own("ChasseuraCheval", 'unitSetTactic("Stagger")', first=3)])],
         note="No key: data and art. 4 m/s on foot, 6 mounted; it mounts again at 40 s."),

    Case("packs-hammer-fanning", {"hammer-fanning": cfg("hammer-fanning")},
         ["size=120", "p{me}=Explorer*1@0.46,0.54", "p0=OutlawPistol*6@0.52,0.48", "at1=Unit Make Invulnerable;DstObject=g0.0;Enable=true",
          "p{op}=Hussar*2@0.7,0.3"],
         {"hammer-fanning": fanned}, packs=("hammer-fanning",), snaps=(14,), secs=25, orders=[(5, "me", fan)],
         note="The ability goes out as the player's click. If the control kills more than one, look at the pictures: his ordinary shots "
              "(6 of damage) cannot."),

    Case("packs-auto-scout", {"auto-scout": cfg("auto-scout")},
         ["size=160", "p{me}=Envoy*1@0.3,0.62", "p{me}=WOLraven*1@0.34,0.72", "p{op}=WOLraven*1@0.66,0.28", "p{op}=Envoy*1@0.7,0.38"],
         {"auto-scout": scouts}, packs=("auto-scout",), snaps=(15, 25, 40), secs=60, civs=("Dutch", "Romanians"),
         orders=[(3, "me", [own("Envoy", 'unitSetTactic("AutoScout")')])],
         note="The one to watch: the scout chooses ground from what its owner has explored, so both machines must hold the same map of "
              "that for both players. The ravens of both scout from birth, and a minute gives a difference time to show."),

    Case("packs-special-transforms", {"special-transforms": cfg("special-transforms", "transformChecks log")},
         ["size=200", "p{me}=AFRICANyouth*2@0.3,0.7", "p{me}=africanGunpowderKraal*1@0.35,0.65", "p{op}=Hussar*2@0.7,0.3",
          "at2=Grant Resources;PlayerID={me};ResName=Food;Amount=1000", "at2=Grant Resources;PlayerID={me};ResName=Gold;Amount=1000"],
         {"special-transforms": matures}, packs=("special-transforms",), snaps=(12,), secs=42, civs=("Zulu", "British"), age=2,
         orders=[(6, "me", [own("AFRICANyouth", 'uiTransformSelectedUnit("AFRICANaskariMATURING")')])],
         note="With its optional key transformChecks, whose build limit is a rule. The map is 200 m: the kraal's rule wants the enemy's "
              "first Town Center 65 m away."),

    Case("packs-me-herdables", {"me-herdables": cfg("me-herdables")},
         ["size=120", "p{me}=Nomad*1@0.3,0.7", "p{me}=Sheep*4@0.31,0.73", "p{op}=Hussar*2@0.88,0.12", "at2=Unit Work;SrcObject=g1;DstObject=g0.0",
          "at12=Move To Point;SrcObject=g0.0;DstPoint=pt:0.6,0.4"],
         {"me-herdables": herd}, packs=("me-herdables",), secs=40, civs=("Persians", "British"),
         note="The sheep, ordered to the nomad, gather from him and follow him. Without the pack the game refuses the order."),

    Case("packs-faith", {"faith": cfg("faith")},
         ["size=150", "p{me}=Church*1@0.3,0.7", "p{me}=Settler*4@0.37,0.63", "p{op}=Church*1@0.7,0.3", "p{op}=Settler*2@0.63,0.37",
          "at4=Unit Work;SrcObject=g1;DstObject=g0.0", "at4=Unit Work;SrcObject=g3;DstObject=g2.0"],
         {"faith": prays}, packs=("faith",), snaps=(14,), secs=34, civs=("Spanish", "Russians"),
         note="Faith is the resource that WoL uses for the home city's skill points, which each player's own home city sets at the start: "
              "without the key the two machines must agree on them too."),

    Case("packs-research-on-the-move", {"research-on-the-move": cfg("research-on-the-move")},
         ["size=120", "p{me}=MapucheWarchief*1@0.3,0.7", "p{op}=Hussar*2@0.7,0.3",
          "at2=Grant Resources;PlayerID={me};ResName=Ships;Amount=5", "at12=Move To Point;SrcObject=g0.0;DstPoint=pt:0.55,0.45"],
         {"research-on-the-move": walks_and_researches}, packs=("research-on-the-move",), snaps=(10,), secs=26,
         civs=("WallMapu", "Spanish"), orders=[(5, "me", research("MapucheVillagers1", "MapucheWarchief"))],
         note="The research takes 40 s, so he walks with it in his queue."),

    # Several packs that touch different files.
    Case("packs-council",
         {"mapuche": cfg("mapuche").replace("shipTechLimit", "shipTechLimit log"), "homecity-models": cfg("homecity-models"),
          "madrid-homecity": cfg("madrid-homecity")},
         ["size=120", "p{me}=MapucheWiseWoman*1@0.35,0.65", "p{op}=Hussar*2@0.7,0.3",
          "at2=Grant Resources;PlayerID={me};ResName=Ships;Amount=5"],
         {"mapuche": council, "homecity-models": cities("homecity-models", "the Mapuche home city, whole and without holes"),
          "madrid-homecity": cities("madrid-homecity", "Madrid, whole and with its new places")},
         packs=("mapuche", "homecity-models", "madrid-homecity"), snaps=(5, 12), secs=45, civs=("WallMapu", "Spanish"),
         orders=[(7, "me", research("HCNativeLore", "MapucheWiseWoman")), (25, "both", ["toggleHomeCityView()"])],
         note="mapuche: both players. The two home city packs also change homecity*.xml, which holds the cards as well as the buildings: "
              "until a `mixed` match proves otherwise, both players need them. Both look at their home city from 25 s."),

    Case("packs-madrid-homecity", {"madrid-homecity": cfg("madrid-homecity")}, ["size=120", "p{op}=Hussar*2@0.7,0.3"],
         {"madrid-homecity": cities("madrid-homecity", "Madrid, with what each has unlocked in it")},
         packs=("madrid-homecity",), secs=75, civs=("Spanish", "Spanish"),
         unlocked={"me": ["Western_BroughamWood", "Western_Hansom"], "op": ["Western_ElectricTram"]},
         orders=[(4, "both", ["toggleHomeCityView()"]), *[(s, "both", [city_picture(s)]) for s in range(10, 75, 8)]],
         note="Each looks at their own Madrid from 4 s. In the pictures `city-…`: \"me\" has the lacquered brougham beside the black one and the "
              "hansom, \"op\" the black one alone and the electric tram; no other carriage in either."),

    Case("packs-guerrilla", {"guerrilla": cfg("guerrilla"), "building-bones": cfg("building-bones"),
                             "art-dmg-bones-20261123": cfg("art-dmg-bones-20261123")},
         ["size=120", "p{me}=Barracks*1@0.34,0.66", "p{me}=Stable*1@0.26,0.54", "p{op}=Pikeman*8@0.43,0.6", "p{op}=Pikeman*8@0.35,0.48",
          "p{me}=RoyalCourt*1@0.6,0.74", "p{me}=Gunsmith*1@0.72,0.52", "p{me}=Mahalla*1@0.6,0.28", "p{me}=Market*1@0.44,0.86", "p{me}=Settler*2@0.88,0.88",
          "at3=Damage Unit Percent;SrcObject=g0.0;DamagePct=95", "at3=Damage Unit Percent;SrcObject=g1.0;DamagePct=95",
          "at4=Unit Work;SrcObject=g2;DstObject=g0.0", "at4=Unit Work;SrcObject=g3;DstObject=g1.0",
          *[f"at5=Damage Unit Percent;SrcObject=g{g}.0;DamagePct=70" for g in (4, 5, 6, 7)],
          "at20=Kill;SrcObject=g5", "at22=Kill;SrcObject=g7"],
         {"guerrilla": guerrilla,
          "building-bones": look("building-bones", "the damaged Royal Court and Mahalla", "RoyalCourt", "Gunsmith", "Mahalla"),
          "art-dmg-bones-20261123": look("art-dmg-bones-20261123", "nothing to see; without it the Market's fall can crash", "Market")},
         packs=("guerrilla", "building-bones", "art-dmg-bones-20261123"), snaps=(8, 11, 14, 17), secs=32,
         civs=("Spanish", "French"), bare=True,
         note="No Town Centers: WoL places no building within 65 m of an enemy's. The buildings fall to the enemy's pikemen, not to a "
              "trigger. The two art packs only touch models and anim files of buildings, which do not move or fire: the match cannot "
              "tell them from WoL's."),

    Case("packs-cuban-tents",
         {"cuban-tents": cfg("cuban-tents"), "paraguayan-works": cfg("paraguayan-works"), "slinger-anims": cfg("slinger-anims")},
         ["size=120", "p{me}=House*1@0.42,0.84", "p{op}=Falconet*4@0.52,0.48", "p{op}=Pikeman*8@0.6,0.4",
          *[f"at1=Unit Create;PlayerID={{me}};ProtoName=WoLCubanTent{n};Location=pt:{x},{z};Heading=0"
            for n, x, z in (("Stable", 0.3, 0.7), ("Barracks", 0.24, 0.6), ("House", 0.36, 0.78))],
          *[f"at2=Grant Resources;PlayerID={{me}};ResName={r};Amount=2000" for r in ("Food", "Wood", "Gold")],
          "p{me}=FoodFactory*1@0.76,0.52", "p{me}=WoodFactory*1@0.6,0.76", "p{me}=GoldFactory*1@0.6,0.22", "p{me}=Settler*2@0.88,0.88",
          *[f"at5=Damage Unit Percent;SrcObject=g{g}.0;DamagePct=60" for g in (3, 4, 5)], "at30=Kill;SrcObject=g4", "go{op}=14@0.3,0.7"],
         {"cuban-tents": tents,
          "paraguayan-works": look("paraguayan-works", "the works damaged, with their smoke", "FoodFactory", "WoodFactory", "GoldFactory"),
          "slinger-anims": look("slinger-anims", "nothing: it only adds clips that no unit of WoL uses yet")},
         packs=("cuban-tents", "paraguayan-works", "slinger-anims"), snaps=(6,), secs=48, civs=("Colombians", "French"), age=1, bare=True,
         orders=[(7, "me", [own("WoLCubanTentStable", 'trainInSelected("Llanero", 2)'),
                            own("WoLCubanTentBarracks", 'trainInSelected("Escopetero", 2)')])],
         note="No civilization has the three buildings yet (the pack's option --civ-tech, which this tool cannot give), so a trigger makes "
              "them for the Colombians, who may train their units."),

    # Maps: they change files the game sums at the start (data\resources.xml). Both players, always.
    Case("packs-red-beach", {"redbeach-terrain": cfg("redbeach-terrain"), "trigger-names": cfg("trigger-names"),
                             "map-descriptions": cfg("map-descriptions")},
         "dansilRed Beach",
         {"redbeach-terrain": look("redbeach-terrain", "the ground is wine, not bright red"),
          "trigger-names": look("trigger-names", "nothing: only a name with an accent shows it; no XS error in the logs"),
          "map-descriptions": look("map-descriptions", "the map's text in lobby.png")},
         packs=("redbeach-terrain", "trigger-names", "map-descriptions"), secs=35, orders=[(3, "both", [TOWN_CENTER])],
         note="map-descriptions changes 208 map files and writes their sums: this match goes out of sync in seconds if they are wrong. "
              "trigger-names changes triggers\\*.xs, which the game does not sum, but the triggers run in both machines."),

    Case("packs-levant", {"maps": cfg("maps")}, "NEWLevant",
         {"maps": look("maps", "both players have a Town Center and settlers", "TownCenter")},
         packs=("maps",), secs=35, orders=[(3, "both", [TOWN_CENTER])],
         note="A summed map. What it repairs needs 6 or 8 players: two only prove the sum and the script. Not on the pair WoLObsA/B, "
              "which has this pack on already."),

    Case("packs-koth", {"maps-koth": cfg("maps-koth"), "politician-ui": cfg("politician-ui")}, "carolina",
         {"maps-koth": hill, "politician-ui": look("politician-ui", "each politician of the age-up window with its techs")},
         packs=("maps-koth", "politician-ui"), rules=7, secs=45, orders=[(5, "both", [TOWN_CENTER]), (35, "both", AGE_UP)],
         note="113 summed maps, King of the Hill. politician-ui is for one screen, but it writes tags in techtreey.xml: here both have it, "
              "and packs-politician-alone asks whether one player may."),

    Case("packs-observer", {"observer": "# none"}, "ESOC_Arizona", {"observer": observer}, data=observer_map, modes=("on",), secs=45,
         orders=[(3, "both", [TOWN_CENTER])],
         note="No apply_fix.py: the map is patched here as observer_maps.py does. A summed map. Nobody observes: that takes a third player "
              "and the lobby's box, which this tool does not set. The interface files of observer_ui.py only show to an observer."),

    # One player's screen: the pack in one copy alone, then in both.
    Case("packs-ui-revamp",
         {"min-ui-revamp": cfg("min-ui-revamp"), "culture-ui": cfg("culture-ui"), "changelog-box": cfg("changelog-box"),
          "homecity-rename": cfg("homecity-rename"), "age-up-ui": cfg("age-up-ui")},
         [*FIGHT, *GREAT_WAR],
         {"min-ui-revamp": screen("min-ui-revamp", r"hook reached: minUI(Stats|Layout)"),
          "culture-ui": screen("culture-ui", r"hook reached: cultureUI HUD build"),
          "changelog-box": screen("changelog-box", r"sliderArt: applied|hook reached: sliderArt"),
          "homecity-rename": screen("homecity-rename", r"homeCityRename: applied"),
          "age-up-ui": look("age-up-ui", "the age-up window in its new look")},
         packs=("min-ui-revamp", "culture-ui", "changelog-box", "homecity-rename", "age-up-ui"), secs=40, modes=ONE_SCREEN,
         orders=[(3, "both", ['uiFindAllOfType("AbstractCavalry")', ("wait", 2)]), (9, "both", ['uiFindType("Settler")', ("wait", 2)]),
                 (16, "both", ['uiFindType("Explorer")', ("wait", 2)]), (24, "both", AGE_UP)],
         note="Each player alone may have them: layouts, pictures and texts. The Great War comes at 12 s, when the panels change. "
              "changelog-box and homecity-rename show in the menus only: the match just proves that they do no harm in it."),

    Case("packs-ui-oil",
         {"oil-panel": cfg("oil-panel", "techGadgets log"), "control-groups": cfg("control-groups", "overlappingGroups log"),
          "command-column": cfg("command-column"), "lobby-decks": cfg("lobby-decks")},
         [*FIGHT, *GREAT_WAR],
         {"oil-panel": screen("oil-panel", r"techGadgets: player \d+, GreatWarizeALL active"),
          "control-groups": screen("control-groups", r"overlappingGroups: unit \d+ added to group 3, still in"),
          "command-column": screen("command-column", r"hook reached: commandPages"),
          "lobby-decks": screen("lobby-decks", r"hook reached: lobbyDecks")},
         packs=("oil-panel", "control-groups", "command-column", "lobby-decks"), secs=38, modes=ONE_SCREEN,
         orders=[(3, "both", ['uiFindAllOfType("AbstractInfantry")', "uiCreateNumberGroup(2)", 'uiFindAllOfType("LogicalTypeLandMilitary")',
                              "uiCreateNumberGroup(3)", ("wait", 2)]),
                 (10, "both", ['uiFindType("Settler")', ("wait", 2)]), (18, "both", ["uiSelectNumberGroup(3)", ("wait", 2)]),
                 (26, "both", ['uiFindType("Explorer")', ("wait", 2)])],
         note="Each player alone may have them. The Decks button is in lobby.png; interface-lobby presses it."),

    Case("packs-ui-faith-panel",
         {"faith-panel": cfg("faith-panel"), "min-ui": cfg("min-ui"), "filled-decals": cfg("filled-decals", "filledDecals")}, FIGHT,
         {"faith-panel": look("faith-panel", "the faith row in the minimized panel"),
          "min-ui": screen("min-ui", r"hook reached: minUIStats"),
          "filled-decals": screen("filled-decals", r"hook reached: filledDecals")},
         packs=("faith-panel", "min-ui", "filled-decals"), secs=32, modes=ONE_SCREEN,
         orders=[(3, "both", ['uiFindAllOfType("LogicalTypeLandMilitary")', ("wait", 2)]),
                 (12, "both", ['uiFindType("Explorer")', ("wait", 2)])],
         note="Each player alone may have them. faith-panel only shows the resource: gathering it is the pack faith, which both need."),

    Case("packs-ui-own-dll",
         {"select-fattened": cfg("select-fattened"), "options-menu": cfg("options-menu"), "editor": cfg("editor")},
         [*FIGHT, "p{me}=ypGoatFat*2@0.45,0.82", "p{op}=ypGoatFat*2@0.55,0.18"],
         {"select-fattened": screen("select-fattened", r"hook reached: selectFattened uhcSelectFattened"),
          "options-menu": screen("options-menu", r"displayedRange: rings while Alt is held"),
          "editor": screen("editor", r"editorSearch: ")},
         packs=("select-fattened", "options-menu", "editor"), setup="uhc", secs=30, modes=ONE_SCREEN,
         orders=[(4, "both", ["uhcSelectFattened()", ("wait", 2)]),
                 (14, "both", ['uiFindAllOfType("LogicalTypeLandMilitary")', ("wait", 2)])],
         note="With our UHC.dll. Each player alone may have them. The editor's pack does nothing "
              "in a match."),

]


# Every home city whose files `homecity-models` moved, two by two, seen from inside a match. The Tupinamba are not a public civilization.
MOVED = ("Ethiopians", "Afghans", "Argentineans", "Bolivians", "Bulgarians", "Centralamericans", "Chileans", "Greeks", "Haitians", "Italians",
         "Egyptians", "Maori", "WallMapu", "Paraguayans", "Romanians", "Serbians", "Swedish", "Zulu")
CASES += [Case(f"packs-cities-{a}-{b}".lower(), {"homecity-models": cfg("homecity-models")}, FIGHT,
               {"homecity-models": cities("homecity-models", f"the home cities of {a} and {b}")}, packs=("homecity-models",), snaps=(5,), secs=16,
               civs=(a, b), modes=("on",), orders=[(6, "both", ["toggleHomeCityView()"])]) for a, b in zip(MOVED[::2], MOVED[1::2])]
