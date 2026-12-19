"""packs.py and manager.py on fake packs (written here) and a fake game folder; and every real pack.json."""
import json
import os
import pathlib
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from modder_tool import manager as managermod, packs as packsmod  # noqa: E402

REPO_PACKS = HERE.parents[2] / "wol-fixes"

# A pack in the common pattern: a backup folder with a manifest, sys.exit("apply_fix: ...") on errors.
SCRIPT = r'''
import json, pathlib, shutil, sys
NO_CFG = "--no-cfg" in sys.argv
root = pathlib.Path(sys.argv[1]); backup = root / "fake-backup"
if "steamapps" in str(root).lower() and "--force" not in sys.argv:
    sys.exit("apply_fix: this is a Steam folder; work on a copy, or add --force to change it anyway")
target = root / "data" / "protoy.xml"
if "--check" in sys.argv:
    print("protoy.xml: " + ("applied" if b"FAKE" in target.read_bytes() else "not applied"))
elif "--restore" in sys.argv:
    if not backup.exists():
        sys.exit("apply_fix: no backup")
    m = json.loads((backup / "manifest.json").read_text())
    for rel in m["added"]:
        (root / rel).unlink()
    for rel in m["changed"]:
        shutil.copy2(backup / rel, root / rel)
    shutil.rmtree(backup)
    print("restored")
else:
    if backup.exists():
        sys.exit("apply_fix: already applied")
    level = sys.argv[sys.argv.index("--level") + 1] if "--level" in sys.argv else "1"
    (backup / "data").mkdir(parents=True)
    shutil.copy2(target, backup / "data" / "protoy.xml")
    target.write_bytes(target.read_bytes() + b"FAKE" + level.encode())
    (root / "art" / "new").mkdir(parents=True, exist_ok=True)
    (root / "art" / "new" / "x.gr2").write_bytes(b"x")
    (backup / "manifest.json").write_text(json.dumps({"changed": ["data/protoy.xml"], "added": ["art/new/x.gr2"]}))
    if not NO_CFG:
        (root / "Startup" / "wol.cfg").write_text("fakeKey\n")
    print("applied level " + level)
'''
# editor and min-ui's style: exit code 2 and a printed message.
SCRIPT2 = r'''
import sys
def main():
    print("refused: a folder under steamapps (add --force if you mean it)")
    return 2
sys.exit(main())
'''


def make_pack(root, name, script, **meta):
    d = root / name
    d.mkdir(parents=True)
    (d / "apply_fix.py").write_text(script, encoding="utf-8")
    m = {"contract": 1, "name": name, "title": name.title(), "description": "d", "version": "0.0.0",
         "files": ["apply_fix.py", "pack.json"], "backup": "fake-backup", "no_cfg_flag": True, "options": [],
         "keys": []}
    m.update(meta)
    (d / "pack.json").write_text(json.dumps(m), encoding="utf-8")
    return d


class Fixture(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        base = pathlib.Path(self.tmp.name)
        self.game = base / "game"
        (self.game / "data").mkdir(parents=True)
        (self.game / "Startup").mkdir()
        (self.game / "engine-ext").mkdir()
        (self.game / "age3y.exe").write_bytes(b"MZ")
        (self.game / "data" / "protoy.xml").write_bytes(b"<protos/>")
        (self.game / "Startup" / "wol.cfg").write_bytes(b"wolKey\r\n")
        (self.game / "engine-ext" / "engine-ext.cfg").write_bytes(b"#template\r\n")
        self.packs = base / "packs"
        make_pack(self.packs, "fake", SCRIPT,
                  options=[{"name": "level", "type": "integer", "arg": "--level", "default": 1, "min": 0, "max": 9},
                           {"name": "extra", "type": "flag", "arg": None, "default": False}],
                  keys=[{"line": "fakeKey"}, {"line": "extraKey 2", "when": "extra"}])
        make_pack(self.packs, "refuser", SCRIPT2)
        self.journals = base / "journals"
        self.before = self.tree()

    def tearDown(self):
        self.tmp.cleanup()

    def tree(self):
        out = {}
        for d, dirs, files in os.walk(self.game):
            for n in files:
                p = pathlib.Path(d) / n
                out[str(p.relative_to(self.game))] = p.read_bytes()
            for n in dirs:
                out["dir:" + str((pathlib.Path(d) / n).relative_to(self.game))] = b""
        return out

    def manager(self):
        return managermod.Manager(self.game, self.packs, self.journals, log=lambda s: None)


class PackTest(Fixture):
    def test_args_validate_keys(self):
        p = packsmod.load_all(self.packs)["fake"]
        self.assertEqual(p.args({"level": "3"}), ["--level", "3"])
        self.assertEqual(p.validate({"level": "12"}), ["level: at most 9"])
        self.assertEqual(p.validate({"level": "x"}), ["level: a whole number is needed"])
        self.assertEqual(p.keys({}), [("fakeKey", "", "single")])
        self.assertEqual(p.keys({"extra": True})[1], ("extraKey", "2", "single"))

    def test_run_in_process_and_status(self):
        p = packsmod.load_all(self.packs)["fake"]
        self.assertEqual(p.status(self.game)[0], "not applied")
        r = p.apply(self.game, {"level": "4"})
        self.assertTrue(r.ok, r)
        self.assertIn("applied level 4", r.output)
        self.assertEqual((self.game / "Startup" / "wol.cfg").read_bytes(), b"wolKey\r\n")  # --no-cfg was passed
        self.assertEqual(p.status(self.game)[0], "applied")
        r = p.apply(self.game, {})
        self.assertEqual((r.code, r.message), (1, "apply_fix: already applied"))
        self.assertTrue(p.restore(self.game).ok)
        self.assertEqual(p.status(self.game)[0], "not applied")

    def test_exit_code_2(self):
        p = packsmod.load_all(self.packs)["refuser"]
        r = p.apply(self.game, {})
        self.assertEqual(r.code, 2)
        self.assertIn("refused", r.message)

    def test_sys_argv_restored(self):
        saved = list(sys.argv)
        packsmod.load_all(self.packs)["fake"].check(self.game)
        self.assertEqual(sys.argv, saved)


class ManagerTest(Fixture):
    def test_apply_remove_restore_everything(self):
        m = self.manager()
        m.apply_recommended()
        m.apply_pack("fake", {"level": "2", "extra": True})
        cfg = (self.game / "engine-ext" / "engine-ext.cfg").read_text()
        self.assertIn("fakeKey  // pack: fake", cfg)
        self.assertIn("extraKey 2  // pack: fake", cfg)
        self.assertIn("bufferedFileReads 64", cfg)
        self.assertEqual(m.applied_values("fake")["level"], "2")
        m.remove_pack("fake")
        cfg = (self.game / "engine-ext" / "engine-ext.cfg").read_text()
        self.assertNotIn("fakeKey", cfg)
        self.assertIn("bufferedFileReads 64", cfg)
        m.apply_pack("fake", {})
        m2 = self.manager()  # a new session reads the journal back
        self.assertGreater(len(m2.journal.entries), 0)
        m2.restore_everything()
        self.assertEqual(self.tree(), self.before)

    def test_steamapps_and_running(self):
        steam = pathlib.Path(self.tmp.name) / "steamapps" / "common" / "game"
        steam.mkdir(parents=True)
        (steam / "age3y.exe").write_bytes(b"MZ")
        m = managermod.Manager(steam, self.packs, self.journals, log=lambda s: None)
        with self.assertRaises(managermod.SteamappsNotConfirmed):
            m.apply_recommended()
        m.game.running = lambda: [123]
        with self.assertRaises(managermod.GameRunning):
            self.manager_running()

    def manager_running(self):
        m = self.manager()
        m.game.refresh = lambda: m.game
        m.game.running = lambda: [1]
        m.apply_recommended()

    def test_keys_need_the_dll_first(self):
        import shutil
        shutil.rmtree(self.game / "engine-ext")
        before = self.tree()
        with self.assertRaises(managermod.PackError) as cm:
            self.manager().apply_pack("fake", {})
        self.assertIn("install the DLL first", str(cm.exception))
        self.assertEqual(self.tree(), before)

    def test_invalid_option_writes_nothing(self):
        m = self.manager()
        with self.assertRaises(managermod.PackError):
            m.apply_pack("fake", {"level": "99"})
        self.assertEqual(self.tree(), self.before)


class RealPackJson(unittest.TestCase):
    """Every pack.json of the repository: the contract's fields, its files present, its options well formed."""

    def test_all(self):
        packs = packsmod.load_all(REPO_PACKS)
        self.assertEqual(len(packs), 35)  # _common is hidden
        for name, p in packs.items():
            with self.subTest(pack=name):
                m = p.meta
                for k in ("name", "title", "description", "version", "files", "options", "keys"):
                    self.assertIn(k, m)
                self.assertEqual(p.missing_files(), [])
                self.assertIn("apply_fix.py", m["files"])
                self.assertTrue(m.get("backup") or m.get("backup_marker"))
                names = [o["name"] for o in m["options"]]
                for o in m["options"]:
                    self.assertIn(o["type"], ("flag", "number", "integer", "choice", "text", "folder"))
                    self.assertTrue(o.get("label"))
                    if o.get("requires"):
                        self.assertIn(o["requires"], names)
                for k in m["keys"]:
                    if k.get("when"):
                        self.assertIn(k["when"], names)
                    self.assertIn(k.get("mode", "single"), ("single", "multi", "merge"))
                if m.get("no_cfg_flag"):
                    self.assertIn("--no-cfg", p.script.read_text(encoding="utf-8"))
                for d in m.get("depends", []) + m.get("requires_applied", []) + m.get("conflicts", []) + m.get("excludes", []):
                    self.assertTrue(d in packs or (REPO_PACKS / d / "pack.json").exists(), d)  # _common: hidden
                self.assertEqual(p.validate(p.defaults()), [])
        self.assertEqual(sum(1 for p in packs.values() if p.external), 1)  # fonts


if __name__ == "__main__":
    unittest.main()
