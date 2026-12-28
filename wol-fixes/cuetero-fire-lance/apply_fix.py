"""The Cuetero and the Fire Lance as light artillery, with the launcher of the Cohete. README.txt has the details.

    python apply_fix.py <WoL folder> [--force]     apply (a backup of every file it replaces goes to
                                                   <WoL folder>\\cuetero-fire-lance-backup\\ first)
    python apply_fix.py <WoL folder> --check       fixed, original or other; change nothing
    python apply_fix.py <WoL folder> --restore     put the backed-up files back, byte for byte
    (a folder under steamapps is refused unless --force is given)

The work is done by wol-fixes/_common/zipfix.py, shared by the packs that only install files; its docstring has
the details. Every file must be WoL's original (originals.json) or this pack's, else nothing is written. In protoy.xml
both units become artillery (ARMOUR and SPEED below are the numbers that change) and keep one attack against units and one
against buildings; in stringtabley.xml their four English texts say so. A translated text stays as it is.
"""
import importlib.util
import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("zipfix", HERE.parent / "_common" / "zipfix.py")
zipfix = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(zipfix)

ARMOUR = {"WOLCuetero": (0.20, "0.7500"), "WOLFireLance": (0.30, "0.7500")}     # against ranged attacks: WoL's, the Cohete's
SPEED = {"MaxVelocity": (4.0, "3.0000"), "MaxRunVelocity": (6.0, "5.0000")}     # WoL's, the Cohete's
# The unit types of infantry, which the Cohete does not have. AbstractArtillery takes the place of the first.
INFANTRY = ("AbstractInfantry", "AbstractWoLInfantry", "AbstractHeavyInfantry", "AbstractSiegeTrooper", "AbstractCavalryInfantry",
            "AbstractRangedInfantry", "AbstractWoLRangedInfantry", "AbstractGunpowderTrooper")
# WoL's artillery upgrades look for an attack by these names.
ATTACKS = {"VolleyRangedAttack": "GroundAttack", "BuildingAttack": "SiegeAttack"}

LINE = "&lt;color=0.19, 0.52, 0.76&gt;line unit"
SKIRMISHER = "&lt;color=0.07, 0.68, 0.17&gt;"
TEXTS = {
    9000902: ("INF R-SK Cuetero", "AR Cuetero"),
    9000903: (f"Heavy-{SKIRMISHER}skirmisher &lt;/color&gt;that launches rockets to defeat infantry.",
              "Light artillery that launches rockets to defeat infantry."),
    9000904: (f"{SKIRMISHER}Skirmisher&lt;/color&gt;", "Light artillery"),
    83392: ("INF R-SK Fire Lance", "AR Fire Lance"),
    83393: (f"Korean infantry that fires rockets to defeat {LINE}s&lt;/color&gt;.",
            f"Korean light artillery that fires rockets to defeat {LINE}s&lt;/color&gt;."),
    83394: (f"Ranged {LINE}&lt;/color&gt;", "Light artillery"),
}


def artillery(text):
    """protoy.xml: both units with the types, armour, speed and place in the formation of the Cohete, and its two attacks."""
    for name, armour in ARMOUR.items():
        unit = zipfix.one(rf'<Unit\b[^>]*\bname\s*=\s*["\']{name}["\'][^>]*>.*?</Unit>', text, f"unit {name}")
        text = text[:unit.start()] + one_unit(unit.group(), name, armour) + text[unit.end():]
    return text


def one_unit(block, name, armour):
    block = zipfix.set_values(block, name, SPEED)
    value = zipfix.one(r'<Armor type="Ranged" value="([^"]*)"', block, f"ranged armour of {name}")
    if float(value.group(1)) not in (armour[0], float(armour[1])):
        raise ValueError(f"{name} has {value.group(1)} of ranged armour, not {armour[0]:g}")
    block = block[:value.start(1)] + armour[1] + block[value.end(1):]
    block = re.sub(r"(<FormationCategory>)Ranged(</FormationCategory>)", r"\1Protected\2", block)
    block = re.sub(r"[ \t]*<PhysicsInfo>dude</PhysicsInfo>\r?\n", "", block)    # a cannon ball throws him no more
    if "<UnitType>AbstractArtillery</UnitType>" not in block:
        first = zipfix.one(rf"<UnitType>(?:{'|'.join(INFANTRY)})</UnitType>(?!.*<UnitType>(?:{'|'.join(INFANTRY)})</UnitType>)", block,
                           f"the infantry types of {name}")
        block = block[:first.start()] + "<UnitType>AbstractArtillery</UnitType>" + block[first.end():]
    block = re.sub(rf"[ \t]*<UnitType>(?:{'|'.join(INFANTRY)})</UnitType>\r?\n", "", block)

    def attack(match):
        old = zipfix.one(r"<Name>([^<]*)</Name>", match.group(), f"an attack of {name}").group(1)
        if old in ATTACKS.values():
            return match.group()
        return match.group().replace(f"<Name>{old}</Name>", f"<Name>{ATTACKS[old]}</Name>") if old in ATTACKS else ""

    block = re.sub(r"[ \t]*<ProtoAction>.*?</ProtoAction>\r?\n", attack, block, flags=re.S)
    names = sorted(re.findall(r"<Name>([^<]*)</Name>", block))
    if names != sorted(ATTACKS.values()):
        raise ValueError(f"{name} has the attacks {', '.join(names) or 'none'}, not {' and '.join(sorted(ATTACKS.values()))}")
    return block


def texts(text):
    """stringtabley.xml: their editor names and descriptions, where they are WoL's English ones."""
    for number, (old, new) in TEXTS.items():
        row = re.compile(rf"""(<String\b[^>]*\b_locID\s*=\s*['"]{number}['"][^>]*>){re.escape(old)}(</String>)""", re.I)
        text = row.sub(lambda match: match.group(1) + new + match.group(2), text)
    return text


SPEC = {
    "name": "cuetero-fire-lance",
    "backup": "cuetero-fire-lance-backup",
    "originals": "originals.json",
    "edits": {"data/protoy.xml": artillery, "data/stringtabley.xml": texts, "translations/_originals/stringtabley.xml": texts},
    "if_present": ["translations/_originals/stringtabley.xml"],
    "sources": [
        {
            "folder": "files",
            "to": ""
        }
    ]
}

if __name__ == "__main__":
    raise SystemExit(zipfix.main(SPEC, __doc__, here=HERE))
