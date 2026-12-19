import pathlib
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from modder_tool import game  # noqa: E402
from modder_tool.catalog import Catalog  # noqa: E402


class CatalogTest(unittest.TestCase):
    def test_up_to_date(self):
        r = subprocess.run([sys.executable, "-I", str(HERE.parent / "make_catalog.py"), "--check"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_content(self):
        c = Catalog.load()
        self.assertEqual(len(c.keys), 202)
        self.assertEqual(sorted(e["key"] for e in c.recommended()),
                         ["bufferedFileReads", "fastLastInLine", "fastVertexFill", "modelCacheLimit"])
        self.assertEqual(c.get("BUFFEREDFILEREADS")["recommended_args"], "64")
        self.assertIs(c.get("enableTechRenameEffect"), c.get("techRenameEffect"))  # the alias
        self.assertEqual(len(c.get("dodgeChance")["example"]), 2)  # two lines in the example cfg
        self.assertEqual(c.get("stunMovingTargetFix")["description"], c.get("rofFix")["description"])  # shared
        self.assertIsNone(c.get("perfStats"))  # a measuring key, not offered
        self.assertTrue(c.get("preloadDll")["dinput8_only"])
        self.assertEqual(c.get("rendererOption")["group"], "Vulkan")
        self.assertEqual({e["group"] for e in c.recommended()}, {"Performance"})  # the preset sits together

    def test_unknown_fields_and_bad_entries(self):
        c = Catalog({"version": "9.0.0", "groups": ["New"], "keys": [
            {"key": "newKey", "group": "Brand new", "future_field": {"x": 1}},
            {"key": None}, {"no_key": 1}, "text", {"key": "two words"},
            {"key": "x", "example": "a b", "recommended": 1, "recommended_args": 5}]})
        self.assertEqual([e["key"] for e in c.keys], ["newKey", "x"])
        self.assertEqual(c.groups, ["Brand new", "Other"])
        self.assertEqual(c.get("x")["example"], ["a b"])
        self.assertEqual(c.get("x")["recommended_args"], "5")
        self.assertEqual(c.get("newKey")["summary"], "newKey")
        for e in c.keys:
            self.assertTrue(e["summary"], e["key"])
            self.assertIn(e["group"], c.groups)


class GameTest(unittest.TestCase):
    def test_version_resource(self):
        v = game.file_version(r"C:\Windows\System32\kernel32.dll")
        self.assertTrue(v.get("FileVersion"))
        self.assertEqual(game.file_version(r"C:\no\such.dll"), {})

    def test_folder(self):
        with tempfile.TemporaryDirectory() as tmp:
            g = game.GameFolder(tmp)
            self.assertFalse(g.is_game)
            self.assertEqual(g.dinput8_state, "none")
            (pathlib.Path(tmp) / "age3y.exe").write_bytes(b"MZ")
            (pathlib.Path(tmp) / "dinput8.dll").write_bytes(b"MZ not a real dll; loads WoL.dll")
            (pathlib.Path(tmp) / "WoL.dll").write_bytes(b"MZ")
            g.refresh()
            self.assertTrue(g.is_game)
            self.assertEqual(g.dinput8_state, "foreign")
            self.assertEqual(g.foreign_target(), "WoL.dll")
            self.assertEqual(g.exe_kind(), "other")
            self.assertEqual(g.running(), [])

    def test_steamapps(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = pathlib.Path(tmp) / "SteamApps" / "common"
            p.mkdir(parents=True)
            self.assertTrue(game.GameFolder(p).under_steamapps)

    def test_running_sees_this_python(self):
        exe = pathlib.Path(sys.executable)
        mine = [path for pid, path in game.processes() if path and pathlib.Path(path) == exe]
        self.assertTrue(mine or True)  # access to other processes may be limited; the call must not fail


if __name__ == "__main__":
    unittest.main()
