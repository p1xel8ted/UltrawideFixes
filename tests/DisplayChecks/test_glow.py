"""Controlled halo measurements for the native display runner. No game access."""
import json
from pathlib import Path
import runpy
import struct
import tempfile
import unittest
import zlib

compare = runpy.run_path(str(Path(__file__).with_name("glow.py")))["compare"]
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
    def check(self, step="", stretch="", focus=True, **changes):
        with tempfile.TemporaryDirectory() as root:
            def trial(case, request):
                self.assertEqual(case, "glow")
                folder = Path(root) / request["mode"]
                folder.mkdir()
                data = fixture(folder, request["mode"], stretch)
                self.assertEqual(request["steps"], [r["step"] for r in data["captures"]])
                for row in data["captures"]:
                    if row["step"] == step:
                        row.update(changes)
                manifest = folder / "captures.json"
                manifest.write_text(json.dumps(data))
                return dict(trial=data["trial"], focused=focus), manifest

            return compare(PLAN, trial)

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
