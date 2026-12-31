"""Buildings, training, research and shipments: what a player orders in a building, and what the building then does.

The trained units cost one resource each and take no population (`trainee`), so that a stockpile tells what one key charged. A tech
that the map turns on, MpSetup, gives the stockpile and enables the units. `STOCK` of each resource is what it gives.
"""
import re

from mptest import REPO, Case

STOCK = 5000


# --- data -----------------------------------------------------------------------------------------

def effect(subtype, amount, target="Player", relativity="Absolute", **more):
    to = "<Target type ='Player' />" if target == "Player" else f"<Target type ='ProtoUnit'>{target}</Target>"
    extra = "".join(f" {name} ='{value}'" for name, value in more.items())
    return f"<Effect type ='Data' amount ='{amount:.2f}' subtype ='{subtype}'{extra} relativity ='{relativity}'>{to}</Effect>"


def setup(d, *effects, enable=()):
    d.add_tech("MpSetup", "".join([effect("Resource", STOCK, resource=r) for r in ("Food", "Wood", "Gold")]
                                  + [effect("Enable", 1, proto) for proto in enable] + list(effects)))


def cost(resource, amount):
    return f'<Cost resourcetype="{resource}">{amount}</Cost>'


OLD_COST = r"<Cost [^>]*>[^<]*</Cost>"


def trainee(d, proto, seconds, resource, amount=100, add="", **values):
    d.unit(proto, drop=[OLD_COST], add=cost(resource, amount) + add, **{"TrainPoints": seconds, "AllowedAge": 0, "PopulationCount": 0, **values})


def research_tech(d, name, price, seconds, marker=0):
    """A tech that any building with its <Tech> row can research from the start; done, it pays `marker` Trade."""
    text, enc = d.read("data/techtreey.xml")
    paid = "".join(f"<Cost resourcetype ='{r}'>{n:.4f}</Cost>\r\n" for r, n in price.items())
    xml = (f"<Tech name ='{name}' type ='Normal'>\r\n<DisplayNameID>23389</DisplayNameID>\r\n{paid}"
           f"<ResearchPoints>{seconds:.4f}</ResearchPoints>\r\n<Status>OBTAINABLE</Status>\r\n"
           f"<Icon>WoL\\ui\\techs\\euros\\optics</Icon>\r\n<Effects>{effect('Resource', marker, resource='Trade')}</Effects>\r\n</Tech>\r\n")
    i = text.rindex("</TechTree>")
    d.write("data/techtreey.xml", text[:i] + xml + text[i:], enc)


def tech_rows(*names, page=1):
    return "".join(f'<Tech column="{i}" page="{page}" row="1">{name}</Tech>' for i, name in enumerate(names))


def civ_tag(d, civ, xml):
    d.civ(civ, lambda b: b.replace("</civ>", xml + "\r\n</civ>"))


# --- orders ---------------------------------------------------------------------------------------

def train(building, proto, clicks=1):
    """`clicks` clicks on the unit's button; `building` as in {id:...}."""
    return [f"uiLookAtAndSelectUnit({{id:{building}}})"] + [f'trainInSelected("{proto}", 1)'] * clicks + [("wait", .3)]


def research(unit, *techs):
    """What the button of a tech runs, in the unit's own copy."""
    def order(run, copy):
        ids = copy.tb.tech_indices(copy.bed)
        return [f"researchByID({ids[t.lower()]}, {{id:{unit}}}, {copy.player})" for t in techs]
    return order


def command_number(copy, command):
    """The number the running game gave to a command of protounitcommands.xml, found by its tech: it is not its place in the file."""
    def data(name):
        return re.sub(r"<!--.*?-->", "", (copy.bed / "data" / name).read_text(encoding="utf-8", errors="replace"), flags=re.S)
    tech = re.search(rf"<name>{command}</name>.*?<associatedtech>([^<]+)", data("protounitcommands.xml"), re.S)[1]
    techs = [t.lower() for t in re.findall(r"<Tech name\s*=\s*'([^']+)'", data("techtreey.xml"))]
    proc = copy.tb.process()
    db = proc.u32(proc.u32(0xC66234) + 0x140)
    records, count = proc.u32(db + 0x2968), proc.u32(db + 0x296C)
    return next(i for i in range(count) if proc.u32(records + 0x4C * i + 0x20) == techs.index(tech.lower()))


def levy(command, *buildings):
    """What a levy's button runs, with all those buildings selected."""
    def order(run, copy):
        select = copy.tb.select_commands([f"{{id:{b}}}" for b in buildings])
        return [*select, ("wait", .5), f"commandResearch({command_number(copy, command)}, {{id:{buildings[0]}}})"]
    return order


def delete(unit):
    # Not uiDeleteSelectedUnit: from the console it reads the interface before it is there and crashes at 0x7E51C8.
    return [f"uiLookAtAndSelectUnit({{id:{unit}}})", "uiDeleteAllSelectedUnits()", ("wait", .3)]


def build(builder, proto, *points, look=None):
    """The builder takes the building from its panel and clicks, at so many pixels from the unit in the middle of the view (about 25 a
    metre; right is +x -z, up is +x +z)."""
    clicks = [step for dx, dy in points for step in (("click", 958 + dx, 568 + dy), ("wait", .4))]
    return [f"uiLookAtAndSelectUnit({{id:{builder}}})", f"uiLookAtUnit({{id:{look or builder}}})", f'tis("{proto}")', ("wait", .6), *clicks]


def picture(name):
    """A picture of the ordering copy, beside the results: what the click found."""
    def order(run, copy):
        copy.shot(run.folder / f"{name}.png")
        return []
    return order


# --- checks ---------------------------------------------------------------------------------------

def spent(run, resource, snap=-1):
    """What "me" paid of a resource since MpSetup gave it."""
    # In tens: the villagers empty the crates of the start, which hold 1 each (Data.empty_crates).
    return round((max(run.res(run.me, resource, "start"), STOCK) - run.res(run.me, resource, snap)) / 10) * 10


def count(run, proto, snap=-1, player=None):
    return len(run.units(proto, player or run.me, snap))


def near(run, proto, player, point, metres, snap=-1):
    return sum((u[4] - point[0]) ** 2 + (u[6] - point[1]) ** 2 < metres ** 2 for u in run.units(proto, player, snap))


def built(run, proto, snap=-1):
    found = run.units(proto, run.me, snap)
    return len(found), round(found[0][3]) if found else 0


# --- 1. training ----------------------------------------------------------------------------------

def train_data(d):
    trainee(d, "WOLLandwehr", 10, "Food", add="<TrainBatchSize>2</TrainBatchSize>")
    trainee(d, "Skirmisher", 30, "Food")
    trainee(d, "WOLRanger", 6, "Food", add="<DoNotQueue/>")
    trainee(d, "WOLLineInfantry", 8, "Wood", add="<TrainTimeIncrease>100</TrainTimeIncrease>")
    trainee(d, "WOLFreischarler", 5, "Wood", add='<SharedBuildLimitUnitType weight="2">Hajduk</SharedBuildLimitUnitType>', BuildLimit=4)
    trainee(d, "Halberdier", 5, "Gold", CostEscalation="1.01")
    d.unit("Settler", TrainPoints=1)  # the Ottomans' starting tech adds 21
    setup(d, effect("CostEscalation", 1.5, "Halberdier", "Assign"),
          enable=("WOLLandwehr", "Skirmisher", "WOLRanger", "WOLLineInfantry", "WOLFreischarler", "Halberdier"))


def batch(run):
    first, last = count(run, "WOLLandwehr", 0), count(run, "WOLLandwehr")
    return run.need(first == 2 and last == 5, f"five clicks: {first} Landwehr out at 19 s, {last} at the end")


def not_queued(run):
    ranger, before = count(run, "WOLRanger", 0), count(run, "Skirmisher", 0)
    return run.need(ranger == 1 and before == 0, f"at 19 s the Ranger, queued second, is {'out' if ranger else 'waiting'}; "
                                                 f"{before} of the Skirmisher queued first")


def slower(run):
    first, last = count(run, "WOLLineInfantry", 0), count(run, "WOLLineInfantry")
    return run.need(first == 2 and last == 3, f"8 s of training with 2 alive: {first} at 19 s, {last} at the end")


def shared_limit(run):
    n = count(run, "WOLFreischarler")
    return run.need(n == 2, f"{n} of 4 trained with a limit of 4 and a Hajduk that counts 2")


def escalation(run):
    paid = spent(run, "gold")
    return run.need(210 <= paid <= 240, f"{paid} gold for a Halberdier of 100 with 2 alive (100 x 1.5 x 1.5 = 225)")


def maintain(run):
    start, held, freed = (count(run, "Settler", s, run.op) for s in ("start", 1, -1))
    log = run.logs("maintainWaitForPop: unit")
    return run.need(held > start, f"the Ottoman Settlers: {start} at the start, {held} at 34 s (room since 28 s), {freed} at the end; "
                                  f"log: {[len(x) for x in log]} lines")


# --- 2. blocks and rates --------------------------------------------------------------------------

# By type: <modifyprotoid> never reached a proto that comes after the aura's own in protoy.xml, as the Barracks does.
AURA = "\r\n\t\t".join((
    "<type>AutoRangedModify</type>", "<active>1</active>", "<maxrange>16</maxrange>", "<persistent>1</persistent>",
    "<modifyabstracttype>Building</modifyabstracttype>", "<modifytype>BuildingWorkRate</modifytype>", "<modifymultiplier>3.0</modifymultiplier>"))


def blocks_data(d):
    trainee(d, "Settler", 4, "Food")
    trainee(d, "WOLLineInfantry", 4, "Food")
    trainee(d, "Pikeman", 4, "Wood", PopulationCount=1)  # a block of units that take no population is refused
    trainee(d, "Hussar", 40, "Gold")
    trainee(d, "WOLRanger", 30, "Gold")  # it takes none and has the tag too: one by one
    d.unit("Halberdier", PopulationCount=0)
    d.unit("Outpost", add='<GarrisonConvertTo from="Settler" delay="3">Halberdier</GarrisonConvertTo>')
    civ_tag(d, "British", """
<roundrobinblocktrain>
<building>AbstractTownCenter</building>
<multipleblockunit>Settler</multipleblockunit>
<units><unit count="4">Settler</unit><unit>WOLLineInfantry</unit></units>
</roundrobinblocktrain>
<increasingblocktrain step="1" timediscount="2"><building>Barracks</building><unit>Pikeman</unit></increasingblocktrain>
<increasingblocktrain step="1" timediscount="2"><building>Barracks</building><unit>WOLRanger</unit></increasingblocktrain>
<NotDeleteable>House</NotDeleteable>""")
    d.add_action("explorer.tactics", "UhcBwrAura", AURA)
    d.add_tech("MpFastStable", effect("BuildingWorkRate", 4, "Stable", "BasePercent"))
    setup(d, enable=("WOLLineInfantry", "Pikeman", "Hussar", "WOLRanger"))


def round_robin(run):
    settlers, line = count(run, "Settler") - count(run, "Settler", "start"), count(run, "WOLLineInfantry")
    # Two of the Settlers of the start turn into Halberdiers in the Outpost, when garrisonConvert works.
    settlers += count(run, "Halberdier")
    return run.need(line == 1 and settlers == 5, f"six clicks on the Settler: {settlers} Settlers and {line} Line Infantry")


def bigger_blocks(run):
    n, paid = count(run, "Pikeman"), spent(run, "wood")
    free = count(run, "WOLRanger")
    return run.need(n == 6 and abs(paid - 600) < 9 and free == 2,
                    f"three clicks on the Pikeman: {n} trained, {paid} wood; two on the Ranger, which takes no population: {free}")


def live_rate(run):
    n = count(run, "Hussar", 0)
    return run.need(n == 1, f"{n} Hussar at 26 s, of 40 s of training, with the Stable at x4 since 8 s")


def rate_aura(run):
    n = count(run, "WOLRanger", 0)
    return run.need(n >= 1, f"{n} Ranger(s) at 26 s, of 30 s of training, with the Explorer's x3 aura")


def kept(run):
    house, market = count(run, "House"), count(run, "Market")
    return run.need(house == 1 and market == 0, f"both deleted by their owner: {house} House (marked), {market} Market left")


def converted(run):
    n = count(run, "Halberdier")
    return run.need(n == 2, f"{n} of the 2 Settlers sent into the Outpost are Halberdiers")


# --- 3. research ----------------------------------------------------------------------------------
# Every tech pays its own power of ten in Trade when it is done, so one number says which ones were researched.

def research_data(d):
    for name, price, seconds, marker in (("MpFreeA", {"Wood": 300}, 5, 0), ("MpFreeB", {"Wood": 300}, 5, 0),
                                         ("MpGrantA", {"Gold": 300}, 5, 0), ("MpGrantB", {"Gold": 300}, 5, 0),
                                         ("MpShipA", {"Ships": 1}, 5, 1), ("MpShipB", {"Ships": 1}, 5, 10),
                                         ("MpWalkA", {"Food": 200}, 25, 100), ("MpWalkB", {"Food": 200}, 25, 1000)):
        research_tech(d, name, price, seconds, marker)
    d.tech("HCNativeLore", effect("Resource", 10000, resource="Trade"))
    d.block("data/techtreey.xml", r"<Tech name\s*=\s*'HCNativeLore'[^>]*>", "</Tech>",
            lambda b: re.sub(r"<ResearchPoints>[^<]*<", "<ResearchPoints>10.0000<", b))
    d.unit("Market", add=tech_rows("MpFreeA", "MpFreeB"))
    d.unit("Church", add="<ResearchGrantInterval>12</ResearchGrantInterval><ResearchGrantMax>1</ResearchGrantMax>"
                         "<ResearchGrantCost>0</ResearchGrantCost><ResearchGrantScope>self</ResearchGrantScope>"
                         + tech_rows("MpGrantA", "MpGrantB"))
    d.unit("MapucheWarchief", add=tech_rows("MpShipA", "MpShipB"))
    d.unit("MapucheShaman", add=tech_rows("MpWalkA"), types=["ResearchOnTheMove"])
    d.unit("MapucheWiseWoman", add=tech_rows("MpWalkB", "HCNativeLore"))
    civ_tag(d, "British", "<ShipTechLimit>1</ShipTechLimit>")
    setup(d, effect("Resource", 3, resource="Ships"), effect("NextResearchIsFree", 1, "Market"),
          "<Effect type ='TechStatus' status ='obtainable'>HCNativeLore</Effect>")


def done(run, player, marker):
    return round((run.res(player, "trade") - run.res(player, "trade", "start")) / marker) % 10 == 1


def next_free(run):
    paid = spent(run, "wood")
    return run.need(paid == 300, f"two researches of 300 wood in the Market: {paid} wood paid")


def grants(run):
    paid = spent(run, "gold")
    return run.need(paid == 300, f"two researches of 300 gold in the Church, one point: {paid} gold paid")


def ship_limit(run):
    a, b = done(run, run.me, 1), done(run, run.me, 10)
    return run.need(a and not b, f"limit of 1 shipment tech: first {'done' if a else 'not done'}, second {'done' if b else 'refused'}; "
                                 f"{run.res(run.me, 'ships'):g} Ships left")


def card_in_unit(run):
    yes = done(run, run.op, 10000)
    return run.need(yes, f"HCNativeLore ordered at a Wise Woman: {'done' if yes else 'not done'}; {run.res(run.op, 'ships'):g} Ships left")


def walks(run):
    def moved(proto):
        a, b = run.units(proto, run.me, "start")[0], run.units(proto, run.me, 0)[0]
        return ((a[4] - b[4]) ** 2 + (a[6] - b[6]) ** 2) ** .5
    marked, plain = moved("MapucheShaman"), moved("MapucheWiseWoman")
    run.need(done(run, run.me, 100), "the Shaman's research was not finished")
    return run.need(marked > 8 and plain < 2, f"both ordered 17 m away while they research: the marked Shaman walked {marked:.1f} m, "
                                              f"the Wise Woman {plain:.1f} m; both researches went on")


# --- 4. foundations placed by a player ------------------------------------------------------------

def place_data(d):
    d.unit("House", drop=[OLD_COST], add=cost("Food", 100), BuildPoints=4)
    d.unit("Outpost", drop=[OLD_COST], add=cost("Wood", 100), BuildPoints=15, Lifespan=10)
    d.unit("WOLTorp", drop=[OLD_COST], add=cost("Wood", 100) + "<AnnexOf>Barracks</AnnexOf><AnnexRange>12</AnnexRange>",
           BuildPoints=4, AllowedAge=0, PlacementFile="mpannex.xml")
    d.unit("Settler", add='<Train column="0" page="9" row="1">WOLTorp</Train>')
    # WoL's annexTorp.xml wants the Torp 4 m from the Barracks, too near for one that faces it.
    d.write("data/placementrules/mpannex.xml", '<?xml version="1.0" encoding="utf-8"?>\r\n<placementrules>\r\n'
            '<distanceatmostfromtype player="own" foundation="any" distance="12" errorstringid="77517">Barracks</distanceatmostfromtype>\r\n'
            '</placementrules>\r\n')
    d.unit("gwBarbedWireConnector", flags=["wallBuild"], AllowedAge=0,
           add="".join(f'<WallPiece type="{t}">gwBarbedWire</WallPiece>' for t in ("Straight5", "Straight2", "Gate")))
    d.unit("gwBarbedWire", drop=[OLD_COST], add=cost("Wood", 10), flags=["wallBuild"], PlacementFile="wall.xml", AllowedAge=0)
    setup(d, effect("NextBuildIsFree", 1, unittype="House"), enable=("WOLTorp", "gwBarbedWireConnector", "gwBarbedWire"))


def free_build(run):
    n, paid = count(run, "House"), spent(run, "food")
    return run.need(n == 2 and paid == 100, f"{n} Houses of 100 food placed, {paid} food paid")


def late_lifespan(run):
    a, b = built(run, "Outpost", 0), built(run, "Outpost")
    return run.need(a[0] == 1 and b[0] == 0, f"an Outpost of 15 s of building and 10 s of life: {a[0]} at 29 s ({a[1]} HP), {b[0]} at the end")


def annex(run):
    a, b, barracks = count(run, "WOLTorp", 0), count(run, "WOLTorp"), count(run, "Barracks")
    return run.need(a == 1 and barracks == 0 and b == 0, f"{a} Torp built beside the Barracks, {b} after it fell ({barracks} Barracks left)")


def wire(run):
    pieces, stone = count(run, "gwBarbedWire"), count(run, "WallStraight5") + count(run, "WallStraight2")
    return run.need(pieces and not stone, f"a line between two clicks: {pieces} pieces of barbed wire, {stone} of the civ's wall")


# --- 5. shipments and levies ----------------------------------------------------------------------

def shipment_data(d):
    d.unit("NatMercHolcanSpearman", BuildLimit=4)
    d.unit("Hussar", PopulationCount=0)
    d.unit("WoLFiremen", PopulationCount=0)
    d.add_tech("MpHolcans", effect("FreeHomeCityUnitIfTechObtainable", 9, unittype="NatMercHolcanSpearman", tech="AAUniversalStartingTechs"),
               "<Flag>HomeCity</Flag>\r\n<Flag>YPIgnorePopCostBuildLimitFreeHCUnitIfTechObtainable</Flag>\r\n")
    d.add_tech("MpHussars", effect("FreeHomeCityUnit", 5, unittype="Hussar"))
    d.block("data/techtreey.xml", r"<Tech name\s*=\s*'FiremenGER'[^>]*>", "</Tech>",
            lambda b: b.replace("<Effects", "<Flag>ResearchInAllSelected</Flag>\r\n<Effects", 1))
    setup(d)


def over_limit(run):
    n = count(run, "NatMercHolcanSpearman", 0)
    return run.need(n == 12, f"{n} Holcans with a limit of 4: 3 on the map and a card of 9")


def all_houses(run):
    n, paid = count(run, "WoLFiremen", 0), spent(run, "food")
    return run.need(n == 9 and paid == 180, f"{n} Firemen, {paid} food paid, from one order with three houses selected")


def no_center(run):
    n, there = count(run, "Hussar"), near(run, "Hussar", run.me, (48, 104), 16)
    centers = count(run, "TownCenter")
    return run.need(centers == 0 and there == 5, f"{n} of 5 Hussars arrived, {there} beside the Market, with {centers} Town Centers")


# --- 6. daimyos beside the enemy ------------------------------------------------------------------

STABLE, FIRST, FREE = (66, 90), (66, 30), (36, 60)  # the three Daimyos, in metres


def daimyo_data(d):
    trainee(d, "Kihei", 8, "Food")
    setup(d, enable=("Kihei",))


def held(run):
    a, free, after = near(run, "Kihei", run.me, STABLE, 15, 0), near(run, "Kihei", run.me, FREE, 15, 0), near(run, "Kihei", run.me, STABLE, 15)
    return run.need(a == 0 and free == 1 and after == 1, f"at 24 s {a} Kihei from the Daimyo by the enemy Stable and {free} from the one far away; "
                                                         f"{after} once the Stable fell")


def new_first(run):
    n, free, end = near(run, "Kihei", run.me, FIRST, 15, 0), near(run, "Kihei", run.me, FREE, 15, 0), near(run, "Kihei", run.me, FIRST, 15)
    return run.need(n == 0 and free == 1 and end == 0, f"{n} and {end} Kihei, at 24 s and at the end, by the enemy Market that took the place of "
                                                       f"the dead first Town Center; {free} far away")


# --- 7. a price that changes ----------------------------------------------------------------------

def random_cost_data(d):
    trainee(d, "Pikeman", 2, "Gold", 60, add='<RandomCost resourcetype="Gold" min="40" max="90"/>')
    setup(d, enable=("Pikeman",))


def random_cost(run):
    seeds = [re.findall(r"new game: seed (\w+)", "\n".join(x)) for x in run.logs("new game: seed")]
    n, paid = count(run, "Pikeman"), spent(run, "gold")
    prices = [re.findall(r"paid (\d+) Gold", "\n".join(x))[-8:] for x in run.logs("randomCost: player")]
    # the sum may be 480 by chance: then the prices one by one tell
    run.need((n == 8 or len(prices[0]) == 8) and (paid != 480 or len(set(prices[0])) > 1), f"{n} Pikemen for {paid} gold (480 at the price of the data)")
    return run.need(seeds[0] and seeds[0] == seeds[1] and prices[0] == prices[1],
                    f"{n} Pikemen for {paid} gold, one by one {prices[0]} in both copies; the seeds of the two copies: {seeds}")


# --- 8. a Trading Post on a socket ----------------------------------------------------------------

def socket_data(d):
    d.unit("TradingPost", BuildPoints=5)
    setup(d)


def on_socket(run, copy):
    socket = next(u for u, (proto, player, *_) in copy.state()["units"].items() if proto == "SocketCaribs")
    return ["uiLookAtAndSelectUnit({id:Settler})", f"uiLookAtUnit({socket})", 'tis("TradingPost")', ("wait", .6),
            *(step for x, y in ((958, 600), (958, 640), (920, 580)) for step in (("click", x, y), ("wait", .4)))]  # the socket's middle is not the unit's


def socket(run):
    n = count(run, "TradingPost")
    return run.need(all(run.logs("gaiaSocketsOnly: applied")), "applied in both copies and in step; the effect NOT SEEN: no order reaches the check "
                    f"(the interface refuses the place first), and {n} Trading Posts were built on Gaia's socket")


# --- 9. what only one player sees -----------------------------------------------------------------

BUTTONS = ("WOLRanger WOLFlankeur Escopetero Volunteer WOLBrenero WOLFriskytte Hajduk Pikeman WOLFreischarler Ordenanca WOLPardo "
           "WOLScytheman WOLPicket WOLLineInfantry Janissary WOLLandsoldat Redcoat Conscripto ARGPatricio Civico WOLRegular Halberdier Rodelero "
           "Longbowman Musketeer Grenadier Skirmisher Strelet Crossbowman Cassador Ruyter Cuirassier Dragoon").split()


def hud_data(d):
    d.unit("House", PopulationCount=20)
    for arrow in ("next", "back"):  # the release ships them: without them the key has no pages
        rel = f"art/ui/uhc/pages/{arrow}.ddt"
        d.copy.keep(rel)
        (d.bed / rel).parent.mkdir(parents=True, exist_ok=True)
        (d.bed / rel).write_bytes((REPO / "tools" / "pages" / f"{arrow}.ddt").read_bytes())
    d.unit("Redcoat", PopulationCount=0, TrainPoints=3)
    d.unit("Stable", add="".join(f'<Train column="{i % 6}" page="{i // 6}" row="0">{p}</Train>' for i, p in enumerate(BUTTONS)))
    setup(d, *(effect("AllowedAge", -1, p) for p in BUTTONS), enable=[*BUTTONS, "House"])  # the Russians have another house


def seen(run, pattern):
    """The last such line of the log, in every copy that has the keys: me's alone in mode mixed."""
    found = run.logs(pattern)
    if run.mode == "mixed":
        found = [found[run.me - 1]]
    run.need(all(found), f"no line {pattern!r} in the log of a copy with the key")
    return found[0][-1].strip()


def levy_text(run):
    n = count(run, "Landowner")
    run.need(n == 1, f"the levy brought {n} Landowners")
    return f"{n} Landowner; {seen(run, 'levyMessages: player .* called a levy')}"


def no_room(run):
    n, paid = count(run, "House"), spent(run, "wood")
    run.need(n == 0 and paid <= 0, f"{n} Houses, {paid} wood paid: it was not refused")
    line = run.logs("popCapBuildMessage no room")[run.me - 1]  # only the copy that ordered it is sure to get here
    return run.need(line, f"no House and nothing paid; the refusal at the population cap: {line[-1].strip() if line else 'not reached'}")


def pages(run):
    n = count(run, "Redcoat")
    run.need(n == 1, f"{n} Redcoats trained from the paged Stable")
    line = run.logs("commandPages: .*, page 2 of ")[run.me - 1]
    return run.need(line, f"{n} Redcoat trained from the Stable; its second page: {line[-1].strip() if line else 'never shown'}")


# --- 10. our DLL in the place of WoL's ------------------------------------------------------------

def own_data(d):
    trainee(d, "WOLTotenkopfHussar", 10, "Food")
    setup(d, effect("Hitpoints", 500, "AbstractWoLInfantry"))


def one_by_one(run):
    first, last = count(run, "WOLTotenkopfHussar", 1), count(run, "WOLTotenkopfHussar")
    return run.need(first == 1 and last >= 2, f"three clicks: {first} Totenkopf at 21 s, {last} at the end")


def walls_repaired(run):
    before, after = (round(sum(u[3] for u in run.units("WallStraight5", run.me, s))) for s in (0, -1))
    return run.need(after > before + 300, f"two walls of 1500 HP hit for 900: {before} HP together at 6 s, {after} at the end")


def wol_types(run):
    hp = run.hp("Pikeman", run.me)
    return run.need(hp > 600, f"a Pikeman of 130 HP has {hp:g} after +500 for AbstractWoLInfantry")


CASES = [
    Case("buildings-train",
         {"trainBatchSize": "trainBatchSize log", "doNotQueue": "doNotQueue log", "trainTimeIncrease": "trainTimeIncrease log",
          "sharedBuildLimit": "sharedBuildLimit log", "costEscalationTechs": "costEscalationTechs log",
          "maintainWaitForPop": "maintainWaitForPop TownCenter log"},
         ["size=120", "p{me}=Barracks*1@0.2,0.8", "p{me}=Barracks*1@0.32,0.68", "p{me}=Barracks*1@0.44,0.56", "p{me}=Barracks*1@0.56,0.44",
          "p{me}=Barracks*1@0.68,0.32", "p{me}=WOLLineInfantry*2@0.5,0.62", "p{me}=Hajduk*1@0.62,0.5", "p{me}=Halberdier*2@0.74,0.38",
          "p{op}=Pikeman*8@0.5,0.92", "tech{me}=MpSetup", "at28=Kill;SrcObject=g8"],
         {"trainBatchSize": batch, "doNotQueue": not_queued, "trainTimeIncrease": slower, "sharedBuildLimit": shared_limit,
          "costEscalationTechs": escalation, "maintainWaitForPop": maintain},
         data=train_data,
         orders=[(3, "me", [*train("Barracks:0", "WOLLandwehr", 5), *train("Barracks:1", "Skirmisher"), *train("Barracks:1", "WOLRanger"),
                            *train("Barracks:2", "WOLLineInfantry"), *train("Barracks:3", "WOLFreischarler", 4),
                            *train("Barracks:4", "Halberdier")])],
         secs=48, snaps=(19, 34), civs=("Germans", "Ottomans"),
         note="maintainWaitForPop is on the Ottomans' Town Center: 6 Settlers and 8 Pikemen for 10 of population, so the Settler that is "
              "finished at about 22 s has no room; the Pikemen die at 28 s and it comes out. Without the key the next one is at 44 s."),

    Case("buildings-blocks",
         {"roundRobinTrain": "roundRobinTrain log", "increasingTrainBlocks": "increasingTrainBlocks log",
          "liveBuildingWorkRate": "liveBuildingWorkRate log", "buildingWorkRateAuras": "buildingWorkRateAuras log",
          "civNotDeleteable": "civNotDeleteable log", "garrisonConvert": "garrisonConvert log"},
         ["size=120", "p{me}=Barracks*1@0.2,0.8", "p{me}=Barracks*1@0.32,0.68", "p{me}=Explorer*1@0.35,0.73", "p{me}=Stable*1@0.44,0.56",
          "p{me}=Outpost*1@0.56,0.44", "p{me}=Settler*2@0.61,0.49", "p{me}=House*1@0.68,0.32", "p{me}=Market*1@0.8,0.22",
          "tech{me}=MpSetup", "at3=Unit Garrison;SrcObject=g5;DstObject=g4.0", "at8=Set Tech Status;PlayerID={me};TechID=tech:MpFastStable;Status=2"],
         {"roundRobinTrain": round_robin, "increasingTrainBlocks": bigger_blocks, "liveBuildingWorkRate": live_rate,
          "buildingWorkRateAuras": rate_aura, "civNotDeleteable": kept, "garrisonConvert": converted},
         data=blocks_data,
         orders=[(3, "me", [*train("Stable", "Hussar"), *train("Barracks:1", "WOLRanger", 2), *train("Barracks:0", "Pikeman", 3),
                            *train("TownCenter", "Settler", 6)]),
                 (8, "me", [*delete("House"), *delete("Market")])],
         secs=40, snaps=(26,)),

    Case("buildings-research",
         {"nextResearchFree": "nextResearchFree log", "researchGrants": "researchGrants log", "shipTechLimit": "shipTechLimit log",
          "homeCityTechsInUnits": "homeCityTechsInUnits log", "researchOnTheMove": "researchOnTheMove log"},
         ["size=120", "p{me}=Market*1@0.24,0.76", "p{me}=Church*1@0.36,0.64", "p{me}=MapucheWarchief*1@0.48,0.52",
          "p{me}=MapucheShaman*1@0.58,0.42", "p{me}=MapucheWiseWoman*1@0.68,0.32", "p{op}=MapucheWiseWoman*1@0.5,0.9",
          "tech{me}=MpSetup", "tech{op}=MpSetup",
          "at9=Move To Point;SrcObject=g3;DstPoint=pt:0.68,0.52;AttackMove=false;Run=false",
          "at9=Move To Point;SrcObject=g4;DstPoint=pt:0.78,0.42;AttackMove=false;Run=false"],
         {"nextResearchFree": next_free, "researchGrants": grants, "shipTechLimit": ship_limit, "homeCityTechsInUnits": card_in_unit,
          "researchOnTheMove": walks},
         data=research_data,
         orders=[(3, "me", [research("MapucheShaman", "MpWalkA"), research("MapucheWiseWoman", "MpWalkB"), research("Market", "MpFreeA"),
                            research("MapucheWarchief", "MpShipA")]),
                 (4, "op", [research("MapucheWiseWoman", "HCNativeLore")]),
                 (11, "me", [research("Market", "MpFreeB"), research("MapucheWarchief", "MpShipB")]),
                 (15, "me", [research("Church", "MpGrantA")]),
                 (18, "me", [research("Church", "MpGrantB")])],
         secs=42, snaps=(21,), civs=("British", "British"),
         note="the card's tech is ordered by the other player, so that it does not count in me's limit of 1. The Church has its only point at "
              "12 s and the next one at 24 s."),

    Case("buildings-place",
         {"nextBuildFree": "nextBuildFree noicon log", "lifespanAfterConstruction": "lifespanAfterConstruction Outpost log",
          "annexFacing": "annexFacing log", "customWalls": "customWalls log"},
         ["size=160", "p{me}=TownCenter*1@0.1,0.5", "p{op}=TownCenter*1@0.93,0.5", "p{me}=Barracks*1@0.4,0.3", "p{me}=Settler*1@0.3,0.62",
          "p{me}=Settler*1@0.4,0.75", "p{me}=Settler*1@0.4,0.36", "p{me}=gwMilitaryPioneer*2@0.25,0.32", "p{me}=Envoy*1@0.52,0.28", "tech{me}=MpSetup",
          "at1=Unforbid and Enable Unit;PlayerID={me};ProtoUnit=gwBarbedWireConnector",
          "at1=Unforbid and Enable Unit;PlayerID={me};ProtoUnit=gwBarbedWire", "at34=Kill;SrcObject=g2"],
         {"nextBuildFree": free_build, "lifespanAfterConstruction": late_lifespan, "annexFacing": annex, "customWalls": wire},
         data=place_data,
         orders=[(3, "me", build("Settler:0", "House", (270, 0))),
                 (6, "me", build("Settler:1", "Outpost", (200, 0))),
                 (9, "me", [*build("Settler:2", "WOLTorp", look="Barracks"), picture("ghost-1"), ("click", 1228, 568), ("wait", 1), picture("ghost-2")]),
                 (12, "me", build("Settler:0", "House", (-270, 0))),
                 (15, "me", build("gwMilitaryPioneer", "gwBarbedWireConnector", (170, -150), (170, 170)))],
         secs=44, snaps=(29,), civs=("French", "British"), bare=True,
         note="160 m, for the rule that keeps every building 65 m from an enemy's first Town Center. The French start with other villagers, so "
              "the Settlers are the case's. Only the second click of a wall gives the order."),

    Case("buildings-shipments",
         {"hcShipmentPointFallback": "hcShipmentPointFallback Market",
          "ifTechObtainableOverLimit": "ifTechObtainableOverLimit AAUniversalStartingTechs log",
          "researchInAllSelected": "researchInAllSelected log"},
         ["size=160", "p{me}=TownCenter*1@0.15,0.5", "p{op}=TownCenter*1@0.85,0.5", "p{me}=Market*1@0.3,0.65",
          "p{me}=GermanHouse*1@0.26,0.34", "p{me}=GermanHouse*1@0.34,0.34", "p{me}=GermanHouse*1@0.42,0.34",
          "p{me}=NatMercHolcanSpearman*3@0.5,0.75", "tech{me}=MpSetup", "tech{me}=FiremenGER",
          "at4=Set Tech Status;PlayerID={me};TechID=tech:MpHolcans;Status=2", "at20=Kill;SrcObject=g0",
          "at24=Set Tech Status;PlayerID={me};TechID=tech:MpHussars;Status=2"],
         {"hcShipmentPointFallback": no_center, "ifTechObtainableOverLimit": over_limit, "researchInAllSelected": all_houses},
         data=shipment_data,
         orders=[(4, "me", [levy("FiremenGER", "GermanHouse:0", "GermanHouse:1", "GermanHouse:2")])],
         secs=32, snaps=(17,), civs=("Germans", "French"), bare=True,
         note="160 m, for the 65 m between a building and an enemy's first Town Center. No card is sent: a trigger turns on a tech with the card's effect, which the game delivers at the same shipment point. The home "
              "cities of the copies have no deck."),

    Case("buildings-daimyo",
         {"noTrainNearEnemyTC": "noTrainNearEnemyTC 40 near Stable near FirstTC log", "startingTC": "startingTC Market log"},
         ["size=120", "p{op}=TownCenter*1@0.88,0.5", "p{me}=TownCenter*1@0.12,0.5", "p{op}=Stable*1@0.75,0.85",
          "p{me}=ypDaimyoKiyomasa*1@0.55,0.75", "p{me}=ypDaimyoKiyomasa*1@0.55,0.25", "p{me}=ypDaimyoKiyomasa*1@0.3,0.5", "tech{me}=MpSetup",
          "at2=Kill;SrcObject=g0", "at4=Unit Create;PlayerID={op};ProtoName=Market;ScenName=mpmarket;Location=pt:0.75,0.15;Heading=0",
          "at26=Kill;SrcObject=g2"],
         {"noTrainNearEnemyTC": held, "startingTC": new_first},
         data=daimyo_data,
         orders=[(7, "me", [step for k in range(3) for step in train(f"ypDaimyoKiyomasa:{k}", "Kihei")])],
         secs=42, snaps=(24,), civs=("Japanese", "British"), bare=True),

    Case("buildings-random-cost", {"randomCost": "randomCost log"},
         ["size=120", "p{me}=Barracks*1@0.4,0.6", "tech{me}=MpSetup"], {"randomCost": random_cost},
         data=random_cost_data, orders=[(3 + 2 * k, "me", train("Barracks", "Pikeman")) for k in range(8)], secs=26,
         note="alone: a seed that differs between the two games changes what each one charges, and that is out of sync."),

    Case("buildings-sockets", {"gaiaSocketsOnly": "gaiaSocketsOnly log"},
         ["size=120", "p{me}=TownCenter*1@0.15,0.5", "p{op}=TownCenter*1@0.85,0.5", "p{me}=Settler*1@0.3,0.62", "p0=SocketCaribs*1@0.36,0.68",
          "tech{me}=MpSetup"],
         {"gaiaSocketsOnly": socket}, data=socket_data, orders=[(3, "me", [on_socket]), (4, "me", [picture("ghost")])], secs=25, civs=("French", "British"), bare=True,
         note="only that it applies and stays in step: no order is known that puts a building on a player's socket, since the interface refuses it first."),

    Case("buildings-hud",
         {"levyMessages": "levyMessages log", "popCapBuildMessage": "popCapBuildMessage 6057443", "commandPages": "commandPages log"},
         ["size=160", "p{me}=Settler*1@0.35,0.65", "p{me}=TownCenter*1@0.1,0.5", "p{op}=TownCenter*1@0.93,0.5", "p{me}=Stable*1@0.35,0.35",
          "tech{me}=MpSetup"],
         {"levyMessages": levy_text, "popCapBuildMessage": no_room, "commandPages": pages},
         data=hud_data,
         orders=[(5, "me", [levy("Landowners", "TownCenter"), ("wait", .5), picture("levy")]),
                 (8, "me", build("Settler:0", "House", (270, 0))),
                 (12, "me", ["uiLookAtAndSelectUnit({id:Stable})", ("wait", 1), "uhcCommandPage(1)", ("wait", 1), 'trainInSelected("Redcoat", 1)'])],
         secs=24, civs=("Russians", "British"), modes=("mixed", "on"), bare=True, packs=("command-column",),
         note="a House takes 20 of population here, over the Town Center's 10. The Stable gets 21 more buttons, for two pages."),

    Case("buildings-own-dll",
         {"customAbstractTypes": "", "trainSingleAbstractType": "", "repairWallGlobal": ""},
         ["size=120", "p{me}=Barracks*1@0.4,0.6", "p{me}=Pikeman*1@0.5,0.5", "p{me}=WallStraight5*1@0.64,0.36", "p{me}=WallStraight5*1@0.28,0.72",
          "tech{me}=MpSetup", "at2=Damage Unit;SrcObject=g2;DamageAmt=900", "at2=Damage Unit;SrcObject=g3;DamageAmt=900"],
         {"customAbstractTypes": wol_types, "trainSingleAbstractType": one_by_one, "repairWallGlobal": walls_repaired},
         data=own_data, setup="uhc",
         orders=[(4, "me", train("Barracks", "WOLTotenkopfHussar", 3)), (24, "me", ["repairWallGlobal()"])],
         secs=48, snaps=(6, 21), civs=("Germans", "French")),
]
