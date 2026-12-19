"""Installing, updating and removing our dinput8.dll from a release zip (UHC-<version>.zip, its beside-another-dll
folder), with every file recorded in the journal first. fetch.py (downloads) hands this module a zip.
"""
import pathlib
import re
import tempfile
import zipfile

from . import game as gamemod

DLL = "dinput8.dll"
CFG = "engine-ext/engine-ext.cfg"
DXVK = ["dxvk/d3d9.dll", "dxvk/LICENSE.txt"]
# Files the DLL itself writes in engine-ext\ (src/engineext.cpp): recorded as absent at install, so that Restore
# everything deletes them with the DLL and the folder goes too.
OUTPUTS = ["engine-ext/engine-ext.log", "engine-ext/uhc-options.cfg", "engine-ext/uhc-recent-maps.txt"]
# The log DXVK writes in dxvk\ when Vulkan is used (rendererOption points DXVK_LOG_PATH there): recorded as absent
# when the folder is copied, so that Restore everything takes the folder away whole.
DXVK_OUTPUTS = ["dxvk/age3y_d3d9.log"]


class Release:
    """What a release zip holds for this program."""

    def __init__(self, path):
        self.path = pathlib.Path(path)
        self.zip = zipfile.ZipFile(self.path)
        names = self.zip.namelist()
        self.root = next((n.split("/")[0] for n in names if n.endswith("/beside-another-dll/" + DLL)), None)
        if self.root is None:
            raise ValueError(f"{self.path.name} has no beside-another-dll\\dinput8.dll: not a release zip")
        m = re.match(r"UHC-(\d+\.\d+\.\d+)$", self.root)
        self.version = m.group(1) if m else None
        self.names = set(names)

    def member(self, rel):
        return f"{self.root}/{rel}"

    def read(self, rel):
        return self.zip.read(self.member(rel))

    def has(self, rel):
        return self.member(rel) in self.names

    def dll_version(self):
        """The FileVersion of the zip's dinput8.dll, read from its version resource."""
        with tempfile.TemporaryDirectory() as tmp:
            p = pathlib.Path(tmp) / DLL
            p.write_bytes(self.read("beside-another-dll/" + DLL))
            return gamemod.file_version(p).get("FileVersion") or self.version

    def art_files(self):
        return sorted(n[len(self.root) + 1:] for n in self.names if n.startswith(self.root + "/art/") and not n.endswith("/"))

    def close(self):
        self.zip.close()


def install(folder, release, journal, art=False, log=print):
    """Puts dinput8.dll next to the exe and, when there is none, the template engine-ext\\engine-ext.cfg (a cfg that is
    there is kept). art: also the release's art folder (rings, bar ends, the progress pie). Returns what was written."""
    folder = pathlib.Path(folder)
    g = gamemod.GameFolder(folder)
    writes = {DLL: release.read("beside-another-dll/" + DLL)}
    if not (folder / CFG).exists():
        writes[CFG] = release.read("beside-another-dll/engine-ext/engine-ext.cfg")
    if art:
        for rel in release.art_files():
            writes[rel] = release.read(rel)
    if g.dinput8_state == "foreign":
        log(f"the folder had another dinput8.dll ({g.dinput8_info.get('ProductName') or 'unknown'}); "
            "a copy is kept for Restore everything")
    outputs = [r for r in OUTPUTS if not (folder / r).exists()] if CFG in writes else []
    entry = journal.snapshot(list(writes) + outputs, f"installed dinput8.dll {release.version or ''}".strip())
    try:
        for rel, data in writes.items():
            p = folder / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)
    except OSError:
        journal.undo(entry)
        raise
    log(f"installed dinput8.dll {release.dll_version()}" + (", the template engine-ext.cfg" if CFG in writes else "")
        + (f", {len(writes) - 2} art files" if art else ""))
    return sorted(writes)


def remove(folder, journal, log=print):
    """Deletes dinput8.dll, engine-ext.cfg and engine-ext.log, and the engine-ext folder when nothing else is in it.
    Other files there (data files of packs) stay, and the log says so."""
    folder = pathlib.Path(folder)
    rels = [r for r in [DLL, CFG] + OUTPUTS if (folder / r).exists()]
    if not rels:
        log("nothing to remove")
        return []
    journal.snapshot(rels, "removed dinput8.dll")
    for rel in rels:
        (folder / rel).unlink()
    ext = folder / "engine-ext"
    if ext.is_dir():
        left = [p.name for p in ext.iterdir()]
        if not left:
            ext.rmdir()
        else:
            log(f"engine-ext\\ still holds {', '.join(left)} (written by packs); it was left in place")
    log("removed dinput8.dll" + (" and engine-ext.cfg" if CFG in rels else ""))
    return rels


def install_art(folder, release, journal, log=print):
    """The release's art folder (aura rings, the HP bar's orange end, the progress pie) into the game's art folder."""
    rels = [r for r in release.art_files() if not (pathlib.Path(folder) / r).exists()]
    if not rels:
        log("the art folder is there already")
        return []
    journal.snapshot(rels, "copied the art folder")
    for rel in rels:
        p = pathlib.Path(folder) / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(release.read(rel))
    log(f"copied {len(rels)} art files")
    return rels


def install_dxvk(folder, release, journal, log=print):
    """The dxvk folder next to the exe (DXVK's d3d9.dll and its license), for rendererOption's Vulkan entry."""
    rels = [r for r in DXVK if release.has(r)]
    if not rels:
        raise ValueError("this release zip has no dxvk folder")
    outputs = [r for r in DXVK_OUTPUTS if not (pathlib.Path(folder) / r).exists()]
    journal.snapshot(rels + outputs, "copied the dxvk folder")
    for rel in rels:
        p = pathlib.Path(folder) / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(release.read(rel))
    log("copied dxvk\\d3d9.dll and its license")
    return rels
