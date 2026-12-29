"""Synthetic measurements. No desktop, display changes or game required."""
import contextlib
import io
from pathlib import Path
import runpy
import unittest

compare = runpy.run_path(str(Path(__file__).with_name("pixels.py")))["compare"]
PLAN = dict(scene="test", pose="door", quality="high", effect="test bloom")


class Pixels(unittest.TestCase):
    def scenario(self, mode="", **options):
        calls = []

        def observe(q):
            calls.append(q)
            high = q["target"][0] > 3200
            stock = q["mode"] == "stock"
            frames = 250 if high else 600
            if high and q["enabled"]:
                if mode == "shared" or mode == "one" and len(calls) <= 4 or mode == "new" and not stock:
                    frames = 45
            row = dict(q, render=q["target"], client=[3200, 600], capture=[1600, 300],
                       framingOK=True, frames=frames, seconds=10, focused=True)
            if mode == "missed":
                row["render"] = [3200, 600]
            if mode == "crop" and high and not stock:
                row["framingOK"] = False
            if mode == "focus":
                row["focused"] = False
            if mode == "changed":
                row["scene"] = "other"
            if mode == "short":
                row["seconds"] = 0.03
            if mode == "bool":
                row["frames"] = True
            return row

        with contextlib.redirect_stdout(io.StringIO()):
            code, message = compare(dict(PLAN, **options), observe)
        return code, message, calls

    def test_full_pair(self):
        code, _, calls = self.scenario()
        self.assertEqual(code, 0)
        self.assertEqual([(q["mode"], q["target"]) for q in calls],
                         [(m, t) for m in ("stock", "candidate") for t in ([3200, 600], [5120, 960])])
        self.assertEqual(self.scenario(larger=[4096, 768])[0], 0)

    def test_invalid_observations(self):
        for mode in ("missed", "focus", "changed", "bool", "short"):
            with self.subTest(mode=mode), self.assertRaises(ValueError):
                self.scenario(mode)
        for target in ([3840, 1080], [3200, 600], [1280, 240]):
            with self.assertRaises(ValueError):
                self.scenario(larger=target)

    def test_repeats(self):
        for mode, label in (("shared", "shared slowdown"), ("new", "excess candidate")):
            code, message, calls = self.scenario(mode)
            self.assertEqual(code, 1)
            self.assertIn(label, message)
            self.assertEqual([q["enabled"] for q in calls], [True] * 8 + [False] * 8)
        self.assertEqual(self.scenario("one")[0], 2)
        self.assertEqual(self.scenario("crop")[0], 1)
        self.assertIn("unverified", self.scenario("new", alwaysOn=True)[1])


if __name__ == "__main__":
    unittest.main(verbosity=2)
