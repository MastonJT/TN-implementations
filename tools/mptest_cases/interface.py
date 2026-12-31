"""Keys of the interface, the files, the start and the lobby.

They change what one player sees, so the question is not what they do (single player proved that) but whether a match
holds when only one player has them: `mixed`, on in player 1's copy alone, then `on` in both. The evidence is the key's
line in the log, written when its hook runs in this match: in `mixed` it must be in the first copy and not in the other.

`setup="uhc"` cases have no `mixed`: WoL's own wol.cfg sets those keys in both copies, before the case's lines, and the
first line of a key wins.
"""
import pathlib
import re
import shutil
import time

from mptest import Case, Missing

BOTH = ("mixed", "on")
TOWN_CENTER = 'uiFindType("TownCenter")'


def age_up(run, copy):
    """What the age-up button of the player's own Town Center runs. The hotkey's uiPoliticianUIInSelected opened nothing here."""
    return [f"uiPoliticianUI({{id:TownCenter}}, {copy.player}, false)"]


# --- evidence -------------------------------------------------------------------------------------

def seen(run, pattern, who="both"):
    """The first line of the log that matches, in the copy of the player with the key. In `mixed` the other copy must not
    have it; with both on, the other must have it too, unless only "me" does what the key needs."""
    logs = run.logs(pattern)
    mine, other = logs[run.me - 1], logs[run.op - 1]
    run.need(mine, f"not in the log of player {run.me}: {pattern}")
    if run.mode == "mixed":
        run.need(not other, f"in the log of player {run.op} too, who does not have the key: {pattern}")
    elif who == "both":
        run.need(other, f"only in the log of player {run.me}: {pattern}")
    return mine[0].strip()[:220]


def line(pattern, who="both"):
    return lambda run: seen(run, pattern, who)


def hook(text, who="both"):
    return line(r"hook reached: .*" + re.escape(text), who)


def applied(key, who="both"):
    """For the keys that only do something before the match or outside it."""
    return line(rf"\b{key}\b[^: ]*: applied", who)


# --- orders ---------------------------------------------------------------------------------------

def nearest(copy, proto, owner):
    """The ID of the unit of that proto and player (0 is nature) nearest to the Town Center of the copy's player."""
    units = copy.state()["units"]
    home = next((u for u in units.values() if u[0] == "TownCenter" and u[1] == copy.player), None)
    x, z = (home[3], home[5]) if home else (0.0, 0.0)
    found = [((u[3] - x) ** 2 + (u[5] - z) ** 2, i) for i, u in units.items() if u[0] == proto and u[1] == owner]
    if not found:
        raise RuntimeError(f"no {proto} of player {owner} for an order")
    return min(found)[1]


def look(*protos):
    """The camera on the first of the player's own units of these protos."""
    def order(run, copy):
        units = copy.state()["units"]
        found = sorted(i for i, u in units.items() if u[0] in protos and u[1] == copy.player)
        return [f"uiLookAtUnit({found[0]})"] if found else []
    return order


def select_gaia(proto):
    return lambda run, copy: [f"uiLookAtAndSelectUnit({nearest(copy, proto, 0)})", ("wait", 2)]


def to_centre(run, copy):
    """The cursor where uiLookAtUnit leaves its unit: a posted move, never the real mouse."""
    tb, rc = copy.tb, copy.tb.RECT()
    tb.user32.GetClientRect(tb.window(), tb.ctypes.byref(rc))
    tb.hover(int(rc.right * 0.49), int(rc.bottom * 0.47))
    return [("wait", 0.4)]


def work_on(proto, enemy=False):
    """The selection right-clicks a unit of that proto, of the player or of the other one."""
    def order(run, copy):
        target = nearest(copy, proto, 3 - copy.player if enemy else copy.player)
        return [f"uiLookAtUnit({target})", ("wait", 1), to_centre, "uiWorkAtPointer()"]
    return order


def wheel(steps):
    """Posted wheel steps over the middle of the window; a wheel message carries screen coordinates."""
    def order(run, copy):
        tb = copy.tb
        hwnd, rc = tb.window(), tb.RECT()
        tb.user32.GetClientRect(hwnd, tb.ctypes.byref(rc))
        point = tb.POINT(rc.right // 2, rc.bottom // 2)
        tb.user32.ClientToScreen(hwnd, tb.ctypes.byref(point))
        for _ in range(abs(steps)):
            tb.user32.PostMessageW(hwnd, 0x020A, (120 if steps > 0 else 0xFF88) << 16,
                                   (point.y & 0xFFFF) << 16 | (point.x & 0xFFFF))
            time.sleep(0.2)
        return []
    return order


# --- the panels of a town centre, an explorer, a cannon and the age-up window -----------------------

def panels_data(data):
    # A name with culture blocks for the choices of the British first age-up. Not through stringtabley.xml: it holds each
    # copy's own My Games folder (string 42265), and the files a case edits are copied to the second copy.
    for tech in ("Prussian", "Danish", "French", "Dutch"):
        data.block("data/techtreey.xml", rf"<Tech name\s*=\s*'EUpolitician{tech}UK'[^>]*>", "</Tech>",
                   lambda b: re.sub(r"<DisplayNameID>\d+<", "<DisplayNameID>71131<", b, count=1))
    data.write("engine-ext/ageuptitles.xml", '<AgeUpTitles>\r\n  <Title age="1" civs="British" text="Appoint a Prime Minister"/>\r\n'
                                             '</AgeUpTitles>\r\n')


def panels_side(player, x):
    """One player's units, mirrored through the middle of the map for the other."""
    at = (lambda a, b: f"{a:g},{b:g}") if x else (lambda a, b: f"{1 - a:g},{1 - b:g}")
    return [f"p{{{player}}}=Longbowman*6@{at(0.4, 0.4)}", f"p{{{player}}}=WOLBarracksGreek*1@{at(0.36, 0.2)}",
            f"p{{{player}}}=Explorer*1@{at(0.3, 0.3)}", f"p{{{player}}}=Falconet*1@{at(0.24, 0.36)}",
            f"p{{{player}}}=Settler*3@{at(0.18, 0.3)}", f"tech{{{player}}}=WOLAbilityHeal", f"tech{{{player}}}=Industrialize"]


# --- the world: bars, rings, circles, groups, a socket ----------------------------------------------

def world_data(data):
    for proto in ("Longbowman", "Skirmisher"):
        data.unit(proto, add="<AlwaysDisplayRange>1</AlwaysDisplayRange>")


def bars(run):
    text = seen(run, r"steadyHitpointBars: unit \d+ .*the bar holds")
    archers = lambda snap: len(run.units("Longbowman", None, snap)) + len(run.units("Skirmisher", None, snap))  # noqa: E731
    left, had = archers(-1), archers("start")
    return text + "; " + run.need(left < had, f"{left} of {had} archers left")


# --- the minimised layout ----------------------------------------------------------------------------

OIL = "\n".join(f"techGadgets GreatWarizeALL SettlerCountDialog-{kind}PanelEurMin-postGW SettlerCountDialog-{kind}PanelEurMin-preGW"
                for kind in ("default", "advanced"))


def put(data, rel, source):
    """A binary file of the copy, undone after the case like the text ones."""
    data.copy.keep(rel)
    shutil.copy2(source, data.bed / rel)
    if rel not in data.changed:
        data.changed.append(rel)


def layout_data(data):
    # The first ability of the wonder is a passive aura, so the panel of powers needs the key to show the second.
    data.block("data/abilities/abilities.xml", "<ypwjtoshogushrine2>", "</ypwjtoshogushrine2>",
               lambda b: b.replace("</ypwjtoshogushrine2>", "<ability>ypPowerInformers<rof>300</rof><castonself>true</castonself>"
                                                            "</ability>\r\n</ypwjtoshogushrine2>"))
    data.write("engine-ext/cultureui.xml", '<?xml version="1.0" encoding="utf-8"?>\r\n<CultureUI>\r\n  <Style suffix="mp" civs="British French">'
                                           '\r\n    <Stage tech="GreatWarizeALL" suffix="mp_gw"/>\r\n  </Style>\r\n</CultureUI>\r\n')
    panel = data.bed / "art/ui/ingame/eur_min_panel.ddt"
    if panel.is_file():  # `check` works on a folder with no art
        for suffix in ("mp", "mp_gw"):
            put(data, f"art/ui/ingame/eur_min_panel_{suffix}.ddt", panel)


# --- files, drawing and the home city panel ------------------------------------------------------------

def files_data(data):
    for file in ("homecitybritish.xml", "homecityfrench.xml"):  # cards of the deck the game makes by itself: four sends each
        for card in ("HCShipWoodCrates3", "HCShipCoinCrates3"):
            data.sub(f"data/{file}", rf"(<name>{card}</name>\s*<maxcount>)\d+(?=<)", lambda m: m[1] + "4")


def last_in_line(run):
    seen(run, r"fastLastInLine verify: player \d+, \d+ entries: 0 bits differ")
    lines = [x for log in run.logs(r"fastLastInLine verify: (player|MISMATCH)") for x in log]
    bad = [x for x in lines if ": 0 bits differ" not in x]
    return run.need(not bad, bad[0] if bad else f"{len(lines)} recomputes, no bit differs from the game's own")


# --- more than 50 units in one order --------------------------------------------------------------------

def seventy(run):
    start = {u[0]: u for u in run.units("Hussar", run.me, "start")}
    far = [u for u in run.units("Hussar", run.me)
           if u[0] in start and ((u[4] - start[u[0]][4]) ** 2 + (u[6] - start[u[0]][6]) ** 2) ** .5 > 15]
    return run.need(len(far) > 50, f"{len(far)} of {len(start)} Hussars went with one order (the game's own limit is 50)")


# --- the lobby --------------------------------------------------------------------------------------------

def has_keys(run, copy):
    return run.mode != "mixed" or copy.player == run.me


def wait_log(copy, pattern, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if re.search(pattern, copy.log()):
            return True
        time.sleep(0.3)
    return False


def open_decks(run):
    """Each player with the key opens the deck builder from the lobby and closes it, which saves the home city's file: the
    game sends that file to the other machine when the match starts."""
    for copy in run.copies:
        if not has_keys(run, copy):
            continue
        copy.shot(run.folder / f"icon-{copy.letter}.png")
        copy.tb.scaled_click((1174, 157 if copy.player == 1 else 246))
        if not wait_log(copy, r"lobbyDecks: player \d+ opened the deck builder", 12):
            continue  # the check says so; the match goes on
        time.sleep(2)
        copy.shot(run.folder / f"decks-{copy.letter}.png")
        copy.tb.scaled_click((321, 1048))  # hctabpanel-DoneButton, 73 729 269 761 of 1024x768
        if not wait_log(copy, r"lobbyDecks: the deck builder closed", 6):
            copy.tb.posted_key("escape")
            if not wait_log(copy, r"lobbyDecks: the deck builder closed", 6):
                raise RuntimeError(f"{copy.bed.name}: the deck builder does not close (see decks-{copy.letter}.png)")
        time.sleep(1)


def choose_random(run):
    """Each player with the key opens the home cities from the slot's flag and double-clicks the first row, Random. A posted
    click does not reach the dialog's OK button in a background copy; the row's double click is its other way in."""
    for copy in run.copies:
        if not has_keys(run, copy):
            continue
        tb = copy.tb
        tb.scaled_click((748, 141 if copy.player == 1 else 229))
        time.sleep(2)
        hwnd, rc = tb.window(), tb.RECT()
        tb.user32.GetClientRect(hwnd, tb.ctypes.byref(rc))
        at = (292 * rc.bottom // 1080) << 16 | (990 * rc.right // 1920)
        for message in (0x0200, 0x0201, 0x0202, 0x0203, 0x0202):  # move, down, up, double click, up
            tb.user32.PostMessageW(hwnd, message, 0 if message in (0x0200, 0x0202) else 1, at)
            time.sleep(0.05)
        chosen = wait_log(copy, r"randomCivLobby: player \d+ chose Random", 6)
        copy.shot(run.folder / f"random-{copy.letter}.png")
        if not chosen:
            tb.posted_key("escape")  # the match goes on with the home city of the profile, and the check says so
            time.sleep(1)


def drew(run):
    return seen(run, r"randomCivLobby: player \d+ drew ") + "; " + seen(run, r"randomCivLobby: player \d+'s slot now has civ")


def map_set(data):
    """The host's lobby asks for the set Normal Maps in place of the case's map. `check` runs on a folder whose profile is the
    user's own, so there it does nothing."""
    if "_check" not in data.bed.parts:
        data.copy.edit_profile({"gamemapname": "normalrandom", "gamefilename": "normalrandom"})


def same_map(run):
    host = seen(run, r"randomMapPick: host: seed \d+.* gives ", who="me")  # player 1 is the host in both modes
    chosen = re.search(r" gives ([^,]+),", host)[1]
    drawn = [re.search(r"randomMapPick: ([^,]+), from", x)[1] for log in run.logs(r"the stock draw of a multiplayer game") for x in log]
    if not drawn:
        raise Missing("no copy logged its draw")
    return run.need(all(d.lower() == chosen.lower() for d in drawn), f"the host worked out {chosen}; drawn: {', '.join(drawn)}")


def dxvk_files(d):
    """The release's DXVK beside the game; without the key nothing reads it."""
    d.write_bytes("dxvk/d3d9.dll", pathlib.Path(r"C:\AoE3-UHC-WoLReal\dxvk\d3d9.dll").read_bytes())


def dxvk(run):
    text = run.seen(r"rendererOption: Direct3DCreate9.* answered by DXVK")
    run.seen(r"rendererOption: first frame presented")
    return text


SMALL = ["p{me}=Longbowman*6@0.35,0.65", "p{op}=Skirmisher*6@0.65,0.35", "go{me}=4@0.65,0.35"]


CASES = [
    Case("interface-panels",
         {"showButtonHotkeys": "showButtonHotkeys log", "ageUpTitles": "ageUpTitles log", "politicianPlacesFix": "politicianPlacesFix log",
          "customHotkeyContexts": "customHotkeyContexts log", "abilitySlots": "abilitySlots 12 log",
          "civSpecificTechText": "civSpecificTechText log", "multiplierDecimals": "multiplierDecimals"},
         ["size=120", *panels_side("me", True), *panels_side("op", False), "go{me}=22@0.6,0.6"],
         {"showButtonHotkeys": line(r"showButtonHotkeys: \w+\(.*\): "),
          "ageUpTitles": line(r"ageUpTitles: player \d+, .*Prime Minister"),
          "politicianPlacesFix": hook("politicianPlacesFix (0x81A45A)"),
          "customHotkeyContexts": line(r"customHotkeyContexts: unit \d+ \(WOLBarracksGreek\) selected"),
          "abilitySlots": line(r"abilitySlots: unit \d+ \(Explorer\) shows ability"),
          "civSpecificTechText": line(r"civSpecificTechText: string \d+ for civ \d+: "),
          "multiplierDecimals": line(r"multiplierDecimals: .*(already has 2 decimals|with 2 decimals)")},
         data=panels_data, civs=("British", "British"), secs=55, modes=BOTH,
         orders=[(3, "both", [TOWN_CENTER, ("wait", 2)]), (7, "both", ['uiFindType("WOLBarracksGreek")', ("wait", 2)]),
                 (11, "both", ['uiFindType("Explorer")', ("wait", 2)]), (15, "both", ['uiFindType("Falconet")', ("wait", 2)]),
                 (19, "both", ['uiFindAllOfType("AbstractInfantry")', ("wait", 2)]), (26, "both", ['uiFindType("Settler")', ("wait", 2)]),
                 (32, "both", [TOWN_CENTER, ("wait", 1), age_up, ("wait", 4)])],
         note="Code: each only changes the text, the buttons or the keymap of the local panels, and a click or a hotkey sends the "
              "game's own command. No random numbers, no clock. Beside WoL's DLL multiplierDecimals finds the digit written already."),

    Case("interface-world",
         {"displayedRange": "displayedRange log", "steadyHitpointBars": "steadyHitpointBars log", "inventoryBars": "inventoryBars always log",
          "filledDecals": "filledDecals log", "overlappingGroups": "overlappingGroups log", "nativePreview": "nativePreview log",
          "matchPortraitFix": "matchPortraitFix"},
         ["size=120", "p{me}=Longbowman*10@0.35,0.65", "p{op}=Skirmisher*10@0.65,0.35", "go{me}=13@0.65,0.35",
          "p{me}=Hussar*6@0.28,0.55", "p{op}=Hussar*6@0.72,0.45",
          "p{me}=Settler*4@0.3,0.32", "p{op}=Settler*4@0.7,0.68", "p{me}=CrateofCoin*2@0.36,0.3", "p{op}=CrateofCoin*2@0.64,0.7",
          "p0=SocketCaribs*1@0.44,0.18", "p0=SocketCaribs*1@0.56,0.82"],
         {"displayedRange": line(r"displayedRange: (ring|fill) of \d+ m on unit"),
          "steadyHitpointBars": bars,
          "inventoryBars": line(r"inventoryBars: unit \d+ \(\w+\) holds"),
          "filledDecals": line(r"filledDecals: .* is filled with|hook reached: filledDecals"),
          "overlappingGroups": line(r"overlappingGroups: unit \d+ added to group 3, still in"),
          "nativePreview": line(r"nativePreview: socket \d+ \(SocketCaribs"),
          "matchPortraitFix": hook("matchPortraitFix")},
         data=world_data, empty_crates=False, packs=("filled-decals",), secs=50, modes=BOTH,
         orders=[(3, "both", ['uiFindAllOfType("AbstractInfantry")', "uiCreateNumberGroup(2)", 'uiFindAllOfType("LogicalTypeLandMilitary")',
                              "uiCreateNumberGroup(3)", look("Longbowman", "Skirmisher"), ("wait", 5)]),
                 (15, "both", ['uiFindAllOfType("Settler")', "uiCreateNumberGroup(4)", work_on("CrateofCoin"), ("wait", 2)]),
                 (21, "both", select_gaia("SocketCaribs")),
                 (25, "both", ["uiSelectNumberGroup(2)", look("Longbowman", "Skirmisher"), ("wait", 5)]),
                 (33, "both", ["uiSelectNumberGroup(3)", work_on("TownCenter", enemy=True)])],
         note="Code: they read the simulation and change only drawing, panels or this machine's own group lists. displayedRange is the "
              "one to watch: from the world update it hangs models on the visual of the units selected on this machine alone "
              "(displayrange.cpp, Tick). steadyHitpointBars and techGadgets use the real clock, only for the drawing. A unit type named "
              "in steadyHitpointBars, inventoryBars, attackTypeIcons or a minUIStats row that the data lacks is ADDED to the database "
              "(unittypes.cpp, RequestAbstractUnitType): name only types that exist when players differ."),

    Case("interface-layout",
         {"minUIStats": "minUIStats", "minUILayout": "minUILayout log", "legacyMinUI": "legacyMinUI", "menuOptions": "menuOptions legacyMinUI",
          "techGadgets": OIL + "\ntechGadgets log", "cultureUI": "cultureUI", "wonderPanelSkipAuras": "wonderPanelSkipAuras log"},
         ["size=120", *SMALL, "p{me}=ypWJToshoguShrine2*1@0.4,0.25", "p{op}=ypWJToshoguShrine2*1@0.6,0.75",
          "at20=Set Tech Status;PlayerID={me};TechID=tech:GreatWarButton;Status=2",
          "at20=Set Tech Status;PlayerID={op};TechID=tech:GreatWarButton;Status=2"],
         {"minUIStats": line(r"minUIStats: panel \w+: \d+ of \d+ row gadgets"),
          "minUILayout": hook("minUILayout map view inset (0x44FC12)"),
          "legacyMinUI": applied("legacyMinUI"),
          "menuOptions": line(r"menuOptions: legacyMinUI follows OptionLegacyMinUI: on"),
          "techGadgets": line(r"techGadgets: player \d+, GreatWarizeALL active: .*postGW shown"),
          "cultureUI": line(r"cultureUI: style mp, stage mp_gw \(\d+ texture"),
          "wonderPanelSkipAuras": line(r"wonderPanelSkipAuras: unit \d+ \(ypWJToshoguShrine2\) shows its ability n=1")},
         data=layout_data, packs=("min-ui-revamp",), secs=45, modes=BOTH,
         orders=[(3, "both", [TOWN_CENTER, ("wait", 2)]), (7, "both", ['uiFindAllOfType("AbstractInfantry")', ("wait", 2)]),
                 (12, "both", ["uiClearSelection()", ("wait", 2)]), (16, "both", ['uiFindType("AbstractWonder")', ("wait", 2)]),
                 (26, "both", [TOWN_CENTER, ("wait", 2)])],
         note="Code: gadgets, textures and texts of the local interface. minUILayout and cultureUI look at the world from its update and "
              "write nothing to it. The Great War comes by trigger at 20 s, to see the panels change in the match."),

    Case("interface-files",
         {"bufferedFileReads": "bufferedFileReads 64 readahead", "fastVertexFill": "fastVertexFill", "fastLastInLine": "fastLastInLine log verify",
          "modelCacheLimit": "modelCacheLimit 0 log", "dataLint": "dataLint", "rendererOption": "rendererOption dx9 log",
          "sliderArt": "sliderArt log", "wheelScrollsText": "wheelScrollsText 3 log", "cardCountBadges": "cardCountBadges log"},
         ["size=120", *SMALL, "at14=Set Tech Status;PlayerID={me};TechID=tech:HCAdvancedArsenal;Status=2",
          "at16=Set Tech Status;PlayerID={op};TechID=tech:HCAdvancedArsenal;Status=2",
          "at24=Set Tech Status;PlayerID={me};TechID=tech:HCUnlockFort;Status=2"],
         {"bufferedFileReads": line(r"bufferedFileReads: read-only files get a 64 KB"),
          "fastVertexFill": hook("fastVertexFill cloth flag fill (0x40D523)"),
          "fastLastInLine": last_in_line,
          "modelCacheLimit": applied("modelCacheLimit"),  # its count needs a long match: long-levant
          "dataLint": line(r"dataLint: the data load ended with"),
          "rendererOption": line(r"rendererOption: .*DirectX 9"),
          "sliderArt": hook("sliderArt (0x5CDFCD)"),
          "wheelScrollsText": applied("wheelScrollsText"),  # the wheel over the map is not its place; a text with a bar is
          "cardCountBadges": line(r"cardCountBadges: first card with \d+ sends|hook reached: cardCountBadges panel")},
         data=files_data, secs=45, modes=BOTH,
         orders=[(3, "both", [TOWN_CENTER, look("TownCenter"), ("wait", 2)]), (7, "me", [wheel(4), wheel(-4)]),
                 (10, "both", ["toggleHomeCityView()", ("wait", 5), "toggleHomeCityView()"]),
                 (30, "both", ['uiFindAllOfType("AbstractInfantry")', ("wait", 1)])],
         note="Code: the same bytes read in larger blocks, the flags' vertices, a cache budget, a log of the data load, pictures. Only "
              "fastLastInLine writes game state, a status bit of every player's techs, with the game's own tests: `verify` compares each "
              "bit with the game's result. DXVK itself is not tried (it needs its folder). Four sends on two cards is test data, in both."),

    Case("interface-vulkan", {"rendererOption": "rendererOption vulkan log"}, ["size=120", *SMALL], {"rendererOption": dxvk},
         data=dxvk_files, secs=40, modes=BOTH,
         orders=[(5, "both", [TOWN_CENTER, look("TownCenter"), ("wait", 2)]), (12, "both", ["toggleHomeCityView()", ("wait", 5), "toggleHomeCityView()"])],
         note="One player draws with Vulkan and the other with DirectX 9, then both with Vulkan."),
    Case("interface-home-city-speed", {"perfHomeCitySpeed": "perfHomeCitySpeed 8"}, ["size=120", *SMALL],
         {"perfHomeCitySpeed": hook("perfHomeCitySpeed clock (0x405F65)", "me")}, secs=40, modes=("mixed",),
         orders=[(8, "both", ["toggleHomeCityView()", ("wait", 8), "toggleHomeCityView()"])],
         note="A key for tests: it speeds up a home city opened from the menu. In a match it must do nothing, not even with the home "
              "city on the screen: with 8 in one copy alone the two clocks stay together."),
    Case("interface-selection", {"selectionLimit": "selectionLimit 75", "noAILimit": "noAILimit"},
         ["size=160", "p{me}=Hussar*70@0.45,0.45", "p{op}=Skirmisher*3@0.7,0.7"],
         {"selectionLimit": seventy, "noAILimit": line(r"noAILimit: \d+ personalities from")},
         setup="uhc", secs=28, modes=("on", "swap"),
         orders=[(4, "me", ['uiFindAllOfType("Hussar")', ("wait", 0.5), work_on("TownCenter", enemy=True)])],
         note="selectionLimit must be the SAME for every player, whatever section 7 of the guide says. Its number is also the cap of the "
              "groups an order makes: the work command's execute (0x7D435C, slot +60h of vtable 0xB95588), which runs on every machine, "
              "calls 0x4FEF3E, 0x4FDAE6 and 0x4FE794, where the patched 0x4FEB94 cuts the order's units into groups. With 50 on one "
              "machine and 75 on the other, one order to 70 units would make other groups. So no `mixed`. noAILimit: only the list of "
              "personalities at the start; no computer player here."),

    Case("interface-wolkeys",
         {"attackTypeIcons": r"attackTypeIcons AbstractRangedCavalry 42033 ui\ingame\stat_icon_cavalry", "compatMode": "compatMode",
          "loadingScreenCount": "loadingScreenCount 28", "noAILimitV2": "noAILimitV2", "ignoreRegistryPath": "ignoreRegistryPath",
          "enableAllTeams": "enableAllTeams"},
         ["size=120", "p{me}=Escopetero*8@0.35,0.65", "p{op}=Hussar*8@0.65,0.35", "p{op}=Escopetero*2@0.7,0.4", "go{me}=8@0.65,0.35"],
         {"attackTypeIcons": hook("attackTypeIcons"), "compatMode": hook("compatMode (0x54D6D1)"),
          "loadingScreenCount": line(r"loadingScreenCount: loading1024y0 to loading1024y\d+"),
          "noAILimitV2": line(r"noAILimitV2: \d+ personalities from"), "ignoreRegistryPath": applied("ignoreRegistryPath"),
          "enableAllTeams": applied("enableAllTeams")},
         setup="uhc", secs=30, modes=("on",),
         orders=[(3, "both", ['uiFindType("Escopetero")', ("wait", 3)])],
         note="Our UHC.dll with the keys WoL's wol.cfg already gives everybody. Code: icons, display modes, a loading picture, the data's "
              "folder and lists of the menus; nothing of the match. enableAllTeams is only the single player setup's list."),

    Case("interface-outside",
         {"editorSearch": "editorSearch log", "editorAutosave": "editorAutosave 5 keep 3 log", "homeCityRename": "homeCityRename",
          "xsErrorLog": "xsErrorLog", "multipleInstances": "multipleInstances background",
          "lanAutoStart": "# lanAutoStart: mptest.py writes its line in both copies", "preloadDll": "preloadDll wol.dll"},
         SMALL,
         {"editorSearch": applied("editorSearch"), "editorAutosave": applied("editorAutosave"), "homeCityRename": applied("homeCityRename"),
          "xsErrorLog": applied("xsErrorLog"), "multipleInstances": line(r"multipleInstances: this copy may run beside"),
          "lanAutoStart": line(r"lanAutoStart: (hosting a LAN game|joining )"), "preloadDll": line(r"preloadDll: wol\.dll: loaded at")},
         packs=("homecity-rename",), secs=25, modes=("on",),
         orders=[(3, "both", [TOWN_CENTER, ("wait", 1)])],
         note="Keys of the editor, the main menu and the start: a match only proves that they do no harm. xsErrorLog, multipleInstances "
              "and lanAutoStart are in every match of this tool. preloadDll loads WoL's own wol.dll, the use it was made for; what a "
              "preloaded DLL changes is its own matter, so every player needs the same."),

    Case("interface-lobby", {"playerIcon": "playerIcon mptest", "lobbyDecks": "lobbyDecks"}, SMALL,
         {"playerIcon": line(r"playerIcon: player \d+'s AvatarID set to \"mptest\""),
          "lobbyDecks": line(r"lobbyDecks: the deck builder closed")},
         data=lambda data: data.write("data/avatar_mptest.xml", '<avatars>\r\n  <avatar id="mptest"><image>ui\\eso\\eso_portrait_08</image>'
                                                                '</avatar>\r\n</avatars>\r\n'),
         packs=("lobby-decks",), lobby=open_decks, secs=25, modes=BOTH,
         note="The icon goes out in a lobby setting of the game; look at lobby.png and icon-*.png for the same icon on both screens. The "
              "deck builder saves the home city's file before the game sends it to the other player."),

    Case("interface-random-civ", {"randomCivLobby": "randomCivLobby log"}, SMALL, {"randomCivLobby": drew},
         lobby=choose_random, secs=25, modes=BOTH,
         note="Alone, because its dialog may refuse the posted double click. The civ is drawn from the lobby's seed on the player's own "
              "machine and goes out as a normal choice of home city, so the others need nothing."),

    Case("interface-random-map", {"randomMapPick": "randomMapPick 5"}, "texas", {"randomMapPick": same_map},
         data=map_set, secs=30, modes=BOTH,
         orders=[(3, "both", ['uiFindAllOfType("Settler")', ("wait", 1)])],
         note="A real map from the set Normal Maps. Every machine draws it by itself from the host's seed, and the draw stays the game's "
              "own; only the host's key may change the seed, before it goes out."),
]
