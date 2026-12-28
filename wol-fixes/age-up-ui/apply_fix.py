"""The age-up windows (generic, native and Asian) in the style of the new minimised interface (WoL request #151): three
layouts and one picture. README.txt has the details.

    python apply_fix.py <WoL folder> [--force]   apply (a backup of every file it replaces goes to
                                                 <WoL folder>\\age-up-ui-backup\\ first)
    python apply_fix.py <WoL folder> --check     fixed, original or other; change nothing
    python apply_fix.py <WoL folder> --restore   put the backed-up files back, byte for byte
    (a folder under steamapps is refused unless --force is given)

The work is done by wol-fixes/_common/zipfix.py, shared by the packs that only install files; its docstring has
the details. Every file must be WoL's original (originals.json) or this pack's, else nothing is written.
"""
import importlib.util
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("zipfix", HERE.parent / "_common" / "zipfix.py")
zipfix = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(zipfix)

SPEC = {
    "name": "age-up-ui",
    "backup": "age-up-ui-backup",
    "originals": "originals.json",
    "sources": [
        {"folder": "data", "to": "data"},
        {"folder": "art", "to": "art"}
    ]
}

if __name__ == "__main__":
    raise SystemExit(zipfix.main(SPEC, __doc__, here=HERE))
