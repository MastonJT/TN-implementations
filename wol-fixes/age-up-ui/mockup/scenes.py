"""The pictures of the age-up windows: WoL's of today and the proposed ones, with real candidates of WoL's data.

write_scenes() leaves <out>\\scenes.json and its layouts for aoe3-blender-tools' tools\\hud_shot.py. Each scene has the window
as the game places it for that many candidates (Window.shown), so what is drawn is not the file as it is written.
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
GROUND = os.path.join(os.path.dirname(os.path.dirname(HERE)), "min-ui-revamp", "mockup", "samples", "ground.jpg").replace("\\", "/")
P, W = "ui\\ingame\\politicians\\politician_", "WoL\\ui\\ingame\\politicians\\"
NA, WONDER = "War of the Triple Alliance\\Politicians\\New\\NA\\", "buildings\\wonders\\"
AGE = "Select a National Age advance option"


def usa(n, name, side, text):
    return (f"{name}\n» {side} «", ((800, "food"),), text, f"{NA}USApoliticianAGE20{n}")


def wonder(name, text, picture):
    return (name, ((800, "food"),), text, picture)


def native(name, text, who):
    return (name, ((800, "food"),), text, f"{P}IR_{who}")


ARTISAN = ("The Artisan", ((800, "food"),), "Cords of 400 wood", W + "artisan")
GOVERNOR = ("The Governor", ((800, "food"),), "1 Frontier Wagon and Chests of 200 coin", W + "governor")
ARISTOCRAT = ("The Aristocrat", ((800, "food"),), "2 Settlers and 2 Cows", W + "politician_naturalist")
MARSHALL = ("The Venezuelan Marshall of Cavalry", ((1200, "food"), (1000, "gold")),
            "4 Llaneros\nReplaces future Venezuelan Politicans with second wave Irish Immigrants.\n"
            "Rompelíneas become availabe at the Presidential Palace.", "wol\\Icons\\politican\\Venezuela\\the_marshall_of_cavalry")

# name: (window, title, candidates, the chosen one, those not available)
CASES = {
    "1-generic-3": ("Eur", (AGE,), (ARTISAN, GOVERNOR, ARISTOCRAT), 1, ()),
    "2-native": ("Nat", ("Select a National Age", "Council Member"), (
        native("The Wise Woman", "200 food, 100 wood, 100 coin, 1 Travois", "wisewoman"), native("The Messenger", "Ages up very fast, plus a travois.", "messenger"),
        native("The Warrior", "1 Mantlet, 1 Travois", "warleader"), native("The Chief", "2 Villagers, 1 Travois", "chief"),
        native("The Shaman", "2 Travois", "shaman")), 0, ()),
    "3-asian": ("Asi", ("Select a National Age", "Wonder"), (
        wonder("White Pagoda", "Shipment: 4 Disciples\n \nPower: Increases Monk attack and hitpoints and Disciple build limit.", P + "white_pagoda"),
        wonder("Summer Palace", "Shipment: 400 food\n \nPower: Produces Banner Armies", P + "summer_palace"),
        wonder("Confucian Academy", "Shipment: 4 Chu Ko Nus\n \nPower: Produces Long Dragons.", WONDER + "confucian_academy\\confucian_academy_icon_politician"),
        wonder("Temple of Heaven", "Shipment: 3 Villagers\n \nPower: Transcendence - all units heal. Monks can now heal units.", P + "templeofheaven"),
        wonder("Porcelain Tower", "Power: Generates resources.", WONDER + "porcelain_tower\\porcelain_tower_icon_politician")), 1, (3,)),
    "4-generic-4": ("Eur", (AGE,), (
        usa(1, "Benjamin Franklin", "Union", "2 Pioneers and 1 Shepherd Dog\nUnit: Leatherneck\nTech: Lightning Rod"),
        usa(2, "George Washington", "Union", "Chests of 500 food\nUnit: Leatherneck\nTech: Continental Army"),
        usa(3, "Thomas Jefferson", "Confederacy", "4 Cows\nUnit: Louisiana Tiger\nTech: Declaration of Independence"),
        usa(4, "James Madison", "Confederacy", "Cords of 400 wood\nUnit: Louisiana Tiger\nTech: Federalist Papers")), 2, ()),
    "5-generic-2": ("Eur", (AGE,), (ARTISAN, MARSHALL), None, ()),
    "6-generic-1": ("Eur", (AGE,), (GOVERNOR,), 0, ()),
}
SIZES = {"": (1920, 1080), "-1024": (1024, 768)}


def dress(w, case):
    """Puts a case's candidates in a window, as the game does, and gives what hud_shot.py needs to know: {gadget: values}."""
    kind, title, people, chosen, out = case
    if kind == "Eur":
        w.shown(len(people))
    g = {}
    for e in w.doc.gadgets():
        # the drawing program fades only what it is told to
        if e.get("background") and e.get("backgroundalpha"):
            g[e.get("name")] = {"alpha": float(e.get("backgroundalpha"))}
    for name, text in zip(("Title", "Title2"), title):
        g[f"PoliticianDlg-{name}"] = {"text": text}
    for n, (name, cost, text, portrait) in enumerate(people):
        d = f"PoliticianDlg-Poli{n}"
        w.set(f"Poli{n}Portrait", background=portrait)
        w.set(f"Poli{n}Description", textwrapon="")
        g[d + "Name"] = {"text": name}
        g[d + "Cost"] = {"text": "Cost:" + "".join(f'\n{a} <icon="(20)(ui\\ingame\\resource_{k})">' for a, k in cost)}
        g[d + "Description"] = {"text": text}
        g[f"PoliticianDlg-PoliticianHilightPositive{n}"] = {"show": n == chosen}
        g[f"PoliticianDlg-PoliticianUnavailable{n}"] = {"show": n in out}
    if chosen is None:                                           # nobody chosen: Accept is off
        e = w.get("AcceptButton")
        for c in e.elements():
            if c.name_lower == "stateentry":
                w.u.set_attr(c, "background", "ui\\core_ui\\button_large_disable")
    return g


def write_scenes(make, uilayout, game, where, out, behind=None):
    """make: the module make_layout. behind: {(width, height): picture} drawn under the window in place of the ground."""
    from studio import hud
    main = {e.get("name") for f in hud.Scene(game, "min").files for e in f["doc"].elements() if e.name_lower == "layout"
            for e in e.elements() if e.name_lower == "gadget"}
    hide = {n: {"show": False} for n in main if n}
    folder, scenes = os.path.join(out, "drawn"), []
    os.makedirs(folder, exist_ok=True)
    for name, case in CASES.items():
        for tag in ("before", "after"):
            w = make.Window(uilayout, game, case[0])
            if tag == "after":
                w.restyle(where)
            g = dress(w, case)
            stem = f"{name}-{tag}"
            with open(os.path.join(folder, stem + ".xml"), "wb") as fh:
                fh.write(w.doc.data())
            for end, size in SIZES.items():
                ground = (behind or {}).get(size, GROUND)
                scenes.append({"name": stem + end, "size": list(size), "extra": [stem], "gadgets": {**hide, **g},
                               "under": [{"file": ground, "rect": [0, 0, 1024, 768]}]})
    with open(os.path.join(out, "scenes.json"), "w", encoding="utf-8") as fh:
        json.dump({"scenes": scenes}, fh, ensure_ascii=False, indent=1)
