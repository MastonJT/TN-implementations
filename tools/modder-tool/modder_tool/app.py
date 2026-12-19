"""Engine Ext Manager: the window (tkinter, the OS theme).

Three tabs (Game, Options, Packs) and a status bar with the log and "Restore everything". The long work (a pack's
script, the status of every pack) runs in a worker thread; the window stays usable and shows "Working...".
Every change goes through manager.Manager, which keeps the journal.

The start never waits on the network: the window shows at once with the last game folder; the packs of the last
complete cache are listed at once; GitHub is asked in a worker thread (a line and a progress bar at the bottom),
and the list is refreshed only when a newer release is out. The times of these steps go to start.log in the
program's folder (%LOCALAPPDATA%, EngineExtManager).
"""
import ctypes
import json
import os
import pathlib
import queue
import sys
import threading
import time
import tkinter as tk
from tkinter import filedialog, ttk

from . import dll, fetch, links, manager as managermod, search, selfupdate, theme as thememod
from .catalog import Catalog

TITLE = "Engine Ext Manager"
RECHECK_S = float(os.environ.get("ENGINE_EXT_MANAGER_RECHECK") or 4 * 3600)  # the check for a newer release, again
RESTART_WAIT_S = 90  # how long the old exe waits for the new one's window before it closes anyway
SUBTITLE = "engine-ext (dinput8.dll) and the WoL packs"
PAD = 8
STATUS_KIND = {"applied": "applied", "partial": "partial", "not applied": "muted", "unknown": "failed",
               "console only": "muted", "checking...": "muted", "not downloaded": "muted",
               "applied, not downloaded": "applied", "included": "applied"}
STATUS_COLOURS = STATUS_KIND  # the status names the list colours (the colour comes from the theme's palette)
OUTCOME = {"done": "Done", "skipped": "Skipped", "failed": "Failed"}
WHOLE_MARK = "\u26a0 replaces whole files"  # beside a pack that replaces whole game files (pack.json replaces_whole_files)
# reasons a ticked pack is left as it is that need no row of their own (Select all, then Remove)
PLAIN_SKIPS = ("not applied", "applied already", "downloaded already", "its files are here already")
DEFAULT_PACKS = pathlib.Path(__file__).resolve().parents[3] / "wol-fixes"
DEFAULT_ZIP_DIRS = [pathlib.Path(__file__).resolve().parents[3] / "dist"]
# Keys that draw art of the release's art folder: the art box is ticked when one of them is on.
ART_KEYS = {"displayedRange": "its range rings (art\\effects\\uhc_rings)",
            "veterancyBonus": "its rank marks (art\\effects\\uhc_rings)",
            "overhealHitpointBars": "the orange end of the HP bar (art\\ui\\uhc)",
            "nurseryFactor": "the progress pie (art\\ui\\uhc\\pie)",
            "cardCountBadges": "its badges x3 to x9 (art\\ui\\uhc\\badges)",
            "multiLaunchpoint": "the cannon icon of its panel row (art\\ui\\uhc)"}
NEXT_STEPS = [("folder", "Choose the game folder: a copy of the game with age3y.exe."),
              ("dll", "Install the DLL (the Install button above)."),
              ("options", "In Options, press Recommended, then Save."),
              ("packs", "In Packs, apply the packs you want."),
              ("play", "Start the game: engine-ext\\engine-ext.log says \"applied\" for each key.")]


def human_size(n):
    for unit in ("B", "KB", "MB", "GB"):
        if n < 1024 or unit == "GB":
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.1f} {unit}"
        n /= 1024


class ScrollFrame(ttk.Frame):
    """A frame whose inner frame scrolls vertically (the mouse wheel too)."""
    instances = []  # their canvases take the theme's background (App.apply_theme)
    background = None

    def __init__(self, parent):
        super().__init__(parent)
        # width: a small request; the rows wrap to the width the canvas gets (a default 10 cm would push the
        # pane wider than a small window has room for)
        self.canvas = tk.Canvas(self, highlightthickness=0, borderwidth=0, width=120)
        if ScrollFrame.background:
            self.canvas.configure(background=ScrollFrame.background)
        ScrollFrame.instances.append(self)
        self.bar = ttk.Scrollbar(self, orient="vertical", command=self.canvas.yview)
        self.inner = ttk.Frame(self.canvas)
        self.window = self.canvas.create_window(0, 0, window=self.inner, anchor="nw")
        self.canvas.configure(yscrollcommand=self.bar.set)
        self.canvas.grid(row=0, column=0, sticky="nsew")
        self.bar.grid(row=0, column=1, sticky="ns")
        self.rowconfigure(0, weight=1)
        self.columnconfigure(0, weight=1)
        self.inner.bind("<Configure>", lambda e: self.canvas.configure(scrollregion=self.canvas.bbox("all")))
        self.canvas.bind("<Configure>", lambda e: self.canvas.itemconfigure(self.window, width=e.width))
        self.canvas.bind("<Enter>", lambda e: self.canvas.bind_all("<MouseWheel>", self._wheel))
        self.canvas.bind("<Leave>", lambda e: self.canvas.unbind_all("<MouseWheel>"))

    def _wheel(self, event):
        self.canvas.yview_scroll(int(-event.delta / 120), "units")

    def top(self):
        self.canvas.yview_moveto(0)


class App:
    def __init__(self, root, folder=None, packs_root=DEFAULT_PACKS, zip_path=None, journal_base=None, source=None,
                 online=True, remember=True, theme=None, open_links=True, updated=None):
        self.root = root
        self.open_links = open_links  # False in the drive steps: a link is only logged
        self.opened = []  # the pages opened (the drive steps and the tests read it)
        self.remember = remember  # the last game folder, in settings.json (not in the drive steps)
        self.marks = []
        self.connecting = False
        self.s = root.tk.call("tk", "scaling") * 72 / 96  # 1.0 at 96 dpi
        self.packs_root = pathlib.Path(packs_root)
        self.journal_base = journal_base
        self.catalog = Catalog.load()
        self.program_version = self.catalog.version  # the bundled catalog's: this program's version
        self.m = None
        self.busy = False
        self.running = False
        self.tasks = queue.Queue()
        self.pack_status = {}
        self.ticked = set()  # the packs ticked in the Packs tab
        self.pack_values = {}  # {pack: its form's values}, kept when another pack is shown
        self.form_pack = None  # the pack whose form is shown
        self.cancel = threading.Event()  # set by Cancel: a batch stops after the current pack
        self.batch_on = False
        self.dialog = None  # the confirmation or the summary (a Toplevel), for the screenshots
        self.option_vars = {}
        self.search_view = False  # the Options tab shows "Search results" instead of a group
        self.search_results = None
        self._search_after = None
        self._pack_search_after = None
        self.source = source
        self.release_error = None
        fetch.LOG = self.log  # retries of downloads are logged (thread safe: through the queue)
        self.latest = None  # the latest release on GitHub, when it was reached: {"version", "tag", "html_url", "assets"}
        # the update bar (selfupdate.py): Later hides it until the next start, Skip this version until a newer one
        self.skip_version = self.settings().get("skip_version") if remember else None
        self.later_version = None
        self.dll_line_later = False
        self.update_state = "updated" if updated else None  # waiting, ready, downloading, restarting, failed, updated
        self.update_message = ""
        self.update_proc = None
        self.can_self_update = selfupdate.frozen()  # from the source code: the bar and the link only
        self.rechecking = False
        self.exited = False
        self.art_by_user = False
        self.zip_path = tk.StringVar(value=str(zip_path or ("" if source else self.find_zip() or "")))
        root.title(f"{TITLE} {self.program_version} - {SUBTITLE}")
        # the theme: the saved choice (System, Light, Dark); the drive steps start in Light unless told otherwise
        self.theme_choice = thememod.normalise(theme or (self.settings().get("theme") if remember else "light"))
        self.mode = thememod.resolve(self.theme_choice)
        self.build()
        self.root.after(100, self.poll)
        self.root.after(3000, self.follow_system)
        self.root.after(0, lambda: self.mark("window shown"))
        last = self.settings().get("folder") if remember and not folder else None
        if folder:
            self.set_folder(folder)
        elif last and (pathlib.Path(last) / "age3y.exe").is_file():
            self.set_folder(last)
        else:
            self.refresh_all()
        if online and source is None:
            self.connecting = True  # the Packs tab shows "Loading the pack list..." from the first frame
            self.fill_pack_tree()
            self.root.after(0, self.connect)  # after the first frame: the window never waits for the network
            self.root.after(int(RECHECK_S * 1000), self.recheck)
        if updated:
            self.log(f"updated from {updated} to {self.program_version}")
            self.root.after(300, lambda: selfupdate.write_started(self.program_version))
        self.refresh_update_bar()
        if selfupdate.frozen():
            threading.Thread(target=self.remove_old_exe, daemon=True).start()

    # --- helpers -------------------------------------------------------------------------------------------------

    def mark(self, what):
        """A step of the start, with its time, in start.log (read by tools/modder-tool/measure_start.py)."""
        if not self.remember:
            return
        self.marks.append((what, time.time()))
        try:
            f = fetch.home() / "start.log"
            f.parent.mkdir(parents=True, exist_ok=True)
            mode = "w" if len(self.marks) == 1 else "a"
            with open(f, mode, encoding="utf-8") as out:
                out.write(f"start: {what} at {time.time():.3f}\n")
        except OSError:
            pass

    @staticmethod
    def settings_path():
        return fetch.home() / "settings.json"

    def settings(self):
        try:
            return json.loads(self.settings_path().read_text(encoding="utf-8"))
        except (OSError, ValueError):
            return {}

    def save_settings(self, **values):
        if not self.remember:
            return
        data = dict(self.settings(), **values)
        try:
            self.settings_path().parent.mkdir(parents=True, exist_ok=True)
            self.settings_path().write_text(json.dumps(data, indent=1), encoding="utf-8")
        except OSError:
            pass

    def net_status(self, text, i=None, n=None):
        """The line at the bottom while the program talks to GitHub: an indeterminate bar, or i of n; None hides it."""
        if text is None:
            self.net_bar.stop()
            self.net_box.grid_remove()
            return
        self.net_box.grid()
        self.net_text.set(text)
        if i is None:
            if str(self.net_bar.cget("mode")) != "indeterminate":
                self.net_bar.configure(mode="indeterminate")
            self.net_bar.start(15)
        else:
            self.net_bar.stop()
            self.net_bar.configure(mode="determinate", maximum=max(1, n), value=i)

    def px(self, n):
        """n pixels at 96 dpi, in this screen's pixels."""
        return int(n * self.s)

    def find_zip(self):
        for d in DEFAULT_ZIP_DIRS:
            zips = sorted(d.glob("UHC-*.zip"), key=lambda p: [int(x) if x.isdigit() else x for x in
                                                               p.stem[4:].replace("-", ".").split(".")])
            if zips:
                return zips[-1]
        return None

    def log(self, text):
        """Thread safe: the worker threads log through the queue."""
        self.tasks.put(("log", text))

    def _log_now(self, text):
        self.log_text.configure(state="normal")
        self.log_text.insert("end", text + "\n")
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def poll(self):
        try:
            while True:
                kind, payload = self.tasks.get_nowait()
                if kind == "log":
                    self._log_now(payload)
                elif kind == "call":
                    payload()
        except queue.Empty:
            pass
        self.root.after(80, self.poll)

    def run(self, what, fn, done=None):
        """fn() in a worker thread; done(result or exception) back in the window's thread."""
        if self.busy:
            return
        self.set_busy(True, what)

        def work():
            try:
                result = fn()
            except Exception as e:  # shown to the modder, never a crash
                result = e
            self.tasks.put(("call", lambda: self._finish(result, done)))

        threading.Thread(target=work, daemon=True).start()

    def _finish(self, result, done):
        self.set_busy(False)
        if isinstance(result, managermod.SteamappsNotConfirmed):
            self.show_error(str(result))
        elif isinstance(result, managermod.GameRunning):
            self.show_error(str(result))
        elif isinstance(result, Exception):
            self.show_error(f"{result}")
        if done:
            done(result)
        self.refresh_all()
        if getattr(self, "refresh_later", False) and not self.busy:
            self.refresh_later = False
            self.refresh_packs()
        if self.update_state == "waiting" and not self.busy and not self.batch_on:
            self.update_state = "ready"
            self.log("the work is done: the update can start")
            self.refresh_update_bar()

    def show_error(self, text, retry=False):
        self._log_now("error: " + text)
        self.error_text.set(text)
        if retry:
            self.retry_button.grid()
        else:
            self.retry_button.grid_remove()
        self.error_bar.grid()
        self.error_label.refit()

    def on_try_again(self):
        self.error_bar.grid_remove()
        self.connect()

    def set_busy(self, on, what=""):
        self.busy = on
        self.busy_text.set(f"Working: {what}..." if on else "")
        self.root.configure(cursor="watch" if on else "")
        self.update_pack_buttons()

    # --- layout --------------------------------------------------------------------------------------------------

    def build(self):
        self.style = style = ttk.Style(self.root)
        thememod.apply(self.root, style, self.mode, self.px)
        self.pal = thememod.palette(self.mode)
        ScrollFrame.background = self.pal["bg"] if self.mode == "dark" else None
        self.box_off, self.box_on = thememod.box_images(tk, self.mode, self.px(14))

        outer = ttk.Frame(self.root, padding=PAD)
        outer.grid(row=0, column=0, sticky="nsew")
        self.root.rowconfigure(0, weight=1)
        self.root.columnconfigure(0, weight=1)
        outer.columnconfigure(0, weight=1)
        outer.rowconfigure(3, weight=1)

        self.build_update_bar(outer)

        # the error bar (hidden until something fails)
        self.error_text = tk.StringVar()
        self.error_bar = ttk.Frame(outer, style="Err.TFrame", padding=(PAD, 6))
        self.error_bar.grid(row=1, column=0, sticky="ew", pady=(0, PAD))
        self.error_bar.columnconfigure(0, weight=1)
        self.error_label = ttk.Label(self.error_bar, textvariable=self.error_text, style="Err.TLabel",
                                     wraplength=self.px(900), justify="left")
        self.error_label.grid(row=0, column=0, sticky="w")
        self.retry_button = ttk.Button(self.error_bar, text="Try again", command=self.on_try_again)
        self.retry_button.grid(row=0, column=1, padx=(PAD, 0))
        ttk.Button(self.error_bar, text="Dismiss", command=self.error_bar.grid_remove).grid(row=0, column=2, padx=(PAD, 0))
        self.retry_button.grid_remove()
        self.error_bar.grid_remove()
        self.fit_bar(self.error_bar, self.error_label)

        # the warning bar (steamapps, the game running)
        self.warn_text = tk.StringVar()
        self.warn_bar = ttk.Frame(outer, style="Warn.TFrame", padding=(PAD, 6))
        self.warn_bar.grid(row=2, column=0, sticky="ew", pady=(0, PAD))
        self.warn_bar.columnconfigure(0, weight=1)
        self.warn_label = ttk.Label(self.warn_bar, textvariable=self.warn_text, style="Warn.TLabel",
                                    wraplength=self.px(900), justify="left")
        self.warn_label.grid(row=0, column=0, sticky="w")
        self.steam_ok = tk.BooleanVar(value=False)
        self.steam_check = ttk.Checkbutton(self.warn_bar, text="I understand: change this folder anyway",
                                           variable=self.steam_ok, style="Warn.TCheckbutton",
                                           command=self.on_steam_ok)
        self.steam_check.grid(row=1, column=0, sticky="w", pady=(4, 0))
        self.warn_bar.grid_remove()
        self.fit_bar(self.warn_bar, self.warn_label)

        self.nb = ttk.Notebook(outer)
        self.nb.grid(row=3, column=0, sticky="nsew")
        self.tab_game = ttk.Frame(self.nb, padding=PAD * 1.5)
        self.tab_options = ttk.Frame(self.nb, padding=PAD * 1.5)
        self.tab_packs = ttk.Frame(self.nb, padding=PAD * 1.5)
        self.nb.add(self.tab_game, text="  Game  ")
        self.nb.add(self.tab_options, text="  Options  ")
        self.nb.add(self.tab_packs, text="  Packs  ")
        self.build_game()
        self.build_options()
        self.build_packs()
        self.build_status(outer)
        self.root.after(0, lambda: thememod.title_bar(self.root, self.mode == "dark"))

    def build_update_bar(self, outer):
        """The bar across the top when a newer release is out (and, below it, when the game's DLL is older)."""
        bar = self.update_bar = ttk.Frame(outer, style="Note.TFrame", padding=(PAD, 6))
        bar.grid(row=0, column=0, sticky="ew", pady=(0, PAD))
        bar.columnconfigure(0, weight=1)
        self.update_text = tk.StringVar()
        self.update_label = ttk.Label(bar, textvariable=self.update_text, style="Note.TLabel",
                                      wraplength=self.px(560), justify="left")
        self.update_label.grid(row=0, column=0, sticky="w")
        self.update_page = self.link(bar, "What's new", "", note=True)
        self.update_page.grid(row=0, column=1, padx=(PAD, 0))
        self.b_update_now = ttk.Button(bar, text="Update now", command=self.on_update_now)
        self.b_update_now.grid(row=0, column=2, padx=(PAD, 0))
        self.b_update_later = ttk.Button(bar, text="Later", command=self.on_update_later)
        self.b_update_later.grid(row=0, column=3, padx=(PAD, 0))
        self.b_update_skip = ttk.Button(bar, text="Skip this version", command=self.on_update_skip)
        self.b_update_skip.grid(row=0, column=4, padx=(PAD, 0))
        self.update_progress = ttk.Progressbar(bar, mode="determinate", maximum=1, value=0)
        self.update_progress.grid(row=1, column=0, columnspan=5, sticky="ew", pady=(6, 0))
        self.dll_line_text = tk.StringVar()
        self.dll_line_label = ttk.Label(bar, textvariable=self.dll_line_text, style="Note.TLabel", justify="left")
        self.dll_line_label.grid(row=2, column=0, sticky="w", pady=(6, 0))
        self.b_dll_line = ttk.Button(bar, text="Update", command=self.on_install)
        self.b_dll_line.grid(row=2, column=2, padx=(PAD, 0), pady=(6, 0))
        self.b_dll_line_later = ttk.Button(bar, text="Later", command=self.on_dll_line_later)
        self.b_dll_line_later.grid(row=2, column=3, padx=(PAD, 0), pady=(6, 0))
        bar.grid_remove()
        self.fit_bar(bar, self.update_label)
        self.fit_bar(bar, self.dll_line_label)

    def fit_bar(self, bar, label):
        """The label of a bar (its column 0) wraps in the width the bar's other widgets on its row leave it: at any
        window width the buttons stay whole and the text takes more lines."""
        def fit(event=None):
            row = int(label.grid_info().get("row", 0)) if label.winfo_manager() else 0
            others = sum(w.winfo_reqwidth() + self._padx(w.grid_info()) for w in bar.grid_slaves(row=row)
                         if w is not label)
            width = bar.winfo_width()
            if width > 1:
                label.configure(wraplength=max(self.px(160), width - others - PAD * 2 - self.px(12)))

        bar.bind("<Configure>", fit, add="+")
        label.refit = fit
        return fit

    def build_status(self, outer):
        bar = ttk.LabelFrame(outer, text="Log", padding=(PAD, 4, PAD, PAD))
        bar.grid(row=4, column=0, sticky="ew", pady=(PAD, 0))
        bar.columnconfigure(0, weight=1)
        self.log_text = tk.Text(bar, height=5, wrap="word", state="disabled", relief="flat",
                                font=("Consolas", 9), background=self.pal["log_bg"], foreground=self.pal["fg"],
                                insertbackground=self.pal["fg"], highlightthickness=0, borderwidth=0)
        sb = ttk.Scrollbar(bar, orient="vertical", command=self.log_text.yview)
        self.log_text.configure(yscrollcommand=sb.set)
        self.log_text.grid(row=0, column=0, rowspan=3, sticky="nsew")
        sb.grid(row=0, column=1, rowspan=3, sticky="ns")
        right = ttk.Frame(bar)
        right.grid(row=0, column=2, rowspan=3, sticky="ns", padx=(PAD, 0))
        self.restore_button = ttk.Button(right, text="Restore everything", command=self.on_restore_all, width=20)
        self.restore_button.grid(row=0, column=0, sticky="ew")
        self.journal_text = tk.StringVar(value="No changes recorded.")
        ttk.Label(right, textvariable=self.journal_text, style="Muted.TLabel", wraplength=self.px(170),
                  justify="center").grid(row=1, column=0, pady=(6, 0))
        self.busy_text = tk.StringVar()
        ttk.Label(right, textvariable=self.busy_text, style="Link.TLabel", wraplength=self.px(170),
                  justify="center").grid(row=2, column=0, pady=(6, 0))
        foot = ttk.Frame(outer)  # the bottom line: the network's progress at the left, the theme at the right
        foot.grid(row=5, column=0, sticky="ew", pady=(PAD // 2, 0))
        foot.columnconfigure(0, weight=1)
        themebox = ttk.Frame(foot)
        themebox.grid(row=0, column=1, sticky="e")
        ttk.Label(themebox, text="Theme", style="Muted.TLabel").grid(row=0, column=0, padx=(0, PAD // 2))
        self.theme_var = tk.StringVar(value=thememod.LABELS[self.theme_choice])
        self.theme_box = ttk.Combobox(themebox, textvariable=self.theme_var, state="readonly", width=8,
                                      values=[thememod.LABELS[c] for c in thememod.CHOICES])
        self.theme_box.grid(row=0, column=1)
        self.theme_box.bind("<<ComboboxSelected>>", lambda e: self.on_theme(self.theme_var.get()))
        self.net_box = ttk.Frame(foot)
        self.net_box.grid(row=0, column=0, sticky="w")
        self.net_bar = ttk.Progressbar(self.net_box, mode="indeterminate", length=self.px(160))
        self.net_bar.grid(row=0, column=0, sticky="w")
        self.net_text = tk.StringVar()
        ttk.Label(self.net_box, textvariable=self.net_text, style="Muted.TLabel").grid(row=0, column=1, sticky="w",
                                                                                      padx=(PAD, 0))
        self.net_box.grid_remove()

    # --- Game tab ------------------------------------------------------------------------------------------------

    def build_game(self):
        t = self.tab_game
        t.columnconfigure(0, weight=1)
        box = ttk.LabelFrame(t, text="Game folder", padding=PAD)
        box.grid(row=0, column=0, sticky="ew")
        box.columnconfigure(0, weight=1)
        self.folder_var = tk.StringVar()
        ttk.Entry(box, textvariable=self.folder_var, state="readonly").grid(row=0, column=0, sticky="ew")
        ttk.Button(box, text="Choose...", command=self.on_choose_folder, width=12).grid(row=0, column=1, padx=(PAD, 0))
        ttk.Label(box, text="The folder with age3y.exe: the copy of the game you work on, never the Steam install.",
                  style="Muted.TLabel").grid(row=1, column=0, columnspan=2, sticky="w", pady=(4, 0))

        info = ttk.LabelFrame(t, text="What the folder holds", padding=PAD)
        info.grid(row=1, column=0, sticky="ew", pady=(PAD * 1.5, 0))
        info.columnconfigure(1, weight=1)
        self.info_vars = {}
        rows = [("exe", "Game"), ("uhc", "Other UHC.dll"), ("dll", "Our dinput8.dll"), ("cfg", "engine-ext.cfg"),
                ("journal", "Changes by this program")]
        for i, (key, label) in enumerate(rows):
            ttk.Label(info, text=label + ":").grid(row=i, column=0, sticky="w", padx=(0, PAD * 2), pady=3)
            v = tk.StringVar(value="-")
            self.info_vars[key] = v
            ttk.Label(info, textvariable=v).grid(row=i, column=1, sticky="w", pady=3)

        dllbox = ttk.LabelFrame(t, text="The DLL", padding=PAD)
        dllbox.grid(row=2, column=0, sticky="ew", pady=(PAD * 1.5, 0))
        dllbox.columnconfigure(1, weight=1)
        ttk.Label(dllbox, text="Release:").grid(row=0, column=0, sticky="w", padx=(0, PAD * 2))
        self.release_text = tk.StringVar(value="-")
        ttk.Label(dllbox, textvariable=self.release_text).grid(row=0, column=1, sticky="w")
        self.b_online = ttk.Button(dllbox, text="Check online", command=self.connect, width=14)
        self.b_online.grid(row=0, column=2, padx=(PAD, 0))
        ttk.Button(dllbox, text="Use a zip...", command=self.on_choose_zip, width=14).grid(row=0, column=3,
                                                                                         padx=(PAD, 0))
        self.zip_info = tk.StringVar()
        ttk.Label(dllbox, textvariable=self.zip_info, style="Muted.TLabel").grid(row=1, column=1, columnspan=3,
                                                                                 sticky="w", pady=(4, 0))
        self.update_link = ttk.Label(dllbox, text="", style="Link.TLabel", cursor="hand2")
        self.update_link.grid(row=2, column=1, columnspan=3, sticky="w")
        self.update_link.bind("<Button-1>", lambda e: self.open_release_page())
        buttons = ttk.Frame(dllbox)
        buttons.grid(row=3, column=0, columnspan=4, sticky="w", pady=(PAD, 0))
        self.b_install = ttk.Button(buttons, text="Install", command=self.on_install, width=14)
        self.b_update = ttk.Button(buttons, text="Update", command=self.on_install, width=14)
        self.b_remove = ttk.Button(buttons, text="Remove", command=self.on_remove_dll, width=14)
        for i, b in enumerate((self.b_install, self.b_update, self.b_remove)):
            b.grid(row=0, column=i, padx=(0 if i == 0 else PAD, 0))
        self.art_var = tk.BooleanVar(value=False)
        ttk.Checkbutton(buttons, text="Also copy the art folder (aura rings, bar ends, progress pie)",
                        variable=self.art_var, command=self.on_art_toggle).grid(row=0, column=3, padx=(PAD * 2, 0))
        self.dll_note = tk.StringVar()
        ttk.Label(dllbox, textvariable=self.dll_note, style="Muted.TLabel", wraplength=self.px(900),
                  justify="left").grid(row=4, column=0, columnspan=4, sticky="w", pady=(PAD, 0))

        nextbox = ttk.LabelFrame(t, text="What to do next", padding=PAD)
        nextbox.grid(row=3, column=0, sticky="ew", pady=(PAD * 1.5, 0))
        self.next_labels = []
        for i, (key, text) in enumerate(NEXT_STEPS):
            mark = ttk.Label(nextbox, text="", width=3)
            mark.grid(row=i, column=0, sticky="w")
            lab = ttk.Label(nextbox, text=f"{i + 1}. {text}")
            lab.grid(row=i, column=1, sticky="w", pady=1)
            self.next_labels.append((key, mark, lab))

    # --- Options tab ---------------------------------------------------------------------------------------------

    def build_options(self):
        t = self.tab_options
        t.columnconfigure(1, weight=1)
        t.rowconfigure(1, weight=1)
        top = ttk.Frame(t)
        top.grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, PAD))
        top.columnconfigure(2, weight=1)
        self.search_var = tk.StringVar()
        box, self.search_entry = self.search_box(top, self.search_var, "Search options\u2026")
        box.grid(row=0, column=0, sticky="w", padx=(0, PAD * 2))
        self.search_var.trace_add("write", lambda *a: self.debounce_search())
        self.root.bind_all("<Control-f>", self.on_ctrl_f)
        self.root.bind_all("<Control-F>", self.on_ctrl_f)
        self.b_recommended = ttk.Button(top, text="Recommended", command=self.on_recommended, width=16)
        self.b_recommended.grid(row=0, column=1, sticky="w")
        self.rec_text = tk.StringVar()
        rec = self.rec_label = ttk.Label(top, textvariable=self.rec_text, style="Muted.TLabel",
                                         wraplength=self.px(470), justify="left")
        rec.grid(row=0, column=2, sticky="w", padx=PAD)
        self.fit_bar(top, rec)  # it wraps in what the box and the buttons leave
        self.adv_var = tk.BooleanVar(value=False)
        ttk.Checkbutton(top, text="Advanced: arguments", variable=self.adv_var,
                        command=self.show_keys).grid(row=0, column=3, padx=(PAD, PAD))
        self.b_save = ttk.Button(top, text="Save", command=self.on_save_options, width=12)
        self.b_save.grid(row=0, column=4, sticky="e")

        left = ttk.Frame(t)
        left.grid(row=1, column=0, sticky="ns", padx=(0, PAD))
        left.rowconfigure(0, weight=1)
        self.groups = ttk.Treeview(left, show="tree", selectmode="browse", height=14)
        self.groups.column("#0", width=self.px(210), stretch=False)
        self.groups.grid(row=0, column=0, sticky="ns")
        self.groups.bind("<<TreeviewSelect>>", lambda e: self.show_group())
        # a click on the group already selected also leaves the search view (no <<TreeviewSelect>> then)
        self.groups.bind("<ButtonRelease-1>", lambda e: self.show_group() if self.search_view else None)

        self.keys_frame = ScrollFrame(t)
        self.keys_frame.grid(row=1, column=1, sticky="nsew")
        self.key_wraps = []
        self.keys_frame.canvas.bind("<Configure>", self.schedule_fit, add="+")
        self.keys_frame.inner.columnconfigure(1, weight=1)
        self.pending_text = tk.StringVar()
        ttk.Label(t, textvariable=self.pending_text, style="Muted.TLabel").grid(row=2, column=0, columnspan=2,
                                                                                sticky="w", pady=(PAD, 0))
        self.dxvk_var = tk.BooleanVar(value=False)
        self.fill_groups()

    def fill_groups(self):
        """The group list and a pair of variables per key, from self.catalog (again after a newer one came)."""
        for e in self.catalog.keys:
            self.option_vars.setdefault(e["key"], (tk.BooleanVar(value=False), tk.StringVar(value="")))
        self.groups.delete(*self.groups.get_children())
        for g in self.catalog.groups:
            self.groups.insert("", "end", iid=g, text=g)
        self.groups.selection_set(self.catalog.groups[0])
        rec = ", ".join(f"{e['key']} {e['recommended_args'] or ''}".strip() for e in self.catalog.recommended())
        self.rec_text.set(f"Ticks the performance set that changes no game rule: {rec}." if rec else "")

    def set_catalog(self, catalog):
        """A newer catalog.json from the release: the keys of a newer DLL show without a new program."""
        self.catalog = catalog
        if self.m:
            self.m.catalog = catalog
        self.fill_groups()
        self.load_options_from_cfg()
        self.run_search()  # the group counts and the results, from the new key list (or the group)
        self.log(f"keys: {len(catalog.keys)} from {catalog.origin} (this program carries {self.program_version}'s)")

    # --- the search (search.py) ----------------------------------------------------------------------------------

    def search_box(self, parent, var, placeholder, width=28):
        """An entry with a placeholder drawn over it while it is empty, and a clear (\u00d7) button; Esc clears it.
        Returns (its frame, the entry)."""
        f = ttk.Frame(parent)
        ent = ttk.Entry(f, textvariable=var, width=width)
        ent.grid(row=0, column=0, sticky="ew")
        hint = ttk.Label(f, text=placeholder, style="Placeholder.TLabel", cursor="xterm")
        hint.bind("<Button-1>", lambda e: ent.focus_set())
        clear = ttk.Button(f, text="\u00d7", width=2, command=lambda: (var.set(""), ent.focus_set()))
        clear.grid(row=0, column=1, padx=(2, 0))

        def update(*_):
            if var.get():
                hint.place_forget()
                clear.grid()
            else:
                hint.place(in_=ent, x=self.px(6), rely=0.5, anchor="w")
                clear.grid_remove()

        var.trace_add("write", update)
        ent.bind("<Escape>", lambda e: (var.set(""), "break")[1])
        update()
        return f, ent

    def on_ctrl_f(self, event=None):
        """Ctrl+F, from anywhere in the window: the Options tab, with its search box focused."""
        self.nb.select(1)
        self.search_entry.focus_set()
        self.search_entry.select_range(0, "end")
        return "break"

    def debounce_search(self):
        if self._search_after is not None:
            self.root.after_cancel(self._search_after)
        self._search_after = self.root.after(150, self.run_search)

    def run_search(self):
        """The results of the box's text (best first) and the count of each group; an empty box: the group."""
        self._search_after = None
        q = self.search_var.get().strip()
        self.search_results = search.rank(self.catalog.keys, q) if q else None
        self.search_counts = search.group_counts(self.search_results or [])  # shown in the group list
        self.root.after_idle(self.rec_label.refit)  # the clear button came or went: the row's text wraps again
        if q:
            self.show_results()
        else:
            self.show_group()

    def show_keys(self):
        """The right side again: the search results while a search is shown, else the selected group."""
        if self.search_view and self.search_var.get().strip():
            self.show_results()
        else:
            self.show_group()

    def clear_keys(self):
        inner = self.keys_frame.inner
        for w in inner.winfo_children():
            w.destroy()
        self.key_wraps = []  # [(label, "cell" or "full")]: their wraplength follows the room they have (fit_keys)
        return inner

    def wrapped(self, label, kind="cell"):
        """A text of the rows that wraps in its column ("cell": the middle column; "full": the rows' whole width)."""
        self.key_wraps.append((label, kind))
        return label

    @staticmethod
    def _padx(info):
        return sum(int(float(x)) for x in str(info.get("padx", 0)).replace("(", " ").replace(")", " ")
                   .replace(",", " ").split())

    def fit_keys(self):
        """Each text of the rows wraps inside the room its column has now: the width of the rows, less the key names'
        column and the links' column. Run after the rows are drawn and at every resize."""
        self._fit_after = None
        inner, canvas = self.keys_frame.inner, self.keys_frame.canvas
        width = canvas.winfo_width()
        if width <= 1 or not getattr(self, "key_wraps", None):
            return
        inner.update_idletasks()
        c0 = c2 = 0
        for w in inner.grid_slaves():
            info = w.grid_info()
            if int(info.get("columnspan", 1)) != 1:
                continue
            need = w.winfo_reqwidth() + self._padx(info)
            if int(info["column"]) == 0:
                c0 = max(c0, need)
            elif int(info["column"]) == 2:
                c2 = max(c2, need)
        cell = max(self.px(120), width - c0 - c2 - self.px(4))
        full = max(self.px(120), width - self.px(4))
        for lab, kind in self.key_wraps:
            try:
                lab.configure(wraplength=cell if kind == "cell" else full)
            except tk.TclError:  # a row drawn again meanwhile
                pass

    def schedule_fit(self, event=None):
        if getattr(self, "_fit_after", None) is None:
            self._fit_after = self.root.after_idle(self.fit_keys)

    def show_results(self):
        self.search_view = True
        q = self.search_var.get().strip()
        results = self.search_results if self.search_results is not None else search.rank(self.catalog.keys, q)
        inner = self.clear_keys()
        ttk.Label(inner, text=f"Search results ({len(results)})", style="Title.TLabel").grid(
            row=0, column=0, columnspan=3, sticky="w", pady=(0, 2))
        if results:
            self.wrapped(ttk.Label(inner, text=f"\u201c{q}\u201d: the name first, then the summary, then the "
                                               "description. Esc clears the search; a group on the left leaves it.",
                                   style="Muted.TLabel", justify="left"), "full").grid(
                row=1, column=0, columnspan=3, sticky="w", pady=(0, PAD))
            self.key_rows(inner, results, 2, group_tag=True)
        else:
            self.wrapped(ttk.Label(inner, text=f"No option matches \u201c{q}\u201d.", justify="left"), "full").grid(
                row=1, column=0, columnspan=3, sticky="w", pady=(PAD, 0))
            hint = ttk.Frame(inner)
            hint.grid(row=2, column=0, columnspan=3, sticky="w", pady=(4, 0))
            ttk.Label(hint, text="It may be a pack, or a word of another key:", style="Muted.TLabel").grid(
                row=0, column=0, sticky="w")
            lab = self.link(hint, "Search packs", "#search-packs")
            for ev in ("<Button-1>", "<Return>", "<space>"):
                lab.bind(ev, lambda e, text=q: (self.search_packs_for(text), "break")[1])
            lab.grid(row=0, column=1, sticky="w", padx=(PAD, 0))
        self.keys_frame.top()
        self.update_pending()
        self.fit_keys()

    def search_packs_for(self, text):
        """"Search packs": the same words in the Packs tab's box, the list filtered at once."""
        self.nb.select(2)
        self.pack_search_var.set(text)
        if self._pack_search_after is not None:
            self.root.after_cancel(self._pack_search_after)
            self._pack_search_after = None
        self.fill_pack_tree()
        self.pack_search_entry.focus_set()
        self.log(f"searching the packs for \u201c{text}\u201d: {len(self.shown_packs())} shown")

    def show_group(self):
        self.search_view = False
        sel = self.groups.selection()
        group = sel[0] if sel and sel[0] in self.catalog.groups else self.catalog.groups[0]
        inner = self.clear_keys()
        ttk.Label(inner, text=group, style="Title.TLabel").grid(row=0, column=0, columnspan=3, sticky="w",
                                                                pady=(0, PAD))
        self.key_rows(inner, self.catalog.group(group), 1)
        self.keys_frame.top()
        self.update_pending()
        self.fit_keys()

    def key_rows(self, inner, entries, row, group_tag=False):
        """The rows of these keys (tick box, summary, links, tags, needs, arguments), from `row` on: the same rows
        for a group and for the search results (group_tag: each says its group). Returns the next row."""
        hand = self.m.cfg().hand_lines() if self.m and self.m.cfg_path.exists() else {}
        wrap = max(self.px(380), self.keys_frame.winfo_width() - self.px(340))  # until fit_keys measures the room
        for e in entries:
            on, args = self.option_vars[e["key"]]
            by_hand = e["key"].lower() in hand
            cb = ttk.Checkbutton(inner, text=e["key"], variable=on, style="Key.TCheckbutton",
                                 command=self.update_pending)
            cb.grid(row=row, column=0, sticky="nw", padx=(0, PAD * 2), pady=(4, 0))
            if by_hand:
                cb.state(["disabled"])
            tags = [e["group"]] if group_tag else []
            if by_hand:
                tags.append("set by hand in the cfg")
            if e.get("simulation") is True:
                tags.append("every player needs the same")
            elif e.get("simulation") is False:
                tags.append("local")
            if e.get("dinput8_only"):
                tags.append("dinput8.dll only")
            self.wrapped(ttk.Label(inner, text=e["summary"], wraplength=wrap, justify="left")).grid(
                row=row, column=1, sticky="nw", pady=(4, 0))
            if e.get("guide") or e.get("perf"):
                lf = ttk.Frame(inner)
                lf.grid(row=row, column=2, sticky="ne", padx=(PAD, 0), pady=(4, 0))
                if e.get("guide"):
                    self.link(lf, "Docs", links.doc(self.tag, e["guide"])).grid(row=0, column=0, sticky="e")
                if e.get("perf"):
                    self.link(lf, "Measured", links.doc(self.tag, e["perf"])).grid(row=1, column=0, sticky="e")
            row += 1
            if tags:
                self.wrapped(ttk.Label(inner, text=" \u00b7 ".join(tags), style="Muted.TLabel", wraplength=wrap,
                                       justify="left")).grid(row=row, column=1, sticky="w")
                row += 1
            for need in e.get("needs", []):
                line = self.need_line(inner, need)
                if line is not None:
                    line.grid(row=row, column=1, sticky="w")
                    row += 1
            if self.adv_var.get():
                f = ttk.Frame(inner)
                f.grid(row=row, column=1, sticky="w", pady=(4, 2))
                ttk.Label(f, text="Arguments:", style="Muted.TLabel").grid(row=0, column=0, sticky="w")
                ent = ttk.Entry(f, textvariable=args, width=30)
                ent.grid(row=0, column=1, padx=(PAD, 0))
                ent.bind("<KeyRelease>", lambda ev: self.update_pending())
                if by_hand:
                    ent.state(["disabled"])
                row += 1
                if e["example"]:  # under the entry: it wraps in the column
                    self.wrapped(ttk.Label(inner, text="example: " + " | ".join(e["example"])[:160],
                                           style="Muted.TLabel", wraplength=wrap, justify="left")).grid(
                        row=row, column=1, sticky="w")
                    row += 1
                if e["description"].strip() != e["summary"].strip():
                    desc = self.wrapped(ttk.Label(inner, text=e["description"], wraplength=wrap, justify="left",
                                                  style="Muted.TLabel"))
                    desc.grid(row=row, column=1, sticky="w", pady=(0, 6))
                    row += 1
            if e["key"] == "rendererOption":
                there = bool(self.m) and (self.m.folder / "dxvk" / "d3d9.dll").exists()
                box = ttk.Checkbutton(inner, text="The dxvk folder is there" if there else "Copy the dxvk folder",
                                      variable=self.dxvk_var, command=self.update_pending)
                box.grid(row=row, column=1, sticky="w", pady=(2, 0))
                if there:
                    self.dxvk_var.set(True)
                    box.state(["disabled"])
                row += 1
                text = ("Save writes rendererOption and adds the Renderer entry to the game's menu (the "
                        "OptionRenderer field of data\\options.xml, in Graphics Options). Players start on DirectX 9 "
                        "and pick Vulkan in Options \u2192 Graphics Options \u2192 Renderer; it is used from the next "
                        "start. The start-up screen's spinning coin shows with Vulkan since 0.11.8. Untick and Save: "
                        "the entry goes again (when this program added it; one added by hand stays). The folder goes "
                        "next to the exe: DXVK's d3d9.dll and its files.")
                self.wrapped(ttk.Label(inner, text=text, style="Muted.TLabel", wraplength=wrap, justify="left")).grid(
                    row=row, column=1, sticky="w", pady=(2, 0))
                row += 1
        return row

    def need_line(self, parent, need):
        """One line under a key: what else it needs and where it stands (a pack applied or not, with its page and a
        shortcut that ticks it in the Packs tab). The text wraps in the column; the links are a line of their own
        under it, so they are never cut."""
        kind = need.get("kind")
        f = ttk.Frame(parent)
        wrap = max(self.px(380), self.keys_frame.winfo_width() - self.px(340))
        if kind == "pack":
            name = need.get("pack")
            p = self.m.packs.get(name) if self.m else None
            title = p.title if p else name
            applied = bool(p and self.m and p.backup_present(self.m.folder))
            state = "applied" if applied else "not applied"
            word = "Works with" if need.get("optional") else "Needs"
            why = f" ({need['why']})" if need.get("why") else ""
            self.wrapped(ttk.Label(f, text=f"{word} the pack {title}{why}: {state}", wraplength=wrap, justify="left",
                                   style="Done.TLabel" if applied else "Muted.TLabel")).grid(
                row=0, column=0, sticky="w")
            lf = ttk.Frame(f)
            lf.grid(row=1, column=0, sticky="w")
            self.link(lf, "Pack page", links.pack_page(self.tag, name)).grid(row=0, column=0, sticky="w")
            if not applied and p is not None:
                tick = self.link(lf, "Tick it in Packs", "")
                tick.url = None
                for ev in ("<Button-1>", "<Return>", "<space>"):
                    tick.bind(ev, lambda e, n=name: (self.show_pack_ticked(n), "break")[1])
                tick.configure(text="Tick it in Packs")
                tick.grid(row=0, column=1, sticky="w", padx=(PAD * 2, 0))
            return f
        texts = {"art": "Uses the release's art folder: Save copies it (the Art folder box on the Game tab).",
                 "dxvk": "Uses the dxvk folder (DXVK's d3d9.dll): the box below copies it.",
                 "manual": "You add: " + str(need.get("why") or "the data its Docs section names") + "."}
        if kind == "options-field":
            text = ("Save adds an entry per named key (bufferedFileReads, fastVertexFill, fastLastInLine) to the "
                    "game's options menu, data\\options.xml." if need.get("fields") == "named" else
                    "Save adds its entry to the game's options menu, data\\options.xml.")
        else:
            text = texts.get(kind)
        if not text:
            return None
        self.wrapped(ttk.Label(f, text=text, style="Muted.TLabel", wraplength=wrap, justify="left")).grid(
            row=0, column=0, sticky="w")
        return f

    def show_pack_ticked(self, name):
        """The shortcut of a key's needs line: the Packs tab, with that pack ticked and shown."""
        if not self.m or name not in self.m.packs:
            return
        self.nb.select(2)
        self.ticked.add(name)
        self.pack_tree.selection_set(name)
        self.pack_tree.focus(name)
        self.pack_tree.see(name)
        self.refresh_ticks()
        self.show_pack()
        self.log(f"ticked the pack {self.m.packs[name].title} in Packs")

    def load_options_from_cfg(self):
        for on, args in self.option_vars.values():
            on.set(False)
            args.set("")
        if not self.m or not self.m.cfg_path.exists():
            return
        cfg = self.m.cfg()
        for e in cfg.entries:
            entry = self.catalog.get(e.key)
            if entry:
                on, args = self.option_vars[entry["key"]]
                on.set(True)
                if not e.packs:
                    args.set(e.args)
        for key in cfg.hand_lines():
            entry = self.catalog.get(key)
            if entry:
                self.option_vars[entry["key"]][0].set(True)

    def option_choices(self):
        """{key: (on, args)} that differ from the cfg's block."""
        if not self.m:
            return {}
        cfg = self.m.cfg() if self.m.cfg_path.exists() else None
        hand = cfg.hand_lines() if cfg else {}
        out = {}
        for key, (on, args) in self.option_vars.items():
            if key.lower() in hand:
                continue
            mine = [e for e in cfg.find(key) if not e.packs] if cfg else []
            any_line = cfg.find(key) if cfg else []
            now_on = bool(mine) or bool(any_line)
            now_args = mine[0].args if mine else ""
            want_on, want_args = on.get(), " ".join(args.get().split())
            if want_on != now_on or (want_on and mine and want_args != now_args) or (want_on and not mine and want_args):
                out[key] = (want_on, want_args)
        return out

    def update_pending(self):
        if self.m:
            self.refresh_art()
            if self.m.game.dinput8_state == "ours" and self.art_var.get() and not self.art_present():
                self.dll_note.set("Save in Options copies the art folder.\n" + self.art_note)
        n = len(self.option_choices())
        extra = " The dxvk folder will be copied." if self.dxvk_var.get() and self.m and not \
            (self.m.folder / "dxvk" / "d3d9.dll").exists() else ""
        self.pending_text.set(f"{n} unsaved change(s).{extra} Save writes them to engine-ext\\engine-ext.cfg." if n or extra
                              else "No unsaved changes.")
        found = getattr(self, "search_counts", {}) if self.search_var.get().strip() else {}
        for g in self.catalog.groups:
            count = sum(1 for e in self.catalog.group(g) if self.option_vars[e["key"]][0].get())
            if found.get(g):  # a search: the results it holds, then the keys on
                self.groups.item(g, text=f"{g} ({found[g]})" + (f" · {count} on" if count else ""))
            else:
                self.groups.item(g, text=f"{g}  ({count} on)" if count else g)

    # --- Packs tab -----------------------------------------------------------------------------------------------

    def build_packs(self):
        t = self.tab_packs
        # the list and the pack's pane share the width 3:2 whatever they hold (uniform), so the pane keeps its room
        # when the search box's clear button shows, and its texts wrap in a width that does not move
        t.columnconfigure(0, weight=3, uniform="packs")
        t.columnconfigure(1, weight=2, uniform="packs")
        t.rowconfigure(0, weight=1)
        left = ttk.Frame(t)
        left.grid(row=0, column=0, sticky="nsew", padx=(0, PAD))
        left.rowconfigure(1, weight=1)
        left.columnconfigure(0, weight=1)
        top = ttk.Frame(left)
        top.grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, PAD))
        self.b_tick_all = ttk.Button(top, text="Select all", command=self.on_tick_all, width=11)
        self.b_tick_none = ttk.Button(top, text="Select none", command=lambda: self.tick_set(()), width=11)
        self.b_tick_new = ttk.Button(top, text="Not downloaded", width=15,
                                     command=lambda: self.tick_set(n for n, p in (self.m.packs.items() if self.m
                                                                                 else ()) if not p.downloaded))
        self.b_tick_all.grid(row=0, column=0)
        self.b_tick_none.grid(row=0, column=1, padx=(PAD, 0))
        self.b_tick_new.grid(row=0, column=2, padx=(PAD, 0))
        self.pack_search_var = tk.StringVar()
        box, self.pack_search_entry = self.search_box(top, self.pack_search_var, "Search packs\u2026", width=20)
        box.grid(row=0, column=3, sticky="w", padx=(PAD * 2, 0))
        self.pack_search_var.trace_add("write", lambda *a: self.debounce_pack_search())
        self.tick_text = tk.StringVar(value="0 ticked")
        ttk.Label(top, textvariable=self.tick_text, style="Muted.TLabel").grid(row=1, column=0, columnspan=4,
                                                                              sticky="w", pady=(4, 0))
        cols = ("title", "status", "size", "keys")
        self.pack_tree = ttk.Treeview(left, columns=cols, show="tree headings", selectmode="extended")
        for c, text, anchor in (("title", "Pack", "w"), ("status", "Status", "w"),
                                ("size", "Size", "e"), ("keys", "Keys it needs", "w")):
            self.pack_tree.heading(c, text=text, anchor=anchor)
        self.pack_tree.heading("#0", image=self.box_off, command=self.on_tick_heading, anchor="center")
        self.pack_tree.column("#0", width=self.px(34), minwidth=self.px(34), stretch=False, anchor="center")
        self.pack_tree.column("title", width=self.px(150), stretch=True)
        self.pack_tree.column("status", width=self.px(92), stretch=False)
        self.pack_tree.column("size", width=self.px(64), stretch=False, anchor="e")
        self.pack_tree.column("keys", width=self.px(110), stretch=True)  # it asks little; the stretching columns take the rest
        sb = ttk.Scrollbar(left, orient="vertical", command=self.pack_tree.yview)
        self.pack_tree.configure(yscrollcommand=sb.set)
        self.pack_tree.grid(row=1, column=0, sticky="nsew")
        sb.grid(row=1, column=1, sticky="ns")
        self.colour_tags(self.pack_tree)
        self.pack_tree.bind("<<TreeviewSelect>>", lambda e: self.show_pack())
        self.pack_tree.bind("<Button-1>", self.on_tree_click)
        self.pack_tree.bind("<space>", lambda e: (self.toggle_ticks(self.pack_tree.selection()), "break")[1])
        below = ttk.Frame(left)
        below.grid(row=2, column=0, columnspan=2, sticky="ew", pady=(PAD, 0))
        below.columnconfigure(4, weight=1)
        self.b_download = ttk.Button(below, text="Download", command=self.on_download_packs, width=15)
        self.b_apply = ttk.Button(below, text="Apply", command=self.on_apply_pack, width=12)
        self.b_unapply = ttk.Button(below, text="Remove", command=self.on_remove_pack, width=12)
        self.b_download.grid(row=0, column=0)
        self.b_apply.grid(row=0, column=1, padx=(PAD, 0))
        self.b_unapply.grid(row=0, column=2, padx=(PAD, 0))
        self.b_check = ttk.Button(below, text="Check again", command=self.refresh_packs, width=12)
        self.b_check.grid(row=0, column=5, sticky="e")
        self.packs_note = tk.StringVar()
        note = ttk.Label(below, textvariable=self.packs_note, style="Muted.TLabel", justify="left")
        note.grid(row=1, column=0, columnspan=6, sticky="w", pady=(4, 0))
        self.fit_bar(below, note)  # a long count wraps under the buttons
        self.progress_box = ttk.Frame(left)
        self.progress_box.grid(row=3, column=0, columnspan=2, sticky="ew", pady=(PAD, 0))
        self.progress_box.columnconfigure(0, weight=1)
        self.progress = ttk.Progressbar(self.progress_box, mode="determinate", maximum=1)
        self.progress.grid(row=0, column=0, sticky="ew")
        self.b_cancel = ttk.Button(self.progress_box, text="Cancel", command=self.on_cancel_batch, width=10)
        self.b_cancel.grid(row=0, column=1, padx=(PAD, 0))
        self.progress_text = tk.StringVar()
        ttk.Label(self.progress_box, textvariable=self.progress_text, style="Muted.TLabel").grid(
            row=1, column=0, columnspan=2, sticky="w")
        self.progress_box.grid_remove()

        self.pack_box = ttk.LabelFrame(t, text="Pack", padding=PAD)
        self.pack_box.grid(row=0, column=1, sticky="nsew")
        self.pack_box.columnconfigure(0, weight=1)
        self.pack_box.rowconfigure(1, weight=1)
        self.pack_head = ttk.Frame(self.pack_box)
        self.pack_head.grid(row=0, column=0, sticky="ew")
        self.pack_head.columnconfigure(0, weight=1)
        self.pack_form = ScrollFrame(self.pack_box)
        self.pack_form.grid(row=1, column=0, sticky="nsew", pady=(PAD, 0))
        self.pack_wraps = []
        t.bind("<Configure>", self.schedule_pack_fit, add="+")  # the window's size, not the pane's
        self.pack_form.inner.columnconfigure(1, weight=1)
        self.form_vars = {}

    # --- ticks ---------------------------------------------------------------------------------------------------

    def on_tree_click(self, event):
        """A click in the tick column toggles that row's box (and leaves the selection as it is)."""
        tree = self.pack_tree
        if tree.identify_region(event.x, event.y) in ("tree", "cell") and tree.identify_column(event.x) == "#0":
            row = tree.identify_row(event.y)
            if row:
                self.toggle_ticks([row])
                return "break"
        return None

    def on_tick_heading(self):
        names = list(self.m.packs) if self.m else []
        if self.pack_query():  # a search: the box of the heading acts on the packs shown
            shown = self.shown_packs()
            if shown and all(n in self.ticked for n in shown):
                self.ticked.difference_update(shown)
                self.refresh_ticks()
            else:
                self.on_tick_all()
            return
        self.tick_set(() if names and all(n in self.ticked for n in names) else names)

    def pack_query(self):
        return self.pack_search_var.get().strip()

    def debounce_pack_search(self):
        if self._pack_search_after is not None:
            self.root.after_cancel(self._pack_search_after)
        self._pack_search_after = self.root.after(150, self.run_pack_search)

    def run_pack_search(self):
        self._pack_search_after = None
        self.fill_pack_tree()

    def shown_packs(self, packs=None):
        """The packs the search box lets through (all of them when it is empty), in the list's order."""
        if packs is None:
            packs = self.m.packs if self.m else self.browse_packs()
        q = self.pack_query()
        if not q:
            return list(packs)
        return search.filter_packs([{"name": n, "title": p.title, "description": p.description,
                                     "keys": sorted({k for k, _, _ in p.keys(every=True)})}
                                    for n, p in packs.items()], q)

    def on_tick_all(self):
        """Select all. While a search hides packs: tick the ones shown, or all of them?"""
        if not self.m:
            return
        names = list(self.m.packs)
        shown = self.shown_packs()
        if not self.pack_query() or len(shown) == len(names):
            self.tick_set(names)
            return
        q = self.pack_query()
        self.confirm(f"Tick the {len(shown)} shown, or all {len(names)}?",
                     [f"The search \u201c{q}\u201d shows {len(shown)} of the {len(names)} packs. Packs ticked before "
                      "stay ticked either way."], [],
                     lambda: (self.ticked.update(shown), self.refresh_ticks()),
                     ok_text=f"The {len(shown)} shown", note="")
        every = ttk.Button(self.confirm_ok.master, text=f"All {len(names)}", width=12,
                           command=lambda: (self.close_dialog(), self.tick_set(names)))
        every.grid(row=0, column=1, padx=(PAD, 0))
        self.confirm_cancel.grid_configure(column=2)
        self.confirm_later = every

    def toggle_ticks(self, names):
        """Ticks them all, or unticks them all when every one is ticked already (the space bar, a click)."""
        names = [n for n in names if self.m and n in self.m.packs]
        if not names:
            return
        if all(n in self.ticked for n in names):
            self.ticked.difference_update(names)
        else:
            self.ticked.update(names)
        self.refresh_ticks()

    def tick_set(self, names):
        self.ticked = {n for n in names if self.m and n in self.m.packs}
        self.refresh_ticks()

    def refresh_ticks(self):
        tree = self.pack_tree
        for n in tree.get_children():
            if n != "__loading":
                tree.item(n, image=self.box_on if n in self.ticked else self.box_off)
        size = sum(self.m.packs[n].size() for n in self.ticked) if self.m else 0
        shown = [n for n in tree.get_children() if n != "__loading"]
        hidden = search.hidden_ticked(self.ticked, shown) if self.pack_query() else []
        text = f"{len(self.ticked)} ticked" + (f" ({len(hidden)} hidden by the search)" if hidden else "")
        self.tick_text.set(f"{text}, {human_size(size)}" if self.ticked else "0 ticked")
        if self.m and self.m.packs:
            all_on = all(n in self.ticked for n in self.m.packs)
            tree.heading("#0", image=self.box_on if all_on else self.box_off)
        self.update_pack_buttons()

    def targets(self):
        """The ticked packs (in the list's order), else the selected rows."""
        order = list(self.m.packs) if self.m else list(self.pack_tree.get_children())  # hidden ticked ones too
        if self.ticked:
            return [n for n in order if n in self.ticked]
        return [n for n in self.pack_tree.selection() if self.m and n in self.m.packs]

    def update_pack_buttons(self):
        if not hasattr(self, "b_apply"):
            return
        names = self.targets() if self.m else []
        free = bool(self.m) and not self.busy and not self.running
        packs = [self.m.packs[n] for n in names] if self.m else []
        k = f" ({len(names)})" if self.ticked else ""
        self.b_download.configure(text="Download" + k)
        self.b_apply.configure(text="Apply" + k)
        self.b_unapply.configure(text="Remove" + k)
        can_get = self.m is not None and self.m.source is not None and any(not p.downloaded for p in packs)
        can_apply = any(not p.external and not p.backup_present(self.m.folder) for p in packs)
        can_remove = any(p.backup_present(self.m.folder) for p in packs)
        self.b_download.state(["!disabled"] if free and can_get else ["disabled"])
        self.b_apply.state(["!disabled"] if free and can_apply else ["disabled"])
        self.b_unapply.state(["!disabled"] if free and can_remove else ["disabled"])
        self.b_check.state(["!disabled"] if free else ["disabled"])
        for b in (self.b_tick_all, self.b_tick_none, self.b_tick_new):
            b.state(["!disabled"] if self.m and not self.batch_on else ["disabled"])

    def remember_form(self):
        """Keeps the values of the shown form, so that a batch uses them after another pack was shown."""
        if self.form_pack and self.form_vars and self.m and self.form_pack in self.m.packs \
                and not self.m.packs[self.form_pack].backup_present(self.m.folder):
            self.pack_values[self.form_pack] = self.form_values()

    def pack_wrap(self, label, where="head", margin=0):
        """A text of the pack pane that wraps in the pane's width (where: "head", or "form", the options below)."""
        self.pack_wraps.append((label, where, margin))
        return label

    def fit_pack(self, event=None):
        """The pane's texts wrap in the pane's share of the tab (2 of 5, the columns being uniform). It is worked out
        from the tab's width, never from the pane's own: the pane's width follows what its texts ask, so wrapping
        them to it would chase itself."""
        self._pack_fit_after = None
        tab = self.tab_packs.winfo_width()
        if tab <= 1:
            return
        pad = int(PAD * 1.5)
        pane = (tab - 2 * pad - PAD) * 2 // 5
        head = pane - 2 * PAD - self.px(6)  # the frame's padding and border
        form = head - self.pack_form.bar.winfo_reqwidth()
        for lab, where, margin in self.pack_wraps:
            width = head if where == "head" else form
            try:
                lab.configure(wraplength=max(self.px(120), width - margin - self.px(4)))
            except tk.TclError:
                pass

    def schedule_pack_fit(self, event=None):
        if getattr(self, "_pack_fit_after", None) is None:
            self._pack_fit_after = self.root.after_idle(self.fit_pack)

    def show_pack(self):
        self.remember_form()
        for w in self.pack_head.winfo_children() + self.pack_form.inner.winfo_children():
            w.destroy()
        self.pack_wraps = []
        self.form_vars = {}
        sel = self.pack_tree.selection()
        focus = self.pack_tree.focus()
        name = focus if focus in sel else (sel[-1] if sel else None)
        self.form_pack = name if self.m and name in self.m.packs else None
        self.update_pack_buttons()
        if not self.form_pack:
            self.pack_box.configure(text="Pack")
            ttk.Label(self.pack_head, text="Choose a pack in the list.", style="Muted.TLabel").grid(row=0, column=0,
                                                                                                sticky="w")
            self.fit_pack()
            return
        p = self.m.packs[name]
        status = self.pack_status.get(p.name, "checking...")
        self.pack_box.configure(text=p.title)
        self.pack_wrap(ttk.Label(self.pack_head, text=p.description, wraplength=self.px(380), justify="left")).grid(
            row=0, column=0, sticky="w")
        facts = [f"Status: {status}", f"Size: {human_size(p.size())}"]
        shown = [d for d in p.depends if not d.startswith("_")]
        if shown:
            facts.append("Uses the files of: " + ", ".join(self.m.packs[d].title if d in self.m.packs else d
                                                          for d in shown))
        if p.excludes:
            facts.append("Not with: " + ", ".join(self.m.packs[d].title if d in self.m.packs else d
                                                  for d in p.excludes) + " (the same files)")
        if p.requires_applied:
            facts.append("Goes on top of: " + ", ".join(self.m.packs[d].title if d in self.m.packs else d
                                                        for d in p.requires_applied))
        keys = sorted({k for k, _, _ in p.keys(every=True)})
        facts.append("Keys: " + (", ".join(keys) if keys else "none"))
        self.pack_wrap(ttk.Label(self.pack_head, text="\n".join(facts), style="Muted.TLabel", justify="left",
                                 wraplength=self.px(380))).grid(row=1, column=0, sticky="w", pady=(6, 0))
        if p.meta.get("notes"):
            self.pack_wrap(ttk.Label(self.pack_head, text=p.meta["notes"], style="Muted.TLabel",
                                     wraplength=self.px(380), justify="left")).grid(row=2, column=0, sticky="w",
                                                                                   pady=(6, 0))
        lk = ttk.Frame(self.pack_head)
        lk.grid(row=4, column=0, sticky="w", pady=(6, 0))
        self.link(lk, "Pack page", links.pack_page(self.tag, p.name)).grid(row=0, column=0, sticky="w")
        if p.meta.get("readme"):
            self.link(lk, "Read me", links.pack_file(self.tag, p.name, p.meta["readme"])).grid(
                row=0, column=1, sticky="w", padx=(PAD * 2, 0))
        if p.meta.get("manual"):
            self.link(lk, "How to add it by hand", links.pack_file(self.tag, p.name, p.meta["manual"])).grid(
                row=1, column=0, columnspan=2, sticky="w", pady=(2, 0))  # a line of its own: never cut
        if p.replaces_whole:
            box = ttk.Frame(self.pack_head, style="Warn.TFrame", padding=(PAD, 4))
            box.grid(row=3, column=0, sticky="ew", pady=(6, 0))
            fs = [managermod.win(f) for f in p.replaces_whole]
            self.pack_wrap(ttk.Label(box, text="\u26a0 Replaces whole game files: " + ", ".join(fs[:6])
                                     + (f" and {len(fs) - 6} more" if len(fs) > 6 else "")
                                     + ". Changes in them (yours or other packs') are lost while it is on; Apply says "
                                       "more.", style="Warn.TLabel", wraplength=self.px(370), justify="left"),
                           margin=PAD * 2).grid(row=0, column=0, sticky="w")
        inner = self.pack_form.inner
        self.form_vars = {}
        if p.external:
            self.pack_wrap(ttk.Label(inner, text=f"Console only: it needs {p.external}. Its README.txt says how to "
                                                 "run it.", wraplength=self.px(380), justify="left"), "form").grid(
                row=0, column=0, columnspan=2, sticky="w")
        elif not p.options:
            ttk.Label(inner, text="This pack has no options.", style="Muted.TLabel").grid(row=0, column=0,
                                                                                    sticky="w")
        else:
            ttk.Label(inner, text="Options", style="Title.TLabel").grid(row=0, column=0, columnspan=2, sticky="w",
                                                                        pady=(0, 4))
        used = self.m.applied_values(p.name)
        locked = p.backup_present(self.m.folder)
        if not locked and used is None:
            used = self.pack_values.get(p.name)  # what the modder chose before showing another pack
        row = 1
        if locked and p.options:
            self.pack_wrap(ttk.Label(inner, text="Applied" + (" with these options" if used is not None
                                                              else " (not by this program)")
                                     + ". To change them, remove the pack and apply it again.", style="Muted.TLabel",
                                     wraplength=self.px(360), justify="left"), "form").grid(
                row=row, column=0, columnspan=3, sticky="w", pady=(0, 4))
            row += 1
        for o in [] if p.external else p.options:
            if used is not None and o["name"] in used:
                o = dict(o, default=used[o["name"]])
            # a label wraps in the pane: a box's text is a label beside it (a click on it ticks the box), a field's
            # label is a line above it
            if o["type"] == "flag":
                v = tk.BooleanVar(value=bool(o.get("default")))
                box = ttk.Checkbutton(inner, variable=v)
                box.grid(row=row, column=0, sticky="nw", pady=(4, 0))
                lab = self.pack_wrap(ttk.Label(inner, text=o["label"], justify="left", wraplength=self.px(330)),
                                     "form", self.px(24))
                lab.grid(row=row, column=1, columnspan=2, sticky="w", pady=(4, 0))
                lab.bind("<Button-1>", lambda e, b=box: b.invoke())
                inputs = [box]
            else:
                self.pack_wrap(ttk.Label(inner, text=o["label"] + ":", justify="left", wraplength=self.px(360)),
                               "form").grid(row=row, column=0, columnspan=3, sticky="w", pady=(4, 0))
                row += 1
                default = o.get("default")
                v = tk.StringVar(value="" if default is None else str(default))
                if o["type"] == "choice":
                    w = ttk.Combobox(inner, textvariable=v, values=o["choices"], state="readonly", width=12)
                elif o["type"] in ("number", "integer"):
                    lo, hi = o.get("min", 0), o.get("max", 100000)
                    w = ttk.Spinbox(inner, textvariable=v, from_=lo, to=hi, width=10,
                                    increment=1 if o["type"] == "integer" else 5)
                else:
                    w = ttk.Entry(inner, textvariable=v, width=12)  # it grows to the pane's width (sticky)
                w.grid(row=row, column=0, columnspan=2, sticky="ew" if o["type"] not in ("choice", "number", "integer")
                       else "w", pady=(2, 0))
                inputs = [w]
                if o["type"] == "folder":
                    b = ttk.Button(inner, text="Browse...", width=10,
                                   command=lambda var=v: var.set(filedialog.askdirectory() or var.get()))
                    b.grid(row=row, column=2, sticky="w", padx=(PAD, 0), pady=(2, 0))
                    inputs.append(b)
            self.form_vars[o["name"]] = (o, v)
            if locked:
                for w in inputs:
                    w.state(["disabled"])
            row += 1
            hint = o.get("help", "")
            if o["type"] in ("number", "integer") and (o.get("min") is not None or o.get("max") is not None):
                lo, hi = o.get("min"), o.get("max")
                hint += (f" Above {lo}" if o.get("min_exclusive") else f" From {lo}") + \
                        (f", up to {hi}." if hi is not None else ", no upper limit.")
            if o.get("test_only"):
                hint += " For a test copy, not for a release."
            self.pack_wrap(ttk.Label(inner, text=hint.strip(), style="Muted.TLabel", wraplength=self.px(360),
                                     justify="left"), "form", 18 if o["type"] == "flag" else 0).grid(
                row=row, column=0, columnspan=3, sticky="w", padx=(18 if o["type"] == "flag" else 0, 0))
            row += 1
        self.pack_form.top()
        self.pack_head.update_idletasks()
        self.fit_pack()

    def form_values(self):
        out = {}
        for name, (o, v) in self.form_vars.items():
            val = v.get()
            if o["type"] == "flag":
                out[name] = bool(val)
            else:
                out[name] = val.strip() or None
        return out

    # --- refreshing ----------------------------------------------------------------------------------------------

    def set_folder(self, folder):
        self.m = managermod.Manager(folder, None if self.source else self.packs_root, self.journal_base,
                                    log=self.log, source=self.source)
        self.folder_var.set(str(self.m.folder))
        self.steam_ok.set(False)
        self.pack_status = {}
        self.art_by_user = False
        self.log(f"folder: {self.m.folder}")
        self.save_settings(folder=str(self.m.folder))
        self.load_options_from_cfg()
        self.show_keys()
        self.refresh_all()
        self.refresh_packs()

    def set_source(self, source, latest=None):
        """A release to take the DLL and the packs from (fetch.Source)."""
        self.source = source
        if latest is not None:
            self.latest = latest
        if source is not None:
            self.zip_path.set("")
            self.log(f"release {source.version} from {source.origin}")
        if self.m:
            self.set_folder(self.m.folder)
        else:
            self.refresh_all()

    def refresh_all(self):
        self.refresh_game()
        self.refresh_warnings()
        self.update_pending()
        self.fill_pack_tree()
        n = len(self.m.journal.entries) if self.m else 0
        self.journal_text.set(f"{n} change{'s' if n != 1 else ''} recorded" if n else "No changes recorded.")
        self.restore_button.state(["!disabled"] if n and not self.busy and not self.running else ["disabled"])

    def release_state(self):
        """(version of the DLL to install or None, a line for the Release row)."""
        zip_path = self.zip_path.get()
        if zip_path and pathlib.Path(zip_path).is_file():
            try:
                r = dll.Release(zip_path)
                version = r.version
                r.close()
                self.zip_info.set(f"dinput8.dll {version} in this zip (its beside-another-dll folder)")
                return version, f"{pathlib.Path(zip_path).name} (a local zip)"
            except (ValueError, OSError) as e:
                self.zip_info.set(f"not a release zip: {e}")
                return None, pathlib.Path(zip_path).name
        if self.source is not None:
            cached = self.source.dll_zip_cached()
            self.zip_info.set("Every file is checked (SHA-256) before it is used: the DLL zip against the release, "
                              "the packs against the repository at its tag."
                              + ("" if cached else " The DLL downloads when you press Install."))
            return self.source.version, f"{self.source.version} from {self.source.origin}"
        self.zip_info.set("No connection: use a zip (UHC-<version>.zip, or UHC-<version>-offline.zip for everything).")
        if getattr(self, "release_error", None):
            return None, "not reached (see the message above: Try again, or Use a zip...)"
        return None, "none yet"

    def refresh_update_link(self):
        """The Game tab's line: the same news as the bar, and still there after Later or Skip this version."""
        mine = self.program_version
        if self.latest and selfupdate.newer(self.latest["version"], mine):
            self.update_link.configure(text=f"Engine Ext Manager {self.latest['version']} is out (you have {mine}): "
                                            "What's new \u2197")
            self.update_link.grid()
        else:
            self.update_link.configure(text="")
            self.update_link.grid_remove()

    # --- the update bar (selfupdate.py) --------------------------------------------------------------------------

    def show_row(self, widgets, on):
        for w in widgets:
            w.grid() if on else w.grid_remove()

    def dll_line(self):
        """"Your game has dinput8.dll 0.11.8; 0.11.9 is out." when the folder's DLL is ours and older than the latest
        release the DLL would come from; else ""."""
        lat = self.latest
        g = self.m.game if self.m else None
        if not (lat and g and g.is_game and g.dinput8_state == "ours" and self.source is not None
                and self.source.online and not self.zip_path.get()
                and fetch.version_tuple(self.source.version) == fetch.version_tuple(lat["version"])
                and selfupdate.newer(lat["version"], g.dinput8_version)):
            return ""
        return f"Your game has dinput8.dll {g.dinput8_version}; {lat['version']} is out."

    def refresh_update_bar(self):
        self.refresh_update_link()
        mine, lat, st = self.program_version, self.latest, self.update_state
        v = lat["version"] if lat else ""
        page = (lat or {}).get("html_url") or links.release_page(v or mine)
        self.update_page.url = page
        program = st is not None or bool(lat and selfupdate.notice(v, mine, self.skip_version, self.later_version))
        now = later = skip = progress = False
        page_text, later_text = "What's new", "Later"
        if st == "updated":
            text, later, later_text = f"Engine Ext Manager was updated to {mine}.", True, "Close"
        elif st == "waiting":
            text, later = (f"Engine Ext Manager {v} is out. The update waits for the current task: it is offered "
                           "when that task ends."), True
        elif st == "ready":
            text, now, later = f"The task has ended. Update Engine Ext Manager to {v} now?", True, True
        elif st == "downloading":
            text, progress = self.update_message or f"Downloading Engine Ext Manager {v}\u2026", True
        elif st == "restarting":
            text = f"Engine Ext Manager {v} is installed. Starting it\u2026"
        elif st == "failed":
            text = (f"The update could not be installed: {self.update_message}. Nothing was changed: this is still "
                    f"{mine}. You can download {v} from the release page.")
            page_text, later, later_text = "Release page", True, "Dismiss"
        elif program:
            text = f"Engine Ext Manager {v} is out (you have {mine})."
            if self.can_self_update:
                now = True
            else:
                text += " This copy runs from the source code: update it with git, or take the exe from the release."
            later = skip = True
        else:
            text = ""
        self.update_text.set(text)
        self.update_page.configure(text=page_text + " \u2197")
        self.b_update_later.configure(text=later_text)
        self.show_row([self.update_label, self.update_page], program)
        self.show_row([self.b_update_now], program and now)
        self.show_row([self.b_update_later], program and later)
        self.show_row([self.b_update_skip], program and skip)
        self.show_row([self.update_progress], program and progress)
        line = "" if self.dll_line_later else self.dll_line()
        self.dll_line_text.set(line)
        self.show_row([self.dll_line_label, self.b_dll_line, self.b_dll_line_later], bool(line))
        if line:
            self.b_dll_line.state(["!disabled"] if self.b_update.instate(["!disabled"]) else ["disabled"])
        self.update_bar.grid() if (program or line) else self.update_bar.grid_remove()
        self.update_label.refit()
        self.dll_line_label.refit()

    def on_update_now(self):
        if not (self.latest and self.can_self_update) or self.update_state in ("downloading", "restarting"):
            return
        if self.busy or self.batch_on:
            self.update_state = "waiting"
            self.log(f"Update now: the update to {self.latest['version']} waits for the current task")
            self.refresh_update_bar()
            return
        self.start_update()

    def on_update_later(self):
        if self.update_state == "updated":
            self.update_state = None
        elif self.latest:
            self.later_version = self.latest["version"]
            self.update_state = None
            self.log(f"Later: the update bar is hidden until the next start ({self.latest['version']} is out)")
        self.refresh_update_bar()

    def on_update_skip(self):
        if not self.latest:
            return
        self.skip_version = self.latest["version"]
        self.save_settings(skip_version=self.skip_version)
        self.log(f"Skip this version: {self.skip_version} is not offered again (a newer release is)")
        self.refresh_update_bar()

    def on_dll_line_later(self):
        self.dll_line_later = True
        self.refresh_update_bar()

    def start_update(self):
        v = self.latest["version"]
        assets = dict(self.latest.get("assets") or {})
        name = selfupdate.exe_asset(assets, v) or selfupdate.EXE_NAME
        size = (assets.get(name) or {}).get("size") or 0
        exe = selfupdate.running_exe()
        self.update_state = "downloading"
        self.update_message = ""
        self.update_progress.configure(maximum=max(1, size), value=0)
        self.log(f"Update now: downloading {name}")
        self.refresh_update_bar()
        last = [0.0]

        def progress(done):
            if time.time() - last[0] < 0.1 and done < size:
                return
            last[0] = time.time()
            text = f"Downloading Engine Ext Manager {v} ({done / 1e6:.1f} of {size / 1e6:.1f} MB)\u2026"
            self.tasks.put(("call", lambda: (self.update_progress.configure(value=done),
                                             self.set_update_message(text))))

        def work():
            try:
                path = selfupdate.download(assets, v, progress=progress)
                self.tasks.put(("call", lambda: self.set_update_message(
                    f"Checked (SHA-256). Putting Engine Ext Manager {v} in place\u2026")))
                try:
                    return "ok", selfupdate.replace(exe, path, assets[name]["sha256"])
                finally:
                    import shutil
                    shutil.rmtree(path.parent, ignore_errors=True)
            except selfupdate.UpdateError as e:
                return "failed", str(e)
            except Exception as e:  # noqa: BLE001 - shown in the bar, never a crash
                return "failed", f"{e}"

        self.run(f"updating the program to {v}", work, self.update_installed)

    def set_update_message(self, text):
        self.update_message = text
        self.refresh_update_bar()

    def update_failed(self, why):
        self.update_state = "failed"
        self.update_message = why.rstrip(".")
        self.log(f"the update failed: {why}")
        self.refresh_update_bar()

    def update_installed(self, r):
        kind, info = r
        if kind != "ok":
            self.update_failed(info)
            return
        v = self.latest["version"]
        exe = selfupdate.running_exe()
        self.log(f"{exe.name} is now {v}; the older one is {info.name} until the new one deletes it")
        self.update_state = "restarting"
        self.refresh_update_bar()
        try:
            self.update_proc = selfupdate.start(exe, v, self.m.folder if self.m else None)
        except OSError as e:
            back = selfupdate.put_back(exe)
            self.update_failed(f"the new exe could not be started ({e})" + ("" if back else
                               f"; the old exe is {info.name}: rename it {exe.name}"))
            return
        self.set_busy(True, f"starting Engine Ext Manager {v}")
        self.update_t0 = time.time()
        self.root.after(250, self.wait_restart)

    def wait_restart(self):
        """Waits for the new exe's window, then closes; puts the old exe back if the new one closes first."""
        v = self.latest["version"]
        if selfupdate.has_started(v, self.update_t0):
            self.log(f"Engine Ext Manager {v} is open: this one closes")
            self.exit_for_update()
            return
        if self.update_proc.poll() is not None:
            exe = selfupdate.running_exe()
            back = selfupdate.put_back(exe)
            self.set_busy(False)
            self.update_failed("the new version closed before its window opened (an antivirus may have stopped it)"
                               + ("; the old exe is back" if back else
                                  f"; the old exe is {exe.name}.old: rename it {exe.name}"))
            return
        if time.time() - self.update_t0 > RESTART_WAIT_S:
            self.log(f"Engine Ext Manager {v} is still starting after {RESTART_WAIT_S} s: this one closes")
            self.exit_for_update()
            return
        self.root.after(250, self.wait_restart)

    def exit_for_update(self):
        self.exited = True
        self.root.destroy()

    def remove_old_exe(self):
        """At each start (the exe): a leftover <exe>.old of an update; the old process may still be closing."""
        try:
            removed = selfupdate.cleanup()
        except Exception as e:  # noqa: BLE001
            self.log(f"the older exe could not be removed: {e}")
            return
        for p in removed:
            self.log(f"removed {p.name}, left by the update")

    def recheck(self):
        """Every few hours: the one API call again; a newer release shows the bar (the pack list stays)."""
        if self.busy or self.batch_on or self.connecting or self.rechecking:
            self.root.after(600_000, self.recheck)
            return
        self.rechecking = True

        def thread():
            try:
                r = fetch.latest_release(timeout=10), None
            except Exception as e:  # noqa: BLE001 - logged, the next check is in a few hours
                r = None, e
            self.tasks.put(("call", lambda: self.rechecked(r)))

        threading.Thread(target=thread, daemon=True).start()

    def rechecked(self, r):
        self.rechecking = False
        rel, error = r
        if rel is None:
            self.log(f"the check for a newer release failed: {error}")
        else:
            known = self.latest["version"] if self.latest else self.program_version
            if selfupdate.newer(rel["version"], known):
                self.log(f"release {rel['version']} is out")
            self.latest = {"version": rel["version"], "tag": rel["tag"], "html_url": rel["html_url"],
                           "assets": rel["assets"]}
            self.refresh_update_bar()
        if not self.exited:
            self.root.after(int(RECHECK_S * 1000), self.recheck)

    def art_needed(self):
        """[(key, what it draws)] of the keys that are on (in the cfg or ticked) and need the art folder."""
        on = {k.lower() for k, (v, _) in self.option_vars.items() if v.get()}
        if self.m and self.m.cfg_path.exists():
            on |= self.m.cfg().active_keys()
        return [(k, what) for k, what in ART_KEYS.items() if k.lower() in on]

    def art_present(self):
        return bool(self.m) and (self.m.folder / "art" / "effects" / "uhc_rings").is_dir() and \
            (self.m.folder / "art" / "ui" / "uhc").is_dir()

    def refresh_art(self):
        need = self.art_needed()
        if self.art_present():
            self.art_note = "The art folder is in the game folder already."
            if not self.art_by_user:
                self.art_var.set(False)
        elif need:
            key, what = need[0]
            if not self.art_by_user:
                self.art_var.set(True)
            self.art_note = (f"Art ticked because {key} is on: it draws {what}. Every player needs that folder."
                             + ("" if self.art_var.get() else " You unticked it."))
        else:
            self.art_note = ""
            if not self.art_by_user:
                self.art_var.set(False)

    def refresh_next(self):
        g = self.m.game if self.m else None
        done = {"folder": bool(g and g.is_game), "dll": bool(g and g.dinput8_state == "ours")}
        keys = self.m.cfg().active_keys() if g and g.cfg.exists() else set()
        done["options"] = all(e["key"].lower() in keys for e in self.catalog.recommended())
        done["packs"] = bool(self.m and self.m.applied_packs())
        done["play"] = bool(g and g.log.exists() and done["dll"])
        first = next((k for k, _ in NEXT_STEPS if not done[k]), None)
        for key, mark, lab in self.next_labels:
            if done[key]:
                mark.configure(text="\u2713", style="Done.TLabel")
                lab.configure(style="Done.TLabel")
            elif key == first:
                mark.configure(text="\u25b6", style="Next.TLabel")
                lab.configure(style="Next.TLabel")
            else:
                mark.configure(text="", style="TLabel")
                lab.configure(style="Muted.TLabel")

    def refresh_game(self):
        v = self.info_vars
        zip_version, release_line = self.release_state()
        self.release_text.set(release_line)
        self.refresh_update_link()
        zip_ok = zip_version is not None
        self.art_note = ""
        if not self.m:
            for k in v:
                v[k].set("-")
            v["exe"].set("No folder chosen.")
            for b in (self.b_install, self.b_update, self.b_remove, self.b_recommended, self.b_save):
                b.state(["disabled"])
            self.dll_note.set("")
            self.refresh_next()
            self.refresh_update_bar()
            return
        g = self.m.game.refresh()
        self.running = bool(g.running())
        if not g.is_game:
            v["exe"].set("No age3y.exe in this folder: choose the game folder.")
        else:
            kind = {"stock": "the Steam exe, unchanged", "loader": "an exe with a UHC.dll loader",
                    "other": "a changed exe"}.get(g.exe_kind(), "")
            v["exe"].set(f"age3y.exe found ({kind})")
        if g.other_uhc:
            info = g.other_uhc_info
            name = f"{info.get('ProductName', '')} {info.get('FileVersion', '')}".strip()
            name = name or "no version information"
            v["uhc"].set(f"uhc.dll ({name}): left as it is")
        else:
            v["uhc"].set("none")
        state = g.dinput8_state
        newer = state == "ours" and zip_ok and \
            fetch.version_tuple(zip_version) > fetch.version_tuple(g.dinput8_version)
        if state == "none":
            v["dll"].set("not installed")
        elif state == "ours":
            v["dll"].set(f"version {g.dinput8_version} installed" + (f"; {zip_version} is available: Update"
                                                                        if newer else ""))
        else:
            target = g.foreign_target()
            v["dll"].set(f"another dinput8.dll ({g.dinput8_info.get('ProductName') or 'unknown'})" +
                         (f", it loads {target}" if target else ""))
        if g.cfg.exists():
            c = self.m.cfg()
            v["cfg"].set(f"present: {len(c.entries)} line(s) by this program, {len(c.hand_lines())} set by hand")
        else:
            v["cfg"].set("not there yet (Install puts the template there)")
        n = len(self.m.journal.entries)
        v["journal"].set(f"{n} recorded (Restore everything undoes them, the last first)" if n else "none")
        ok = g.is_game and zip_ok and not self.busy and not self.running
        self.b_install.state(["!disabled"] if ok and state != "ours" else ["disabled"])
        self.b_update.state(["!disabled"] if ok and newer else ["disabled"])
        self.b_remove.state(["!disabled"] if g.is_game and state == "ours" and not self.busy and not self.running
                            else ["disabled"])
        cfg_ok = g.cfg.exists() and not self.busy and not self.running
        self.b_recommended.state(["!disabled"] if cfg_ok else ["disabled"])
        self.b_save.state(["!disabled"] if cfg_ok else ["disabled"])
        self.refresh_art()
        if state == "foreign":
            target = g.foreign_target()
            note = ("Install replaces that dinput8.dll (a copy is kept for Restore everything)."
                    + (f" To keep what it loads, turn on preloadDll {target} in Options." if target
                       else " If it loaded a DLL of the mod, name it with preloadDll in Options."))
        elif state == "none" and g.is_game:
            note = ("Install copies dinput8.dll next to the exe and the template engine-ext\\engine-ext.cfg "
                    "(every key off). The other UHC.dll and its cfg are not touched.")
        elif state == "ours" and self.art_var.get() and not self.art_present():
            note = "Save in Options copies the art folder."
        else:
            note = ""
        self.dll_note.set("\n".join(x for x in (note, self.art_note) if x))
        self.refresh_next()
        self.refresh_update_bar()

    # --- the release ---------------------------------------------------------------------------------------------

    def connect(self):
        """The release, without blocking the window. At the first start of the session the last complete cache is
        listed at once; GitHub is asked (one API call, then the index and each pack.json, from the cache when they
        are there) in a worker thread. The same tag: the list stays as it is. A newer one: the list is refreshed.
        No answer: the offline zip next to the program, else the cache; the error shows with "Try again"."""
        if self.connecting and self.release_error is None and getattr(self, "_connect_thread", None) is not None \
                and self._connect_thread.is_alive():
            return
        mine = self.program_version
        self.release_error = None
        self.connecting = True
        first = self.source is None
        self.net_status("Checking GitHub for the latest release\u2026")
        if first:
            self.fill_pack_tree()  # "Loading the pack list..." until the release or the cache answers

        def progress(i, n):
            self.tasks.put(("call", lambda: self.net_status(f"Loading the pack list ({i} of {n})\u2026", i, n)))

        def work():
            if first:
                try:
                    cached = fetch.Source.cached()
                except Exception:  # noqa: BLE001 - no cache: the network decides
                    cached = None
                if cached is not None:
                    self.tasks.put(("call", lambda: self.use_cached(cached)))
            try:
                src = fetch.Source.from_github(timeout=10, progress=progress)
            except Exception as e:  # noqa: BLE001 - any failure is shown, never a silent stop
                return None, e, None
            try:
                return src, None, src.newer_catalog(mine)
            except Exception:  # noqa: BLE001 - the bundled key list stays
                return src, None, None

        def thread():
            r = work()
            self.tasks.put(("call", lambda: self.connected(r)))

        self._connect_thread = threading.Thread(target=thread, daemon=True)
        self._connect_thread.start()

    def use_cached(self, cached):
        if self.source is None:
            self.log(f"listing the packs of release {cached.version} from the cache while GitHub answers")
            self.set_source(cached)
            self.mark("packs from the cache")

    def connected(self, r):
        self.connecting = False
        self.net_status(None)
        source, error, catalog = r
        if source is not None:
            latest = {"version": source.version, "tag": source.tag, "html_url": source.html_url,
                      "assets": source.assets}
            if self.source is not None and self.source.tag == source.tag and not self.source.offline_zip:
                self.source = source  # the same release: only the connection is new (downloads work again)
                self.latest = latest
                if self.m:
                    self.m.source = source
                self.log(f"release {source.version}: the latest on GitHub (the list is up to date)")
                self.refresh_all()
            else:
                self.set_source(source, latest)
            if catalog is not None:
                self.set_catalog(catalog)
            self.mark("release confirmed")
            return
        self.release_error = f"The release could not be reached ({str(error).rstrip('.')})."
        self.show_error(self.release_error + " Press Try again, or use a zip (UHC-<version>-offline.zip).",
                        retry=True)
        self.mark("release not reached")
        if self.source is not None or self.zip_path.get():
            self.refresh_all()
            return
        try:
            here = pathlib.Path(sys.executable if getattr(sys, "frozen", False) else sys.argv[0]).resolve().parent
            offline = sorted(here.glob("UHC-*-offline.zip"))
            if offline:
                self.log(f"using {offline[-1].name}, next to the program")
                self.use_zip(str(offline[-1]))
                return
        except Exception as e:  # noqa: BLE001
            self.log(f"no offline zip next to the program: {e}")
        self.refresh_all()

    def open_release_page(self):
        if self.latest and self.latest.get("html_url"):
            self.open_url(self.latest["html_url"])

    def on_art_toggle(self):
        self.art_by_user = True
        self.refresh_game()

    def refresh_warnings(self):
        texts = []
        steam = False
        if self.m:
            g = self.m.game
            if g.running():
                texts.append("The game is running from this folder. Close it, then press Check again: nothing can be "
                             "changed while the game keeps its files in use.")
            if g.under_steamapps:
                steam = True
                texts.append("This folder is inside steamapps: it looks like the Steam install. Work on a copy of the "
                             "game. Steam may also put its own files back over the changes.")
        if texts:
            self.warn_text.set("\n".join(texts))
            self.warn_bar.grid()
            if steam:
                self.steam_check.grid()
            else:
                self.steam_check.grid_remove()
        else:
            self.warn_bar.grid_remove()

    def fill_pack_tree(self):
        tree = self.pack_tree
        sel = tree.selection()
        tree.delete(*tree.get_children())
        if not self.m:
            packs = self.browse_packs()
            shown = set(self.shown_packs(packs))
            for name, p in packs.items():
                if name not in shown:
                    continue
                tree.insert("", "end", iid=name, values=(p.title, "-", human_size(p.size()), ""),
                            tags=("not applied",))
            if not packs and self.connecting:
                tree.insert("", "end", iid="__loading", values=("Loading the pack list\u2026", "", "", ""),
                            tags=("checking...",))
            self.packs_note.set("Choose the game folder (Game tab) to see the status of each pack and apply it.")
            self.refresh_ticks()
            if packs and not any(w == "packs listed" for w, _ in self.marks):
                self.mark("packs listed")
            return
        if not self.m.packs and self.connecting:
            tree.insert("", "end", iid="__loading", values=("Loading the pack list\u2026", "", "", ""),
                        tags=("checking...",))
            self.packs_note.set("Loading the pack list\u2026")
            self.refresh_ticks()
            return
        counts = {}
        listed = self.shown_packs()
        for name, p in self.m.packs.items():
            st = self.pack_status.get(name, "checking...")
            counts[st] = counts.get(st, 0) + 1
            if name not in listed:
                continue
            keys = sorted({k for k, _, _ in p.keys(every=True)})
            shown = ([WHOLE_MARK] if p.replaces_whole else []) + keys
            tree.insert("", "end", iid=name, image=self.box_on if name in self.ticked else self.box_off,
                        values=(p.title, st, human_size(p.size()), "    " + (", ".join(shown) if shown else "-")),
                        tags=(st if st in STATUS_COLOURS else "included",))
        self.ticked &= set(self.m.packs)
        keep = [n for n in sel if n in listed]  # a row the search hides is not selected
        if keep:
            tree.selection_set(keep)
            tree.see(keep[0])
        note = ", ".join(f"{v} {k}" for k, v in sorted(counts.items())) + "."
        q = self.pack_query()
        if q:
            note = (f"No pack matches \u201c{q}\u201d. " if not listed else
                    f"{len(listed)} of {len(self.m.packs)} packs match \u201c{q}\u201d (Esc shows them all). ") + note
        self.packs_note.set(note)
        self.refresh_ticks()
        if self.m.packs and not any(w == "packs listed" for w, _ in self.marks):
            self.mark("packs listed")

    def browse_packs(self):
        """The packs to list before a folder is chosen: the release's, or the local packs folder's."""
        from . import packs as packsmod
        root = self.source.packs_root if self.source is not None else self.packs_root
        try:
            return packsmod.load_all(root) if pathlib.Path(root).is_dir() else {}
        except (OSError, ValueError):
            return {}

    def refresh_packs(self, names=None):
        if not self.m:
            return
        if self.busy:  # checked when the work in progress ends (_finish)
            self.refresh_later = True
            return
        m = self.m
        names = list(names or m.packs)

        def work():
            out = {}
            for n in names:
                try:
                    out[n] = m.pack_status(n)[0]
                except Exception:
                    out[n] = "unknown"
                self.tasks.put(("call", lambda n=n, st=out[n]: self._set_status(n, st)))
            return out

        def done(r):
            self.show_pack()
            if not any(w == "packs checked" for w, _ in self.marks) and self.source is not None:
                self.mark("packs checked")

        self.run("checking the packs", work, done)

    def _set_status(self, name, st):
        self.pack_status[name] = st
        if self.pack_tree.exists(name):
            self.pack_tree.set(name, "status", st)
            self.pack_tree.set(name, "size", human_size(self.m.packs[name].size()) if name in self.m.packs else "")
            self.pack_tree.item(name, tags=(st if st in STATUS_COLOURS else "included",))

    # --- actions -------------------------------------------------------------------------------------------------

    def on_steam_ok(self):
        if self.m:
            self.m.steamapps_confirmed = self.steam_ok.get()
            self.log("steamapps: confirmed by the modder" if self.steam_ok.get() else "steamapps: not confirmed")

    def on_choose_folder(self):
        d = filedialog.askdirectory(title="The game folder (with age3y.exe)")
        if d:
            self.set_folder(d)

    def on_choose_zip(self):
        f = filedialog.askopenfilename(title="A release zip", filetypes=[("Release zip", "UHC-*.zip"), ("Zip", "*.zip")])
        if f:
            self.use_zip(f)

    def use_zip(self, f):
        """A release zip (UHC-<version>.zip) for the DLL, or an offline zip (with release.json) for everything."""
        import zipfile
        try:
            offline = "release.json" in zipfile.ZipFile(f).namelist()
        except (OSError, zipfile.BadZipFile) as e:
            self.show_error(f"{pathlib.Path(f).name} is not a zip: {e}")
            return
        if not offline:
            self.zip_path.set(f)
            self.refresh_all()
            return
        mine = self.program_version

        def work():
            src = fetch.Source.from_offline_zip(f)
            return src, src.newer_catalog(mine)

        def done(r):
            if isinstance(r, Exception):
                return
            self.set_source(r[0])
            if r[1] is not None:
                self.set_catalog(r[1])

        self.run("checking the offline zip", work, done)

    def on_install(self):
        art, zip_path = self.art_var.get(), self.zip_path.get() or None  # tk values are read here, never in the worker
        self.run("installing the DLL", lambda: self.m.install_dll(zip_path, art=art),
                 lambda r: self.load_options_from_cfg() if not isinstance(r, Exception) else None)

    def on_remove_dll(self):
        self.run("removing the DLL", self.m.remove_dll)

    def on_recommended(self):
        for e in self.catalog.recommended():
            on, args = self.option_vars[e["key"]]
            on.set(True)
            args.set(e["recommended_args"] or "")
        self.groups.selection_set("Performance")
        self.show_group()
        self.log("Recommended: " + ", ".join(e["key"] for e in self.catalog.recommended()) + " ticked; Save writes them")

    def on_save_options(self, packs_chosen=None):
        """Save. A ticked key that needs one of our packs, not applied: one dialog offers to apply them too (Yes: the
        packs are applied after the save, as from the Packs tab; No: the key is saved and its line says the pack is
        not applied). A key that cannot work without its pack (faithResource) is refused unless the pack is chosen."""
        choices = self.option_choices()
        if packs_chosen is None and self.m:
            offers = self.m.pack_offers(choices)
            if offers:
                self.offer_packs(offers)
                return
        packs_chosen = list(packs_chosen or [])
        dxvk = self.dxvk_var.get() and not (self.m.folder / "dxvk" / "d3d9.dll").exists()
        zip_path = self.zip_path.get() or None
        self.refresh_art()
        art = self.art_var.get() and not self.art_present() and self.m.game.dinput8_state == "ours"
        need = ", ".join(k for k, _ in self.art_needed())

        def work():
            out = self.m.save_options(choices, packs_chosen) if choices else ([], [])
            if dxvk:
                self.m.install_dxvk(zip_path)
            if art:
                self.m.log(f"copying the art folder ({need} needs it)" if need else "copying the art folder")
                self.m.install_art(zip_path)
            return out

        def done(r):
            if isinstance(r, Exception):
                return
            removed, added = r
            self.log(f"saved: {len(added)} line(s) added, {len(removed)} removed" if added or removed
                     else "saved: nothing changed in the cfg")
            self.load_options_from_cfg()
            self.show_keys()
            if packs_chosen:
                self.root.after(0, lambda: self.apply_offered(packs_chosen, list(choices)))

        self.run("saving the options", work, done)

    def offer_packs(self, offers):
        """The one dialog for every ticked key whose pack is not applied."""
        lines, packs, required = [], [], []
        for key, pack, how in offers:
            title = self.m.title(pack)
            lines.append(f"{key} needs the pack {title}" + ("  (required: Save refuses without it)"
                                                           if how == "refuse" else ""))
            if pack not in packs:
                packs.append(pack)
            if how == "refuse":
                required.append((key, title))
        head = ("A key you ticked needs one of our packs: apply it too?" if len(offers) == 1
                else f"{len(offers)} keys you ticked need our packs: apply them too?")
        self.confirm(head, lines + ["", "Apply: the keys are saved, then the packs are applied as from the Packs tab "
                                        "(a backup, Remove and Restore everything undo them). Save only: the keys "
                                        "are saved and their lines say the pack is not applied."], [],
                     lambda: self.on_save_options(packs_chosen=packs), ok_text="Apply them too" if len(packs) > 1
                     else "Apply it too")
        later = ttk.Button(self.confirm_ok.master, text="Save only", width=12,
                           command=lambda: (self.close_dialog(), self.save_without(required)))
        later.grid(row=0, column=1, padx=(PAD, 0))
        self.confirm_cancel.grid_configure(column=2)
        self.confirm_later = later

    def save_without(self, required):
        if required:
            self.show_error(" ".join(f"{key} needs the pack {title} to work." for key, title in required)
                            + " Save refused, nothing was saved: apply the pack too, or untick the key.")
            for key, _ in required:  # show the key's row, with its needs line
                e = next((x for x in self.catalog.keys if x["key"] == key), None)
                if e and e["group"] in self.catalog.groups:
                    self.groups.selection_set(e["group"])
                    self.show_group()
                    self.root.after(150, lambda k=key: self.scroll_to_key(k))
            return
        self.on_save_options(packs_chosen=[])

    def scroll_to_key(self, key):
        """The Options list scrolled so that a key's row is at the top."""
        inner = self.keys_frame.inner
        self.root.update_idletasks()
        canvas = self.keys_frame.canvas
        canvas.configure(scrollregion=canvas.bbox("all"))
        for w in inner.winfo_children():
            if isinstance(w, ttk.Checkbutton) and str(w.cget("text")) == key:
                height = max(1, inner.winfo_height())
                self.keys_frame.canvas.yview_moveto(max(0.0, (w.winfo_y() - 8) / height))
                return

    def apply_offered(self, packs, keys):
        """After Save with "Apply it too": the packs, in the usual order, with the whole-file warning if one gives
        it, as from the Packs tab."""
        try:
            order, skipped = self.m.plan_apply(packs)
        except managermod.PackError as e:
            self.show_error(f"{e} The keys were saved; the packs were not applied.")
            return
        values = {n: dict(self.m.packs[n].defaults(), **self.m.pack_values(n, keys)) for n in order}
        warning = self.m.whole_file_warning(order)
        if warning:
            self.confirm(None, [], [], lambda: self.start_batch("apply", order, values, skipped), warning=warning,
                         ok_text="Apply anyway")
        elif order:
            self.start_batch("apply", order, values, skipped)

    def values_for(self, name):
        """A pack's option values: its form's (shown now, or kept), else its defaults."""
        if name == self.form_pack and self.form_vars:
            return self.form_values()
        return dict(self.pack_values.get(name) or self.m.packs[name].defaults())

    def on_apply_pack(self):
        names = self.targets()
        if not names:
            return
        if len(names) == 1 and not self.ticked:  # one pack, as before: no confirmation, no summary
            name, values = names[0], self.values_for(names[0])
            problems = self.m.packs[name].validate(values)
            if problems:
                self.show_error(f"{self.m.packs[name].title}: " + "; ".join(problems))
                return
            touched = [name] + list(self.m.packs[name].conflicts) + list(self.m.packs[name].requires_applied)

            def go():
                self.run(f"applying {self.m.packs[name].title}", lambda: self.m.apply_pack(name, values),
                         lambda r: (self.load_options_from_cfg(), self.refresh_packs(touched)))

            first = [r for r in self.m.packs[name].requires_applied
                     if r in self.m.packs and not self.m.packs[r].backup_present(self.m.folder)]
            warning = self.m.whole_file_warning(first + [name])  # with the pack it goes on top of, applied first
            if warning:
                self.confirm(None, [], [], go, warning=warning, ok_text="Apply anyway")
            else:
                go()
            return
        self.remember_form()
        try:
            order, skipped = self.m.plan_apply(names)
        except managermod.PackError as e:
            self.show_error(f"{e} Nothing was changed.")
            return
        values = {n: self.values_for(n) for n in order}
        problems = [f"{self.m.title(n)}: " + "; ".join(self.m.packs[n].validate(values[n])) for n in order
                    if self.m.packs[n].validate(values[n])]
        if problems:
            self.show_error(" ".join(problems))
            return
        if not order:
            self.show_summary("Apply", [(n, "skipped", r) for n, r in skipped.items()])
            return
        lines = []
        for i, n in enumerate(order, 1):
            p = self.m.packs[n]
            shown = [(o["label"], values[n].get(o["name"])) for o in p.options]
            opts = "; ".join(f"{label}: {self.show_value(v)}" for label, v in shown) if shown else "no options"
            if shown and n not in self.pack_values and n != self.form_pack:
                opts += "  (its defaults)"
            extra = "  (added: a ticked pack goes on top of it)" if n not in names else ""
            mark = f"   {WHOLE_MARK}" if p.replaces_whole else ""
            lines.append(f"{i}. {p.title}{mark}{extra}\n      {opts}")
        need = [n for n in order if not self.m.packs[n].downloaded]
        head = f"Apply {len(order)} pack{'s' if len(order) > 1 else ''}, in this order"
        if need:
            head += f" (first downloading {len(need)})"
        warning = self.m.whole_file_warning(order)
        self.confirm(head + ":", lines, self.skip_lines(skipped),
                     lambda: self.start_batch("apply", order, values, skipped), warning=warning,
                     ok_text="Apply anyway" if warning else "OK")

    def skip_lines(self, skipped):
        """The packs left out, one line per reason ("Faith panel: Oil panel includes it"); the plain reasons of many
        packs ("28 not applied", after Select all) as a count."""
        by = {}
        for n, r in skipped.items():
            by.setdefault(r, []).append(self.m.title(n))
        out = []
        for r, ns in by.items():
            if r in PLAIN_SKIPS and len(ns) > 3:
                out.append(f"{len(ns)} {r}")
            else:
                out += [f"{n}: {r}" for n in ns]
        return out

    @staticmethod
    def show_value(v):
        if v is True:
            return "on"
        if v in (False, None, ""):
            return "off" if v is False else "empty"
        return str(v)

    def on_remove_pack(self):
        names = self.targets()
        if not names:
            return
        if len(names) == 1 and not self.ticked:
            name = names[0]
            self.run(f"removing {self.m.packs[name].title}", lambda: self.m.remove_pack(name),
                     lambda r: (self.load_options_from_cfg(), self.refresh_packs([name])))
            return
        order, skipped = self.m.plan_remove(names)
        if not order:
            self.show_summary("Remove", [(n, "skipped", r) for n, r in skipped.items()])
            return
        lines = [f"{i}. {self.m.title(n)}" for i, n in enumerate(order, 1)]
        self.confirm(f"Remove {len(order)} pack{'s' if len(order) > 1 else ''}, the last applied first:", lines,
                     self.skip_lines(skipped),
                     lambda: self.start_batch("remove", order, None, skipped))

    def on_download_packs(self):
        names = [n for n in self.targets() if not self.m.packs[n].downloaded]
        if names:
            self.start_batch("download", names, None, {})

    def on_cancel_batch(self):
        self.cancel.set()
        self.b_cancel.state(["disabled"])
        self.progress_text.set(self.progress_text.get() + "  -  cancelling after this one...")

    # --- a batch -------------------------------------------------------------------------------------------------

    def confirm(self, head, lines, skipped, ok, warning=None, ok_text="OK",
                note="Remove undoes each pack; Restore everything undoes them all."):
        """One window that lists what a batch will do, with OK and Cancel (not modal for the program's thread: the
        drive steps press its buttons). warning (manager.whole_file_warning): an amber block at the top, and the
        OK button says "Apply anyway"."""
        self.close_dialog()
        self.error_bar.grid_remove()  # an older message no longer applies
        d = self.toplevel()
        f = ttk.Frame(d, padding=PAD * 2)
        f.grid(row=0, column=0, sticky="nsew")
        row = 0
        if warning:
            box = ttk.Frame(f, style="Warn.TFrame", padding=(PAD * 1.5, PAD))
            box.grid(row=row, column=0, columnspan=2, sticky="ew", pady=(0, PAD))
            ttk.Label(box, text="\u26a0  " + warning["title"], style="WarnTitle.TLabel").grid(row=0, column=0,
                                                                                         sticky="w")
            files = "\n".join(f"{title}:  " + ", ".join(fs) for title, fs in warning["files"])
            ttk.Label(box, text=files, style="Warn.TLabel", justify="left", wraplength=self.px(640),
                      font=("Segoe UI", 9, "bold")).grid(row=1, column=0, sticky="w", pady=(4, 0))
            ttk.Label(box, text="\n".join("\u2022  " + line for line in warning["lines"]), style="Warn.TLabel",
                      justify="left", wraplength=self.px(640)).grid(row=2, column=0, sticky="w", pady=(6, 0))
            manuals = [n for n in warning["packs"] if self.m.packs[n].meta.get("manual")]
            if manuals:
                lf = ttk.Frame(box, style="Warn.TFrame")
                lf.grid(row=3, column=0, sticky="w", pady=(6, 0))
                for i, n in enumerate(manuals):
                    text = "Add by hand instead" + (f": {self.m.packs[n].title}" if len(manuals) > 1 else "")
                    self.link(lf, text, links.pack_file(self.tag, n, self.m.packs[n].meta["manual"]), warn=True).grid(
                        row=0, column=i, sticky="w", padx=(0 if i == 0 else PAD * 2, 0))
            row += 1
        if head:
            ttk.Label(f, text=head, style="Title.TLabel").grid(row=row, column=0, columnspan=2, sticky="w")
            row += 1
        if lines:
            ttk.Label(f, text="\n".join(lines), justify="left", wraplength=self.px(620)).grid(
                row=row, column=0, columnspan=2, sticky="w", pady=(PAD, 0))
            row += 1
        if skipped:
            ttk.Label(f, text="Left out:\n" + "\n".join(skipped), style="Muted.TLabel", justify="left",
                      wraplength=self.px(620)).grid(row=row, column=0, columnspan=2, sticky="w", pady=(PAD, 0))
            row += 1
        if note and not warning:  # the warning says it already
            ttk.Label(f, text=note, style="Muted.TLabel").grid(row=row, column=0, columnspan=2, sticky="w",
                                                               pady=(PAD, 0))
        bf = ttk.Frame(f)
        bf.grid(row=row + 1, column=0, columnspan=2, sticky="e", pady=(PAD * 1.5, 0))

        def go():
            self.close_dialog()
            ok()

        self.confirm_ok = ttk.Button(bf, text=ok_text, command=go, width=14 if len(ok_text) > 4 else 10)
        self.confirm_cancel = ttk.Button(bf, text="Cancel", command=self.close_dialog, width=10)
        self.confirm_ok.grid(row=0, column=0)
        self.confirm_cancel.grid(row=0, column=1, padx=(PAD, 0))
        d.protocol("WM_DELETE_WINDOW", self.close_dialog)
        self.place_dialog(d)
        self.confirm_ok.focus_set()
        d.bind("<Return>", lambda e: go())
        d.bind("<Escape>", lambda e: self.close_dialog())
        self.dialog = d

    # --- links ---------------------------------------------------------------------------------------------------

    @property
    def tag(self):
        """The tag the pages are read at: the release's, else this program's version."""
        return links.tag_for(self.source, self.program_version)

    def open_url(self, url):
        self.opened.append(url)
        self.log(f"opening {url}" if self.open_links else f"link: {url}")
        if self.open_links:
            import webbrowser
            webbrowser.open(url)

    def link(self, parent, text, url, warn=False, note=False):
        """A link: the theme's link colour, a hand cursor, underlined under the mouse and with the keyboard focus
        (Tab reaches it, Enter or the space bar opens it). warn: on the warning colours; note: on the update bar's."""
        kind = "Warn" if warn else "Note" if note else ""
        base, hover = f"{kind}Link.TLabel", f"{kind}LinkHover.TLabel"
        lab = ttk.Label(parent, text=text + " \u2197", style=base, cursor="hand2", takefocus=1)
        lab.url = url
        on = lambda e: lab.configure(style=hover)  # noqa: E731
        off = lambda e: lab.configure(style=base) if lab.focus_get() is not lab else None  # noqa: E731
        lab.bind("<Enter>", on)
        lab.bind("<Leave>", off)
        lab.bind("<FocusIn>", on)
        lab.bind("<FocusOut>", lambda e: lab.configure(style=base))
        for ev in ("<Button-1>", "<Return>", "<space>"):  # "break": Enter on a link is not the dialog's OK
            lab.bind(ev, lambda e: (self.open_url(lab.url), "break")[1])
        return lab

    def toplevel(self):
        d = tk.Toplevel(self.root)
        d.title(TITLE)
        d.transient(self.root)
        d.resizable(False, False)
        if self.mode == "dark":
            d.configure(background=self.pal["bg"])
        d.after(0, lambda: thememod.title_bar(d, self.mode == "dark"))
        return d

    def colour_tags(self, tree):
        for st, kind in STATUS_KIND.items():
            tree.tag_configure(st, foreground=self.pal[kind])

    def on_theme(self, label):
        choice = next((c for c, lab in thememod.LABELS.items() if lab == label), thememod.DEFAULT)
        self.theme_choice = choice
        self.save_settings(theme=choice)
        self.log(f"theme: {thememod.LABELS[choice]}" + (f" (Windows uses {self.mode_for(choice)})"
                                                         if choice == "system" else ""))
        self.apply_theme(thememod.resolve(choice))

    @staticmethod
    def mode_for(choice):
        return "dark" if thememod.resolve(choice) == "dark" else "light"

    def apply_theme(self, mode):
        """Switches the whole window, its dialogs and the Windows title bars to light or dark, while it runs."""
        if mode == self.mode:
            return
        self.mode = mode
        thememod.apply(self.root, self.style, mode, self.px)
        self.pal = thememod.palette(mode)
        ScrollFrame.background = self.pal["bg"] if mode == "dark" else None
        for sf in list(ScrollFrame.instances):
            try:
                sf.canvas.configure(background=self.pal["bg"] if mode == "dark" else "SystemButtonFace")
            except tk.TclError:
                ScrollFrame.instances.remove(sf)
        self.log_text.configure(background=self.pal["log_bg"], foreground=self.pal["fg"],
                                insertbackground=self.pal["fg"])
        self.box_off, self.box_on = thememod.box_images(tk, mode, self.px(14))
        self.colour_tags(self.pack_tree)
        self.refresh_ticks()
        thememod.title_bar(self.root, mode == "dark")
        if self.dialog is not None:
            try:
                if mode == "dark":
                    self.dialog.configure(background=self.pal["bg"])
                thememod.title_bar(self.dialog, mode == "dark")
            except tk.TclError:
                pass
        self.show_keys()
        self.show_pack()

    def follow_system(self):
        """With the System choice, Windows' app theme is read again every 3 s; a change switches the window."""
        if self.theme_choice == "system":
            mode = thememod.resolve("system")
            if mode != self.mode:
                self.log(f"theme: Windows switched to {mode}")
                self.apply_theme(mode)
        self.root.after(3000, self.follow_system)

    def place_dialog(self, d):
        d.update_idletasks()
        x = self.root.winfo_rootx() + (self.root.winfo_width() - d.winfo_reqwidth()) // 2
        y = self.root.winfo_rooty() + max(0, (self.root.winfo_height() - d.winfo_reqheight()) // 3)
        d.geometry(f"+{x}+{y}")

    def close_dialog(self):
        if self.dialog is not None:
            try:
                self.dialog.destroy()
            except tk.TclError:
                pass
            self.dialog = None

    def start_batch(self, kind, order, values, skipped):
        """Downloads (what is missing), then applies or removes, in a worker thread; the window stays usable, the
        progress bar and Cancel show below the list, and a summary closes it."""
        m = self.m
        self.error_bar.grid_remove()
        self.cancel.clear()
        self.batch_on = True
        self.progress_box.grid()
        self.b_cancel.state(["!disabled"])
        self.progress.configure(value=0, maximum=1)
        self.progress_text.set("Starting...")
        verb = {"apply": "applying", "remove": "removing", "download": "downloading"}[kind]
        t0 = time.time()

        def show(value, maximum, text):
            self.tasks.put(("call", lambda: (self.progress.configure(value=value, maximum=max(1, maximum)),
                                             self.progress_text.set(text))))

        def work():
            results = [(n, "skipped", r) for n, r in skipped.items()]
            todo = list(order)
            if kind in ("apply", "download"):
                need = [n for n in todo if not m.packs[n].downloaded]
                if need and m.source is not None:
                    show(0, 1, f"Downloading {len(need)} pack(s)...")
                    got = m.download_packs(need, lambda i, total, path: show(
                        i, total, f"Downloading file {i} of {total}: {m.title(path.split('/')[1])}, "
                                  f"{path.rsplit('/', 1)[-1]}"), self.cancel)
                    if kind == "download":
                        results += got
                    else:
                        bad = {n: (o, r) for n, o, r in got if o != "done"}
                        results += [(n, o, f"not downloaded: {r}") for n, (o, r) in bad.items()]
                        todo = [n for n in todo if n not in bad]
                elif kind == "download":
                    results += [(n, "skipped", "its files are here already") for n in todo]
            if kind in ("apply", "remove") and todo:
                def step(i, n_, name):
                    show(i, n_, f"{verb.capitalize()} {i + 1} of {n_}: {m.title(name)}")

                results += m.run_batch(kind, todo, values, self.cancel, step)
            return results

        def finished(r):
            self.batch_on = False
            self.progress_box.grid_remove()
            if isinstance(r, Exception):
                return
            took = time.time() - t0
            shown = [(n, o) for n, o, why in r if not (o == "skipped" and why in PLAIN_SKIPS)]
            left = len(r) - len(shown)
            self.log(f"{verb}: " + ", ".join(f"{n} {o}" for n, o in shown) + (f", {left} left as they were"
                                                                               if left else "") + f" ({took:.1f} s)")
            self.show_summary(kind.capitalize(), r, took)
            self.load_options_from_cfg()
            self.refresh_packs()

        self.run(f"{verb} {len(order)} pack(s)", work, finished)

    def show_summary(self, what, results, took=None):
        self.close_dialog()
        d = self.toplevel()
        f = ttk.Frame(d, padding=PAD * 2)
        f.grid(row=0, column=0, sticky="nsew")
        plain = {}
        for n, o, why in results:
            if o == "skipped" and why in PLAIN_SKIPS:
                plain.setdefault(why, []).append(n)
        rows = [r for r in results if not (r[1] == "skipped" and r[2] in PLAIN_SKIPS)]
        counts = {k: sum(1 for _, o, _ in rows if o == k) for k in OUTCOME}
        head = f"{what}: {counts['done']} done, {counts['skipped']} skipped, {counts['failed']} failed"
        if took is not None:
            head += f" ({took:.0f} s)"
        ttk.Label(f, text=head, style="Title.TLabel").grid(row=0, column=0, sticky="w")
        tree = ttk.Treeview(f, columns=("pack", "result", "why"), show="headings", selectmode="none",
                            height=min(max(len(rows), 1), 14))
        for c, text, w in (("pack", "Pack", 190), ("result", "Result", 70), ("why", "Why", 380)):
            tree.heading(c, text=text, anchor="w")
            tree.column(c, width=self.px(w), stretch=c == "why")
        tree.tag_configure("failed", foreground=self.pal["failed"])
        tree.tag_configure("skipped", foreground=self.pal["muted"])
        tree.tag_configure("done", foreground=self.pal["applied"])
        for n, o, why in rows:
            tree.insert("", "end", values=(self.m.title(n), OUTCOME[o], why.replace("\n", " ")), tags=(o,))
        tree.grid(row=1, column=0, sticky="nsew", pady=(PAD, 0))
        if len(rows) > 14:
            sb = ttk.Scrollbar(f, orient="vertical", command=tree.yview)
            tree.configure(yscrollcommand=sb.set)
            sb.grid(row=1, column=1, sticky="ns", pady=(PAD, 0))
        if plain:
            ttk.Label(f, text="Left as they were: " + "; ".join(f"{len(ns)} {why}" for why, ns in plain.items()) + ".",
                      style="Muted.TLabel").grid(row=2, column=0, sticky="w", pady=(PAD, 0))
        self.summary_close = ttk.Button(f, text="Close", command=self.close_dialog, width=10)
        self.summary_close.grid(row=3, column=0, sticky="e", pady=(PAD * 1.5, 0))
        d.protocol("WM_DELETE_WINDOW", self.close_dialog)
        d.bind("<Return>", lambda e: self.close_dialog())
        d.bind("<Escape>", lambda e: self.close_dialog())
        self.place_dialog(d)
        self.dialog = d

    def on_restore_all(self, confirm=True):
        if confirm:
            n = len(self.m.journal.entries) if self.m else 0
            self.confirm("Restore everything?", [f"Undo the {n} change{'s' if n != 1 else ''} this program made to "
                                                 f"{self.m.folder}, the last first."], [],
                         lambda: self.on_restore_all(confirm=False))
            return
        self.run("restoring everything", self.m.restore_everything,
                 lambda r: (self.load_options_from_cfg(), self.show_keys(), self.refresh_packs()))


def close_splash():
    """The exe's splash (PyInstaller --splash) covers the unpacking; it closes when the window shows."""
    try:
        import pyi_splash  # noqa: F401 - only in the built exe
        pyi_splash.close()
    except (ImportError, RuntimeError):
        pass


def set_dpi_awareness():
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    except (AttributeError, OSError):
        pass


def make_root(scale=None):
    set_dpi_awareness()
    root = tk.Tk()
    if scale:
        root.tk.call("tk", "scaling", scale * 96 / 72)
    s = root.tk.call("tk", "scaling") * 72 / 96
    root.geometry(f"{int(1100 * s)}x{int(700 * s)}")
    root.minsize(int(900 * s), int(580 * s))
    return root


def main(argv=None):
    """The window; --folder <game folder>, --updated <the version it replaced> (the new exe after Update now)."""
    argv = list(sys.argv[1:] if argv is None else argv)

    def opt(name):
        return argv[argv.index(name) + 1] if name in argv and argv.index(name) + 1 < len(argv) else None

    folder = opt("--folder") or (argv[0] if argv and not argv[0].startswith("--") else None)
    root = make_root()
    App(root, folder, updated=opt("--updated"))
    root.after(0, close_splash)
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
