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
            if mode in ("fixed", "resize", "variable", "once", "unsteady", "wrongheight", "control"):
                row["client"] = [5120, 960]
                if mode == "variable" or (not stock and mode in ("resize", "unsteady")):
                    row["client"] = q["target"]
                if mode == "once" and len(calls) == 3:
                    row["client"] = [3200, 600]
                if mode == "unsteady" and len(calls) == 4:
                    row["frames"] = 45
                if mode == "wrongheight" and stock and high:
                    row["client"] = [5120, 900]
                if mode == "control" and high and not stock:
                    if q["enabled"]:
                        row["frames"] = 45
                    else:
                        row["client"] = [3200, 600]
            if mode == "missing":
                del row["client"]
            if mode == "different capture":
                row["capture"] = q["target"]
                row["client"] = [2560, 480] if stock else [3200, 600]
            if mode in ("stock drift", "off drift", "off variable", "off fixed"):
                if q["enabled"] and high and not stock:
                    row["frames"] = 45
                if mode == "stock drift" and len(calls) > 4:
                    row["client"] = [5120, 960]
                if mode == "off drift" and len(calls) > 12:
                    row["client"] = [5120, 960]
                if mode == "off variable" and not q["enabled"]:
                    row["client"] = q["target"]
                if mode == "off fixed" and (q["enabled"] or not stock):
                    row["client"] = q["target"]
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

    def test_fixed_client(self):
        code, _, calls = self.scenario("fixed", fixedClient=[5120, 960])
        self.assertEqual(code, 0)
        self.assertEqual([q["fixedClient"] for q in calls], [[5120, 960]] * 4)
        code, _, calls = self.scenario("variable")
        self.assertEqual(code, 0)
        self.assertTrue(all("fixedClient" not in q for q in calls))

    def test_client_change(self):
        for mode in ("resize", "unsteady"):
            code, message, calls = self.scenario(mode, fixedClient=[5120, 960])
            self.assertEqual((code, len(calls)), (1, 8))
            self.assertIn("candidate client [3200, 600]", message)
            self.assertIn("expected [5120, 960]", message)
        code, message, _ = self.scenario("wrongheight", fixedClient=[5120, 960])
        self.assertEqual(code, 1)
        self.assertIn("stock client [5120, 900]", message)
        self.assertEqual(self.scenario("once", fixedClient=[5120, 960])[0], 2)
        code, message, calls = self.scenario("control", fixedClient=[5120, 960])
        self.assertEqual((code, len(calls)), (1, 16))
        self.assertIn("candidate client", message)
        self.assertNotIn("changes with the effect", message)

    def test_infer_from_stock_only(self):
        code, message, calls = self.scenario("fixed")
        self.assertEqual((code, len(calls)), (0, 4))
        self.assertIn("Fixed stock client [5120, 960]", message)
        self.assertTrue(all("fixedClient" not in q for q in calls))
        code, message, calls = self.scenario("variable")
        self.assertEqual((code, len(calls)), (0, 4))
        self.assertIn("Variable stock client", message)
        for mode in ("resize", "unsteady", "different capture"):
            with self.subTest(mode=mode):
                code, message, calls = self.scenario(mode)
                self.assertEqual((code, len(calls)), (1, 8))
                self.assertIn("candidate client [3200, 600]", message)
                self.assertIn("expected [2560, 480]" if mode == "different capture" else "expected [5120, 960]", message)
                self.assertTrue(all("fixedClient" not in q for q in calls))
        with self.assertRaises(ValueError):
            self.scenario("missing")

    def test_inferred_controls(self):
        for mode in ("once", "stock drift", "off drift", "off variable"):
            with self.subTest(mode=mode):
                self.assertEqual(self.scenario(mode)[0], 2)
        for mode in ("control", "off fixed"):
            with self.subTest(mode=mode):
                code, message, calls = self.scenario(mode)
                self.assertEqual((code, len(calls)), (1, 16))
                self.assertIn("Effect-off window size changed twice", message)

    def test_invalid_client(self):
        for value in (None, [], [True, 960], [5120, 0], "5120x960"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                self.scenario(fixedClient=value)
        with self.assertRaises(ValueError):
            self.scenario("missing", fixedClient=[5120, 960])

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
