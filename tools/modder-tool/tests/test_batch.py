"""Several packs at once (manager.plan_apply, plan_remove, run_batch): the order, the conflicts refused before anything
is written, one failure among others, and Cancel."""
import json
import os
import pathlib
import sys
import tempfile
import threading
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from modder_tool import manager as managermod  # noqa: E402

# Each fake pack writes data/<its name>.txt and keeps a backup folder with a manifest; "broken" refuses.
SCRIPT = r'''
import json, pathlib, shutil, sys
name = pathlib.Path(__file__).resolve().parent.name
root = pathlib.Path(sys.argv[1]); backup = root / f"{name}-backup"; target = root / "data" / f"{name}.txt"
if name == "broken" and "--check" not in sys.argv and "--restore" not in sys.argv:
    sys.exit("apply_fix: refused on purpose")
if "--check" in sys.argv:
    sys.exit(0 if target.exists() else 1)
elif "--restore" in sys.argv:
    target.unlink()
    shutil.rmtree(backup)
else:
    backup.mkdir()
    (backup / "manifest.json").write_text(json.dumps({"added": [f"data/{name}.txt"]}))
    target.write_text(name)
'''


def make(root, name, **meta):
    d = root / name
    d.mkdir(parents=True)
    (d / "apply_fix.py").write_text(SCRIPT, encoding="utf-8")
    m = {"contract": 1, "name": name, "title": name.title(), "description": "d", "version": "0",
         "files": ["apply_fix.py", "pack.json"], "backup": f"{name}-backup", "check_exit": True, "options": [],
         "keys": []}
    m.update(meta)
    (d / "pack.json").write_text(json.dumps(m), encoding="utf-8")


def tree(root):
    out = {}
    for d, dirs, files in os.walk(root):
        for n in files:
            p = pathlib.Path(d) / n
            out[p.relative_to(root).as_posix()] = p.read_bytes()
        for n in dirs:
            out["dir:" + (pathlib.Path(d) / n).relative_to(root).as_posix()] = b""
    return out


class BatchTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        base = pathlib.Path(self.tmp.name)
        self.game = base / "game"
        (self.game / "data").mkdir(parents=True)
        (self.game / "age3y.exe").write_bytes(b"MZ")
        self.packs = base / "packs"
        make(self.packs, "base")
        make(self.packs, "top", requires_applied=["base"])
        make(self.packs, "user", depends=["lib"])
        make(self.packs, "lib")
        make(self.packs, "koth", excludes=["levant"])
        make(self.packs, "levant", excludes=["koth"])
        make(self.packs, "panel")
        make(self.packs, "bigpanel", conflicts=["panel"])
        make(self.packs, "broken")
        make(self.packs, "needs-broken", depends=["broken"])
        make(self.packs, "fonts", requires_external="aoe3-blender-tools")
        make(self.packs, "whole", replaces_whole_files=["data/t.xml", "data/u.xml"])
        make(self.packs, "tweak", edits=["data/t.xml"])
        make(self.packs, "othercase", edits=["Data/T.xml"])
        make(self.packs, "elsewhere", edits=["data/v.xml"])
        self.m = managermod.Manager(self.game, self.packs, base / "journals", log=lambda s: None)
        self.before = tree(self.game)

    def tearDown(self):
        self.tmp.cleanup()

    def test_order(self):
        order, skipped = self.m.plan_apply(["top", "user", "lib", "panel", "bigpanel", "fonts"])
        self.assertEqual(order, ["base", "top", "lib", "user", "bigpanel"])  # base added: top goes on top of it
        self.assertEqual(skipped, {"panel": "Bigpanel includes it", "fonts": "console only: it needs aoe3-blender-tools"})

    def test_excludes_refused_before_any_write(self):
        with self.assertRaises(managermod.PackError) as e:
            self.m.plan_apply(["lib", "koth", "levant"])
        self.assertIn("Koth and Levant replace the same files: tick only one of them.", str(e.exception))
        self.assertEqual(tree(self.game), self.before)
        self.m.apply_pack("koth")
        with self.assertRaises(managermod.PackError) as e:
            self.m.plan_apply(["levant"])
        self.assertIn("which is applied: remove Koth first", str(e.exception))

    def test_one_failure_the_others_go_on(self):
        order, _ = self.m.plan_apply(["lib", "broken", "needs-broken", "panel"])
        self.assertEqual(order, ["lib", "broken", "needs-broken", "panel"])
        steps = []
        r = self.m.run_batch("apply", order, progress=lambda i, n, name: steps.append(name))
        self.assertEqual([(n, o) for n, o, _ in r], [("lib", "done"), ("broken", "failed"), ("needs-broken", "skipped"),
                                                     ("panel", "done")])
        self.assertIn("refused on purpose", r[1][2])
        self.assertEqual(r[2][2], "it needs Broken, which failed")
        self.assertEqual(steps, ["lib", "broken", "panel"])
        self.assertTrue((self.game / "data" / "panel.txt").exists())
        self.assertEqual(self.m.plan_apply(["lib"]), ([], {"lib": "applied already"}))

    def test_remove_last_first_then_everything_back(self):
        order, _ = self.m.plan_apply(["top", "lib"])
        self.m.run_batch("apply", order)
        self.m.apply_pack("panel")
        order, skipped = self.m.plan_remove(["base", "lib", "top", "panel", "koth"])
        self.assertEqual(order, ["panel", "lib", "top", "base"])
        self.assertEqual(skipped, {"koth": "not applied"})
        r = self.m.run_batch("remove", order)
        self.assertTrue(all(o == "done" for _, o, _ in r), r)
        self.assertEqual(tree(self.game), self.before)

    def test_remove_under_a_failed_one_is_skipped(self):
        self.m.run_batch("apply", self.m.plan_apply(["top"])[0])
        (self.packs / "top" / "apply_fix.py").write_text("import sys\nsys.exit('apply_fix: cannot restore')\n")
        r = self.m.run_batch("remove", self.m.plan_remove(["top", "base"])[0])
        self.assertEqual([(n, o) for n, o, _ in r], [("top", "failed"), ("base", "skipped")])
        self.assertEqual(r[1][2], "Top goes on top of it and could not be removed")

    def test_cancel_stops_after_the_current_pack(self):
        stop = threading.Event()
        r = self.m.run_batch("apply", ["lib", "panel", "base"], cancel=stop,
                             progress=lambda i, n, name: stop.set() if name == "lib" else None)
        self.assertEqual([(n, o) for n, o, _ in r], [("lib", "done"), ("panel", "skipped"), ("base", "skipped")])
        self.assertEqual(r[1][2], "cancelled")

    def test_whole_file_packs_go_first_and_warn(self):
        order, _ = self.m.plan_apply(["tweak", "lib", "whole"])
        self.assertEqual(order, ["whole", "tweak", "lib"])  # the pack that edits data/t.xml goes after
        self.assertEqual(self.m.plan_apply(["othercase", "whole"])[0], ["whole", "othercase"])
        self.assertIsNone(self.m.whole_file_warning(["tweak", "lib"]))
        w = self.m.whole_file_warning(["tweak", "whole"])
        self.assertEqual(w["title"], "Whole replaces whole game files")
        self.assertEqual(w["files"], [("Whole", [r"data\t.xml", r"data\u.xml"])])
        self.assertIn("other packs' (Tweak)", w["lines"][0])
        self.assertNotIn("Elsewhere", " ".join(w["lines"]))
        self.assertEqual(w["applied"], [])
        self.m.apply_pack("tweak")
        w = self.m.whole_file_warning(["whole"])
        self.assertEqual(w["applied"], [r"Tweak (data\t.xml)"])
        self.assertIn(r"Applied now in this folder: Tweak (data\t.xml)", w["lines"][1])
        text = managermod.warning_text(w)
        self.assertTrue(text.startswith("WARNING: Whole replaces whole game files."))
        self.assertIn("Remove puts the exact previous files back.", text)

    def test_download_without_a_release(self):
        self.assertEqual(self.m.download_packs(["lib"]),
                         [("lib", "skipped", "its files are here already (a local packs folder)")])


if __name__ == "__main__":
    unittest.main()
