"""Check measured Gestalt camera observations and their accompanying PNGs. See README.md."""
import argparse
import json
import math
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "evidence"))
from check import array, fields, label, unique_object
from capture_png import png_size

# Count physical visits, excluding the plugin's internal EnterRoom refresh.
STEPS = (
    ("reference", 16, "Show Outside", 1),
    ("zoom1", 48, "Zoom In", 1),
    ("before1", 48, "Show Outside", 1),
    ("zoom2", 32, "Zoom In", 1),
    ("before2", 32, "Show Outside", 1),
    ("return2", 32, "Show Outside", 2),
    ("return1", 48, "Show Outside", 3),
)


def number(value):
    if type(value) not in (float, int) or not math.isfinite(value):
        raise ValueError("expected a finite measurement")
    return value


def pair(value):
    x, y = array(value)
    return number(x), number(y)


def compare(manifest, directory, build=None, *, kind="recorded"):
    fields(manifest, "kind build captures")
    if manifest["kind"] != kind or not re.fullmatch(r"[0-9a-f]{64}\+[0-9a-f]{64}", label(manifest["build"])):
        raise ValueError("wrong capture kind or missing build hashes")
    if build is not None and manifest["build"] != build:
        raise ValueError("game or fix build mismatch")
    captures = array(manifest["captures"])
    if len(captures) != len(STEPS):
        raise ValueError("need seven ordered captures")
    views = {}
    images = set()
    sizes = {}
    directory = directory.resolve()
    for row, (step, aspect, mode, entry) in zip(captures, STEPS):
        fields(row, "step image scene room bounds pose mode height center settled moved entry")
        if row["step"] != step or row["mode"] != mode or type(row["entry"]) is not int or row["entry"] != entry:
            raise ValueError(f"{step}: wrong order, mode or physical room visit")
        if row["settled"] is not True or type(row["moved"]) is not bool:
            raise ValueError(f"{step}: need settled framing and a movement observation")
        scene, room = label(row["scene"]), label(row["room"])
        bounds, pose = pair(row["bounds"]), pair(row["pose"])
        height, center = number(row["height"]), number(row["center"])
        if step == "reference":
            left, right = bounds
            if "irkalla" not in scene.lower() or not left <= pose[0] <= right:
                raise ValueError("expected a pose in an Irkalla interior")
            if not height * 16 / 9 <= right - left < height * 32 / 9 - 0.01:
                raise ValueError("room must fit 16:9 and be narrow at 32:9")
            reference = scene, room, bounds, pose
        if (scene, room, bounds, pose) != reference or height <= 0:
            raise ValueError(f"{step}: mismatched room, bounds or pose, or invalid view height")

        name = Path(label(row["image"]))
        if name.anchor or ".." in name.parts:
            raise ValueError(f"{step}: expected a relative capture path")
        path = (directory / name).resolve()
        if not path.is_relative_to(directory) or path in images:
            raise ValueError(f"{step}: need distinct local PNGs")
        images.add(path)
        w, h = png_size(path)
        if not h or w * 9 != h * aspect or sizes.setdefault(aspect, (w, h)) != (w, h):
            raise ValueError(f"{step}: expected matching {aspect}:9 client dimensions")
        views[step] = height, center, row["moved"]

    errors = []
    normal = views["reference"][0]
    for step, (height, center, moved) in views.items():
        if not moved:
            errors.append(f"{step}: movement failed")
        if step.startswith("zoom"):
            if height >= normal - 0.01:
                errors.append(f"{step}: Zoom In did not narrow the view")
            continue
        if abs(center - (left + right) / 2) > 0.01:
            errors.append(f"{step}: camera off centre")
        if abs(height - normal) > 0.01:
            errors.append(f"{step}: height {height} differs from reference {normal}")
    for n in (1, 2):
        before, after = views[f"before{n}"], views[f"return{n}"]
        if any(abs(before[i] - after[i]) > 0.01 for i in (0, 1)):
            errors.append(f"before{n}: framing changed on re-entry (height, centre) {before[:2]} -> {after[:2]}")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--build", help="expected game SHA256+fix SHA256")
    args = parser.parse_args()
    try:
        manifest = json.loads(args.manifest.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_object)
        errors = compare(manifest, args.manifest.parent, args.build)
    except (ValueError, OSError, OverflowError, RuntimeError, struct.error) as error:
        print(f"Gestalt unverified: {error}")
        return 2
    if errors:
        print("Gestalt failed: " + " | ".join(errors))
        return 1
    print("Gestalt recorded observations match before and after both doorway visits.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
