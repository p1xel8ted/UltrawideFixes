"""Controlled halo measurements for the native display runner. No game access."""
import json
from pathlib import Path
import runpy
import struct
import tempfile
import unittest
import zlib

compare = runpy.run_path(str(Path(__file__).with_name("glow.py")))["compare"]
checks = runpy.run_path(str(Path(__file__).with_name("check.py")))
PLAN = dict(scene="station", pose="at gate", light="lamp", exposure="fixed", phase="steady",
            contour="half peak", tolerance=0.05)


def chunk(tag, body):
    return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))


def fixture(folder, mode, stretch=""):
    """The reference is deliberately oval. Only the horizontal radius changes on a fault."""
    steps = ["reference", "repeat"] if mode == "stock" else ["normal", "tall", "wide", "restored"]
    rows = []
    for step in steps:
        w, h = {"tall": (320, 200), "wide": (640, 120)}.get(step, (320, 180))
        ry = 10 if step == "wide" else 20
        rx = (3 if step == stretch else 2) * ry
        image = step + ".png"
        header = struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)
        pixels = bytearray((w + 1) * h)
        for y in range(-ry, ry):
            for x in range(-rx, rx):
                if ((x + .5) / rx)**2 + ((y + .5) / ry)**2 <= 1:
                    pixels[(y + h // 2) * (w + 1) + 1 + x + w // 2] = 255
        (folder / image).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                                     + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))
        row = dict(PLAN, step=step, image=image, clear=True,
                   bounds=[w // 2 - rx, h // 2 - ry, rx * 2, ry * 2])
        del row["tolerance"]
        rows.append(row)
    return dict(trial="fixture-" + mode, mode=mode, captures=rows)


class Glow(unittest.TestCase):
    def check(self, step="", stretch="", focus=True, plan=PLAN, observed=PLAN, **changes):
        with tempfile.TemporaryDirectory() as root:
            def trial(case, request):
                self.assertEqual(case, "glow")
                details = {k: v for k, v in request.items() if k not in ("mode", "steps")}
                if plan is None and request["mode"] == "stock":
                    self.assertEqual(details, {"observeGlow": True})
                else:
                    self.assertEqual(details, {k: v for k, v in PLAN.items() if k != "tolerance"})
                folder = Path(root) / request["mode"]
                folder.mkdir()
                data = fixture(folder, request["mode"], stretch)
                self.assertEqual(request["steps"], [r["step"] for r in data["captures"]])
                for row in data["captures"]:
                    if row["step"] == step:
                        row.update(changes)
                manifest = folder / "captures.json"
                manifest.write_text(json.dumps(data))
                observation = dict(trial=data["trial"], focused=focus)
                if request.get("observeGlow") and observed is not None:
                    observation["glow"] = observed
                return observation, manifest

            return compare(plan, trial)

    def test_native_selection(self):
        required = checks["needs_glow"]
        native, managed = Path("game.ASI"), Path("game.dll")
        self.assertIn("stockGlow", checks["SUPPORTED"])
        self.assertTrue(required(dict(noPixels="No pixel effects."), native))
        self.assertTrue(required(dict(pixels={}), native))
        self.assertFalse(required(dict(noGlow="No isolated lights."), native))
        self.assertFalse(required({}, managed))
        self.assertTrue(required(dict(glow=PLAN), managed))
        for plan in (dict(glow=None), dict(glow=PLAN, noGlow="None."), dict(noGlow="  "), dict(noGlow=True)):
            with self.subTest(plan=plan), self.assertRaises(ValueError):
                required(plan, native)

    def test_observed_context(self):
        self.assertEqual(self.check(plan=None)[0], 0)
        self.assertEqual(self.check(plan=None, stretch="wide")[0], 1)
        for observed in (None, {}, dict(PLAN, light=" "), dict(PLAN, tolerance=True), dict(PLAN, tolerance=1)):
            with self.subTest(observed=observed), self.assertRaisesRegex(ValueError, "noGlow"):
                self.check(plan=None, observed=observed)
        for step in ("reference", "repeat", "wide"):
            with self.subTest(step=step), self.assertRaisesRegex(ValueError, "different exposure"):
                self.check(step, plan=None, exposure="different")
        with self.assertRaisesRegex(ValueError, "Stock glow shape varies"):
            self.check(plan=None, stretch="repeat")

    def test_oval_at_both_scales_and_after_restore(self):
        self.assertEqual(self.check()[0], 0)
        self.assertEqual(self.check("wide", bounds=[299, 50, 42, 20])[0], 0)
        self.assertEqual(self.check("wide", bounds=[301, 50, 38, 20])[0], 0)

    def test_width_only_and_stale_restore(self):
        for step in ("normal", "tall", "wide", "restored"):
            with self.subTest(step=step):
                code, result = self.check(stretch=step)
                self.assertEqual(code, 1)
                self.assertIn(f"changed at {step}.", result)

    def test_inconclusive(self):
        for changes in (dict(stretch="repeat"), dict(focus=False), dict(exposure="changed"),
                        dict(phase="moving"), dict(clear=False), dict(bounds=[1, 1, 0, 40]),
                        dict(bounds=[0, 50, 40, 20]), dict(image="normal.png"),
                        dict(image="../stock/reference.png")):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                self.check("wide", **changes)


if __name__ == "__main__":
    unittest.main(verbosity=2)
