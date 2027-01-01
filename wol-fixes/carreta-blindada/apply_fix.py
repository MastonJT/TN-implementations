"""Install the armoured cart that fires from its sides (Carreta blindada) in a Wars of Liberty test copy."""
import argparse
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import sys
import tempfile


HERE = Path(__file__).resolve().parent
FILES = HERE / "files"
BACKUP = "carreta-blindada-backup"
EXT_CFG = "engine-ext/engine-ext.cfg"
UNIT = "WoLWarWagon"
KEYS = ("landBroadside", "broadsideBothSides", "broadsideSoundSet", "broadsideMuzzleEffect", "broadsideAim")
# Keys with a line for each unit: the horse walks a curve in a turn, 1.75 m ahead of the point the cart turns about (its
# bone_attachpoint), with two clips of its own; the cart bends behind it; a group keeps its places round the turn.
UNIT_LINES = (f"towBend {UNIT}", f"towTurn {UNIT} 90 1.75 Canter_left Canter_right", f"groupKeepsPace {UNIT}")
PROTO = "data/protoy.xml"
TACTICS = "data/tactics/carretablindada.tactics"
PARTICLES = "art/effects/particlesets_wol.xml"
# The flash of a shot. The game places it at the muzzle's bone, turned with it: the game's own pistol particles, which start
# at the muzzle, on bones whose y axis looks out of the loophole. The musket's start 1.15 to 1.5 m ahead of the soldier's
# hand, a musket's length: on the cart they showed above the roof.
FLASH = "carreta_blindada_shot"
# The Melee stance and the attack on a building fire through a clip, whose tag names the set: the same flash at the muzzle of
# the man who fires. The game blows a tag's set the way the unit faces, so each side has copies of the four particles turned
# 90 degrees to it (<offplane>, muzzle_fx.py --turn of aoe3-blender-tools), or the flash would go to the horse.
FLASH_SETS = ((FLASH, "", "effects\\weapon_fire\\"),
              (FLASH + "_r", "bone_muzzler02", "WoL\\units\\carreta_blindada\\carreta_blindada_right_"),
              (FLASH + "_l", "bone_muzzlel02", "WoL\\units\\carreta_blindada\\carreta_blindada_left_"))
# The dust of the fall, at three places of the wreck.
DUST = "carreta_blindada_dust"
FLASH_PARTICLES = ("pistol_fire_A", "pistol_spark_A", "pistol_flair_A", "pistol_smoke_A")
ANIM = "art/WoL/units/carreta_blindada/carreta_blindada.xml"
HORSE = "art/WoL/units/carreta_blindada/carreta_blindada_horse.xml"
DAMAGE = "art/WoL/units/carreta_blindada/carreta_blindada.dmg"
OLD_ANIM, NEW_ANIM = "units\\cavalry\\war_wagon\\war_wagon.xml", "WoL\\units\\carreta_blindada\\carreta_blindada.xml"
OLD_TACTICS, NEW_TACTICS = "warwagon.tactics", "carretablindada.tactics"
# One shot per muzzle (two loopholes a side): the stock 44 per volley becomes 15 per shot.
OLD_DAMAGE, NEW_DAMAGE = 44.0, 15.0
# A side fires its muzzles one after another, each 0.25 to 1.75 ROF after the last (FUN_004CEE48): at ROF 1 a side fires
# about one shot of 15 a second (18 in 17 s in game), the stock cart's 44 every 3 s.
OLD_ROF, NEW_ROF = 3.0, 1.0
# The ranged attacks of the Stagger tactic (the default, the first in the file) and of the Defend tactic.
RANGED = ("StaggerRangedAttack", "DefendRangedAttack")
TURN_FLAG = "RotateInPlace"


def encoding(raw):
    for bom, codec in ((b"\xff\xfe", "utf-16-le"), (b"\xfe\xff", "utf-16-be"),
                       (b"\xef\xbb\xbf", "utf-8")):
        if raw.startswith(bom):
            return bom, codec
    return b"", "utf-8"


def edit_xml(path, edit):
    """The file's text edited, its byte order mark, encoding and every untouched byte kept."""
    raw = path.read_bytes()
    bom, codec = encoding(raw)
    text = raw[len(bom):].decode(codec, errors="surrogateescape")
    return bom + edit(text).encode(codec, errors="surrogateescape")


def one(pattern, text, what, flags=re.S | re.I):
    found = list(re.finditer(pattern, text, flags))
    if len(found) != 1:
        raise ValueError(f"{what}: found {len(found)} times, the pack needs exactly one")
    return found[0]


def unit_block(text, name):
    return one(rf'<Unit\b[^>]*\bname\s*=\s*["\']{name}["\'][^>]*>.*?</Unit>', text, f"unit {name} in {PROTO}")


def swap_line(block, tag, old, new, what):
    """One <tag>old</tag> of the block made <tag>new</tag>; already new is left alone."""
    values = re.findall(rf"<{tag}>([^<]*)</{tag}>", block)
    if len(values) != 1:
        raise ValueError(f"{what} has {len(values)} {tag} lines in {PROTO}")
    if values[0].strip().lower() == new.lower():
        return block
    if values[0].strip().lower() != old.lower():
        raise ValueError(f"{what} has {tag} {values[0].strip()} in {PROTO}, not {old}")
    return block.replace(f"<{tag}>{values[0]}</{tag}>", f"<{tag}>{new}</{tag}>")


def edit_proto(text):
    """The cart's anim file and tactics pointed at the pack's, its two ranged attacks' damage and ROF made per shot, and the flag
    RotateInPlace added. Every other byte is kept. The German War Wagon, which shares the stock files, is left alone."""
    unit = unit_block(text, UNIT)
    block = swap_line(unit.group(), "AnimFile", OLD_ANIM, NEW_ANIM, UNIT)
    block = swap_line(block, "Tactics", OLD_TACTICS, NEW_TACTICS, UNIT)
    for name in RANGED:
        action = one(rf"<ProtoAction>(?:(?!</ProtoAction>).)*?<Name>{name}</Name>.*?</ProtoAction>", block,
                     f"{name} of {UNIT} in {PROTO}")
        damage = one(r"<Damage>([^<]*)</Damage>", action.group(), f"the Damage of {name} of {UNIT}")
        value = float(damage.group(1))
        if value not in (OLD_DAMAGE, NEW_DAMAGE):
            raise ValueError(f"{name} of {UNIT} has Damage {value} in {PROTO}, not {OLD_DAMAGE}")
        new_action = action.group().replace(damage.group(), f"<Damage>{NEW_DAMAGE:.6f}</Damage>", 1)
        rof = one(r"<ROF>([^<]*)</ROF>", new_action, f"the ROF of {name} of {UNIT}")
        if float(rof.group(1)) not in (OLD_ROF, NEW_ROF):
            raise ValueError(f"{name} of {UNIT} has ROF {rof.group(1)} in {PROTO}, not {OLD_ROF}")
        new_action = new_action.replace(rof.group(), f"<ROF>{NEW_ROF:.6f}</ROF>", 1)
        block = block[:action.start()] + new_action + block[action.end():]
    # RotateInPlace (proto flag 129): the broadside's facing step (0x4C1020) turns a unit whose current action forbids
    # a move only when it has this flag, as the artillery does; without it the cart never turns its side to the target.
    if f"<Flag>{TURN_FLAG}</Flag>" not in block:
        last = list(re.finditer(r"([ \t]*)<Flag>[^<]*</Flag>(\r?\n)", block))
        if not last:
            raise ValueError(f"{UNIT} has no Flag line in {PROTO}")
        m = last[-1]
        block = block[:m.end()] + f"{m.group(1)}<Flag>{TURN_FLAG}</Flag>{m.group(2)}" + block[m.end():]
    return text[:unit.start()] + block + text[unit.end():]


def edit_particles(text):
    """The particle sets FLASH_SETS and DUST added at the end. Every other byte is kept. A side's set that is there with the
    game's particles, from a mod that already carries this pack as it was before 2026-12-31, gets the turned ones."""
    for name, _, stem in FLASH_SETS[1:]:
        text = re.sub(rf'<particleset\s+name\s*=\s*"{name}".*?</particleset>',
                      lambda m: re.sub(r'(filename\s*=\s*")effects[\\/]weapon_fire[\\/](?=pistol_)', lambda f: f[1] + stem, m[0], flags=re.I),
                      text, flags=re.S | re.I)
    missing = [entry for entry in FLASH_SETS + ((DUST, None, None),)
               if not re.search(rf'<particleset\s+name\s*=\s*"{entry[0]}"', text, re.I)]
    if not missing:
        return text
    end = one(r"[ \t]*</particlesetdef>", text, f"the end of {PARTICLES}")
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = []
    for name, bone, stem in missing:
        lines.append(f'\t<particleset name="{name}">')
        if name == DUST:
            particle = "WoL\\units\\carreta_blindada\\carreta_blindada_dust"
            lines += [f'\t\t<particle filename="{particle}.particle" bone="bone_dust{i}"/>' for i in (1, 2, 3)]
        else:
            where = f' bone="{bone}"' if bone else ""
            lines += [f'\t\t<particle filename="{stem}{p}.particle"{where}/>' for p in FLASH_PARTICLES]
        lines.append("\t</particleset>")
    block = "".join(line + newline for line in lines)
    head = text[:end.start()]
    return head + ("" if head.endswith("\n") else newline) + block + text[end.start():]


def desired_files(root):
    desired = {PROTO: edit_xml(root / PROTO, edit_proto), PARTICLES: edit_xml(root / PARTICLES, edit_particles)}
    for path in sorted(FILES.rglob("*")):
        if path.is_file():
            rel = path.relative_to(FILES).as_posix()
            data = path.read_bytes()
            if (root / rel).exists() and (root / rel).read_bytes() != data:
                raise ValueError(f"{rel} already exists with different data")
            desired[rel] = data
    # Loose XML must win over any previously compiled copies.
    for rel in (PROTO, PARTICLES, TACTICS, ANIM, HORSE, DAMAGE):
        desired[rel + ".xmb"] = None
    return desired


def read_optional(path):
    return path.read_bytes() if path.is_file() else None


def plan_cfg(root, managed):
    rel = EXT_CFG if managed or (root / "engine-ext").is_dir() else "Startup/wol.cfg"
    old = read_optional(root / rel) or b""
    text = old.decode("latin-1")
    have = set()
    for line in text.splitlines():
        words = line.split("//", 1)[0].replace("=", " ", 1).lower().split()
        if words:
            have.add(words[0])
            have.update((words[0], unit) for unit in words[1:])
    missing = [key for key in KEYS if key.lower() not in have]
    missing += [line for line in UNIT_LINES if tuple(line.lower().split()[:2]) not in have]
    if not missing:
        return rel, old
    newline = "\r\n" if "\r\n" in text or not text else "\n"
    added = "".join(key + newline for key in missing)
    return rel, (text.rstrip("\r\n") + (newline if text else "") + added).encode("latin-1")


def write_atomic(path, data):
    fd, name = tempfile.mkstemp(prefix=".cb-", dir=path.parent)
    tmp = Path(name)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(data)
        os.replace(tmp, path)
    finally:
        tmp.unlink(missing_ok=True)


def restore(root, backup, no_cfg=False):
    common = runpy.run_path(str(HERE.parent / "_common/zipfix.py"))
    path = backup / "manifest.json"
    if no_cfg and path.is_file():
        manifest = json.loads(path.read_text(encoding="utf-8"))
        groups = ("changed", "added", "removed")
        cfgs = {EXT_CFG, "Startup/wol.cfg"}
        if any(cfgs.intersection(manifest[key]) for key in groups):
            for key in groups:
                manifest[key] = [rel for rel in manifest[key] if rel not in cfgs]
            path = backup / "restore-without-cfg.json"
            write_atomic(path, json.dumps(manifest).encode("utf-8"))
    return common["restore"](root, backup, path)


def apply(root, backup, desired):
    before = {rel: read_optional(root / rel) for rel in desired}
    changed = {rel: data for rel, data in desired.items() if data != before[rel]}
    manifest = {"changed": [], "added": [], "removed": [], "folders": []}
    backup.mkdir()
    try:
        for rel, data in changed.items():
            original = before[rel]
            if original is None:
                manifest["added"].append(rel)
                parent = (root / rel).parent
                while not parent.exists():
                    folder = parent.relative_to(root).as_posix()
                    if folder not in manifest["folders"]:
                        manifest["folders"].append(folder)
                    parent = parent.parent
            else:
                saved = backup / rel
                saved.parent.mkdir(parents=True, exist_ok=True)
                saved.write_bytes(original)
                manifest["removed" if data is None else "changed"].append(rel)
        write_atomic(backup / "manifest.json", json.dumps(manifest, indent=1).encode("utf-8"))
    except Exception:
        shutil.rmtree(backup)
        raise
    try:
        for rel, data in changed.items():
            dst = root / rel
            if data is None:
                dst.unlink()
            else:
                dst.parent.mkdir(parents=True, exist_ok=True)
                write_atomic(dst, data)
    except OSError:
        restore(root, backup)
        raise
    print(f"applied the side-firing Carreta blindada; {len(changed)} files changed, backup in {backup}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--force", action="store_true")
    parser.add_argument("--no-cfg", action="store_true")
    operation = parser.add_mutually_exclusive_group()
    operation.add_argument("--check", action="store_true")
    operation.add_argument("--restore", action="store_true")
    args = parser.parse_args()
    root = args.folder.resolve()
    if any(part.lower() == "steamapps" for part in root.parts) and not args.force:
        raise ValueError("this is a Steam folder; work on a copy, or add --force")
    backup = root / BACKUP
    if args.restore:
        return restore(root, backup, no_cfg=args.no_cfg)
    if backup.exists() and not args.check:
        raise ValueError("already applied; run --restore first")
    desired = desired_files(root)
    if not args.no_cfg or not args.check:
        cfg = plan_cfg(root, managed=args.no_cfg)
        if not args.no_cfg:
            desired[cfg[0]] = cfg[1]
    if args.check:
        done = all(read_optional(root / rel) == data for rel, data in desired.items())
        print("Carreta blindada: " + ("applied" if done else "not applied"))
        return 0 if done else 1
    apply(root, backup, desired)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError) as error:
        sys.exit(f"apply_fix: {error}")
