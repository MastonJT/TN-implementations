"""Play every random map of a test copy for a short while and write one CSV row per run: does the map
generate, load and run, or does the game crash, hang or report an XS error?

    python -I tools/mapsweep.py --bed <copy> --csv <out.csv> [options]

Options:
  --maps A,B,...        these maps (file names without .xs); default: every .xs of the copy's map
                        folder (RM4 in WoL) that has an .xml, so the include libraries are skipped
  --list <file>         the maps of a text file, one per line (# comments)
  --match <regex>       only the maps whose name matches
  --players 2[,4,8]     player counts (default 2)
  --seeds 1[,2,3]       map seeds (default 1)
  --seconds 30          game time to let pass once the map runs (default 30)
  --route scenario      scenario (default): testbed's editor route, startRandomGame2 then save and
                        load as a scenario, players without AI. skirmish: the profile's skirmish with
                        AIs (see below); only one copy at a time, as the profile is shared
  --ai <personality>    skirmish: the AI personalities left in AI4 (one per AI: players - 1; an AI with
                        none starts without a civ and the game falls at 0x7C252C); default wolOtto
  --teams | --ffa       skirmish: two teams (players 1..N/2 against the rest) or Free for All, set on
                        the setup screen by posted clicks; without either, the setup shows the human
                        in the profile's team and every AI as "Team ?"
  --team-list 1,1,2,2,3,3  skirmish: the team (1-4) of each player, in slot order, by the same clicks
                        (one --players count); e.g. 2v2 plus two observers in their own team
  --koth                skirmish: King of the Hill (the Game Rules list, by posted clicks)
  --difficulty N        skirmish: the AI difficulty written to the profile (gamedifficulty: 0 Sandbox,
                        1 Easy, 2 Moderate, 3 Hard, 4 Expert); default: the profile's
  --set name=value      skirmish: any other setting of the profile's RandomMapGameSettings (repeatable),
                        e.g. --set gamecampaignshownhcnote=true, the setting 37h that WoL's uhc.dll reads
                        as the lobby's Observer mode box (rmIsObserverMode)
  --save-load           skirmish: at half the game time, save the game from the console, load it back
                        and play the other half
  --label <text>        added to the route column (skirmish:<text>), so runs of the same map, players
                        and seed with other AIs or modes are kept apart in one CSV
  --shard K/N           only the maps whose index modulo N is K (from 0), for copies run in parallel
  --evidence <dir>      where crash reports, per-run logs and shots go (default: next to the CSV)
  --no-debugger         do not attach tools/re/debugger.py's crash watch; a crash then comes from the
                        Windows Application log (Application Error, the faulting offset)
  --dry-run             print the runs left and stop

Results: ok, crash (the process died: code, EIP, module from the crash watch or the event log), hang
(window not responding, or the world clock stood still 60 s), xs-error (the run went on but
engine-ext.log got xsErrorLog lines: the copy's cfg needs xsErrorLog), timeout (a step did not finish
and the game still answers), launch-failed, wrong-map (skirmish: the game compiled another map
than the one asked, seen by the time of Age3RM<file>.dmp.txt in My Games). The CSV is resumable: a
run already in it (same map, players, seed and route) is skipped, so the sweep can be stopped and
started again; use one CSV per copy of the game when the copies differ. Rows also list the units per
player once the map runs; the map's trigger script (My Games/Trigger3/trigtemp.xs, shared by
every copy of the mod: parallel copies can overwrite each other's) is kept in <evidence>/runs/.

The copy needs testbed.py's harness: perfExecFile and multipleInstances background in the cfg the
exe reads (engine-ext\\engine-ext.cfg beside another UHC.dll). Before each run the sweep waits for
6 GB of free memory (UHC_SWEEP_MIN_FREE_GB). A game it started and that hangs is killed; a game it
did not start is never touched: the sweep refuses to begin while the copy is already running.

Skirmish route: the profile (Users3\\*.xml of the copy's My Games folder) is backed up when the
sweep starts and restored byte for byte when it ends, as are the AI personalities
(tools/ai_personality.py ... restore); the home city and the AI's memory files are copied back too.
The game is closed before each profile edit (it rewrites the profile when it exits). The setup screen
restores the profile's map by its shown name, except a name that starts with a quote ("NEW" Levant):
then it falls back to the list's first map, "NEW" Barbary Coast, so such a map is picked in the list
with posted clicks (start_skirmish).
"""
import csv
import ctypes
import ctypes.wintypes as wt
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time

TOOLS = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "re"))
import testbed as T  # noqa: E402

FIELDS = ["map", "players", "seed", "route", "result", "code", "eip", "module", "detail", "units",
          "xs_errors", "log_tail", "age3log_tail", "started", "seconds", "bed"]
MIN_FREE_GB = float(os.environ.get("UHC_SWEEP_MIN_FREE_GB", "6"))


class MEMORYSTATUSEX(ctypes.Structure):
    _fields_ = [("dwLength", wt.DWORD), ("dwMemoryLoad", wt.DWORD), ("ullTotalPhys", ctypes.c_ulonglong),
                ("ullAvailPhys", ctypes.c_ulonglong), ("ullTotalPageFile", ctypes.c_ulonglong),
                ("ullAvailPageFile", ctypes.c_ulonglong), ("ullTotalVirtual", ctypes.c_ulonglong),
                ("ullAvailVirtual", ctypes.c_ulonglong), ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]


def free_gb():
    m = MEMORYSTATUSEX()
    m.dwLength = ctypes.sizeof(m)
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m))
    return m.ullAvailPhys / 2 ** 30


def wait_memory():
    told = False
    while free_gb() < MIN_FREE_GB:
        if not told:
            print(f"mapsweep: {free_gb():.1f} GB free, waiting for {MIN_FREE_GB:g}", flush=True)
            told = True
        time.sleep(30)


def say(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


# --- the CSV --------------------------------------------------------------------------------------

def done_runs(path):
    if not path.exists():
        return set()
    with open(path, newline="", encoding="utf-8") as f:
        return {(r["map"], r["players"], r["seed"], r["route"]) for r in csv.DictReader(f)}


def append_row(path, row):
    """Appends one row under a lock file, as several copies may write the same CSV."""
    lock = path.with_suffix(".lock")
    while True:
        try:
            os.close(os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY))
            break
        except FileExistsError:
            if time.time() - lock.stat().st_mtime > 60:
                lock.unlink(missing_ok=True)
            time.sleep(0.2)
    try:
        new = not path.exists()
        with open(path, "a", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, FIELDS)
            if new:
                w.writeheader()
            w.writerow({k: row.get(k, "") for k in FIELDS})
    finally:
        lock.unlink(missing_ok=True)


# --- the game -----------------------------------------------------------------------------------

def testbed(bed, *args, timeout=600):
    """Runs a testbed.py command; returns (exit code, output). A step that overruns its own timeout
    is reported as exit code 2."""
    try:
        r = subprocess.run([sys.executable, "-I", str(TOOLS / "testbed.py"), "--bed", str(bed), *args],
                           capture_output=True, text=True, timeout=timeout)
        return r.returncode, (r.stdout + r.stderr).strip()
    except subprocess.TimeoutExpired as e:
        out = ((e.stdout or b"").decode("utf-8", "replace") if isinstance(e.stdout, bytes) else (e.stdout or ""))
        return 2, out + f"\nmapsweep: testbed {' '.join(args)} overran {timeout} s"


class Game:
    """The copy's game, started by this sweep, and its crash watch."""

    def __init__(self, bed, evidence, debugger=True):
        self.bed, self.evidence, self.debugger = bed, evidence, debugger
        self.pid, self.watch, self.report = None, None, None

    def running(self):
        return self.pid is not None and T.bed_pid() == self.pid

    def start(self):
        if T.bed_pid():
            sys.exit(f"mapsweep: a game this sweep did not start runs in {self.bed}; close it first")
        for attempt in (1, 2):
            rc, out = testbed(self.bed, "launch", timeout=420)
            pid = T.bed_pid()
            if rc == 0 and pid:
                self.pid = pid
                break
            say(f"launch failed (attempt {attempt}): {out[-300:]}")
            if pid:
                self.kill(pid)
        else:
            return False
        if self.debugger:
            self.report = self.evidence / f"crash-{self.bed.name}-{self.pid}.jsonl"
            env = dict(os.environ, UHC_GAME_DIR=str(self.bed))
            self.watch = subprocess.Popen(
                [sys.executable, "-I", str(TOOLS / "re" / "debugger.py"), "crash", "--out", str(self.report),
                 "--log", str(self.report.with_suffix(".log"))],
                env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(2)
        say(f"game started, pid {self.pid}" + (", crash watch attached" if self.watch else ""))
        return True

    def reports(self):
        if not self.report or not self.report.exists():
            return []
        return [json.loads(line) for line in self.report.read_text(encoding="utf-8").splitlines() if line.strip()]

    def kill(self, pid=None):
        pid = pid or self.pid
        if pid and T.bed_pid() == pid:
            subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)
            for _ in range(30):
                if T.bed_pid() != pid:
                    break
                time.sleep(1)
        self.ended()

    def close(self):
        if self.running():
            testbed(self.bed, "close", timeout=120)
            if self.running():
                self.kill()
        self.ended()

    def ended(self):
        if self.watch:
            try:
                self.watch.wait(timeout=20)  # it ends by itself when the game exits
            except subprocess.TimeoutExpired:
                self.watch.kill()  # no breakpoint is set, so this cannot hurt the game
            self.watch = None
        self.pid = None


def event_log_crash(pid, since):
    """The Application Error entry (event 1000) of this pid after `since`, from the Windows log."""
    script = ("$e = Get-WinEvent -FilterHashtable @{LogName='Application'; ProviderName='Application Error'; "
              f"StartTime=[datetime]::Parse('{time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(since - 5))}')}} "
              "-ErrorAction SilentlyContinue | Where-Object { $_.Id -eq 1000 }; "
              "$e | ForEach-Object { ($_.Properties | ForEach-Object { $_.Value }) -join '|' }")
    try:
        out = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, text=True,
                             timeout=60).stdout
    except subprocess.TimeoutExpired:
        return None
    for line in out.splitlines():
        p = line.split("|")
        # 0 app, 1 version, 2 stamp, 3 module, 4 version, 5 stamp, 6 code, 7 offset, 8 pid (decimal)
        if len(p) > 8 and p[0].lower() == "age3y.exe" and p[8].strip().isdigit() and int(p[8]) == pid:
            offset = int(p[7], 16)
            eip = offset + 0x400000 if p[3].lower() == "age3y.exe" else None
            return {"code": "0x" + p[6].lower().removeprefix("0x").zfill(8), "module": f"{p[3]}+{offset:#x}",
                    "eip": f"{eip:#x}" if eip is not None else ""}
    return None


# --- one run --------------------------------------------------------------------------------------

def tail_since(path, offset, lines=6, pattern=None):
    if not path.exists():
        return "", []
    with open(path, "rb") as f:
        f.seek(offset if path.stat().st_size >= offset else 0)
        text = f.read().decode("utf-8", "replace")
    rows = [r for r in text.splitlines() if r.strip()]
    if pattern:
        rows = [r for r in rows if re.search(pattern, r)]
    return text, rows[-lines:]


def size(path):
    return path.stat().st_size if path.exists() else 0


def unit_counts(bed, keep=None):
    """The units per player; `keep`, a path: the full `testbed.py units` list is saved there too
    (tools/mapfacts.py --check compares it with what the map script places)."""
    rc, out = testbed(bed, "units", timeout=60)
    if keep:
        keep.parent.mkdir(parents=True, exist_ok=True)
        keep.write_text(out + "\n", encoding="utf-8")
    counts = {}
    for line in out.splitlines():
        m = re.match(r"\s*\d+\s+player (-?\d+)", line)
        if m:
            counts[m.group(1)] = counts.get(m.group(1), 0) + 1
    return " ".join(f"p{k}:{v}" for k, v in sorted(counts.items(), key=lambda kv: int(kv[0])))


XS_LINE = r"xsErrorLog: (?!applied)|XS: "


def run_one(game, bed, map_name, players, seed, seconds, route, evidence, ai, opts=None):
    opts = opts or {}
    label = route + (f":{opts['label']}" if opts.get("label") else "")
    row = {"map": map_name, "players": players, "seed": seed, "route": label, "bed": bed.name,
           "started": time.strftime("%Y-%m-%d %H:%M:%S")}
    t0 = time.time()
    tag = re.sub(r"[^\w.-]+", "_", f"{map_name}-p{players}-s{seed}-{label}")
    log = T.log_path(bed)
    age3log = T.my_games(bed) / "Age3Log.txt"
    if route == "skirmish":
        game.close()
        set_skirmish(bed, map_name, players, ai, opts, seed)
    wait_memory()
    if not game.running() and not game.start():
        row.update(result="launch-failed", seconds=round(time.time() - t0))
        return row
    pid = game.pid
    log_at, age3_at = size(log), size(age3log)
    reports_before = len(game.reports())
    if route == "scenario":
        rc, out = testbed(bed, "scenario", map_name, "--players", str(players), "--seed", str(seed), timeout=900)
    else:
        dmp = T.my_games(bed) / T.bed_profile(bed)["rm"] / f"Age3RM{map_name}.dmp.txt"
        dmp_before = dmp.stat().st_mtime if dmp.exists() else 0
        rc, out = start_skirmish(bed, map_name, evidence / "shots" / f"{tag}.setup.png", players, opts)
    step = route
    if rc == 0 and route == "skirmish" and not (dmp.exists() and dmp.stat().st_mtime > dmp_before):
        # The game writes Age3RM<file>.dmp.txt when it compiles a map: no new one = another map ran.
        folder = dmp.parent
        newest = max(folder.glob("Age3RM*.dmp.txt"), key=lambda q: q.stat().st_mtime, default=None)
        rc, out = 5, f"the setup played another map: newest dump {newest.name if newest else 'none'}"
    if rc == 0:
        # The map's triggers, compiled at the start from My Games\Trigger3\trigtemp.xs (a file every
        # copy of the mod shares): kept for an xs-error.
        trig = T.my_games(bed) / "Trigger3" / "trigtemp.xs"
        if trig.exists():
            (evidence / "runs").mkdir(parents=True, exist_ok=True)
            shutil.copy2(trig, evidence / "runs" / f"{tag}.trigtemp.xs")
        row["units"] = unit_counts(bed, evidence / "units" / f"{tag}.txt")
        if opts.get("save_load"):
            rc, out = save_and_load(bed, tag, seconds / 2, evidence)
            step = "save-load"
            if rc == 0:
                rc, out = testbed(bed, "wait", str(seconds / 2), "--hang", "60", timeout=int(seconds * 5 + 200))
                step = "wait"
        else:
            rc, out = testbed(bed, "wait", str(seconds), "--hang", "60", timeout=int(seconds * 10 + 200))
            step = "wait"
    alive = T.bed_pid() == pid
    if rc == 0 and alive:
        row["result"] = "ok"
        testbed(bed, "shot", str(evidence / "shots" / f"{tag}.png"), "4", timeout=60)
    elif rc == 3 or not alive:
        row["result"] = "crash"
        game.ended()  # waits for the crash watch to write its report
    elif rc == 4:
        row["result"] = "hang"
    elif rc == 5:
        row["result"] = "wrong-map"
        game.close()
    else:
        row["result"] = "timeout"
    if row["result"] in ("hang", "timeout"):
        testbed(bed, "shot", str(evidence / "shots" / f"{tag}.{row['result']}.png"), "4", timeout=60)
    row["detail"] = f"{step}: " + " / ".join(line for line in out.splitlines()[-2:])[:300]
    if row["result"] == "crash":
        crash = [r for r in game.reports()[reports_before:] if not r["first_chance"]]
        first = [r for r in game.reports()[reports_before:] if r["first_chance"]]
        r = (crash or first or [None])[-1]
        if r:
            row.update(code=r["code"], eip=r["eip"], module=r["module"])
            row["detail"] += f" | chain {' '.join(r['call_chain'][:8])}"
            if r.get("access"):
                row["detail"] += f" | {r['access']} of {r['target']}"
        else:
            ev = event_log_crash(pid, t0)
            if ev:
                row.update(code=ev["code"], eip=ev["eip"], module=ev["module"] + " (event log)")
    elif row["result"] in ("hang", "timeout"):
        game.kill()  # a game this sweep started; the next run starts a new one
        ev = event_log_crash(pid, t0)  # without the crash watch, Windows' error dialog keeps a crash alive
        if ev:
            row.update(result="crash", code=ev["code"], eip=ev["eip"], module=ev["module"] + " (event log)")
    text, xs = tail_since(log, log_at, 8, XS_LINE)
    if xs:
        row["xs_errors"] = " || ".join(xs)[:800]
        if row["result"] == "ok":
            row["result"] = "xs-error"
    row["log_tail"] = " || ".join(tail_since(log, log_at, 4)[1])[:500]
    age3_text, age3_rows = tail_since(age3log, age3_at, 4)
    row["age3log_tail"] = " || ".join(age3_rows)[:500]
    runs = evidence / "runs"
    runs.mkdir(parents=True, exist_ok=True)
    (runs / f"{tag}.log").write_text(f"{out}\n--- {log.name}\n{text}\n--- Age3Log.txt\n{age3_text}\n",
                                     encoding="utf-8")
    scn = T.my_games(bed) / "Scenario" / f"uhc-{map_name}.age3Yscn"
    if route == "scenario" and scn.exists() and row["result"] in ("ok", "xs-error"):
        scn.unlink(missing_ok=True)  # this sweep's scenario; a failed one is kept for a look
    if route == "skirmish":
        game.close()
    row["seconds"] = round(time.time() - t0)
    return row


PAUSED_CONTINUE = (969, 537)  # the "Game Paused" dialog's Continue (client, 1920 x 1080)


def save_and_load(bed, tag, first, evidence):
    """Plays `first` seconds, saves the game from the console, loads that save and waits until its
    clock runs again. Returns (exit code as testbed's, message). The save is deleted afterwards."""
    rc, out = testbed(bed, "wait", str(first), "--hang", "60", timeout=int(first * 10 + 200))
    if rc:
        return rc, out
    name = "uhc-sweep-" + re.sub(r"[^\w-]+", "", tag)[-40:]
    save = T.my_games(bed) / "Savegame" / f"{name}.age3Ysav"
    save.unlink(missing_ok=True)
    proc = T.process()
    try:
        T.run_commands(bed, [f'saveGame("{name}")'])
        T.wait_until(lambda: save.exists() and save.stat().st_size > 0, 120, 1, f"the save {save.name}")
        size = -1
        while save.stat().st_size != size:  # written in pieces: wait until it stops growing
            size = save.stat().st_size
            time.sleep(2)
        saved_at = T.game_time(proc) or 0
        world = T.D.world(proc)
        T.run_commands(bed, [f'loadGame("{name}")'])
        # The loaded game is a new world, and it comes back paused behind a "Game Paused" dialog. The new
        # world can get the old one's address; its clock is then back before saved_at, read after the save.
        T.wait_until(lambda: T.D.world(proc) and (T.D.world(proc) != world or (T.game_time(proc) or saved_at) < saved_at),
                     240, 1, "the saved game to load")
        time.sleep(10)
        deadline, last, moving, still = time.time() + 180, None, 0, 0
        while time.time() < deadline:
            T.check_alive("the loaded game")
            now = T.game_time(proc)
            if now is not None and last is not None and now > last:
                moving, still = moving + 1, 0
                if moving >= 3:
                    return 0, f"saved at {saved_at} ms ({size} bytes), loaded, clock running at {now} ms"
            else:
                moving, still = 0, still + 1
                if still % 15 == 5:  # paused: the dialog's Continue, as a player would
                    T.scaled_click(PAUSED_CONTINUE)
            last = now
            time.sleep(1)
        return 2, f"save-load: the loaded game did not run (clock {last})"
    except SystemExit as e:
        return (e.code if isinstance(e.code, int) else 1), f"save-load: {e.code}"
    finally:
        save.unlink(missing_ok=True)


# --- the skirmish route's profile ----------------------------------------------------------------

# The setup screen's map list (client coordinates at 1920 x 1080): it opens at LIST_OPEN, shows 9 rows
# from LIST_ROW0 one LIST_STEP apart, and its down arrow scrolls one row. The 11 map sets (Mapas ...)
# come first, then the maps sorted by the name shown. The setup restores the profile's map by that
# name (gamemapname), but never a name that starts with a quote ("NEW" Levant): then it shows the
# list's first map, "NEW" Barbary Coast, so such a map is picked in the list with posted clicks.
LIST_OPEN, LIST_DOWN, LIST_ROW0, LIST_STEP, LIST_ROWS, LIST_SETS = (1557, 437), (1733, 818), (1520, 484), 38, 9, 11


def list_index(bed, map_name):
    folder = bed / T.bed_profile(bed)["rm"]
    names = sorted(display_name(bed, p.stem) for p in folder.glob("*.xs") if (folder / f"{p.stem}.xml").exists())
    return LIST_SETS + names.index(display_name(bed, map_name))


# The setup's team dropdowns and rules (client coordinates at 1920 x 1080, checked 2026-11-21 in WoL):
# player k's team arrow is at TEAM_ARROW + (k - 1) * TEAM_ROW; its list opens below it (above it for
# player 8) with Team 1, 2, 3, 4 and "Team ?" one TEAM_STEP apart. The setup restores the human's team from
# the profile but shows every AI as "Team ?", so teams are picked by clicks. Free for All is a check
# box; King of the Hill is the last Game Rules entry.
TEAM_ARROW, TEAM_ROW, TEAM_ITEM0, TEAM_STEP = (1067, 141), 102.6, (887, 42), 38
TEAM_LIST_H, TEAM_ABOVE = 225, 216  # the list's height below the arrow; its first item when it opens above
FFA_BOX, RULES_ARROW, RULES_KOTH = (1451, 987), (1739, 535), (1467, 845)


def setup_clicks(players, opts):
    """Teams, Free for All and King of the Hill on the setup screen, by posted clicks."""
    if opts.get("mode") in ("teams", "list"):
        for k in range(1, players + 1):
            if opts.get("mode") == "list":
                team = opts["team_list"][k - 1] - 1
            else:
                team = 0 if k <= (players + 1) // 2 else 1
            y = round(TEAM_ARROW[1] + (k - 1) * TEAM_ROW)
            T.scaled_click((TEAM_ARROW[0], y))
            time.sleep(1.5)
            # The list opens below its field, or above it where it would leave the screen (row 8).
            first = y + TEAM_ITEM0[1] if y + TEAM_LIST_H <= 1080 else y - TEAM_ABOVE
            T.scaled_click((TEAM_ITEM0[0], first + TEAM_STEP * team))
            time.sleep(1.5)
    elif opts.get("mode") == "ffa":
        T.scaled_click(FFA_BOX)  # set_skirmish leaves it unticked in the profile
        time.sleep(1.5)
    if opts.get("koth"):
        T.scaled_click(RULES_ARROW)
        time.sleep(1.5)
        T.scaled_click(RULES_KOTH)
        time.sleep(1.5)


def start_skirmish(bed, map_name, setup_shot, players=2, opts=None):
    """From the main menu to a running skirmish on the profile's setup, picking a quoted map in the
    list. Returns (exit code as testbed's, message)."""
    for handle in T._WATCHED.values():  # this process may have watched an earlier game
        T.D.k32.CloseHandle(handle)
    T._WATCHED.clear()
    lock = T.start_lock(bed)
    try:
        T.skirmish_to_setup(bed)
        if display_name(bed, map_name).startswith('"'):
            index = list_index(bed, map_name)
            T.posted_click(*LIST_OPEN)
            time.sleep(2)
            scroll = max(0, index - (LIST_ROWS - 1))
            for _ in range(scroll):
                T.posted_click(*LIST_DOWN)
                time.sleep(0.3)
            T.posted_click(LIST_ROW0[0], LIST_ROW0[1] + LIST_STEP * (index - scroll))
            time.sleep(4)
        setup_clicks(players, opts or {})
        time.sleep(3)
        for _ in range(6):  # a background copy's PrintWindow returns a black picture now and then
            testbed(bed, "shot", str(setup_shot), "2", timeout=60)
            if setup_shot.exists() and setup_shot.stat().st_size > 100_000:
                break
            time.sleep(4)
        proc = T.process()
        before = T.game_time(proc) or 0
        T.posted_click(*T.SKIRMISH_PLAY)
        T.wait_until(lambda: (T.game_time(proc) or 0) > before + 2000, 240, 1, "the skirmish to start")
        return 0, f"skirmish running, game time {T.game_time(proc)} ms"
    except SystemExit as e:
        return (e.code if isinstance(e.code, int) else 1), str(e.code)
    finally:
        lock.unlink(missing_ok=True)

def display_name(bed, map_name):
    """The name the setup screen shows: the .xml's displayName, or its displayNameID's string."""
    xml = (bed / T.bed_profile(bed)["rm"] / f"{map_name}.xml").read_text(encoding="utf-8", errors="replace")
    m = re.search(r'displayName\s*=\s*"([^"]*)"', xml)
    if m:
        return re.sub(r"&#(\d+);", lambda g: chr(int(g.group(1))), m.group(1)).replace("&quot;", '"')
    m = re.search(r'displayNameID\s*=\s*"(\d+)"', xml)
    if m:
        raw = (bed / "data" / "stringtabley.xml").read_bytes()
        text = raw.decode("utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8", "replace")
        s = re.search(r"""_locID\s*=\s*['"]%s['"][^>]*>([^<]*)<""" % m.group(1), text)
        if s:
            return s.group(1)
    return map_name


def profiles(bed):
    return sorted((T.my_games(bed) / "Users3").glob("*.xml"))


def set_skirmish(bed, map_name, players, ai, opts=None, seed=None):
    opts = opts or {}
    values = {"gamefilename": map_name, "gamemapname": display_name(bed, map_name),
              "gamenumplayers": str(players)}
    if seed is not None:
        values["gamerandomseed"] = str(seed)
    if opts.get("difficulty") is not None:  # 0 Sandbox, 1 Easy, 2 Moderate, 3 Hard, 4 Expert
        values["gamedifficulty"] = str(opts["difficulty"])
    values.update(opts.get("settings") or {})  # --set name=value
    if opts.get("mode"):  # the setup screen's clicks set the teams or tick Free for All (setup_clicks)
        values["gamefreeforall"] = "false"
        values["gameplayer1teamid"] = str(opts["team_list"][0] - 1) if opts.get("mode") == "list" else "0"
    for path in profiles(bed):
        text = path.read_bytes().decode("utf-16")
        b0 = text.find('<GameSettings Name="RandomMapGameSettings"')
        if b0 < 0:
            continue
        b1 = text.index("</GameSettings>", b0)
        block = text[b0:b1]
        for name, value in values.items():
            block = re.sub(r'(<Setting Name="%s">)[^<]*(<)' % name,
                           lambda m: m.group(1) + value.replace("&", "&amp;").replace('"', "&quot;")
                           .replace("<", "&lt;") + m.group(2), block)
        path.write_bytes(b"\xff\xfe" + (text[:b0] + block + text[b1:]).encode("utf-16-le"))


class SkirmishState:
    """Backs up what a skirmish changes and puts it back."""

    def __init__(self, bed, ai):
        self.bed, self.ai = bed, ai
        games = T.my_games(bed)
        self.files = [*profiles(bed), *(games / "Savegame").glob("sp_*_homecity.xml"),
                      *(games / "Savegame").glob("LastHomeCity*.xml"), *(games / "AI4").glob("*.personality")]
        self.saved = {p: p.read_bytes() for p in self.files}

    def __enter__(self):
        rc = subprocess.run([sys.executable, "-I", str(TOOLS / "ai_personality.py"), str(self.bed), *self.ai]).returncode
        if rc:
            sys.exit("mapsweep: ai_personality.py failed")
        return self

    def __exit__(self, *exc):
        subprocess.run([sys.executable, "-I", str(TOOLS / "ai_personality.py"), str(self.bed), "restore"])
        for path, data in self.saved.items():
            if not path.exists() or path.read_bytes() != data:
                path.write_bytes(data)
                print(f"mapsweep: restored {path}")


# --- main -----------------------------------------------------------------------------------------

def arg(argv, name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


def map_list(bed, argv):
    folder = bed / T.bed_profile(bed)["rm"]
    if "--maps" in argv:
        maps = [m.strip() for m in arg(argv, "--maps").split(",") if m.strip()]
    elif "--list" in argv:
        maps = [line.split("#")[0].strip() for line in open(arg(argv, "--list"), encoding="utf-8")]
        maps = [m for m in maps if m]
    else:
        maps = sorted(p.stem for p in folder.glob("*.xs") if (folder / f"{p.stem}.xml").exists())
    missing = [m for m in maps if not (folder / f"{m}.xs").exists()]
    if missing:
        sys.exit(f"mapsweep: not in {folder}: {', '.join(missing)}")
    if "--match" in argv:
        maps = [m for m in maps if re.search(arg(argv, "--match"), m)]
    if "--shard" in argv:
        k, n = (int(v) for v in arg(argv, "--shard").split("/"))
        maps = [m for i, m in enumerate(maps) if i % n == k]
    return maps


def main(argv):
    if "--bed" not in argv or "--csv" not in argv:
        sys.exit(__doc__)
    bed = T.BED = T.bed_folder(arg(argv, "--bed"))
    out = pathlib.Path(arg(argv, "--csv")).resolve()
    evidence = pathlib.Path(arg(argv, "--evidence", str(out.parent))).resolve()
    (evidence / "shots").mkdir(parents=True, exist_ok=True)
    route = arg(argv, "--route", "scenario")
    players = [int(v) for v in arg(argv, "--players", "2").split(",")]
    seeds = [int(v) for v in arg(argv, "--seeds", "1").split(",")]
    seconds = float(arg(argv, "--seconds", "30"))
    ai = arg(argv, "--ai", "wolOtto").split(",")
    opts = {"label": arg(argv, "--label"), "save_load": "--save-load" in argv,
            "difficulty": arg(argv, "--difficulty"),
            "settings": dict(argv[i + 1].split("=", 1) for i, a in enumerate(argv) if a == "--set"),
            "mode": "teams" if "--teams" in argv else "ffa" if "--ffa" in argv else
            "list" if "--team-list" in argv else None,
            "team_list": [int(t) for t in arg(argv, "--team-list", "").split(",") if t.strip()],
            "koth": True if "--koth" in argv else None}
    if opts["mode"] == "list" and (len(players) != 1 or len(opts["team_list"]) != players[0]
                                   or not all(1 <= t <= 4 for t in opts["team_list"])):
        sys.exit("mapsweep: --team-list needs one team (1-4) per player and a single --players count")
    if route != "skirmish" and (opts["save_load"] or opts["mode"] or opts["koth"]):
        sys.exit("mapsweep: --teams, --ffa, --koth and --save-load are skirmish options")
    label = route + (f":{opts['label']}" if opts["label"] else "")
    maps = map_list(bed, argv)
    done = done_runs(out)
    runs = [(m, p, s) for m in maps for p in players for s in seeds if (m, str(p), str(s), label) not in done]
    print(f"mapsweep: {bed}, {len(maps)} maps, {len(runs)} runs left (route {route})", flush=True)
    if "--dry-run" in argv:
        for r in runs:
            print("  ", *r)
        return
    if route == "skirmish" and "--shard" in argv:
        sys.exit("mapsweep: the skirmish route edits the shared profile: one copy at a time, no --shard")
    game = Game(bed, evidence, "--no-debugger" not in argv)
    if T.bed_pid():
        sys.exit(f"mapsweep: a game already runs in {bed}; close it first (the sweep only kills games it started)")
    state = SkirmishState(bed, ai) if route == "skirmish" else None
    try:
        if state:
            state.__enter__()
        for i, (m, p, s) in enumerate(runs, 1):
            row = run_one(game, bed, m, p, s, seconds, route, evidence, ai, opts)
            append_row(out, row)
            say(f"[{i}/{len(runs)}] {m} p{p} s{s}: {row['result']} {row.get('code', '')} {row.get('eip', '')} "
                f"{row.get('module', '')} ({row['seconds']} s) {row.get('units', '')}")
    finally:
        game.close()
        if state:
            state.__exit__()
        T.remove_own_scenarios(bed)


if __name__ == "__main__":
    main(sys.argv[1:])
