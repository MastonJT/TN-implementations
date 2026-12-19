"""Test data for gatherBoth in a WoL bed: python -I tools/gatherboth_testdata.py <bed> [--video | --mixed | --restore]

Edits the bed's data\\protoy.xml and data\\techtreey.xml (the originals stay as *.gb-orig; --restore puts them back):
- Mill: Gold 999 next to its Food 999 (UnlimitedSupply), CarryCapacity Gold, AbstractGatherBoth (plain Settler
  line 0.5: the split case, infinite).
- Plantation: Food 999 next to its Gold 999, CarryCapacity Food, AbstractGatherBoth; the Settler gets
  <Rate resource="Gold" type="Plantation">0.70 and <Rate resource="Food" type="Plantation">0.30 (the per-resource case).
- BerryBush: Food 40 and Gold 120 (finite, DieAtZeroResources), CarryCapacity both, AbstractGatherBoth (run-out case);
  with --video 150 and 150 (CarryCapacity 150), and the Mill finite instead: Food 150, Gold 150, CarryCapacity 150, no
  UnlimitedSupply (the video).
- LivestockPen: Gold 999 instead of 0, without its FazendaCoin / FazendaFood buttons and its ModifyGatherCoin /
  ModifyGatherFood proto actions, AbstractGatherBoth (the pen case);
  Cow: CarryCapacity Gold 200 and <Rate resource="Gold" type="LivestockPen">0.60 (a herdable that fattens both).
- Tapir and Capybara: Gold 100 next to their food, AbstractGatherBoth (the hunts of the Yucatan skirmish map, for
  the AI).
- techtreey: UHCGatherBothGoldTech appended (a Data2 WorkRateSpecific, Gold from Plantation x2 on Settler, BasePercent), for an
  "at<s>=Set Tech Status;PlayerID=2;TechID=tech:UHCGatherBothGoldTech;Status=2" trigger.

With --mixed, a mixed farm (the Farm that settlers and herdables share, with both resources) and the Plantation above:
- Farm: Gold 999 next to its Food 999, CarryCapacity Gold, AbstractGatherBoth.
- Settler: <Rate resource="Food" type="Farm">0.50 next to its plain Farm line (food only, at the whole rate; the plain
  line is the one WorkRate techs change); the ypSettlerAsian keeps the plain line alone (both, split), to compare.
- Cow: CarryCapacity Gold 200 (its plain Farm line then fattens both); WoolSheep, which holds Gold alone, gets the Farm
  line it lacks, 0.40; the other herdables stay as they are.
- techtreey: UHCGatherBothGoldTech as above; UHCMixedFarmTech and UHCMixedPlantationTech, plain Data WorkRate effects x2
  on Farm for Settler, ypSettlerAsian, Cow and Sheep, and on Plantation for Settler.
"""
import pathlib
import re
import shutil
import sys

MARKER = "\t\t<UnitType>AbstractGatherBoth</UnitType>\n"


def unit_span(text, name):
    m = re.search(r"<Unit [^>]*name=[\"']%s[\"'][^>]*>" % re.escape(name), text)
    if not m:
        sys.exit("no unit " + name)
    end = text.index("</Unit>", m.end())
    return m.start(), end


def edit_unit(text, name, fn):
    a, b = unit_span(text, name)
    return text[:a] + fn(text[a:b]) + text[b:]


def add_before_end(block, lines):
    return block.rstrip("\t") + "".join(lines) + "\t"


def gather_action_add(block, lines):
    m = re.search(r"<Name>Gather</Name>", block)
    end = block.index("</ProtoAction>", m.end())
    return block[:end].rstrip("\t") + "".join("\t\t\t" + l + "\n" for l in lines) + "\t\t" + block[end:]


TECH = """	<Tech name ='UHCGatherBothGoldTech' type ='Normal'>
		<DBID>159999</DBID>
		<DisplayNameID>713602</DisplayNameID>
		<Cost resourcetype ='Gold'>0.0000</Cost>
		<ResearchPoints>1.0000</ResearchPoints>
		<Status>UNOBTAINABLE</Status>
		<Icon>WoL\\ui\\techs\\homecity\\mapuche\\hc_early_tralkatufe</Icon>
		<RolloverTextID>713603</RolloverTextID>
		<Flag>UniqueTech</Flag>
		<Effects>
			<Effect type ='Data2' action ='Gather' amount ='2.00' subtype ='WorkRateSpecific' resource ='Gold' unittype ='Plantation' relativity ='BasePercent'>
				<Target type ='ProtoUnit'>Settler</Target></Effect>
		</Effects>
	</Tech>
"""


def work_rate_tech(name, dbid, building, targets):
    effects = "".join(
        f"\t\t\t<Effect type ='Data' action ='Gather' amount ='2.00' subtype ='WorkRate' unittype ='{building}' "
        f"relativity ='BasePercent'>\n\t\t\t\t<Target type ='ProtoUnit'>{t}</Target></Effect>\n" for t in targets)
    tech = TECH.replace("UHCGatherBothGoldTech", name).replace("159999", dbid)
    return re.sub(r"<Effects>.*</Effects>", lambda _: f"<Effects>\n{effects}\t\t</Effects>", tech, flags=re.S)


MIXED_TECHS = (TECH + work_rate_tech("UHCMixedFarmTech", "159998", "Farm", ("Settler", "ypSettlerAsian", "Cow", "Sheep"))
               + work_rate_tech("UHCMixedPlantationTech", "159997", "Plantation", ("Settler",)))


def plantation(proto):
    proto = edit_unit(proto, "Plantation", lambda b: add_before_end(b, [
        '\t\t<InitialResource resourcetype="Food">999.0000</InitialResource>\n',
        '\t\t<CarryCapacity resourcetype="Food">100.0000</CarryCapacity>\n', MARKER]))
    return edit_unit(proto, "Settler", lambda b: gather_action_add(b, [
        '<Rate resource="Gold" type="Plantation">0.700000</Rate>',
        '<Rate resource="Food" type="Plantation">0.300000</Rate>']))


def mixed(proto):
    proto = plantation(proto)
    proto = edit_unit(proto, "Farm", lambda b: add_before_end(b, [
        '\t\t<InitialResource resourcetype="Gold">999.0000</InitialResource>\n',
        '\t\t<CarryCapacity resourcetype="Gold">100.0000</CarryCapacity>\n', MARKER]))
    proto = edit_unit(proto, "Settler", lambda b: gather_action_add(b, [
        '<Rate resource="Food" type="Farm">0.500000</Rate>']))
    proto = edit_unit(proto, "WoolSheep", lambda b: gather_action_add(b, ['<Rate type="Farm">0.400000</Rate>']))
    return edit_unit(proto, "Cow", lambda b: b.replace(
        '<CarryCapacity resourcetype="Food">500.0000</CarryCapacity>',
        '<CarryCapacity resourcetype="Food">500.0000</CarryCapacity>\n'
        '\t\t<CarryCapacity resourcetype="Gold">200.0000</CarryCapacity>'))


def write(bed, proto, tech_text, files):
    (bed / "protoy.xml").write_text(proto, encoding="utf-8", newline="")
    tech = (bed / "techtreey.xml.gb-orig").read_text(encoding="utf-8")
    i = tech.rindex("</TechTree>")
    tech = tech[:i] + tech_text.replace("\n", "\r\n") + tech[i:]
    (bed / "techtreey.xml").write_text(tech, encoding="utf-8", newline="")
    print("written", files)


def main():
    bed = pathlib.Path(sys.argv[1]) / "data"
    files = [bed / "protoy.xml", bed / "techtreey.xml"]
    if "--restore" in sys.argv:
        for f in files:
            orig = f.with_name(f.name + ".gb-orig")
            if orig.exists():
                shutil.copy2(orig, f)
                orig.unlink()
                print("restored", f)
        return
    for f in files:
        orig = f.with_name(f.name + ".gb-orig")
        if not orig.exists():
            shutil.copy2(f, orig)
    proto = (bed / "protoy.xml.gb-orig").read_text(encoding="utf-8")
    if "--mixed" in sys.argv:
        return write(bed, mixed(proto), MIXED_TECHS, files)

    def mill(b):
        if "--video" not in sys.argv:
            return add_before_end(b, [
                '\t\t<InitialResource resourcetype="Gold">999.0000</InitialResource>\n',
                '\t\t<CarryCapacity resourcetype="Gold">100.0000</CarryCapacity>\n', MARKER])
        # The video: a finite Mill of the player's, so the panel shows both amounts falling.
        b = b.replace('<InitialResource resourcetype="Food">999.0000</InitialResource>',
                      '<InitialResource resourcetype="Food">150.0000</InitialResource>')
        b = b.replace('<CarryCapacity resourcetype="Food">100.0000</CarryCapacity>',
                      '<CarryCapacity resourcetype="Food">150.0000</CarryCapacity>')
        b = re.sub(r"\t*<Flag>UnlimitedSupply</Flag>\r?\n", "", b)
        return add_before_end(b, [
            '\t\t<InitialResource resourcetype="Gold">150.0000</InitialResource>\n',
            '\t\t<CarryCapacity resourcetype="Gold">150.0000</CarryCapacity>\n', MARKER])
    proto = edit_unit(proto, "Mill", mill)
    proto = plantation(proto)

    food, gold, cap = ("150", "150", "150") if "--video" in sys.argv else ("40", "120", "100")

    def bush(b):
        b = b.replace('<InitialResource resourcetype="Food">1000.0000</InitialResource>',
                      '<InitialResource resourcetype="Food">%s.0000</InitialResource>' % food)
        return add_before_end(b, [
            '\t\t<InitialResource resourcetype="Gold">%s.0000</InitialResource>\n' % gold,
            '\t\t<CarryCapacity resourcetype="Food">%s.0000</CarryCapacity>\n' % cap,
            '\t\t<CarryCapacity resourcetype="Gold">%s.0000</CarryCapacity>\n' % cap, MARKER])
    proto = edit_unit(proto, "BerryBush", bush)

    def pen(b):
        b = b.replace('<InitialResource resourcetype="Gold">0.0000</InitialResource>',
                      '<InitialResource resourcetype="Gold">999.0000</InitialResource>')
        b = re.sub(r"\t*<Command [^>]*>Fazenda(Coin|Food)</Command>\r?\n", "", b)
        b = re.sub(r"\t*<ProtoAction>\s*<Name>ModifyGather(Coin|Food)</Name>.*?</ProtoAction>\r?\n", "", b, flags=re.S)
        return add_before_end(b, [MARKER])
    proto = edit_unit(proto, "LivestockPen", pen)
    for hunt in ("Tapir", "Capybara"):
        proto = edit_unit(proto, hunt, lambda b: add_before_end(b, [
            '\t\t<InitialResource resourcetype="Gold">100.0000</InitialResource>\n', MARKER]))
    proto = edit_unit(proto, "Cow", lambda b: gather_action_add(
        b.replace('<CarryCapacity resourcetype="Food">500.0000</CarryCapacity>',
                  '<CarryCapacity resourcetype="Food">500.0000</CarryCapacity>\n'
                  '\t\t<CarryCapacity resourcetype="Gold">200.0000</CarryCapacity>'),
        ['<Rate resource="Gold" type="LivestockPen">0.600000</Rate>']))
    write(bed, proto, TECH, files)


if __name__ == "__main__":
    main()
