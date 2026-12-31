"""What the window and the console do to a game folder: one object per folder, every change in the journal.

The rules it keeps:
- nothing is written while the game runs from the folder (GameRunning);
- a folder under steamapps is written only after the modder confirms (SteamappsNotConfirmed), and the packs then
  get --force;
- a pack writes no cfg (--no-cfg): its pack.json keys go into the cfg's managed block, with the pack's name;
- a pack is removed only when no pack applied after it changed the same files (its --restore puts whole files back).
"""
import pathlib

from . import cfgfile, dll, game as gamemod, journal as journalmod, optionsxml, packs as packsmod
from .catalog import Catalog


def win(path):
    """A game path as Windows shows it (data\\techtreey.xml)."""
    return path.replace("/", "\\")


def warning_text(w):
    """The warning of whole_file_warning as plain text (the console)."""
    out = [f"WARNING: {w['title']}."]
    for title, fs in w["files"]:
        out.append(f"  {title}: " + ", ".join(fs))
    out += [f"  - {line}" for line in w["lines"]]
    return "\n".join(out)


class GameRunning(Exception):
    pass


class SteamappsNotConfirmed(Exception):
    pass


class PackError(Exception):
    pass


class Manager:
    def __init__(self, folder, packs_root=None, journal_base=None, log=print, source=None):
        self.folder = pathlib.Path(folder)
        self.game = gamemod.GameFolder(self.folder)
        self.journal = journalmod.Journal(self.folder, journal_base)
        self.source = source  # fetch.Source: the packs and the DLL zip come from a release
        if source is not None:
            packs_root = source.packs_root
        self.packs = packsmod.load_all(packs_root) if packs_root and pathlib.Path(packs_root).is_dir() else {}
        self.catalog = Catalog.load()
        self.log = log
        self.steamapps_confirmed = False

    # --- guards --------------------------------------------------------------------------------------------------

    def guard(self):
        self.game.refresh()
        if self.game.running():
            raise GameRunning("The game is running from this folder. Close it first: files in use cannot be changed.")
        if self.game.under_steamapps and not self.steamapps_confirmed:
            raise SteamappsNotConfirmed("This folder is inside steamapps (the Steam install). Work on a copy of the "
                                        "game instead, or confirm that you really want to change this folder.")

    # --- the DLL -------------------------------------------------------------------------------------------------

    def release_zip(self, zip_path=None):
        """The DLL zip to use: the one given, else the release's (downloaded and checked)."""
        if zip_path:
            return zip_path
        if self.source is None:
            raise PackError("Choose a release zip, or connect to download the release.")
        return self.source.dll_zip()

    def install_dll(self, zip_path=None, art=False):
        self.guard()
        release = dll.Release(self.release_zip(zip_path))
        try:
            out = dll.install(self.folder, release, self.journal, art=art, log=self.log)
        finally:
            release.close()
        self.game.refresh()
        return out

    def remove_dll(self):
        self.guard()
        out = dll.remove(self.folder, self.journal, log=self.log)
        self.game.refresh()
        return out

    def install_art(self, zip_path=None):
        self.guard()
        release = dll.Release(self.release_zip(zip_path))
        try:
            return dll.install_art(self.folder, release, self.journal, log=self.log)
        finally:
            release.close()

    def install_dxvk(self, zip_path=None):
        self.guard()
        release = dll.Release(self.release_zip(zip_path))
        try:
            return dll.install_dxvk(self.folder, release, self.journal, log=self.log)
        finally:
            release.close()

    # --- the cfg -------------------------------------------------------------------------------------------------

    @property
    def cfg_path(self):
        return self.folder / dll.CFG

    def cfg(self):
        return cfgfile.CfgFile.load(self.cfg_path)

    def write_cfg(self, cfg, what):
        """Writes the cfg if it changed (a copy first, in the journal). Returns (removed, added) lines."""
        removed, added = cfg.changed_lines()
        if not removed and not added:
            return [], []
        if not self.cfg_path.parent.is_dir():
            raise PackError("There is no engine-ext folder: install the DLL first.")
        self.journal.snapshot([dll.CFG], what)
        self.cfg_path.write_bytes(cfg.render())
        for line in removed:
            self.log(f"cfg: removed  {line}")
        for line in added:
            self.log(f"cfg: added    {line}")
        return removed, added

    def save_options(self, choices, packs_chosen=()):
        """choices: {key: (on, args)}. Writes the managed block; returns (removed, added).
        The entries of the game's options screen the keys need are set up from the cfg as it will be (option_fields):
        OptionRenderer for rendererOption, a field per performance key a menuOptions line names; worked out before
        anything is written, so a missing or foreign data\\options.xml is refused with nothing changed. A key whose
        pack must be applied (needs "refuse") is refused unless the pack is applied or in packs_chosen."""
        self.guard()
        refused = [(k, p) for k, p, how in self.pack_offers(choices) if how == "refuse" and p not in packs_chosen]
        if refused:
            raise PackError(" ".join(f"{k} needs the pack {self.title(p)}, which is not applied: apply it too, or "
                                     f"untick {k}." for k, p in refused) + " Nothing was saved.")
        cfg = self.cfg()
        for key, (on, args) in choices.items():
            cfg.set_option(key, on, args)
        plan = self.field_plan(cfg)
        out = self.write_cfg(cfg, "saved the options")
        self.apply_field_plan(plan)
        return out

    # --- what a key needs: packs, and the options screen's entries -------------------------------------------------

    def needs(self, key):
        e = next((x for x in self.catalog.keys if x["key"].lower() == key.lower()), None)
        return e.get("needs", []) if e else []

    def pack_offers(self, choices):
        """[(key, pack, how)] for the keys turned on in `choices` whose pack is not applied: how is "offer" (Save asks
        to apply it too) or "refuse" (the key cannot work without it: Save refuses unless it is chosen)."""
        out = []
        for key, (on, _) in choices.items():
            if not on:
                continue
            for n in self.needs(key):
                if n.get("kind") != "pack" or n.get("optional"):
                    continue
                p = n.get("pack")
                if p in self.packs and not self.packs[p].backup_present(self.folder):
                    out.append((key, p, "refuse" if n.get("refuse") else "offer"))
        return out

    def pack_values(self, pack, keys=()):
        """The option values the keys ask of a pack they need (incomeRates: the oil panel's rates)."""
        values = {}
        for key in keys:
            for n in self.needs(key):
                if n.get("kind") == "pack" and n.get("pack") == pack:
                    values.update(n.get("values") or {})
        return values

    def option_fields(self, cfg):
        """The entries of data\\options.xml the cfg asks for."""
        want = set()
        keys = cfg.active_keys()
        if "rendereroption" in keys:
            want.add("OptionRenderer")
        named = [w for e in cfg.find("menuOptions") for w in e.args.split()]
        named += [w for args in cfg.hand_lines().get("menuoptions", []) for w in args]
        want |= {optionsxml.MENU_FIELDS[w.lower()] for w in named if w.lower() in optionsxml.MENU_FIELDS}
        return want

    def field_plan(self, cfg):
        """(text with the fields to add, encoding, [(op, name, detail)]) for the fields the cfg asks for: "add" the
        ones missing, "remove" those this program added and no key asks for any more, "keep" the ones there by hand.
        Raises PackError when a field is needed and options.xml is missing or not the game's."""
        want = self.option_fields(cfg)
        path = self.folder / optionsxml.REL
        if not path.is_file():
            if want:
                raise PackError("data\\options.xml is missing, so the game's options screen cannot get "
                                + ", ".join(optionsxml.LABELS[n] for n in sorted(want))
                                + ": is this a Wars of Liberty folder? Nothing was changed.")
            return None, None, []
        text, enc = optionsxml.read(path)
        ops = []
        for name in optionsxml.FIELDS:
            present = optionsxml.has_field(text, name)
            ours = self.journal.last_field(optionsxml.REL, name)
            if name in want and not present:
                try:
                    text, where = optionsxml.add(text, name)
                except optionsxml.NotTheGames as e:
                    raise PackError(f"{e}. {optionsxml.LABELS[name].capitalize()} was not added and nothing was "
                                    "changed; docs/bug-fixes.md has the field to add by hand.") from None
                ops.append(("add", name, where))
            elif name in want and present and not ours:
                ops.append(("keep", name, f"data\\options.xml has {optionsxml.LABELS[name]} already (not added by "
                                          "this program); left as it is"))
            elif name not in want and present and ours:
                ops.append(("remove", name, ours))
            elif name not in want and present:
                ops.append(("keep", name, f"data\\options.xml keeps {optionsxml.LABELS[name]}: this program did not "
                                          "add it"))
        return text, enc, ops

    def apply_field_plan(self, plan):
        text, enc, ops = plan
        adds = [o for o in ops if o[0] == "add"]
        if adds:
            for _, name, _ in adds:
                self.journal.record_field(optionsxml.REL, name, f"added {optionsxml.LABELS[name]} to "
                                                                "data\\options.xml")
            (self.folder / optionsxml.REL).write_bytes(optionsxml.encode(text, enc))
            for _, name, where in adds:
                self.log(f"data\\options.xml: added {optionsxml.LABELS[name]}, {where}")
        for op, name, detail in ops:
            if op == "remove":
                self.journal.undo(detail)
                self.log(f"data\\options.xml: took out {optionsxml.LABELS[name]} this program had added")
            elif op == "keep" and name in self.option_fields(self.cfg()):
                self.log(detail)

    def renderer_field(self):
        """"ours" (this program added it), "other" (there, by hand or another tool), "none", or "no file"."""
        path = self.folder / optionsxml.REL
        if not path.is_file():
            return "no file"
        text, _ = optionsxml.read(path)
        if not optionsxml.has_field(text):
            return "none"
        return "ours" if self.journal.last_field(optionsxml.REL, optionsxml.NAME) else "other"

    def recommended(self):
        return {e["key"]: (True, e["recommended_args"] or "") for e in self.catalog.recommended()}

    def apply_recommended(self):
        return self.save_options(self.recommended())

    # --- packs ---------------------------------------------------------------------------------------------------

    def pack_status(self, name):
        """(status, the check's output); a pack another applied pack includes (faith-panel in oil-panel with its
        faith row) is "in <that pack's title>"."""
        for other, p in self.packs.items():
            if name in p.conflicts and other != name and p.backup_present(self.folder):
                return f"in {p.title}", ""
        return self.packs[name].status(self.folder)

    def applied_values(self, name):
        """The option values the pack was applied with by this program, or None."""
        e = self.journal.last_pack(name)
        return dict(e.get("values") or {}) if e else None

    def applied_packs(self):
        """Names of the packs whose backup is in the folder."""
        return [n for n, p in self.packs.items() if not p.external and p.backup_present(self.folder)]

    def download_pack(self, name):
        """Downloads a pack (and its dependencies) from the release; returns the names unpacked."""
        if self.source is None:
            return []
        done = self.source.ensure_pack(name)
        for n in done:
            p = packsmod.Pack(self.source.packs_root / n)
            if not p.meta.get("hidden"):  # _common: shared code, never listed
                self.packs[n] = p
            self.log(f"got the pack {n} from release {self.source.version} (SHA-256 checked)")
        return done

    def apply_pack(self, name, values=None, log_output=True):
        self.guard()
        self.download_pack(name)
        pack = self.packs[name]
        values = dict(pack.defaults(), **(values or {}))
        if pack.external:
            raise PackError(f"{pack.title} needs {pack.external}: run it from the console (its README.txt says how).")
        problems = pack.validate(values)
        if problems:
            raise PackError("; ".join(problems))
        for dep in pack.depends:
            if dep not in self.packs and not dep.startswith("_"):  # _common: shared code, not a pack of its own
                raise PackError(f"{pack.title} needs the pack {dep} next to it (its files are used); it is missing.")
        for need in pack.requires_applied:  # a pack that goes on top of another (campaign-historical)
            if need not in self.packs:
                raise PackError(f"{pack.title} goes on top of the pack {need}, which is missing.")
            if not self.packs[need].backup_present(self.folder):
                self.log(f"{pack.title} goes on top of {self.packs[need].title}: applying that pack first")
                self.apply_pack(need, None, log_output)
        for other in pack.excludes:  # the same file, two versions: one or the other (maps-koth, maps)
            if other in self.packs and self.packs[other].backup_present(self.folder):
                raise PackError(f"{pack.title} and {self.packs[other].title} replace the same files: remove "
                                f"{self.packs[other].title} first.")
        for other in pack.conflicts:
            if other in self.packs and self.packs[other].backup_present(self.folder):
                if self.journal.last_pack(other) is None:
                    raise PackError(f"{self.packs[other].title} is applied (not by this program); {pack.title} "
                                    f"includes it: remove it first.")
                self.log(f"{pack.title} includes {self.packs[other].title}: removing that pack first")
                self.remove_pack(other)
        if pack.backup_present(self.folder):
            raise PackError(f"{pack.title} is applied already: remove it first to apply it with other options.")
        if pack.keys(values) and not self.cfg_path.parent.is_dir():
            raise PackError(f"{pack.title} needs keys in engine-ext\\engine-ext.cfg: install the DLL first.")
        dirs = journalmod.all_dirs(self.folder)
        r = pack.apply(self.folder, values, force=self.game.under_steamapps)
        if log_output:
            for line in r.output.strip().splitlines():
                self.log(f"{name}: {line}")
        if not r.ok:
            if pack.backup_present(self.folder):  # it wrote something before it stopped: keep a way back
                self.journal.record_pack(name, pack.args(values), dirs, values, pack.folder)
            raise PackError(f"{pack.title}: {r.message or 'it stopped'}")
        self.journal.record_pack(name, pack.args(values), dirs, values, pack.folder)
        keys = pack.keys(values)
        if keys:
            cfg = self.cfg()
            for key, args, mode in keys:
                how = cfg.add_pack_line(name, key, args, mode)
                if how == "by hand":
                    self.log(f"cfg: {key} is set by hand outside the program's block; left as it is")
                elif how == "different":
                    self.log(f"cfg: {key} is already there with other arguments; they were kept")
            self.write_cfg(cfg, f"the keys of {name}")
        self.log(f"applied {pack.title}")
        return r

    def overlapping_later(self, name):
        """Packs applied after `name` (by the journal's order, else any applied one) that changed a file it changed."""
        mine = set(packsmod.backup_files(self.folder, self.packs[name])) - {self.packs[name].meta.get("backup")}
        entry = self.journal.last_pack(name)
        later = []
        if entry is not None:
            seen = False
            for e in self.journal.entries:
                if e is entry:
                    seen = True
                elif seen and e["type"] == "pack":
                    later.append(e["pack"])
        out = []
        for other in later:
            if other in self.packs and self.packs[other].backup_present(self.folder):
                theirs = set(packsmod.backup_files(self.folder, self.packs[other]))
                shared = sorted(f for f in mine & theirs if "/" in f or "." in f)
                if shared:
                    out.append((other, shared))
        return out

    def remove_pack(self, name):
        self.guard()
        self.download_pack(name)
        pack = self.packs[name]
        if not pack.backup_present(self.folder):
            raise PackError(f"{pack.title} is not applied (no backup of it in the folder).")
        blocking = self.overlapping_later(name)
        if blocking:
            raise PackError(f"Remove {', '.join(self.packs[o].title for o, _ in blocking)} first: applied after "
                            f"{pack.title}, it changed the same files ({', '.join(blocking[0][1][:3])}).")
        entry = self.journal.last_pack(name)
        if entry is not None:
            self.journal.undo(entry, self._restore_pack)
        else:  # applied before the program: keep a copy of what its --restore changes
            snap = self.journal.snapshot(packsmod.backup_files(self.folder, pack), f"removed the pack {name}")
            if not self._restore_pack(name):
                self.journal.undo(snap)
                raise PackError(f"{pack.title}: its --restore failed")
        cfg = self.cfg()
        cfg.drop_pack(name, [(k, a) for k, a, m in pack.keys(every=True) if m == "merge"])
        self.write_cfg(cfg, f"dropped the keys of {name}")
        self.log(f"removed {pack.title}")

    def _restore_pack(self, name):
        if name not in self.packs:  # applied from another packs folder (a release's cache): use that copy
            e = self.journal.last_pack(name)
            if e and e.get("pack_folder") and (pathlib.Path(e["pack_folder"]) / "pack.json").exists():
                self.packs[name] = packsmod.Pack(e["pack_folder"])
        self.download_pack(name)
        r = self.packs[name].restore(self.folder, force=self.game.under_steamapps)
        for line in r.output.strip().splitlines():
            self.log(f"{name}: {line}")
        return r.ok

    # --- several packs at once -----------------------------------------------------------------------------------

    def title(self, name):
        return self.packs[name].title if name in self.packs else name

    def download_packs(self, names, progress=None, cancel=None):
        """Downloads several packs in one go (fetch.Source.ensure_packs). Returns [(name, outcome, reason)], outcome
        "done", "skipped" or "failed"."""
        if self.source is None:
            return [(n, "skipped", "its files are here already (a local packs folder)") for n in names]
        todo = [n for n in names if not self.packs[n].downloaded]
        out = [(n, "skipped", "downloaded already") for n in names if n not in todo]
        if not todo:
            return out
        complete, failed = self.source.ensure_packs(todo, progress, cancel)
        for n in complete:
            p = packsmod.Pack(self.source.packs_root / n)
            if not p.meta.get("hidden"):
                self.packs[n] = p
            self.log(f"got the pack {n} from release {self.source.version} (SHA-256 checked)")
        for n in todo:
            if n in failed:
                out.append((n, "skipped" if failed[n] == "cancelled" else "failed", failed[n]))
            elif n in complete:
                out.append((n, "done", ""))
        return out

    def plan_apply(self, names):
        """(order, skipped) for applying `names`: the packs that go first (requires_applied, depends) before the
        ones that need them, the others in the order given; skipped = {name: reason} (applied already, console
        only, included in another ticked pack). Raises PackError, before anything is written, when two of them
        replace the same files ("excludes"), or one would replace the files of an applied pack that does."""
        skipped, chosen = {}, []
        for n in names:
            p = self.packs[n]
            if p.external:
                skipped[n] = f"console only: it needs {p.external}"
            elif p.backup_present(self.folder):
                skipped[n] = "applied already"
            else:
                chosen.append(n)
        for n in list(chosen):
            for b in self.packs[n].conflicts:
                if b in chosen and n in chosen:
                    chosen.remove(b)
                    skipped[b] = f"{self.title(n)} includes it"
        problems = []
        for i, n in enumerate(chosen):
            for x in self.packs[n].excludes:
                if x in chosen[i + 1:]:
                    problems.append(f"{self.title(n)} and {self.title(x)} replace the same files: tick only one "
                                    f"of them.")
                elif x in self.packs and x not in chosen and self.packs[x].backup_present(self.folder):
                    problems.append(f"{self.title(n)} replaces the same files as {self.title(x)}, which is applied: "
                                    f"remove {self.title(x)} first.")
        if problems:
            raise PackError(" ".join(problems))
        for n in list(chosen):
            for r in self.packs[n].requires_applied:
                if r in self.packs and r not in chosen and not self.packs[r].backup_present(self.folder):
                    chosen.append(r)  # applied first by the order below

        def needs(n):
            p = self.packs[n]
            out = [d for d in p.requires_applied + p.depends if d in chosen]
            if not p.replaces_whole:  # a pack that edits files in place goes after one that replaces them whole
                mine = {f.lower() for f in p.edits}
                out += [w for w in chosen if w != n and mine & {f.lower() for f in self.packs[w].replaces_whole}]
            return out

        order = []

        def visit(n, path=()):
            if n in order or n in path:
                return
            for d in needs(n):
                visit(d, path + (n,))
            order.append(n)

        for n in chosen:
            visit(n)
        return order, skipped

    def whole_file_warning(self, names):
        """None, or what to say before applying packs (of `names`) that replace whole game files:
        {"title", "files": [(pack title, [paths])], "lines": [short sentences], "applied": [titles]}."""
        whole = [n for n in names if n in self.packs and self.packs[n].replaces_whole]
        if not whole:
            return None
        files = {}
        for n in whole:
            for f in self.packs[n].replaces_whole:
                files.setdefault(f, []).append(n)
        family = set(whole) | {r for n in whole for r in self.packs[n].requires_applied}
        family |= {o for o, p in self.packs.items() if set(p.requires_applied) & set(whole)}
        others, applied = [], []
        for o, p in self.packs.items():
            if o in family:
                continue
            touched = sorted((set(p.edits) | set(p.replaces_whole)) & set(files))
            if touched:
                if p.backup_present(self.folder):
                    applied.append(f"{p.title} ({', '.join(win(f) for f in touched[:3])})")
                else:
                    others.append(p.title)
        one = len(whole) == 1
        it, its, obj = ("it", "its", "it") if one else ("they", "their", "them")
        lines = []
        names_txt = ", ".join(others[:5]) + (f" and {len(others) - 5} more" if len(others) > 5 else "")
        lines.append(f"While {it} {'is' if one else 'are'} on, {its} copies are used: changes in these files are "
                     f"lost until you remove {obj}: your own edits, and other packs'"
                     + (f" ({names_txt})" if names_txt else "") + ".")
        if applied:
            lines.append("Applied now in this folder: " + "; ".join(applied) + ". The program refuses to replace "
                         "files that are not WoL's own: remove " + ("it" if len(applied) == 1 else "them")
                         + " first, and apply " + ("it" if len(applied) == 1 else "them") + " again after.")
        else:
            lines.append("The program refuses if these files are not WoL's own, so nothing is lost by mistake.")
        lines.append(f"In a batch {it} {'goes' if one else 'go'} first; the packs that edit these files can be "
                     "applied after, on top.")
        lines.append(f"A WoL update of these files does not reach players while {it} {'is' if one else 'are'} on: "
                     f"after an update, remove {obj} and apply {obj} again.")
        lines.append("Remove puts the exact previous files back.")
        title = (f"{self.packs[whole[0]].title} replaces whole game files" if one
                 else f"{len(whole)} packs replace whole game files")
        listed = []
        for n in whole:
            fs = [win(f) for f in self.packs[n].replaces_whole]
            listed.append((self.packs[n].title, fs[:8] + ([f"and {len(fs) - 8} more"] if len(fs) > 8 else [])))
        return {"title": title, "files": listed, "lines": lines, "applied": applied, "packs": whole}

    def plan_remove(self, names):
        """(order, skipped) for removing `names`: the last applied first (the journal's order), packs applied
        before the program (not in the journal) last; skipped = {name: "not applied"}."""
        skipped = {n: "not applied" for n in names if not self.packs[n].backup_present(self.folder)}
        chosen = [n for n in names if n not in skipped]
        pos = {e["pack"]: i for i, e in enumerate(self.journal.entries) if e["type"] == "pack"}
        return sorted(chosen, key=lambda n: -pos.get(n, -1)), skipped

    def run_batch(self, kind, order, values=None, cancel=None, progress=None):
        """Applies ("apply") or removes ("remove") the packs of `order`, one after the other. One that fails does
        not stop the others, but a pack that needs a failed one is skipped (apply: it depends on it or goes on top
        of it; remove: the failed one goes on top of it). cancel (a threading.Event) stops before the next pack.
        progress(i, n, name) before each. Returns [(name, outcome, reason)]."""
        values = values or {}
        results, failed = [], set()
        for i, n in enumerate(order):
            if cancel is not None and cancel.is_set():
                results.append((n, "skipped", "cancelled"))
                continue
            p = self.packs[n]
            if kind == "apply":
                blockers = [d for d in p.requires_applied + p.depends if d in failed]
                why = "it needs {}, which failed"
            else:
                blockers = [d for d in failed if n in self.packs[d].requires_applied]
                why = "{} goes on top of it and could not be removed"
            if blockers:
                failed.add(n)
                results.append((n, "skipped", why.format(self.title(blockers[0]))))
                continue
            if progress:
                progress(i, len(order), n)
            try:
                if kind == "apply":
                    self.apply_pack(n, values.get(n))
                else:
                    self.remove_pack(n)
                results.append((n, "done", ""))
            except Exception as e:  # noqa: BLE001 - reported in the summary, the others go on
                failed.add(n)
                results.append((n, "failed", str(e)))
                self.log(f"{self.title(n)}: failed: {e}")
        return results

    # --- everything ----------------------------------------------------------------------------------------------

    def restore_everything(self):
        self.guard()
        n = len(self.journal.entries)
        self.journal.restore_everything(self._restore_pack, log=self.log)
        self.game.refresh()
        self.log(f"restored everything: {n} change(s) undone")
        return n
