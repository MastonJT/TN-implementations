"""Gathering, income, healing and the economy's interface keys between two players.

Every map is 200 m wide: a Town Center shoots at 32 m, so "me" has the north-west quarter and "op" the south-east one,
each more than 45 m from both Town Centers. Places are in metres (world() turns them into the fractions of a map spec).
The numbers in the checks are the ones measured in single player (docs/modding-guide.md, docs/bug-fixes.md).
"""
import math
import re
import time

from mptest import REPO, Case

SIZE = 200
SAME_CIV = ("British", "British")  # where one player's stockpile is compared with the other's


# --- maps and orders ------------------------------------------------------------------------------

def world(groups, *more):
    """The map specs of {name: (owner, proto, count, x, z)} in metres, and of the lines in `more`, where @name is the
    group of that name (@name.0 its first unit)."""
    names = list(groups)
    specs = [f"size={SIZE}"] + [f"p{owner}={proto}*{count}@{x / SIZE:.4f},{z / SIZE:.4f}"
                                for owner, proto, count, x, z in groups.values()]
    return specs + [re.sub(r"@(\w+)", lambda m: f"g{names.index(m[1])}", line) for line in more]


def work(second, who, what):
    return f"at{second}=Unit Work;SrcObject=@{who};DstObject=@{what}.0"


def tech(second, player, name):
    return f"at{second}=Set Tech Status;PlayerID={player};TechID=tech:{name};Status=2"


def pointer(run, copy):
    """The game's cursor on the ground beside the unit the camera looks at: a posted move, never the real mouse."""
    copy.tb.hover(int(1920 * 0.53), int(1080 * 0.53))
    time.sleep(0.3)
    return []


# --- data -----------------------------------------------------------------------------------------

def tactics_file(data, name, **actions):
    """A tactics file of our own, in CRLF: {action name: the XML inside it}, all in the tactic Normal."""
    text = '<?xml version="1.0" encoding="utf-8"?>\n\n<tactics>\n'
    text += "".join(f"\t<action>\n\t\t<name>{a}</name>\n\t\t{xml}\n\t</action>\n" for a, xml in actions.items())
    text += "\t<tactic>Normal" + "".join(f"<action>{a}</action>" for a in actions) + "\n\t</tactic>\n</tactics>\n"
    data.write(f"data/tactics/{name}", text.replace("\n", "\r\n"))


def proto_block(data, proto, change):
    data.block("data/protoy.xml", rf"<Unit id\s*=\s*['\"]\d+['\"] name\s*=\s*['\"]{proto}['\"]>", "</Unit>", change)


# --- reading a match ------------------------------------------------------------------------------

def gain(run, player, resource, snap=-1, since="start"):
    return run.res(player, resource, snap) - run.res(player, resource, since)


def spot(run, uid, snap=-1):
    """(x, z) of a unit by its ID, None when it is gone."""
    return next(((u[4], u[6]) for u in run.units(snap=snap) if u[0] == uid), None)


def health(run, uid, snap=-1):
    return next((u[3] for u in run.units(snap=snap) if u[0] == uid), 0.0)


def ids_of(run, proto, player):
    """The IDs of a proto's units in the order of the map's groups."""
    return [u[0] for u in run.units(proto, player, "start")]


def apart(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def around(run, building, owner, player, radius, snap):
    """The building's place and {ID: place} of the player's Settlers within `radius` metres of it."""
    found = run.units(building, owner, snap)
    run.need(found, f"{building} is on the map")
    centre = found[0][4], found[0][6]
    people = {u[0]: (u[4], u[6]) for u in run.units("Settler", player, snap)}
    return centre, {i: p for i, p in people.items() if apart(p, centre) <= radius}


def spread(places):
    """The mean distance of the places from their own middle."""
    places = list(places)
    middle = sum(p[0] for p in places) / len(places), sum(p[1] for p in places) / len(places)
    return sum(apart(p, middle) for p in places) / len(places)


# --- buildings that pay ---------------------------------------------------------------------------

def buildings_data(data):
    # The guide's AutoGather, on a Blockhouse whose own attack is left out.
    tactics_file(data, "uhcmpfort.tactics", AutoGather="""<type>AutoGather</type>
		<active>1</active>
		<persistent>1</persistent>
		<Rate type ='Food'>0.25</Rate>
		<scalebycontainedunits>1</scalebycontainedunits>""")
    data.unit("Blockhouse", Tactics="uhcmpfort.tactics")
    # WoL's own aura on its own Sawmill, with the amount of the guide's second video.
    data.tactics("sawmill.tactics", r"<maxrange>6\.2</maxrange>(.*?)<modifyamount>0\.05</modifyamount>",
                 lambda m: f"<maxrange>14</maxrange>{m[1]}<modifyamount>15</modifyamount>")
    # A Market that gathers, as in the section of buildingGather.
    data.add_action("autogatherer.tactics", "MarketGather", """<type>Gather</type>
		<maxrange>15</maxrange>
		<rate type="AbstractMine">5.0</rate>""".replace("\n", "\r\n"))
    data.unit("Market", add='<CarryCapacity resourcetype="Gold">1.0000</CarryCapacity>')
    # The stock orchard made the monastery of tools/monastery_testdata.py, beside a mine of 200 gold.
    tactics_file(data, "uhcmporchard.tactics", AutoGatherGold="""<type>AutoGather</type>
		<active>1</active>
		<persistent>1</persistent>
		<gatherlinkedresource>1</gatherlinkedresource>""")
    data.unit("ypBerryBuilding", drop=(r'<InitialResource resourcetype="Food">[^<]*</InitialResource>',
                                       r"<UnitType>AbstractFruit</UnitType>", r"<UnitType>Food</UnitType>",
                                       r"<Flag>DieAtZeroResources</Flag>"),
              types=("Gold", "AbstractMine"), ResourceSubType="Gold", Tactics="uhcmporchard.tactics",
              add='<InitialResource resourcetype="Gold">900.0000</InitialResource>\r\n'
                  '<ProtoAction><Name>AutoGatherGold</Name><Rate type="Gold">8.0000</Rate></ProtoAction>\r\n'
                  "<LinkedResourceType>AbstractMine</LinkedResourceType>\r\n<LinkedResourceRange>12</LinkedResourceRange>")
    proto_block(data, "MineTin", lambda b: re.sub(r'(<InitialResource resourcetype="Gold">)[^<]*', r"\g<1>200.0000", b))


BUILDINGS = world({
    "fort": ("{me}", "Blockhouse", 1, 45, 110), "inside": ("{me}", "Settler", 4, 45, 119),
    "sawmill": ("{me}", "WOLSawmill", 1, 75, 140), "trees": (0, "TreeGreatLakes", 4, 84, 140),
    "orchard": ("{me}", "ypBerryBuilding", 1, 40, 150), "tin": (0, "MineTin", 1, 49, 150),
    "empty": ("{op}", "Blockhouse", 1, 150, 90),
    "market": ("{op}", "Market", 1, 125, 50), "silver": (0, "Mine", 1, 136, 50), "watch": ("{op}", "Settler", 1, 136, 57),
}, "at3=Unit Garrison;SrcObject=@inside;DstObject=@fort.0", work(4, "market.0", "silver"))


def scales_by_contained(run):
    full, empty = gain(run, run.me, "food"), gain(run, run.op, "food")
    return run.need(full > 20 and empty < 5, f"food: {full:.1f} with 4 inside, {empty:.1f} from the same building empty")


def sawmill_takes_trees(run):
    before, now = len(run.units("TreeGreatLakes", snap="start")), len(run.units("TreeGreatLakes"))
    wood = gain(run, run.me, "wood")
    return run.need(now < before and wood > 300, f"{wood:.0f} wood, {before - now} of {before} trees used up")


def orchard_draws_the_mine(run):
    gold, left = gain(run, run.me, "gold"), len(run.units("MineTin"))
    return run.need(not left and 100 < gain(run, run.me, "gold") < 260,
                    f"{gold:.0f} gold from a mine of 200, {left} mine left")


def market_gathers(run):
    gold = gain(run, run.op, "gold")
    return run.need(gold > 60, f"the Market took {gold:.0f} gold from the Mine beside it")


# --- units that start on their own ----------------------------------------------------------------

def idle_data(data):
    # 20 m: the map puts the villagers anywhere up to 14 m from the bushes
    data.tactics("settler.tactics", r'(<name stringid="42178">Gather</name>.*?)<maxrange>0\.5</maxrange>',
                 lambda m: m[1] + '<maxrange>20</maxrange>\r\n\t\t<AutogatherFrom delay="3">BerryBush</AutogatherFrom>')
    data.add_action("explorer.tactics", "UhcMineAura", "\r\n\t\t".join((
        "<type>AutoRangedModify</type>", "<active>1</active>", "<maxrange>40</maxrange>", "<persistent>1</persistent>",
        "<modifyabstracttype>AbstractVillager</modifyabstracttype>", "<modifytype>MineGatherRate</modifytype>",
        "<modifymultiplier>2</modifymultiplier>")))
    data.unit("Cow", add="<DeadReplacement>Turkey</DeadReplacement>")
    # The nomad of wol-fixes/me-herdables, with the herd's stock range of 0.5 m, where the fault shows, and a Sheep that is full at 150.
    data.unit("Nomad", types=("AbstractTypeHerdableMagnet", "Resource"), flags=("UnlimitedSupply",),
              add='<GathererLimit>10</GathererLimit>\r\n<InitialResource resourcetype="Food">999.0000</InitialResource>')
    data.tactics("herd.tactics", r'<rate type="LivestockPen">1\.0</rate>',
                 '<rate type="LivestockPen">1.0</rate>\r\n\t\t<rate type="Nomad">1.0</rate>')
    proto_block(data, "Sheep", lambda b: re.sub(r'(<CarryCapacity resourcetype="Food">)[^<]*', r"\g<1>150.0000", b)
                .replace('<Rate type="WOLCoop">', '<Rate type="Nomad">2.000000</Rate>\r\n\t\t\t<Rate type="WOLCoop">', 1))


IDLE = world({
    "nomad": ("{me}", "Nomad", 1, 35, 115), "sheep": ("{me}", "Sheep", 5, 35, 122),
    "idle": ("{me}", "Settler", 4, 70, 150), "berries": (0, "BerryBush", 3, 70, 157),
    "mine_me": (0, "Mine", 1, 45, 160), "miners": ("{me}", "Settler", 4, 45, 152), "explorer": ("{me}", "Explorer", 1, 53, 156),
    "mine_op": (0, "Mine", 1, 150, 60), "op_miners": ("{op}", "Settler", 4, 150, 52),
    "cow": ("{op}", "Cow", 1, 115, 45), "butchers": ("{op}", "Settler", 3, 115, 57),
}, work(3, "miners", "mine_me"), work(3, "op_miners", "mine_op"), "at5=Kill;SrcObject=@cow.0", work(14, "butchers", "cow"),
    f"at12=Move To Point;SrcObject=@nomad.0;DstPoint=pt:{80 / SIZE},{115 / SIZE}")


def idle_villagers_start(run):
    food = gain(run, run.me, "food")
    return run.need(food > 30, f"4 villagers never ordered took {food:.0f} food from the bushes beside them")


def mine_aura(run):
    with_aura, without = gain(run, run.me, "gold"), gain(run, run.op, "gold")
    run.need(without > 20, f"the 4 miners without the aura work ({without:.0f} gold)")
    return run.need(with_aura > 1.6 * without, f"gold of 4 miners: {with_aura:.0f} beside the Explorer, {without:.0f} without")


def turkey_after_the_meal(run):
    early, late = len(run.units("Turkey", snap=0)), len(run.units("Turkey"))
    return run.need(not early and late, f"turkeys: {early} six seconds after the kill, {late} once the cow is eaten")


def sheep_stay(run):
    """Drawn in at one place, fattened at another 45 m away: stock walks them back to the first."""
    nomad = run.units("Nomad", run.me)
    run.need(nomad, "the Nomad lives")
    # The map scatters them: one that stands out of the nomad's reach never joins him, and never moves.
    joined = [u for u in run.units("Sheep", run.me) if apart((u[4], u[6]), spot(run, u[0], "start")) > 1]
    run.need(len(joined) > 1, f"{len(joined)} sheep joined the Nomad")
    away = [apart((u[4], u[6]), (nomad[0][4], nomad[0][6])) for u in joined]
    moved = apart((nomad[0][4], nomad[0][6]), spot(run, nomad[0][0], "start"))
    run.need(moved > 30, f"the Nomad walked {moved:.0f} m")
    text = run.need(away and max(away) < 20, "the sheep stand " + ", ".join(f"{d:.0f}" for d in away) + " m from the Nomad")
    if run.mode != "off":  # without this, sheep that never got full would pass
        full = [len(lines) for lines in run.logs(r"herdWalkAwayFix: .*walks away")]
        run.need(min(full) > 0, f"walk-aways of full sheep in the two logs: {full}")
        text += f"; {full} walk-aways logged"
    return text


# --- faith, crates and healers --------------------------------------------------------------------

HEAL_FAITH = world({
    "church": ("{me}", "Church", 1, 45, 110), "faithful": ("{me}", "Settler", 4, 45, 120),
    "porter": ("{me}", "Settler", 1, 70, 150), "wood": ("{me}", "CrateofWood", 1, 70, 157),
    "food": ("{me}", "CrateofFood", 3, 62, 157), "coin": ("{me}", "CrateofCoin", 3, 78, 157),
    "tomahawk": ("{me}", "xpTomahawk", 1, 94, 100), "medicine": ("{me}", "xpMedicineMan", 1, 86, 100),
    "line": ("{op}", "WOLLineInfantry", 1, 106, 100),
    "nurse": ("{op}", "NAnurse", 1, 140, 60), "hp45": ("{op}", "Settler", 1, 140, 64), "hp33": ("{op}", "Settler", 1, 140, 68),
    "hp70": ("{op}", "Settler", 1, 133, 60), "hp90": ("{op}", "Settler", 1, 147, 60),
}, work(4, "faithful", "church"), work(4, "porter", "wood"), work(4, "tomahawk.0", "line"),
    *(f"at8=Damage Unit;SrcObject=@{who}.0;DamageAmt={hit}" for who, hit in (("hp45", 82), ("hp33", 100), ("hp70", 45), ("hp90", 15))))


def faith_gathered(run):
    faith = gain(run, run.me, "skill/faith")
    return run.need(faith > 15, f"4 villagers at the Church: {faith:.1f} faith")


def food_after_wood(run):
    wood, food, gold = (gain(run, run.me, r) for r in ("wood", "food", "gold"))
    return run.need(food > 50 and food > gold, f"after {wood:.0f} wood: {food:.0f} food and {gold:.0f} gold")


def healed_in_the_fight(run):
    hp, enemy = run.hp("xpTomahawk", run.me), run.hp("WOLLineInfantry", run.op)
    return run.need(hp > 90 and enemy <= 0, f"the Tomahawk ends with {hp:.0f} HP, its enemy with {enemy:.0f}")


def worst_first(run):
    second, worst = ids_of(run, "Settler", run.op)[:2]
    a, b = health(run, worst, 0), health(run, second, 0)
    run.need(health(run, worst, "start") > 140, "the settlers start whole")
    return run.need(a > 53 and b < 70, f"4 s after the hits: the one left at 50 has {a:.0f} HP, the nearer one left at 68 has {b:.0f}")


# --- two resources, a debt and a nursery ----------------------------------------------------------

def both_data(data):
    data.unit("Mill", types=("AbstractGatherBoth",), add='<InitialResource resourcetype="Gold">999.0000</InitialResource>\r\n'
                                                         '<CarryCapacity resourcetype="Gold">100.0000</CarryCapacity>')
    data.add_tech("UhcMpDebt", "".join(
        f"<Effect type ='Data' amount ='{n}.00' subtype ='{what}' resource ='Food' relativity ='Absolute'><Target type ='Player' /></Effect>"
        for n, what in ((-20, "MinimumResourceTrickleRate"), (-10, "ResourceTrickleRate"))))
    tactics_file(data, "uhcmpbank.tactics", AutoGather="""<type>AutoGather</type>
		<active>1</active>
		<persistent>1</persistent>""")
    nursery(data, "<NurseryFactorInitial>0</NurseryFactorInitial>\r\n<NurseryFactorInterval>3</NurseryFactorInterval>\r\n"
                  '<NurseryFactorGarrisonUnit amount="3">ypGoat</NurseryFactorGarrisonUnit>', "uhcmpbank.tactics")


def nursery(data, tags, tactics):
    data.unit("Bank", Tactics=tactics, drop=(r"<ProtoAction>.*?</ProtoAction>", r"<Flag>InitialGarrisonOnly</Flag>"),
              add="<MaxContained>10</MaxContained>\r\n<Contain>ypGoat</Contain>\r\n<NurseryFactorMax>10</NurseryFactorMax>\r\n" + tags
                  + '\r\n<ProtoAction><Name>AutoGather</Name><Rate type="Gold">0.500000</Rate></ProtoAction>')


BOTH = world({
    "mill": ("{me}", "Mill", 1, 50, 140), "farmers": ("{me}", "Settler", 4, 50, 150),
    "bank": ("{op}", "Bank", 1, 140, 60), "goat": ("{op}", "ypGoat", 1, 140, 70),
}, work(3, "farmers", "mill"), "at10=Unit Garrison;SrcObject=@goat;DstObject=@bank.0", "tech{op}=UhcMpDebt")


def food_and_gold(run):
    food, gold = gain(run, run.me, "food"), gain(run, run.me, "gold")
    return run.need(min(food, gold) > 10 and abs(food - gold) < 0.2 * max(food, gold),
                    f"4 villagers at one Mill: {food:.1f} food and {gold:.1f} gold")


def below_zero(run):
    food = run.res(run.op, "food")
    return run.need(food < -50, f"a trickle of -10 a second leaves {food:.0f} food")


def nursery_grows(run):
    gold, goats = gain(run, run.op, "gold"), len(run.units("ypGoat", run.op))
    return run.need(gold > 60, f"a Bank of 0.5 a second made {gold:.0f} gold in {run.snaps[-1][0]['time'] / 1000:.0f} s; "
                               f"goats left of the 1 sent in: {goats}")


# --- a scout, overheal and the mining techs -------------------------------------------------------

def scout_data(data):
    # The Envoy's tactics of wol-fixes/auto-scout, in the control too: there the tactic exists and nothing scouts.
    pack = REPO / "wol-fixes" / "auto-scout" / "files" / "data" / "tactics" / "wolenvoyautoscout.tactics"
    data.write("data/tactics/wolenvoyautoscout.tactics", pack.read_bytes().decode("utf-8"))
    data.unit("Envoy", Tactics="wolenvoyautoscout.tactics")
    data.unit("Pikeman", types=("AbstractOverheal",), MaxHitpoints="156.0000")
    data.unit("Longbowman", types=("AbstractOverheal",), MaxHitpoints="144.0000", add='<OverhealDecay delay="1">5</OverhealDecay>')
    data.unit("Halberdier", types=("AbstractOverheal",), MaxHitpoints="240.0000", add="<OverhealDecay>0</OverhealDecay>")
    proto_block(data, "NAnurse", lambda b: re.sub(
        r'(<Rate type="LogicalTypeHealed">[^<]*</Rate>)', r"\g<1>\r\n\t\t\t<CanOverheal>1</CanOverheal>", b, count=1))
    data.add_tech("UhcMpHitpoints", "<Effect type ='Data' amount ='1.50' subtype ='Hitpoints' relativity ='BasePercent'>"
                                    "<Target type ='ProtoUnit'>Halberdier</Target></Effect>")


SCOUT = world({
    "envoy": ("{me}", "Envoy", 1, 60, 130), "plants_me": ("{me}", "Plantation", 1, 35, 120), "planters": ("{me}", "Settler", 4, 35, 109),
    "pike": ("{me}", "Pikeman", 1, 90, 165), "surgeon": ("{me}", "Surgeon", 1, 90, 158),
    "bow": ("{me}", "Longbowman", 1, 60, 170), "nurse": ("{me}", "NAnurse", 1, 60, 163), "halberd": ("{me}", "Halberdier", 1, 95, 120),
    "plants_op": ("{op}", "Plantation", 1, 150, 60), "op_planters": ("{op}", "Settler", 4, 150, 49),
}, *("tech{me}=" + name for name in ("Amalgamation", "HCSilversmith", "HCIronmonger")),
    work(3, "planters", "plants_me"), work(3, "op_planters", "plants_op"), "at6=Damage Unit;SrcObject=@pike.0;DamageAmt=40",
    tech(8, "{me}", "UhcMpHitpoints"), "at24=Destroy;SrcObject=@nurse.0")


def scouts_until_stopped(run):
    envoy = ids_of(run, "Envoy", run.me)[0]
    places = [spot(run, envoy, s) for s in ("start", 0, 1, 2)]
    run.need(None not in places, "the Envoy lives")
    walked, after = apart(places[0], places[1]), apart(places[2], places[3])
    run.need(walked > 15, f"the Envoy went {walked:.0f} m from its place in 18 s of scouting")
    return run.need(after < 3, f"the Envoy scouted to {walked:.0f} m, and moved {after:.1f} m after the Stop order")


def hitpoints_tech(run):
    hp, before = run.hp("Halberdier", run.me), run.hp("Halberdier", run.me, "start")
    return run.need(abs(hp - 1.5 * before) < 2, f"+50 % on a unit with a 20 % overheal: {before:.0f} -> {hp:.1f} HP")


def only_the_tagged_healer(run):
    pike, bow = run.hp("Pikeman", run.me), run.hp("Longbowman", run.me, 0)
    full = run.hp("Pikeman", run.me, "start")
    return run.need(abs(pike - full) < 1 and bow > 128,
                    f"the Surgeon heals the Pikeman to {pike:.0f} of {full:.0f}; the nurse with <CanOverheal> takes the Longbowman to {bow:.0f} of 120")


def overheal_wears_off(run):
    top, end = run.hp("Longbowman", run.me, 0), run.hp("Longbowman", run.me)
    return run.need(top > 128 and abs(end - 120) < 1.5, f"the Longbowman: {top:.1f} HP beside the nurse, {end:.1f} after she is gone")


def mining_techs(run):
    with_techs, without = gain(run, run.me, "gold"), gain(run, run.op, "gold")
    run.need(without > 15, f"the 4 without the techs gather ({without:.0f} gold)")
    return run.need(with_techs > 1.35 * without, f"gold of 4 villagers at a Plantation: {with_techs:.0f} with 3 mining techs, {without:.0f} without")


# --- what one player sees -------------------------------------------------------------------------

DISPLAY = world({
    "mill": ("{me}", "Mill", 1, 50, 140), "farmers": ("{me}", "Settler", 2, 50, 150),
    "pike": ("{me}", "Pikeman", 1, 80, 160), "surgeon": ("{me}", "Surgeon", 1, 80, 153),
    "op_mill": ("{op}", "Mill", 1, 150, 60), "op_farmers": ("{op}", "Settler", 2, 150, 50),
}, work(3, "farmers", "mill"), work(3, "op_farmers", "op_mill"), "at8=Damage Unit;SrcObject=@pike.0;DamageAmt=90")


def display_data(data):
    data.unit("Pikeman", types=("AbstractOverheal",), MaxHitpoints="156.0000")


def rate_on_the_panel(run):
    line = run.seen(r"showGatherRate: unit \d+ \(Settler\).*stat panel", "me")
    shown = float(re.search(r"at ([\d.]+)/s", line)[1])
    real = gain(run, run.me, "food", -1, 0) / 2 / ((run.snaps[-1][0]["time"] - run.snaps[0][0]["time"]) / 1000)
    return run.need(abs(shown - real) < 0.12, f"the panel shows {shown:.2f} food a second, each of the 2 villagers brought {real:.2f}")


def bar_while_healed(run):
    return run.seen(r"hook reached: healHitpointBars", "me") + f"; the Pikeman went from 40 to {run.hp('Pikeman', run.me):.0f} HP"


def income_counted(run):
    line = run.seen(r"incomeRates: last 60 s of game time: \d+ adds", "me")
    return run.need(int(re.search(r"(\d+) counted", line)[1]) > 0, line)


def bar_of_the_reference(run):
    return run.seen(r"overhealHitpointBars: unit \d+ \(Pikeman\).*instead of its max", "me")


# --- keys of WoL's own DLL: farms -----------------------------------------------------------------

FARMS = world({
    "mill": ("{me}", "Mill", 1, 45, 110), "millers": ("{me}", "Settler", 4, 45, 120), "sawmill": ("{me}", "WOLSawmill", 1, 80, 165),
    "estate": ("{me}", "WOLPlantationIroquois", 1, 60, 148), "estaters": ("{me}", "Settler", 5, 56, 135), "estaters2": ("{me}", "Settler", 5, 65, 135),
    "farm": ("{op}", "WOLFarmIroquois", 1, 145, 60), "farmers": ("{op}", "Settler", 4, 132, 60),
}, work(3, "millers", "mill"), work(3, "estaters", "estate"), work(3, "estaters2", "estate"), work(3, "farmers", "farm"))


def rate_of_the_data(run):
    """Against the Sawmill's AutoGather, 1.75 wood a second, which no animation changes: 4 x 0.5 food is 1.14 of it."""
    food, wood = gain(run, run.me, "food", -1, 0), gain(run, run.me, "wood", -1, 0)
    run.need(food > 5 and wood > 5, f"both come in ({food:.0f} food, {wood:.0f} wood)")
    return run.need(1.02 < food / wood < 1.3, f"4 villagers at a Mill bring {food / wood:.2f} times the Sawmill's 1.75 a second (the data says 1.14)")


def farmers_keep_their_spot(run):
    here = [around(run, "Mill", run.me, run.me, 14, s)[1] for s in (0, 1, 2)]
    same = set(here[0]) & set(here[1]) & set(here[2])
    run.need(len(same) >= 3, f"{len(same)} villagers at the Mill all along")
    moved = max(apart(here[0][i], here[1][i]) + apart(here[1][i], here[2][i]) for i in same)
    return run.need(moved < 1.5, f"{len(same)} villagers at the Mill moved {moved:.1f} m at most between three looks")


def spread_round_the_estate(run):
    _, people = around(run, "WOLPlantationIroquois", run.me, run.me, 20, -1)
    run.need(len(people) >= 6, f"{len(people)} villagers at the estate")
    wide = spread(people.values())
    return run.need(wide > 5, f"{len(people)} villagers stand {wide:.1f} m from their middle on average (bunched at one side: about 3)")


def far_from_the_estate(run):
    reach = []
    for s in (0, 1, 2):
        centre, people = around(run, "WOLPlantationIroquois", run.me, run.me, 20, s)
        reach += [apart(p, centre) for p in people.values()]
    run.need(len(reach) >= 18, f"{len(reach)} places seen in three looks")
    return run.need(max(reach) > 8, f"the farthest works {max(reach):.1f} m from the estate's centre (the exe's 4.5 gives 6.4 at most)")


def in_the_rows(run):
    """Each at a point of the model's rows, turned its own way; without the key they line up along the wall, all facing it."""
    centre, people = around(run, "WOLFarmIroquois", run.op, run.op, 16, -1)
    run.need(len(people) >= 3, f"{len(people)} villagers at the farm")
    reach = sum(apart(p, centre) for p in people.values()) / len(people)
    return run.need(reach > 4.2, f"{len(people)} villagers work {reach:.1f} m from the farm's centre on average (lined up along its wall: about 3.3)")


# --- keys of WoL's own DLL: market, free units, and the nursery's buttons -------------------------

def market_data(data):
    data.add_tech("UhcMpFreeSheep", "<Effect type ='Data' amount ='-10.00' subtype ='FreeHomeCityUnit' unittype ='Sheep' "
                                    "relativity ='Absolute'><Target type ='Player' /></Effect>")
    nursery(data, "<NurseryFactorInitial>8</NurseryFactorInitial>\r\n<NurseryFactorTrickle>0</NurseryFactorTrickle>\r\n"
                  '<NurseryFactorCommand factor="-4" unit="CrateofCoin" count="2">UhcSell</NurseryFactorCommand>', "autogatherer.tactics")


BUY = 'resourceMarket(-1, "food", 100.0, "gold")'
SELL = ["uiLookAtAndSelectUnit({id:Bank})", 'nurseryFactorCommand("UhcSell")']

MARKET = world({
    "market": ("{me}", "WOLMarketGreek", 1, 50, 140), "bank": ("{me}", "Bank", 1, 80, 150), "op_man": ("{op}", "Settler", 1, 150, 60),
}, *(f"at2=Grant Resources;PlayerID={p};ResName=gold;Amount=1000" for p in ("{me}", "{op}")), tech(45, "{me}", "UhcMpFreeSheep"))


def buys_with_a_greek_market(run):
    food, gold, other = gain(run, run.me, "food", 0), gain(run, run.me, "gold", 0), gain(run, run.op, "food", 0)
    return run.need(food >= 290 and gold < 900 and other < 20, f"three orders bought {food:.0f} food for {1000 - gold:.0f} gold; "
                                                              f"the player with no market got {other:.0f}")


def sheep_by_the_clock(run):
    n = len(run.units("Sheep", run.me))
    return run.need(1 <= n <= 6, f"{n} free sheep at 45 s of an effect of 10 every 2 minutes (whole steps give 10)")


def sells_twice(run):
    n = len(run.units("CrateofCoin", run.me))
    return run.need(n == 4, f"{n} crates from three orders of 2 (8 of 10 in stock, 4 each: the third is refused)")


# --- keys of WoL's own DLL: what one player sees --------------------------------------------------

DISPLAY_UHC = world({
    "monk": ("{me}", "WOLMonkKorean", 1, 60, 140), "goats": ("{me}", "ypGoatFat", 5, 85, 150), "sheep": ("{me}", "Sheep", 2, 90, 156),
    "flag": ("{me}", "Settler", 1, 60, 165), "op_man": ("{op}", "Settler", 1, 150, 60),
}, "at20=Damage Unit;SrcObject=@monk.0;DamageAmt=1000")


def hero_messages(run):
    run.seen(r"hook reached: explorerUnits hero name", "me")
    return "the name, and " + run.seen(r"hook reached: explorerUnits knockout message", "me")


def selects_the_fat_ones(run):
    line = run.seen(r"selectFattened: player \d+, \d+ fattened", "me")
    found, chosen = re.search(r"(\d+) fattened, (\d+) selected", line).groups()
    goats = ids_of(run, "ypGoatFat", run.me)
    moved = sum(apart(spot(run, g, "start"), spot(run, g) or (0, 0)) > 8 for g in goats)
    return run.need((found, chosen) == ("5", "5"), f"{chosen} of 5 fattened goats selected, the 2 sheep not; the move order after it took {moved} away")


CASES = [
    Case("economy-buildings", {"autoGatherScaleByContained": "", "unitResourceAuras": "", "linkedResource": "", "buildingGather": ""},
         BUILDINGS, {"autoGatherScaleByContained": scales_by_contained, "unitResourceAuras": sawmill_takes_trees,
                     "linkedResource": orchard_draws_the_mine, "buildingGather": market_gathers},
         data=buildings_data, secs=45, snaps=(20,)),
    Case("economy-idle", {"autoGatherFrom": "", "resourceGatherAuras": "", "deadReplacementAtZeroInventory": "",
                          "herdWalkAwayFix": "herdWalkAwayFix log"},
         IDLE, {"autoGatherFrom": idle_villagers_start, "resourceGatherAuras": mine_aura,
                "deadReplacementAtZeroInventory": turkey_after_the_meal, "herdWalkAwayFix": sheep_stay},
         data=idle_data, secs=88, snaps=(11, 50), civs=SAME_CIV,
         note="88 s: the sheep fatten (about 45 s), walk away and would walk 45 m back"),
    Case("economy-heal-faith", {"faithResource": "", "cratePriority": "cratePriority all Gold Wood Food",
                                "healNonIdle": "healNonIdle xpMedicineMan", "smartHealTargets": ""},
         HEAL_FAITH, {"faithResource": faith_gathered, "cratePriority": food_after_wood, "healNonIdle": healed_in_the_fight,
                      "smartHealTargets": worst_first},
         empty_crates=False, packs=("faith",), secs=50, snaps=(12, 30)),
    Case("economy-both-debt", {"gatherBoth": "", "resourceDebt": "resourceDebt Food", "nurseryFactor": "nurseryFactor log"},
         BOTH, {"gatherBoth": food_and_gold, "resourceDebt": below_zero, "nurseryFactor": nursery_grows},
         data=both_data, secs=45, snaps=(20,)),
    Case("economy-scout-overheal", {"autoScout": "autoScout log", "overhealHitpointBars": "overhealHitpointBars AbstractOverheal segment stat",
                                    "overhealSources": "", "overhealDecay": "", "workRateByAbstractType": ""},
         SCOUT, {"autoScout": scouts_until_stopped, "overhealHitpointBars": hitpoints_tech, "overhealSources": only_the_tagged_healer,
                 "overhealDecay": overheal_wears_off, "workRateByAbstractType": mining_techs},
         data=scout_data, secs=50, snaps=(22, 36), civs=SAME_CIV,
         orders=[(4, "me", ["uiLookAtAndSelectUnit({id:Envoy})", 'unitSetTactic("AutoScout")']),
                 (30, "me", ["uiLookAtAndSelectUnit({id:Envoy})", 'doCommandInSelected("Stop")'])],
         note="overhealHitpointBars here is its rule of the match: the Hitpoints techs of marked units"),
    Case("economy-display", {"showGatherRate": "showGatherRate log", "healHitpointBars": "healHitpointBars log", "incomeRates": "incomeRates log",
                             "overhealHitpointBars": "overhealHitpointBars AbstractOverheal segment stat log"},
         DISPLAY, {"showGatherRate": rate_on_the_panel, "healHitpointBars": bar_while_healed, "incomeRates": income_counted,
                   "overhealHitpointBars": bar_of_the_reference},
         data=display_data, secs=66, snaps=(25,), modes=("mixed", "on"),
         orders=[(12, "me", ["uiLookAtAndSelectUnit({id:Pikeman})"]), (30, "me", ["uiLookAtAndSelectUnit({id:Settler})"])],
         note="66 s: incomeRates writes its count once a minute"),
    Case("economy-farms", {"gatherFix": "", "nowalkfarm": "", "enableFarmAnim": "enableFarmAnim WOLPlantationIroquois",
                           "farmingRadius": "farmingRadius 1 12.0 12.0", "enableRectFarmAnim": "enableRectFarmAnim WOLFarmIroquois"},
         FARMS, {"gatherFix": rate_of_the_data, "nowalkfarm": farmers_keep_their_spot, "enableFarmAnim": spread_round_the_estate,
                 "farmingRadius": far_from_the_estate, "enableRectFarmAnim": in_the_rows},
         secs=50, snaps=(22, 36), setup="uhc"),
    Case("economy-market", {"marketUnits": "marketUnits WOLMarketGreek", "betterfreedynamicunit": "", "nurseryFactor": "nurseryFactor log"},
         MARKET, {"marketUnits": buys_with_a_greek_market, "betterfreedynamicunit": sheep_by_the_clock, "nurseryFactor": sells_twice},
         data=market_data, secs=65, snaps=(12,), setup="uhc",
         orders=[(6, "me", ["uiLookAtAndSelectUnit({id:WOLMarketGreek})", BUY, BUY, BUY]), (8, "op", [BUY]),
                 (14, "me", SELL), (18, "me", SELL), (22, "me", SELL)]),
    Case("economy-display-uhc", {"explorerUnits": "explorerUnits WOLMonkKorean 1 632054", "selectFattened": "selectFattened log"},
         DISPLAY_UHC, {"explorerUnits": hero_messages, "selectFattened": selects_the_fat_ones},
         secs=34, snaps=(8,), setup="uhc", modes=("mixed", "on"),
         orders=[(5, "me", ["uiLookAtAndSelectUnit({id:WOLMonkKorean})"]),
                 (11, "me", ["uhcSelectFattened()", ("wait", 0.5), "uiLookAtUnit({id:Settler})", ("wait", 0.3), pointer, "uiWorkAtPointer"])]),
    # Beside WoL's DLL their commands need InstallUiSyscallHook: the other syscall sites are WoL's.
    Case("economy-fattened-ext", {"selectFattened": "selectFattened log"}, DISPLAY_UHC, {"selectFattened": selects_the_fat_ones},
         secs=20, modes=("mixed", "on"), orders=[(11, "me", ["uhcSelectFattened()", ("wait", 0.5), "uiLookAtUnit({id:Settler})", ("wait", 0.3),
                                                            pointer, "uiWorkAtPointer"])]),
    Case("economy-nursery-ext", {"nurseryFactor": "nurseryFactor log"}, MARKET, {"nurseryFactor": sells_twice}, data=market_data, secs=40,
         orders=[(14, "me", SELL), (18, "me", SELL), (22, "me", SELL)]),
]
