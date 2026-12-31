"""testbed.py states: puts a unit through every animation it has, for real, and saves a sheet of pictures of each.

    python -I tools/testbed.py --bed <copy> states Fahrpanzer [--out FOLDER] [--foe Halberdier] [--friend Skirmisher]

The game must be at its main menu (testbed.py launch), with the unit's pack and keys in place. It takes about 3 minutes: the
animation of a bored unit alone needs up to 35 s of rest. One map, three copies of the unit side by side under a still camera:
they rest in each mode until they are bored, walk, run, change their mode, beat two waves of 12 enemies with 24 friends beside
them (so that they attack, reload and celebrate, in one mode after the first wave and in the other after the second), and die,
one in each mode.

It films the scene and reads from memory which animation each copy shows, by its name, and which each model hung on it does.
FOLDER (test-states\\<Proto> in the copy) gets states.mp4 and a sheet per mode and animation, eight pictures from just before it
starts to just after it ends. Then it prints which animations of the unit's card (tools/anim_states.py) were seen, which were
not, and where a hung model showed another animation than its unit. It exits with 1 when one was not seen: play that one by hand.
An animation seen is one that the game asks for and has; only a look at its sheet says whether it is right.
"""
import concurrent.futures
import json
import pathlib
import re
import subprocess
import sys
import threading
import time

import anim_states
import testbed as T

D = T.D
NAMES = 0xC6CBB0        # the exe's table of animation names: names, count, capacity, then their numbers (0x421C0D)
MAP = "uhcstates"
END = 194               # seconds of game time, from the start of the scenario to the last picture
WAVE = 12               # enemies a wave: 12 Halberdiers are 144 points, over the 75 a celebration takes
FPS = 15                # pictures a second of real time; with the frame rate free the game's clock runs up to twice as fast


class Reader:
    """What a unit shows, from memory (docs/engine-symbols.md, "The clips a unit shows")."""

    def __init__(self, proc):
        self.p = proc
        names, count, ids = proc.u32(NAMES), proc.u32(NAMES + 4), proc.u32(NAMES + 0xC)
        self.names = {proc.u32(ids + 4 * i): proc.wstr(proc.u32(names + 4 * i)) for i in range(count or 0)}

    def shown(self, visual):
        definition = self.p.u32(visual) if visual else 0
        return self.names.get(self.p.u32(definition + 0x14), "?") if definition else None

    def hung(self, visual):
        first, count = self.p.u32(visual + 0x24), self.p.u32(visual + 0x28)
        return [self.shown(self.p.u32(first + 4 * i)) for i in range(min(count or 0, 16))] if first else []

    def modes(self, unit):
        db = self.p.u32(self.p.u32(0xC66234) + 0x140)
        tactics = self.p.u32(self.p.u32(unit + 0x5C) + 0x44)
        if not tactics:
            return []
        listed = self.p.u32(tactics + 0x10)
        return [self.p.wstr(self.p.u32(self.p.u32(db + 0x1FF0) + 4 * self.p.i32(self.p.u32(listed + 4 * i) + 8)))
                for i in range(self.p.i32(tactics + 0x14))]

    def mode(self, unit):
        index = self.p.i32(self.p.u32(unit + 0x58) + 0xA8)
        modes = self.modes(unit)
        return modes[index] if 0 <= index < len(modes) else "-"


class Watch:
    """The text on the film, and the record of what each picture shows."""

    def __init__(self, reader, ids):
        self.r, self.ids, self.rows, self.at, self.bottom, self.perf, self.left = reader, ids, [], [], [], None, None

    def text(self, real):
        p, r = self.r.p, self.r
        now = (T.game_time(p) or 0) / 1000
        units = {p.u32(u + 0x10): u for u in D.units(p)}
        row, lines = [], []
        for letter, uid in zip("ABC", self.ids):
            unit = units.get(uid)
            visual = p.u32(unit + 0x60) if unit else 0
            name = r.shown(visual)
            if name is None:
                row.append(None)
                continue
            mode, hung = r.mode(unit), r.hung(visual)
            row.append((mode, name, tuple(hung)))
            lines.append(f"{letter}: {mode}, {name}")
        self.left = sum(1 for u in units.values() if D.unit_player(p, u) == 2 and p.f32(u + 0x64) > 0
                        and D.proto_name(p, p.u32(u + 0x5C)) == self.foe)
        self.rows.append((now, row, self.left))
        self.at.append(real)
        return [f"{now:.1f} s, {self.left} enemies", *lines]


def paces(bed, proto):
    """How many times its walking speed a unit has to go to jog and to run: half way to its running speed, and that speed."""
    raw = (bed / "data" / "protoy.xml").read_bytes()
    text = raw.decode("utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8", errors="replace")
    unit = re.search(rf'<unit [^>]*name="{re.escape(proto)}".*?</unit>', text, re.S | re.I)
    speed = {k.lower(): float(v) for k, v in re.findall(r"(?i)<(max\w*velocity)>\s*([\d.]+)", unit[0] if unit else "")}
    walk, run = speed.get("maxvelocity", 0), speed.get("maxrunvelocity", 0)
    return ((walk + run) / 2 / walk, run / walk) if walk and run > walk else (1.0, 1.0)


def write_map(bed, proto, foe, friend):
    """Times in seconds of the game. The copies stand 5 m apart; the enemies wait 70 m away until their wave is called."""
    jog, run_ = paces(bed, proto)

    def go(seconds, who, x, z, run="false", attack="false", pace=1.0):
        return (f"at{seconds}=Move To Point;SrcObject={who};DstPoint=pt:{x},{z};AttackMove={attack};Run={run};RunSpeed={pace:.3f}")
    T.write_map(bed, MAP, [
        "size=260", f"p1={proto}*1@0.40,0.52", f"p1={proto}*1@0.42,0.50", f"p1={proto}*1@0.44,0.48",
        f"p1={friend}*12@0.43,0.54", f"p1={friend}*12@0.46,0.51", f"p2={foe}*{WAVE}@0.66,0.66", f"p2={foe}*{WAVE}@0.70,0.68",
        "p1=House*1@0.1,0.9", "p2=House*1@0.9,0.1",
        go(62, "g0", 0.36, 0.48), go(62, "g1", 0.38, 0.46), go(68, "g0", 0.40, 0.52, "true", pace=jog),
        go(68, "g1", 0.42, 0.50, "true", pace=jog), go(73, "g0", 0.36, 0.48, "true", pace=run_),
        go(73, "g1", 0.38, 0.46, "true", pace=run_), go(78, "g0", 0.40, 0.52, "true", pace=run_),
        go(78, "g1", 0.42, 0.50, "true", pace=run_),        # together again before the first wave
        go(80, "g5", 0.44, 0.52, attack="true"), go(130, "g6", 0.44, 0.52, attack="true"),
        "at172=Kill;SrcObject=g0", "at184=Kill;SrcObject=g1"])


def drive(bed, ids, modes, watch, clock, stop):
    """Orders that no trigger can give: the changes of mode, at their times."""
    def tactic(who, mode):
        T.run_commands(bed, T.select_commands([ids[i] for i in who]) + [f'unitSetTactic("{mode}")', "uiClearSelection()",
                                                                       f"uiLookAtUnit({ids[1]})"])

    def until(when, enemies=None):
        while not stop.is_set() and clock() < when and not (enemies is not None and watch.left is not None and watch.left <= enemies):
            time.sleep(0.05)
        return clock()

    def look(*times, who=1):
        for when in times:
            until(when)
            T.run_commands(bed, [f"uiLookAtUnit({ids[who]})"])

    if len(modes) < 2:
        look(66, 71, 76, 82)
        look(170, who=0)
        look(182)
        return
    first = "Limber" if "Limber" in modes else modes[0]         # the mode it travels in, wherever the file has it
    second = next(m for m in reversed(modes) if m != first)     # the mode it fires in
    until(4)
    tactic([0], first)
    tactic([1, 2], second)
    look(66, 71, 76, 82)
    ended = until(120, (watch.left or 2 * WAVE) // 2)      # beaten: they celebrate in the mode they fired in
    until(ended + 12)
    tactic([0, 1, 2], first)
    until(136)
    tactic([0, 1, 2], second)           # the second wave. To celebrate in the first mode they have to fire, change
    # to it (seconds) and stand in it when the battle ends, 1 to 5 s after the last hit; the game forgets who fired long before
    for who, enemies in ((0, 4), (1, 2), (2, 1)):
        until(160, enemies)
        tactic([who], first)
    until(165)
    tactic([0], first)
    look(170, who=0)
    until(174)
    tactic([1], second)
    look(182)


def spans(rows):
    """{(mode, animation): [(copy, first row, last row)]}"""
    out = {}
    for k in range(3):
        start = None
        for i in range(len(rows) + 1):
            key = rows[i][1][k][:2] if i < len(rows) and rows[i][1][k] else None
            before = rows[i - 1][1][k][:2] if i and rows[i - 1][1][k] else None
            if key != before or i == len(rows):
                if before is not None:
                    out.setdefault(before, []).append((k, start, i - 1))
                start = i
    return out


def sheet(film, path, first, last):
    """Eight pictures of the film between two frames, side by side."""
    picks = sorted({round((last - first) * i / 7) for i in range(8)})
    chosen = "+".join(f"eq(n\\,{n})" for n in picks)
    subprocess.run([T.ffmpeg_path(), "-hide_banner", "-loglevel", "error", "-y", "-ss", f"{first / FPS:.2f}", "-i", str(film), "-vf",
                    f"select='{chosen}',scale=640:-2,tile=4x2", "-frames:v", "1", "-fps_mode", "vfr", "-q:v", "3", str(path)],
                   stdin=subprocess.DEVNULL, check=True)


def sweep(bed, proto, out=None, foe="Halberdier", friend="Skirmisher"):
    out = pathlib.Path(out) if out else bed / "test-states" / proto
    out.mkdir(parents=True, exist_ok=True)
    for old in out.glob("*.jpg"):
        old.unlink()
    T.BED = bed          # testbed.py runs as __main__: this copy of it has to be told
    zoom = ['configSetFloat("minZoom", 20)', 'configSetFloat("normalZoom", 20)']
    T.run_commands(bed, zoom)       # before the scenario too: the first one of a game starts with the zoom it had
    write_map(bed, proto, foe, friend)
    T.scenario(bed, MAP, 1234)
    proc = T.process()
    reader = Reader(proc)
    copies = sorted((proc.u32(u + 0x10), u) for u in D.units(proc) if D.unit_player(proc, u) == 1
                    and D.proto_name(proc, proc.u32(u + 0x5C)).lower() == proto.lower())[:3]
    if len(copies) < 3:
        sys.exit(f"states: the map has {len(copies)} of 3 {proto}; is that the name of a unit?")
    ids = [uid for uid, _u in copies]
    modes = [m for m in reader.modes(copies[0][1]) if m not in ("Stealth", "Cover")][:2]
    print(f"states: {proto}, modes {', '.join(modes)}")
    watch = Watch(reader, ids)
    watch.foe = foe
    clock = lambda: (T.game_time(proc) or 0) / 1000
    stop = threading.Event()
    T.run_commands(bed, ['configSetInt("cameraMovementLock", 1)', 'config("cameraMovementLock")', 'configSetFloat("zoomSpeed", 20)',
                         *zoom, f"uiLookAtUnit({ids[1]})"])
    orders = threading.Thread(target=drive, args=(bed, ids, modes, watch, clock, stop), daemon=True)
    orders.start()
    film = out / "states.mp4"
    try:
        # On a busy PC the game's clock runs slower than the real one: twice the time, or the deaths of the end are cut off.
        T.record(film, 2 * END, FPS, until=lambda: clock() >= END, overlay=watch, crop=(960, 640, *T.CROP_CENTRE), background=T.bed_has_background())
    finally:
        stop.set()
    orders.join(30)
    return report(proto, out, film, watch.rows, watch.at)


def report(proto, out, film, rows, at):
    seen = spans(rows)
    # a picture that takes long to capture is repeated in the film: a row's frame goes by its time, not by its number
    frame = [round((t - at[0]) * FPS) for t in at]
    (out / "states.json").write_text(json.dumps(rows), encoding="utf-8")
    print(f"states: {len(rows)} pictures, {rows[0][0]:.1f} to {rows[-1][0]:.1f} s")
    pool, jobs = concurrent.futures.ThreadPoolExecutor(4), []
    for (mode, name), found in sorted(seen.items(), key=lambda kv: kv[1][0][1]):
        # the longest showing, up to 5 s of it, with half a second before and after
        k, a, b = max(found, key=lambda f: (min(frame[f[2]] - frame[f[1]], 5 * FPS), -f[1]))
        path = out / f"{mode}-{re.sub(r'[^A-Za-z0-9_]+', '_', name)}.jpg"
        jobs.append(pool.submit(sheet, film, path, max(0, frame[a] - FPS // 2),
                                min(frame[-1], min(frame[b], frame[a] + 5 * FPS) + FPS // 2)))
        # a hung model that shows another animation for more than half a second did not follow
        apart = {}
        for i in range(a, b + 1):
            for n, other in enumerate(rows[i][1][k][2]):
                if other is not None and other != name:
                    apart[n, other] = apart.get((n, other), 0) + 1
        note = "; ".join(f"model {n} shows {other}" for (n, other), count in apart.items() if count > FPS // 2)
        print(f"  {mode:10} {name:24} {len(found)} times, copy {'ABC'[k]} at {rows[a][0]:.1f} s, {rows[min(b + 1, len(rows) - 1)][0] - rows[a][0]:.1f} s"
              + (f"  [{note}]" if note else ""))
    for job in jobs:
        job.result()
    unit = next((u for _p, u, _x in anim_states.units() if u is not None and u.name.lower() == proto.lower()), None)
    missing = []
    if unit is not None:
        had = {(mode.lower(), name.lower()) for mode, name in seen}
        for mode, state, name, verdict, _lacking in unit.rows():
            if unit.tactics.speed[mode] == 0 and state in ("walk", "jog", "run"):
                continue        # its speed there is 0
            if state == "cheer" and (mode.lower(), f"{mode}_cheer".lower()) in had:
                continue        # the key modeCheer took the mode's own, which the card of a unit that does without it calls Cheer
            if verdict == "ok" and (mode.lower(), name.lower()) not in had and not state.startswith("change to"):
                missing.append(f"{mode} {state} ({name})")
            elif state.startswith("change to") and not any(name.lower() == n for _m, n in had):
                missing.append(f"{mode} {state} ({name})")
        print("states: not seen: " + ("; ".join(missing) or "nothing, all of its card was"))
    print(f"states: look at every sheet in {out}")
    return 1 if missing else 0
