"""Check recorded Crow Country menu visits against each run's gameplay camera."""
import argparse
import json
import math
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "evidence"))
from capture_png import png_size
from check import array, fields, label, unique_object


def compare(manifest, directory, build=None, *, kind="recorded"):
    fields(manifest, "kind build adjustment captures")
    if manifest["kind"] != kind or not re.fullmatch(r"[0-9a-f]{64}\+[0-9a-f]{64}", label(manifest["build"])):
        raise ValueError("wrong capture kind or missing build hashes")
    if build is not None and manifest["build"] != build:
        raise ValueError("game or fix build mismatch")
    adjustment = manifest["adjustment"]
    if type(adjustment) is not int or not -75 <= adjustment <= 100 or adjustment == 0:
        raise ValueError("use a nonzero gameplay FOV percentage to distinguish it from the menu view")
    rows = array(manifest["captures"])
    if len(rows) != 10:
        raise ValueError("need two runs, each with a reference and two menu visits followed by gameplay")

    directory = directory.resolve()
    images = set()
    runs = set()
    errors = []
    # Check what the player saw. The game's Tips object need not use PlayMakerFSM.
    for start, first, second in [(0, "item", "tip"), (5, "tip", "item")]:
        for offset, step in enumerate(("reference", first, "play", second, "play")):
            row = rows[start + offset]
            extra = {"reference": "fov", "play": "fov moved"}.get(step, "visible")
            fields(row, "run step scene image " + extra)
            if row["step"] != step:
                raise ValueError(f"capture {start + offset + 1}: expected {step}")
            name = Path(label(row["image"]))
            if name.anchor or ".." in name.parts or ":" in str(name):
                raise ValueError("expected a relative PNG path")
            path = (directory / name).resolve()
            if not path.is_relative_to(directory) or not path.is_file() or path in images:
                raise ValueError("need distinct local screenshots")
            images.add(path)
            size = png_size(path)
            if not all(size):
                raise ValueError("empty screenshot")
            if step == "reference":
                run, scene, client = label(row["run"]), label(row["scene"]), size
                if run in runs:
                    raise ValueError("repeat with the other menu first in a fresh run")
                runs.add(run)
            if (row["run"], row["scene"], size) != (run, scene, client):
                raise ValueError(f"{run}: run, scene or client dimensions changed mid-test")
            if step in ("item", "tip"):
                if type(row["visible"]) is not bool:
                    raise ValueError(f"{run}: missing {step} visibility observation")
                if not row["visible"]:
                    errors.append(f"{run}: {step} did not appear")
                continue

            fov = row["fov"]
            if type(fov) not in (int, float) or not math.isfinite(fov) or not 0 < fov < 180:
                raise ValueError(f"{run}: need measured gameplay FOV in degrees")
            if step == "reference":
                reference = fov
                continue
            menu = rows[start + offset - 1]["step"]
            if type(row["moved"]) is not bool:
                raise ValueError(f"{run}: missing movement observation after {menu}")
            if not row["moved"]:
                errors.append(f"{run}: no movement after {menu}")
            if abs(fov - reference) > 0.01:
                errors.append(f"{run}: FOV after {menu} was {fov}, expected {reference}")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--build", required=True, help="expected lowercase game SHA256+fix SHA256")
    args = parser.parse_args()
    try:
        manifest = json.loads(args.manifest.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_object)
        errors = compare(manifest, args.manifest.parent, args.build)
    except (ValueError, OSError, OverflowError, RuntimeError, struct.error) as error:
        print(f"Crow Country unverified: {error}")
        return 2
    if errors:
        print("Crow Country failed: " + " | ".join(errors))
        return 1
    print("Crow Country recorded both opening orders and restored gameplay FOV and movement after each menu.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
