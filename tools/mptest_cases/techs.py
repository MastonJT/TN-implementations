"""Techs, shipments, decks, population, King of the Hill, civilizations and age-ups.

Every case places its own Town Centers by role (bare=True): the ones of mptest.py stand by player number, so with the
roles swapped the units of "me" would be under the other player's guns. Player 1 and 2 are far apart on purpose: nothing
but what a case orders may change hit points.
"""
import re

import debugger as D
from mptest import HOME_CITY, PAIRS, STEAM, Case

TECHS = "data/techtreey.xml"
# Places of a side's groups on a map of 120 m, around its Town Center at 0.25, 0.25 (the other side's are the mirror). Buildings
# only from the fifth on (index 4): WoL lets none stand nearer than 65 m to an enemy's first Town Center.
SPOT = [(.25, .25), (.40, .20), (.40, .28), (.40, .36), (.32, .40), (.24, .40), (.16, .40), (.40, .12), (.48, .24), (.24, .48)]


def side(who, *groups):
    """Map specs of a side: its Town Center and the groups (proto, count, place in SPOT)."""
    out = []
    for proto, count, n in (("TownCenter", 1, 0), *groups):
        x, z = SPOT[n] if who == "me" else (1 - SPOT[n][0], 1 - SPOT[n][1])
        out.append(f"p{{{who}}}={proto}*{count}@{x:.2f},{z:.2f}")
    return out


def tech_at(second, who, tech):
    return f"at{second}=Set Tech Status;PlayerID={{{who}}};TechID=tech:{tech};Status=2"


def grant(who, amount=3000):
    return [f"at2=Grant Resources;PlayerID={{{who}}};ResName={r};Amount={amount}" for r in ("Food", "Wood", "Gold")]


def create(second, who, proto, n):
    x, z = SPOT[n] if who == "me" else (1 - SPOT[n][0], 1 - SPOT[n][1])
    return f"at{second}=Unit Create;PlayerID={{{who}}};ProtoName={proto};ScenName=Default;Location=pt:{x:.2f},{z:.2f};Heading=0"


# --- data -----------------------------------------------------------------------------------------

def hp(proto, factor=2, more=""):
    """Effect: hit points of a unit or type."""
    return (f"<Effect type ='Data'{more} amount ='{factor:.2f}' subtype ='Hitpoints' relativity ='BasePercent'>"
            f"<Target type ='ProtoUnit'>{proto}</Target></Effect>")


def player_effect(subtype, amount, more=""):
    return (f"<Effect type ='Data' amount ='{amount:.2f}' subtype ='{subtype}' {more} relativity ='Absolute'>"
            "<Target type ='Player' /></Effect>")


def tech_effect(subtype, amount, tech, more="", relativity="Absolute"):
    return (f"<Effect type ='Data' amount ='{amount}' subtype ='{subtype}' {more} relativity ='{relativity}'>"
            f"<Target type ='Tech'>{tech}</Target></Effect>")


def in_tech(d, name, pattern, new):
    """Changes one tag of a tech of techtreey.xml."""
    def change(b):
        b, n = re.subn(pattern, lambda m: new, b, count=1)
        if not n:
            raise ValueError(f"{name}: nothing matches {pattern!r}")
        return b
    d.block(TECHS, rf"<Tech name\s*=\s*'{re.escape(name)}'[^>]*>", "</Tech>", change)


def quick(d, *techs, points=4):
    for name in techs:
        in_tech(d, name, r"<ResearchPoints>[^<]*<", f"<ResearchPoints>{points}.0000<")


def button_tech(d, name, effects, more="", points=3, building="Market"):
    """A tech that a player researches in a building, free and in a few seconds."""
    d.add_tech(name, effects, more)
    in_tech(d, name, "<Flag>Shadow</Flag>", "")
    d.tech(name, status="OBTAINABLE")
    quick(d, name, points=points)
    d.unit(building, add=f'<Tech column="0" page="1" row="0">{name}</Tech>')


def beds(d):
    """Both copies of the pair of a case; none in `check`, which has no game copy."""
    name = d.bed.name.removeprefix("AoE3-UHC-")
    return next(([d.bed.with_name(f"AoE3-UHC-{n}") for n in pair] for pair in PAIRS.values() if name in pair), [])


def wol_line(key):
    """A key's line as WoL's wol.cfg has it."""
    text = (STEAM / "Startup" / "wol.cfg").read_text(encoding="utf-8", errors="replace")
    return re.search(rf"^{key}\b[^\r\n]*", text, re.M | re.I)[0].strip()


def dbids(d):
    return dict(re.findall(r"<Tech name\s*=\s*'([^']+)'[^>]*>.*?<DBID>(\d+)<", d.read(TECHS)[0], re.S))


def fresh_cities(d, saved=()):
    """The saved home cities of the two civilizations with no deck, so that the match takes the default deck of the data; with
    `saved` (tech names), the British one has a saved deck of those cards. The game writes its deck into the file after
    every match, so without this the second run of a case would not read the data's deck."""
    deck = active = ""
    if saved:
        ids = {k.lower(): (k, v) for k, v in dbids(d).items()}
        cards = [ids[c.lower()] for c in saved]
        deck = ("\t\t<deck>\n\t\t\t<name>Test</name>\n\t\t\t<gameid>4</gameid>\n\t\t\t<cards>\n"
                + "".join(f'\t\t\t\t<card dbid ="{v}">{k}</card>\n' for k, v in cards) + "\t\t\t</cards>\n\t\t</deck>\n")
        active = "".join(f'\t\t<tech dbid ="{v}">{k}</tech>\n' for k, v in cards)
    for bed in beds(d):
        for civ in ("British", "French"):
            name = f"sp_MP{civ}_homecity.xml"
            text = HOME_CITY.format(file=f"homecity{civ.lower()}.xml", civ=civ)
            if saved and civ == "British":
                text = text.replace("\t<decks>\n", "\t<decks>\n" + deck).replace("\t<activetechs>\n", "\t<activetechs>\n" + active)
            (d.copy.tb.my_games(bed) / "Savegame" / name).write_text(text, encoding="utf-16")
            used = next(n for n, c in d.copy.tb.saved_home_cities(bed) if c.lower() == civ.lower())
            if used != name:
                raise RuntimeError(f"{bed.name}: the match would take {used}, not {name}")


def default_deck(d, civ):
    """The names of the cards in the data's default deck."""
    text = d.read(f"data/homecity{civ.lower()}.xml")[0]
    return re.findall(r"<card[^>]*>([^<]+)</card>", re.search(r"<decks>.*?</deck>", text, re.S)[0])


def in_card(d, civ, card, change):
    d.block(f"data/homecity{civ.lower()}.xml", rf"<card>\s*<name>(?i:{card})</name>", "</card>", change)


# --- what the checks read -------------------------------------------------------------------------

def agree(run, read):
    """read(process) of both copies while they still run: the same, or the check fails in every mode."""
    a, b = (read(c.tb.process()) for c in run.copies)
    if a != b:
        raise RuntimeError(f"the two copies disagree: {a} / {b}")
    return a


def player(proc, number):
    return proc.u32(proc.u32(D.world(proc) + 0x58) + 4 * number)


def age(run, number):
    return agree(run, lambda p: p.i32(player(p, number) + 0x50))


def unit(proc, uid):
    return next(u for u in D.units(proc) if proc.u32(u + 0x10) == uid)


def sight(run, uid):
    return agree(run, lambda p: round(p.f32(p.u32(unit(p, uid) + 0xB4) + 0x90), 2))


def holds(run, uid, resource=0):
    """The amount of a resource inside a unit (0 gold), None when it has no inventory."""
    def read(p):
        inventory = p.u32(p.u32(unit(p, uid) + 0xB4) + 0x94)
        array = p.u32(inventory + 4) if inventory else 0
        return round(D.struct.unpack("<f", D.struct.pack("<I", p.u32(array + 4 * resource) ^ p.u32(0xC6DF14 + 4 * resource)))[0], 1) \
            if array else None
    return agree(run, read)


def deck(proc, number):
    """The cards of a player's home city in the match: tech indices, in the order that homeCityTrain2 counts."""
    city = D.home_city(proc, number)
    return [proc.i32(proc.u32(city + 0x244) + 0x28 * i) for i in range(proc.i32(city + 0x248))] if city else []


def mine(run, pattern):
    """Evidence of what only one player sees: the line in the log of "me"."""
    found = run.logs(pattern)[run.me - 1]
    return run.need(found, f"no line {pattern!r} in the log of the player who has it") and found[0].strip()[-150:]


def grew(run, proto, number, factor=2):
    """True when the unit's hit points are `factor` times the ones it had at the start of the match."""
    first = run.hp(proto, number, "start")
    if not first:
        raise RuntimeError(f"no {proto} of player {number} on the map")
    return run.hp(proto, number) > first * (1 + factor) / 2


def made(run, proto, number):
    return len(run.units(proto, number)) - len(run.units(proto, number, "start"))


# --- orders ---------------------------------------------------------------------------------------

def send(name):
    """Sends a card, if the player's deck in the match has it (its place is looked up in memory)."""
    def order(run, copy):
        want = copy.tb.tech_indices(copy.bed)[name.lower()]
        cards = deck(copy.tb.process(), copy.player)
        return [f"homeCityTrain2({copy.player}, {cards.index(want)})"] if want in cards else []
    return order


def research(*techs, building="Market"):
    def order(run, copy):
        ids = copy.tb.tech_indices(copy.bed)
        return [f"researchByID({ids[t.lower()]}, {{id:{building}}}, {copy.player})" for t in techs]
    return order


def train(building, proto, count):
    return [f"uiLookAtAndSelectUnit({{id:{building}}})", ("wait", 0.5), f'trainInSelected("{proto}", {count})']


def dialog(building, revolution="false"):
    return lambda run, copy: [f"uiPoliticianUI({{id:{building}}}, {copy.player}, {revolution})"]


def typed(text):
    def order(run, copy):
        copy.tb.posted_chars(text)
        return []
    return order


# --- techs-effects --------------------------------------------------------------------------------

def or_prereqs(*buildings):
    return ("<Flag qty ='2'>OrPrereqs</Flag>\r\n" + count_prereqs(*buildings))


def count_prereqs(*buildings):
    return "<Prereqs>" + "".join(f"<TypeCount unit ='{b}' count ='1' state ='noneState aliveState' operator ='gte' />"
                                 for b in buildings) + "</Prereqs>\r\n"


def effects_data(d):
    d.add_tech("MpPerCiv", hp("Halberdier", more=" onlyciv ='British'"))
    d.add_tech("MpAddType", "<Effect type ='Data' amount ='1.00' subtype ='AddUnitType' unittype ='AbstractWokou' "
                            "relativity ='Absolute'><Target type ='ProtoUnit'>Rodelero</Target></Effect>")
    d.add_tech("MpTyped", hp("AbstractWokou"))
    d.add_tech("MpEnemy", hp("Pikeman"), "<Flag>HCTargetEnemy</Flag>\r\n")
    d.add_tech("MpOneOfTwo", hp("Grenadier"), or_prereqs("Stable", "Outpost"))
    d.add_tech("MpTwoOfThree", hp("Skirmisher"), or_prereqs("Stable", "Barracks", "Outpost"))
    d.add_tech("MpChurch", hp("Hussar"), count_prereqs("Church"))
    for name in ("MpOneOfTwo", "MpTwoOfThree", "MpChurch"):
        d.tech(name, status="OBTAINABLE")


def per_civ(run):
    me, op = grew(run, "Halberdier", run.me), grew(run, "Halberdier", run.op)
    return run.need(me and not op, f"Halberdier: British {run.hp('Halberdier', run.me):.0f}, French {run.hp('Halberdier', run.op):.0f}")


def unit_type(run):
    me, op = grew(run, "Rodelero", run.me), grew(run, "Rodelero", run.op)
    return run.need(me and not op, f"Rodelero: with the type {run.hp('Rodelero', run.me):.0f}, without {run.hp('Rodelero', run.op):.0f}")


def enemy_tech(run):
    me, op = grew(run, "Pikeman", run.me), grew(run, "Pikeman", run.op)
    return run.need(op and not me, f"Pikeman: the enemy's {run.hp('Pikeman', run.op):.0f}, the owner's {run.hp('Pikeman', run.me):.0f}")


def or_quantity(run):
    # Not grew(): the two buildings are there from the start, so the tech may be active before second 1.
    one, two = run.hp("Grenadier", run.me) > 160, run.hp("Skirmisher", run.me) > 130
    return run.need(two and not one, f"with 2 of 2 met: Skirmisher {run.hp('Skirmisher', run.me):.0f}; with 1 of 2: Grenadier "
                                     f"{run.hp('Grenadier', run.me):.0f}")


def recheck(run):
    if grew_at(run, "Hussar", run.me, 0):
        raise RuntimeError("the Church tech ran before there was a Church")
    return run.need(grew(run, "Hussar", run.me), f"Hussar {run.hp('Hussar', run.me):.0f} after the Church, 320 before")


def grew_at(run, proto, number, snap):
    return run.hp(proto, number, snap) > run.hp(proto, number, "start") * 1.5


EFFECTS = Case(
    "techs-effects",
    {"perCivEffects": "perCivEffects log", "unitTypeTechs": "unitTypeTechs log", "hcTargetTechs": "hcTargetTechs log",
     "orPrereqsQty": "orPrereqsQty log", "techPrereqRecheck": "techPrereqRecheck log"},
    ["size=120",
     *side("me", ("Halberdier", 2, 1), ("Rodelero", 2, 2), ("Pikeman", 2, 3), ("Grenadier", 2, 4), ("Skirmisher", 2, 5), ("Hussar", 2, 6)),
     *side("op", ("Halberdier", 2, 1), ("Rodelero", 2, 2), ("Pikeman", 2, 3)),
     "p{me}=Stable*1@0.20,0.50", "p{me}=Barracks*1@0.12,0.30", tech_at(4, "me", "MpPerCiv"), tech_at(4, "op", "MpPerCiv"),
     tech_at(4, "me", "MpAddType"), tech_at(4, "me", "MpEnemy"), tech_at(7, "me", "MpTyped"), tech_at(7, "op", "MpTyped"),
     create(22, "me", "Church", 7)],
    {"perCivEffects": per_civ, "unitTypeTechs": unit_type, "hcTargetTechs": enemy_tech, "orPrereqsQty": or_quantity,
     "techPrereqRecheck": recheck},
    data=effects_data, secs=34, snaps=(18,), bare=True,
    note="No tech changes after second 7, so that in the control nothing makes the game look at the Church tech.")


# --- techs-transforms -----------------------------------------------------------------------------

def transform(old, new, more=""):
    return f"<Effect type ='TransformUnit' toprotoid ='{new}' fromprotoid ='{old}'{more} />"


def transforms_data(d):
    d.add_tech("MpSpan", transform("Pikeman", "Rodelero", " transformspan ='16'"))
    d.add_tech("MpSight", transform("Calarashi", "Vanator"))
    d.add_tech("MpCrate", transform("PetWolf", "CrateofCoin"))
    d.unit("Skirmisher", flags=("NonCollideable",), AllowedAge=0, BuildLimit=3)


def span(run):
    before = {u[0] for u in run.units("Pikeman", run.me, "start")}
    during = {u[0] for u in run.units("Rodelero", run.me, 0)}
    after = {u[0] for u in run.units("Pikeman", run.me)}
    if not before or during != before:
        raise RuntimeError(f"the tech did not transform the Pikemen: {before} / {during}")
    return run.need(after == before, f"{len(before)} Pikemen, {len(during)} Rodeleros at 14 s, {len(after)} Pikemen again at 34 s, same IDs")


def new_sight(run):
    found = run.units("Vanator", run.me)
    if not found:
        raise RuntimeError("no Vanator: the tech did not run")
    los = [sight(run, u[0]) for u in found]
    return run.need(min(los) > 18, f"line of sight of the Vanatori: {los} (the Calarashi's is 15)")


def new_inventory(run):
    from_wolf = {u[0] for u in run.units("PetWolf", run.me, "start")}
    crates = [u[0] for u in run.units("CrateofCoin", run.me) if u[0] in from_wolf]
    if not crates:
        raise RuntimeError("no crate made of a wolf: the tech did not run")
    gold = [holds(run, u) for u in crates]
    return run.need(all(gold), f"gold inside the crates made of wolves: {gold}")


def limited_transform(run):
    new, old = len(run.units("Skirmisher", run.me)), len(run.units("Grenadier", run.me))
    if not new:
        raise RuntimeError("the order transformed nobody")
    return run.need(new == 3 and old == 3, f"{new} Skirmishers and {old} Grenadiers after the order on six, with a limit of 3")


TRANSFORMS = Case(
    "techs-transforms",
    {"transformSpan": "transformSpan log", "transformUpdatesLOS": "transformUpdatesLOS log",
     "transformInventory": "transformInventory log", "transformChecks": "transformChecks log"},
    ["size=120", *side("me", ("Pikeman", 3, 1), ("Calarashi", 3, 3), ("Grenadier", 6, 8)), "p{me}=PetWolf*2@0.72,0.28",  # far from the villagers, who empty crates
     *side("op"),
     *grant("me"), tech_at(4, "me", "MpSpan"), tech_at(4, "me", "MpSight"), tech_at(4, "me", "MpCrate")],
    {"transformSpan": span, "transformUpdatesLOS": new_sight, "transformInventory": new_inventory, "transformChecks": limited_transform},
    data=transforms_data, secs=34, snaps=(14,), bare=True,
    orders=[(8, "me", ['uiFindAllOfType("Grenadier")', ("wait", 0.5), 'uiTransformSelectedUnit("Skirmisher")'])],
    note="transformChecks: the order is the button's own command, given by one player to six selected units.")


# --- techs-research -------------------------------------------------------------------------------

def research_data(d):
    button_tech(d, "MpTimed", hp("Halberdier"), "<EffectDuration>12</EffectDuration>\r\n")
    button_tech(d, "MpGiven", hp("Pikeman"))
    button_tech(d, "MpNotGiven", hp("Rodelero"))
    button_tech(d, "MpEarly", hp("Skirmisher"), "<Prereqs><TechStatus status ='Active'>Colonialize</TechStatus></Prereqs>\r\n")
    d.add_tech("MpGive", tech_effect("ResearchLimit", "1.00", "MpGiven") + tech_effect("AgeRequirement", "-1", "MpEarly"))
    d.add_tech("MpNeverActive", tech_effect("ResearchLimit", "1.00", "MpNotGiven"))
    d.add_tech("MpHouses", player_effect("FreeHomeCityUnitPerBuilding", 2, "unittype ='Hussar' building ='House' per ='2'"))


def timed(run):
    at = [run.hp("Halberdier", run.me, s) for s in ("start", 0, -1)]
    if at[1] < at[0] * 1.5:
        raise RuntimeError(f"the timed tech was not researched: Halberdier {at}")
    return run.need(at[2] < at[0] * 1.5, f"Halberdier {at[0]:.0f}, {at[1]:.0f} at 13 s, {at[2]:.0f} at 36 s")


def limited_research(run):
    given, other = grew(run, "Pikeman", run.me), grew(run, "Rodelero", run.me)
    return run.need(given and not other, f"tech with a use given: Pikeman {run.hp('Pikeman', run.me):.0f}; with none: Rodelero "
                                         f"{run.hp('Rodelero', run.me):.0f}")


def early_tech(run):
    return run.need(grew(run, "Skirmisher", run.me) and age(run, run.me) == 0,
                    f"tech of Age II researched in the Discovery Age: Skirmisher {run.hp('Skirmisher', run.me):.0f} (120 without)")


def per_building(run):
    houses, came = len(run.units("House", run.me)), len(run.units("Hussar", run.me))
    if houses < 2:
        raise RuntimeError(f"only {houses} houses on the map")
    return run.need(came == houses // 2 * 2, f"{came} Hussars for {houses} houses (2 for every 2)")


RESEARCH = Case(
    "techs-research",
    {"timedTechs": "timedTechs log", "researchLimit": "researchLimit log", "techAgeRequirement": "techAgeRequirement log",
     "freeUnitsPerBuilding": "freeUnitsPerBuilding log"},
    ["size=120", *side("me", ("Halberdier", 2, 1), ("Pikeman", 2, 2), ("Rodelero", 2, 3), ("Skirmisher", 2, 4)), *side("op"),
     *grant("me"), create(2, "me", "Market", 9), *(create(2, "me", "House", n) for n in (5, 6, 7, 8)),
     "at2=Unit Create;PlayerID={me};ProtoName=House;ScenName=Default;Location=pt:0.30,0.14;Heading=0",
     tech_at(4, "me", "MpGive"), tech_at(16, "me", "MpHouses")],
    {"timedTechs": timed, "researchLimit": limited_research, "techAgeRequirement": early_tech, "freeUnitsPerBuilding": per_building},
    data=research_data, secs=36, snaps=(13,), bare=True,
    orders=[(6, "me", [research("MpTimed")]), (11, "me", [research("MpGiven")]), (17, "me", [research("MpNotGiven")]),
            (22, "me", [research("MpEarly")]), (27, "me", [research("MpGiven")])],
    note="All four techs are researched in one Market with researchByID, as its buttons do, by one player.")


# --- shipments ------------------------------------------------------------------------------------

def ships_data(d):
    fresh_cities(d)
    d.add_tech("MpShips", player_effect("Resource", 8, "resource ='Ships'"))
    d.unit("TownCenter", PopulationCapAddition=100)


def cards_data(d):
    ships_data(d)
    quick(d, "HCShipCoinCrates2", "HCShipWoodCrates3")
    in_card(d, "British", "HCShipCoinCrates2", lambda b: b.replace("</card>", "<resendeveryage>1</resendeveryage></card>"))
    d.add_tech("MpCount", player_effect("FreeHomeCityUnitByShipmentCount", 1, "unittype ='Hussar' age ='1'"))


def coin_crates(run):
    """The large crates of coin that ever came: the villagers empty the first one before the second arrives."""
    return len({u[0] for i in range(len(run.snaps)) for u in run.units("CrateofCoinLarge", run.me, snap=i)})


def resent(run):
    crates = coin_crates(run)
    if not crates:
        raise RuntimeError("the card never arrived")
    return run.need(crates == 2, f"{crates} of its large crates of coin: sent in Age II and once more in Age III")


def counted(run):
    sent = coin_crates(run) + 1
    mine_, other = len(run.units("Hussar", run.me)), len(run.units("Hussar", run.op))
    return run.need(mine_ == sent and not other, f"{mine_} Hussars for {sent} cards of Age II; the player with no card, {other}")


CARDS = Case(
    "techs-cards",
    {"resendableCards": "resendableCards log", "shipmentCounts": "shipmentCounts log"},
    ["size=120", *side("me"), *side("op"), "tech{me}=MpShips", "at16=Player : SetAge;Player={me};Age=2;DisplayEffect=true",
     tech_at(34, "me", "MpCount"), tech_at(34, "op", "MpCount")],
    {"resendableCards": resent, "shipmentCounts": counted},
    data=cards_data, secs=42, snaps=(15,), bare=True, age=1,
    orders=[(4, "me", [send("HCShipCoinCrates2")]), (6, "me", [send("HCShipWoodCrates3")]), (20, "me", [send("HCShipCoinCrates2")])],
    note="Cards of the default British deck; each takes 4 s to arrive instead of 40.")


def early_data(d):
    ships_data(d)
    quick(d, "HCShipCoinCrates3", "HCShipredcoats3")
    in_card(d, "British", "HCShipredcoats3", lambda b: re.sub(r"<age>\d</age>", "<age>4</age>", b))
    d.add_tech("MpEarlyCard", tech_effect("CardAge", "-1", "HCShipCoinCrates3"))


def early_card(run):
    return run.need(run.units("CrateofCoinLarge", run.me, 0) and age(run, run.me) == 4,
                    f"{len(run.units('CrateofCoinLarge', run.me, 0))} large crate of coin of an Age II card at 13 s, in the Discovery Age")


def age_five(run):
    came = len(run.units("Redcoat", run.me))
    return run.need(came, f"{came} Redcoats of a card with <age>4</age>, sent in Age V")


EARLY = Case(
    "techs-cards-ages",
    {"cardAge": "cardAge log", "ageFiveShipments": ""},
    ["size=120", *side("me"), *side("op"), "tech{me}=MpShips", "tech{me}=MpEarlyCard",
     "at15=Player : SetAge;Player={me};Age=4;DisplayEffect=true"],
    {"cardAge": early_card, "ageFiveShipments": age_five},
    data=early_data, secs=32, snaps=(13,), bare=True,
    orders=[(4, "me", [send("HCShipCoinCrates3")]), (19, "me", [send("HCShipredcoats3")])],
    note="With the key off the Age V card is not in the match's deck, so there is nothing to send.")


# --- decks ----------------------------------------------------------------------------------------

BIG = 32  # cards of the French deck in techs-decks


def decks_data(d):
    fresh_cities(d)
    d.sub("data/homecitylevels.xml", "<maxdecksize>25<", "<maxdecksize>40<", count=0)
    text = d.read("data/homecityfrench.xml")[0]
    ids = {k.lower(): v for k, v in dbids(d).items()}
    cards = {m[1]: (int(m[2]), m[3]) for m in re.finditer(
        r"<card>\s*<name>([^<]+)</name>(?:(?!</card>).)*?<level>(-?\d+)</level>(?:(?!</card>).)*?<age>(\d)</age>", text, re.S)}
    have = [c for c in default_deck(d, "French")]
    lower = {c.lower() for c in have}
    ages = [cards[c][1] for c in cards if c.lower() in lower]
    extra = []
    for name, (level, when) in cards.items():  # at most ten cards of each age, as the game asks
        if len(have) + len(extra) < BIG and level <= 10 and name.lower() not in lower and name.lower() in ids and ages.count(when) < 10:
            extra.append(name)
            ages.append(when)
    if len(have) + len(extra) != BIG:
        raise ValueError(f"the French deck has {len(have) + len(extra)} cards, not {BIG}")
    d.block("data/homecityfrench.xml", "<decks>", "</deck>", lambda b: b.replace(
        "</cards>", "".join(f'<card dbid ="{ids[c.lower()]}">{c}</card>\r\n' for c in extra) + "</cards>"))


def cards_of(run, number):
    return len(agree(run, lambda p: deck(p, number)))


def big_deck(run):
    n = cards_of(run, run.op)
    return run.need(n == BIG, f"the French deck of {BIG} cards has {n} in the match")


def small_deck(run):
    n = cards_of(run, run.me)
    return run.need(n == 10, f"the British deck of 25 cards has {n} in the match")


def limited(run):
    """The limit is the deck builder's: a deck saved before it keeps its cards, as the guide of trimDecks says (techs-trimdecks)."""
    line = run.seen(r"civDeckSize: British home city .*: deck limit 40 -> 10")
    return f"{line} in both; the deck saved with 25 cards keeps {cards_of(run, run.me)}, which trimDecks cuts"


DECKS = Case(
    "techs-decks",
    {"deckCardCount": "deckCardCount 40", "civDeckSize": "civDeckSize 10 British"},
    ["size=120", *side("me"), *side("op")], {"deckCardCount": big_deck, "civDeckSize": limited},
    data=decks_data, secs=12, bare=True, same=("deckCardCount",),  # WoL's own DLL has it too
    note="Read from the home cities in the memory of both copies. The decks come from the data's default ones.")


def trim_data(d):
    cards = default_deck(d, "British")
    if len(cards) != 25:
        raise ValueError(f"the British default deck has {len(cards)} cards, not 25")
    fresh_cities(d, cards)


TRIM = Case(
    "techs-trimdecks", {"trimDecks": "trimDecks end"}, ["size=120", *side("me"), *side("op")], {"trimDecks": small_deck},
    data=trim_data, secs=12, bare=True, extra=["civDeckSize 10 British"],
    note="The British home city has a saved deck of 25 cards; the limit of 10 is there in the control too.")


# --- population -----------------------------------------------------------------------------------

def pop_data(d):
    d.unit("TownCenter", PopulationCapAddition=400)
    d.unit("Halberdier", PopulationCount=100)
    d.unit("Grenadier", PopulationCount=120)
    d.unit("Settler", TrainPoints=4)
    d.unit("WOLPiedNoir", TrainPoints=4)
    d.add_tech("MpRoom", player_effect("PopulationCapExtra", 100))


def base_pop(run):
    n = made(run, "Settler", run.me)
    return run.need(n == 1, f"{n} Settler trained at a population over 200 (2 Halberdiers of 100 each)")


def extra_pop(run):
    n = made(run, "WOLPiedNoir", run.op)
    return run.need(n == 1, f"{n} settler trained at a population over 360, with 300 of buildings and 100 of a tech")


POP = Case(
    "techs-pop", {"basePop": "basePop 300", "extraPop": "extraPop 100"},
    ["size=120", *side("me", ("Halberdier", 2, 1)), *side("op", ("Grenadier", 3, 1)), *grant("me"), *grant("op"), tech_at(3, "op", "MpRoom")],
    {"basePop": base_pop, "extraPop": extra_pop}, data=pop_data, secs=22, bare=True,
    orders=[(6, "me", train("TownCenter", "Settler", 1)), (6, "op", train("TownCenter", "WOLPiedNoir", 1))],
    note="The French player is over 350, the limit with basePop alone, so his settler needs extraPop.")


def decimal_data(d):
    d.unit("TownCenter", PopulationCapAddition=12.5)
    d.unit("Settler", PopulationCount=1.5, TrainPoints=4)


def decimals(run):
    first, n = len(run.units("Settler", run.me, "start")), made(run, "Settler", run.me)
    if first != 6:
        raise RuntimeError(f"{first} Settlers at the start, not the six of the British")
    return run.need(n == 2, f"{n} of 3 Settlers trained: 6 of 1.5 each in a limit of 12.5")


DECIMAL = Case(
    "techs-pop-decimal", {"decimalPopulation": "decimalPopulation 10 log"}, ["size=120", *side("me"), *side("op"), *grant("me")],
    {"decimalPopulation": decimals}, data=decimal_data, secs=30, bare=True,
    orders=[(5, "me", train("TownCenter", "Settler", 3))],
    note="Alone: it changes how every population number is kept. In the control 1.5 is read as 1 and 12.5 as 12: three.")


# --- King of the Hill -----------------------------------------------------------------------------

def hill_time(run):
    def read(p):
        world = D.world(p)
        team = p.u32(p.u32(world + 0x188) + 4 * p.i32(player(p, run.me) + 0x10))
        return p.u32(team + 0x80), p.u32(world + 0x108)
    end, now = agree(run, read)
    if not end:
        raise RuntimeError("the team that holds the hill has no timer")
    return run.need((end - now) / 1000 > 700, f"{(end - now) / 1000:.0f} s left of the hill (900 in the key, 600 in the data)")


def base_shield(run):
    at = lambda snap: [u[3] for u in run.units("House", run.op, snap)]  # noqa: E731
    first, last = at("start"), {u[0]: u[3] for u in run.units("House", run.op)}
    near, far = (last.get(u[0], 0) for u in run.units("House", run.op, "start"))
    if far >= first[1]:
        raise RuntimeError(f"nobody hurt the far house ({far:.0f})")
    return run.need(near == first[0], f"house at 18 m of the Town Center {near:.0f} of {first[0]:.0f}, at 43 m {far:.0f}")


KOTH = Case(
    "techs-koth", {"kothTimer": "kothTimer players 2=900", "kothBaseProtection": "kothBaseProtection 30 0 log"},
    ["size=120", "p{op}=House*1@0.68,0.62", "p{op}=House*1@0.40,0.82", "p{me}=Falconet*2@0.60,0.44", "p{me}=Falconet*2@0.28,0.70",
     "p0=ypKingsHill*1@0.50,0.50", "p{me}=Hussar*3@0.47,0.44", *side("me"), *side("op"),
     "at5=Unit Work;SrcObject=g2;DstObject=g0.0", "at5=Unit Work;SrcObject=g3;DstObject=g1.0"],
    {"kothTimer": hill_time, "kothBaseProtection": base_shield}, secs=50, snaps=(25,), bare=True, age=1, rules=7,
    note="Falconets fire at two houses, one inside the radius of the first Town Center; 50 s for the far one to lose hit points.")


# --- civilizations --------------------------------------------------------------------------------

DANCE = ["size=120", *side("me", ("FirePit", 1, 4), ("{0}", 8, 3)), *side("op", ("FirePit", 1, 4), ("Settler", 8, 3)),
         "at3=Unit Work;SrcObject=g2;DstObject=g1.0", "at3=Unit Work;SrcObject=g5;DstObject=g4.0"]


def dance_data(d):
    """The fire pit's first dance runs from the start, with the XP of the Gift Dance."""
    d.sub("data/tactics/firepit.tactics", r"(FertilityDance\s*<action>SpawnDeers</action>.*?)<active>0</active>",
          lambda m: m[1].replace("<action>VillagerTrainFaster</action>",
                                 "<action>VillagerTrainFaster</action>\r\n\t\t<action>XPTrickleIncrease</action>") + "<active>1</active>")


def dance_xp(run):
    def gain(number):
        return sum(k * (run.res(number, r) - run.res(number, r, 0)) for r, k in (("xp", 1), ("ships", 1000)))
    me, op = gain(run.me), gain(run.op)
    return run.need(me > 1.4 * op > 0, f"{me:.0f} XP in 25 s with eight dancers, {op:.0f} for the same dance of the other civilization")


DANCES = Case(
    "techs-dance", {"danceBonusCivs": "danceBonusCivs British log"}, [s.replace("{0}", "Settler") for s in DANCE],
    {"danceBonusCivs": dance_xp}, data=dance_data, secs=40, snaps=(15,), bare=True,
    note="Both players dance; only the listed civilization gets the XP.")


def first_market(d):
    d.civ("British", lambda b: b.replace("</civ>", "<firstTC>Market</firstTC>\r\n</civ>"))


def civ_data(d):
    first_market(d)
    text = d.read("data/civs.xml")[0]
    block = re.search(r"<civ>\s*<name>French</name>.*?</civ>", text, re.S)[0].replace("<name>French</name>", "<name>MpTestCiv</name>")
    d.write("data/scenariocivs.xml", f'<?xml version="1.0" encoding="utf-8"?>\r\n<civs>\r\n{block}\r\n</civs>\r\n')


def market_first(run):
    market, tc = run.units("Market", run.me, "start"), run.units("TownCenter", run.me, "start")
    run.need(market and not tc, f"the building of the civilization with the tag: {len(market)} Market, {len(tc)} Town Center")
    first = agree(run, lambda p: p.i32(player(p, run.me) + 0x4F0))
    other = len(run.units("TownCenter", run.op, "start"))
    return run.need(first == market[0][0] and other == 1, f"a Market is the first Town Center (unit {first}); the other player has {other} Town Center")


def one_more_civ(run):
    def read(p):
        return p.i32(D.database(p) + 0x28)
    n, lines = agree(run, read), run.logs(r"scenarioCivs: \d+ civ\(s\) added")
    return run.need(all(lines), f"{n} civilizations in both copies, the file's added in {sum(map(bool, lines))} of 2")


def start_civs(run):
    said = [sorted(set(re.findall(r"civlessPlayerGuard: player (\d) starts as (\w+)", "\n".join(lines))))
            for lines in run.logs("civlessPlayerGuard: player")]
    if said[0] != said[1]:
        raise RuntimeError(f"the two copies start other civilizations: {said}")
    return run.need(len(said[0]) >= 2, f"both copies start the players as {said[0]}")


CIVS = Case(
    "techs-civs", {"civFirstTC": "civFirstTC log", "scenarioCivs": "scenarioCivs log", "civlessPlayerGuard": ""},
    ["size=120", *side("me", ("Settler", 3, 1)), *side("op", ("Pikeman", 1, 1))],
    {"civFirstTC": market_first, "scenarioCivs": one_more_civ, "civlessPlayerGuard": start_civs},
    data=civ_data, secs=20, bare=True,
    note="A player with a Market and nobody loses at once: hence the Settlers. scenarioCivs only has to keep the match equal: its civilization is for scenarios. civlessPlayerGuard: the ordinary start only.")


def first_tc_data(d):
    first_market(d)
    colonies = "data/placementrules/colonies.xml"
    if (d.bed / colonies).is_file():  # `check` has no copy of this folder
        d.sub(colonies, r"(<type maxcount=\"1\">TownCenter</type>)", lambda m: m[1] + '\r\n\t\t\t<type maxcount="1">Market</type>')


def market_town(run):
    text = market_first(run)
    near = [u for u in run.units("Settler", run.me, "start") if abs(u[4] - 30) + abs(u[6] - 30) < 40]
    return run.need(near, f"{text}; {len(near)} of its Settlers came to it")


FIRST_TC = Case(
    "techs-firsttc", {"firstTC": "firstTC log"}, ["size=120", *side("me"), *side("op", ("Pikeman", 1, 1))], {"firstTC": market_town},
    data=first_tc_data, secs=15, bare=True, note="Its own match: it takes the place of civFirstTC.")


# --- age-ups --------------------------------------------------------------------------------------

def age_up_data(d):
    d.unit("Market", add='<Tech column="0" page="1" row="0">EUpoliticianFrenchUK</Tech>')
    quick(d, "EUpoliticianFrenchUK", points=5)


def age_up_elsewhere(run):
    text = mine(run, r"ageUpBuildings: the age-up dialog opens on proto")
    return run.need(age(run, run.me) == 1, f"{text}; age {age(run, run.me)} after the politician was researched in the Market (0 before)")


AGE_UP = Case(
    "techs-ageup", {"ageUpBuildings": "ageUpBuildings log Market"},
    ["size=120", *side("me"), *side("op"), "p{me}=Market*1@0.20,0.50", *grant("me")], {"ageUpBuildings": age_up_elsewhere},
    data=age_up_data, secs=26, bare=True,
    orders=[(6, "me", [dialog("Market")]), (9, "me", [research("EUpoliticianFrenchUK")])],
    note="The dialog opens by its button's command; the politician is then ordered as the dialog does, by researchByID.")


def panel_data(d):
    d.add_tech("MpIcon", tech_effect("TechIcon", "0", "HuntingDogs", r"icon ='WoL\ui\techs\euros\steel_traps'", "Assign"))
    button_tech(d, "MpBar", hp("Pikeman"), "<Flag>AgeUpBar</Flag>\r\n", points=15)
    in_tech(d, "HCShipCoinCrates2", "<Flag>HomeCity</Flag>", "<Flag>HomeCity</Flag><Flag>QuickArrival</Flag>")


PANELS = Case(
    "techs-panels", {"techIcon": "techIcon log", "ageUpBarTechs": "ageUpBarTechs log", "quickArrivalCards": "quickArrivalCards log"},
    ["size=120", *side("me", ("Pikeman", 2, 1)), *side("op"), "p{me}=Market*1@0.20,0.50", *grant("me"), tech_at(4, "me", "MpIcon")],
    {"techIcon": lambda run: mine(run, r"techIcon: player \d.*HuntingDogs"),
     "ageUpBarTechs": lambda run: mine(run, r"ageUpBarTechs: the bar shows tech"),
     "quickArrivalCards": lambda run: mine(run, r"quickArrivalCards: tech \d+ has the QuickArrival flag")},
    data=panel_data, secs=24, bare=True, modes=("mixed", "on"),
    orders=[(6, "me", [research("MpBar"), "uiLookAtAndSelectUnit({id:Market})"])],
    note="Only on screen. quickArrivalCards adds a line to a card's rollover, which no order can open: here only its flag is read.")

POLITICIANS = Case(
    "techs-politicians", {"politicianEnablesTech": "politicianEnablesTech log"}, ["size=120", *side("me"), *side("op")],
    {"politicianEnablesTech": lambda run: mine(run, r"politicianEnablesTech: the age-up dialog has") + "; "
        + mine(run, r"politicianEnablesTech: \d+ politician")},
    secs=16, bare=True, civs=("Argentineans", "French"), modes=("on", "swap"), packs=("politician-ui",),
    orders=[(5, "me", [dialog("TownCenter")])],
    note="Only on screen, but the pack changes techtreey.xml: with it in one copy alone the other cannot join (Version mismatch).")


# --- keys that WoL's own DLL has: our UHC.dll in its place ----------------------------------------

WOL = ["customAbstractTypes", "customProtoUnitCommands"]  # what WoL's DLL always does and ours needs a line for


def exports(run):
    me, op = (run.res(n, "trade") - run.res(n, "trade", "start") for n in (run.me, run.op))
    text = run.need(me > 0 and op <= 0, f"export: {me:.1f} for the Koreans with five miners, {op:.1f} for the French")
    # WoL's data gives them the export; the key, what the exe asks of an Asian civilization (wonders, consulate)
    return f"{text}; {run.reached('asianCivs isAsianCiv')}"


KOREANS = Case(
    "techs-asian", {"asianCivs": wol_line("asianCivs")},
    ["size=120", *side("me", ("ypSettlerAsian", 5, 2)), *side("op", ("Settler", 5, 2)), "p0=Mine*1@0.42,0.36", "p0=Mine*1@0.58,0.64",
     "at3=Unit Work;SrcObject=g1;DstObject=g4.0", "at3=Unit Work;SrcObject=g3;DstObject=g5.0"],
    {"asianCivs": exports}, secs=45, snaps=(20,), bare=True, setup="uhc", extra=WOL, civs=("Koreans", "French"),
    note="twoScoutCivs Koreans is in WoL's own lines, so it runs here in every mode.")

MAORI = Case(
    "techs-wonder-unit", {"wonderCivUnitType": wol_line("wonderCivUnitType")},
    ["size=120", *side("me", ("Rangatira", 1, 2)), *side("op")],
    {"wonderCivUnitType": lambda run: mine(run, r"wonderCivUnitType: Rangatira accepted")},
    secs=16, bare=True, setup="uhc", extra=WOL, civs=("Maori", "French"),
    orders=[(5, "me", ["uiLookAtAndSelectUnit({id:Rangatira})", ("wait", 0.5), dialog("Rangatira")])],
    note="One player opens the age-up list on the Rangatira; the voyage itself is not started.")

WALLMAPU = Case(
    "techs-native", {"nativeCivs": wol_line("NativeCivs")}, [s.replace("{0}", "SettlerNative") for s in DANCE], {"nativeCivs": dance_xp},
    data=dance_data, secs=40, snaps=(15,), bare=True, setup="uhc", extra=WOL, civs=("WallMapu", "French"),
    note="No order may open the age-up window in the control: without the key it closes the game (docs/modding-guide.md, nativeCivs).")

BUTTONS = Case(
    "techs-big-button", {"bigButtonCivs": wol_line("bigButtonCivs"), "noBigButtonBlds": "noBigButtonBlds WOLTotem"},
    ["size=120", *side("me", ("WOLTotem", 1, 4)), *side("op")],
    {"bigButtonCivs": lambda run: mine(run, r"hook reached: bigButtonCivs command panel"),
     "noBigButtonBlds": lambda run: mine(run, r"hook reached: bigButtonCivs command panel")},
    secs=16, bare=True, modes=("mixed", "on"), setup="uhc", extra=WOL,
    civs=("WallMapu", "French"),
    orders=[(4, "me", ["uiLookAtAndSelectUnit({id:TownCenter})"]), (8, "me", ["uiLookAtAndSelectUnit({id:WOLTotem})"])],
    note="Only on screen; the two keys share one hook, which cannot tell which of them decided.")

def banner(run):
    """The other player's window, the one of the revolutions."""
    text = next(c for c in run.copies if c.player == run.op).log()
    return run.need("hook reached: customRevolutionBanners" in text, "a revolution's banner chosen in the window of the other player")


WINDOWS = Case(
    "techs-windows", {"removeFameRestriction": "", "customRevolutionBanners": ""}, ["size=120", *side("me"), *side("op"), *grant("me"), *grant("op"),
    "at2=Set Tech Status;PlayerID={op};TechID=tech:Industrialize;Status=2", "at3=Set Tech Status;PlayerID={op};TechID=tech:XPRevolutionWOLAlgeria;Status=1"],
    {"removeFameRestriction": lambda run: mine(run, r"hook reached: removeFameRestriction costs"),
     "customRevolutionBanners": banner},
    secs=24, bare=True, setup="uhc", extra=WOL, age=3,
    orders=[(5, "me", [dialog("TownCenter")]), (5, "op", [dialog("TownCenter", "true")])],
    note="removeFameRestriction renames a unit type in the data, so it is not tried in one copy alone.")


def rename_data(d):
    for bed in beds(d):  # WoL's name for the same key, which would leave it on in the control
        path = bed / "Startup" / "wol.cfg"
        text = path.read_text(encoding="utf-8", errors="replace")
        path.write_text(re.sub(r"(?im)^enabletechrenameeffect\b.*\n", "", text), encoding="utf-8")
    d.add_tech("MpRename", "<Effect type ='SetTechName' tech ='GreatWarButton' newName ='11070' newRolloverTextID ='10670' />")


def renamed(run):
    index = run.copies[0].tb.tech_indices(run.copies[0].bed)["greatwarbutton"]

    def read(p):
        out = []
        for number in (run.me, run.op):
            tree = p.u32(p.u32(D.world(p) + 0x7C) + 4 * number)
            out.append(p.i32(p.u32(p.u32(p.u32(tree + 4) + 4 * index)) + 8))
        return out
    me, op = agree(run, read)
    return run.need(me == 11070 and op != 11070, f"the tech's name is string {me} for the player who has the effect, {op} for the other")


RENAME = Case(
    "techs-rename", {"techRenameEffect": "techRenameEffect log", "customProtoUnitCommands": ""},
    ["size=120", *side("me", ("AFRICANyouth", 2, 1)), *side("op"), tech_at(4, "me", "MpRename")],
    {"techRenameEffect": renamed, "customProtoUnitCommands": lambda run: run.reached("customProtoUnitCommands")},
    data=rename_data, secs=18, bare=True, setup="uhc",
    extra=["customAbstractTypes"], civs=("Zulu", "French"),
    orders=[(8, "me", ["uiLookAtAndSelectUnit({id:AFRICANyouth})"])],
    note="customProtoUnitCommands gives the youth its buttons; what a button runs is uiTransformSelectedUnit, ordered in techs-transforms.")


def plugins(run):
    loaded = run.logs(r"customSyscalls: [1-9]\d* of \d+ plugin")
    run.need(all(loaded), "the plugins did not load in both copies")
    nature = len(run.units(None, 0))
    return run.need(nature > 50, f"the map script, which calls kbGetTechID, made {nature} units of nature; {loaded[0][0].strip()[-90:]}")


SYSCALLS = Case(
    "techs-syscalls", {"customSyscalls": wol_line("customSyscalls")}, "ESOC_Arizona", {"customSyscalls": plugins},
    secs=30, setup="uhc", extra=WOL, modes=("on", "swap"),
    note="A real map whose script calls the plugin's kbGetTechID. No control: without the key that script does not compile.")


def cheat_data(d):
    if beds(d):  # the host's setting is the one of the match
        d.copy.edit_profile({"gameallowcheats": "true"})


def cannons(run):
    n = len(run.units("Cannon", run.me))
    return run.need(n > 20, f"{n} Cannons of the player who typed the cheat, {len(run.units('Cannon', run.op))} of the other")


CHEATS = Case(
    "techs-cheats", {"customCheats": ""}, ["size=120", *side("me"), *side("op")], {"customCheats": cannons},
    data=cheat_data, secs=24, bare=True, setup="uhc", extra=WOL,
    orders=[(5, "me", [("key", "return"), typed("kill 'em all"), ("wait", 0.5), ("key", "return")])],
    note="A plugin's cheat typed in the chat by one player: it must run in both copies.")


CASES = [EFFECTS, TRANSFORMS, RESEARCH, CARDS, EARLY, DECKS, TRIM, POP, DECIMAL, KOTH, DANCES, CIVS, FIRST_TC, AGE_UP, PANELS,
         POLITICIANS, KOREANS, MAORI, WALLMAPU, BUTTONS, WINDOWS, RENAME, SYSCALLS, CHEATS]
