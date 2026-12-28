"""The Cohete and the Mussak carried and fired from the shoulder, as the Abus gun. README.txt has the details.

    python apply_fix.py <WoL folder> [--force]     apply (a backup of every file it replaces goes to
                                                   <WoL folder>\\shoulder-rockets-backup\\ first)
    python apply_fix.py <WoL folder> --check       fixed, original or other; change nothing
    python apply_fix.py <WoL folder> --restore     put the backed-up files back, byte for byte
    (a folder under steamapps is refused unless --force is given)

The work is done by wol-fixes/_common/zipfix.py, shared by the packs that only install files; its docstring has
the details. Every file must be WoL's original (originals.json) or this pack's, else nothing is written. In protoy.xml
both units lose the buttons of their two modes, as they have one, and the Cohete gets the AbusGun's turn rate and width.
Their speed stays the one of the WoL folder.
"""
import importlib.util
import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("zipfix", HERE.parent / "_common" / "zipfix.py")
zipfix = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(zipfix)

UNITS = ("Cohete", "Mussak")
BUTTONS = ("Tactic4", "Tactic3")                            # Limber Mode, Bombard Mode
# WoL's value and the AbusGun's: the Cohete still turned as a cannon and was as wide as one.
MOVES = {"Cohete": {"TurnRate": (3.0, "18.0000"), "ObstructionRadiusX": (0.99, "0.4900"), "ObstructionRadiusZ": (0.99, "0.4900")}}


def one_mode(text):
    """protoy.xml: no buttons for modes the units no longer have, and the Cohete turns and stands as the AbusGun."""
    for name in UNITS:
        unit = zipfix.one(rf'<Unit\b[^>]*\bname\s*=\s*["\']{name}["\'][^>]*>.*?</Unit>', text, f"unit {name}")
        block = re.sub(rf"[ \t]*<Command\b[^>]*>(?:{'|'.join(BUTTONS)})</Command>\r?\n", "", unit.group())
        block = zipfix.set_values(block, name, MOVES.get(name, {}))
        text = text[:unit.start()] + block + text[unit.end():]
    return text


SPEC = {
    "name": "shoulder-rockets",
    "backup": "shoulder-rockets-backup",
    "originals": "originals.json",
    "edits": {"data/protoy.xml": one_mode},
    "sources": [
        {
            "folder": "files",
            "to": ""
        }
    ]
}

if __name__ == "__main__":
    raise SystemExit(zipfix.main(SPEC, __doc__, here=HERE))
