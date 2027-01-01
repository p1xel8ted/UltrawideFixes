"""Compare measured halo bounds from the same light before and after resizing."""
import json
from pathlib import Path
import runpy
import struct

EVIDENCE = Path(__file__).resolve().parents[2] / "tools/evidence"
png_size = runpy.run_path(str(EVIDENCE / "capture_png.py"))["png_size"]
helpers = runpy.run_path(str(EVIDENCE / "check.py"))
fields, label, unique = (helpers[k] for k in ("fields", "label", "unique_object"))
CONTEXT = "scene pose light exposure phase contour"


def measure(row, directory, step, context, images):
    fields(row, CONTEXT + " step image bounds clear")
    if row["step"] != step or row["clear"] is not True:
        raise ValueError(f"{step}: need an unobstructed, settled glow in the requested order.")
    for key, value in context.items():
        if row[key] != value:
            raise ValueError(f"{step}: different {key}.")
    image = Path(label(row["image"]))
    path = (directory / image).resolve()
    if image.anchor or ".." in image.parts or not path.is_relative_to(directory) or path in images:
        raise ValueError(f"{step}: need distinct local PNGs.")
    images.add(path)
    w, h = png_size(path)
    x, y, width, height = helpers["array"](row["bounds"])
    if (any(type(v) is not int for v in (x, y, width, height))
            or min(x, y, width, height) <= 0 or x + width >= w or y + height >= h):
        raise ValueError(f"{step}: missing or clipped halo bounds.")
    return (w, h), width / height


def settings(plan):
    fields(plan, CONTEXT + " tolerance")
    context = {k: label(plan[k]) for k in CONTEXT.split()}
    tolerance = plan["tolerance"]
    if type(tolerance) not in (float, int) or not 0 <= tolerance < 1:
        raise ValueError("Specify the measured relative glow tolerance as a fraction below one.")
    return context, tolerance


def compare(plan, trial):
    context, tolerance = settings(plan) if plan is not None else (None, None)
    images, ratios, sizes = set(), {}, {}
    candidate = ["normal", "tall", "wide", "restored"]
    for mode, steps in (("stock", ["reference", "repeat"]), ("candidate", candidate)):
        if context is None:
            observation, path = trial("glow", dict(mode=mode, steps=steps, observeGlow=True))
            try:
                context, tolerance = settings(observation.get("glow"))
            except ValueError as exc:
                raise ValueError("Supply reviewed stock glow context in observation.glow or display.glow, "
                                 f"or explain noGlow for this build. {exc}") from exc
        else:
            observation, path = trial("glow", dict(context, mode=mode, steps=steps))
        data = json.loads(path.read_text(encoding="utf-8-sig"), object_pairs_hook=unique)
        fields(data, "trial mode captures")
        rows = helpers["array"](data["captures"])
        if (data["mode"] != mode or data["trial"] != observation["trial"]
                or observation["focused"] is not True or len(rows) != len(steps)):
            raise ValueError(f"{mode}: mismatched glow trial, focus loss or incomplete sequence.")
        for step, row in zip(steps, rows):
            try:
                size, ratio = measure(row, path.parent.resolve(), step, context, images)
            except struct.error as exc:
                raise ValueError(f"{step}: incomplete PNG.") from exc
            a, b = {"tall": (16, 10), "wide": (48, 9)}.get(step, (16, 9))
            if size[0] * b != size[1] * a or sizes.setdefault((a, b), size) != size:
                raise ValueError(f"{step}: expected a matching {a}:{b} capture.")
            ratios[step] = ratio
            print(f"Glow {step} {size} bounds={row['bounds']} width/height={ratio:.4f}")
        if mode == "stock":
            reference = ratios["reference"]
            low, high = reference * (1 - tolerance), reference * (1 + tolerance)
            if not low <= ratios["repeat"] <= high:
                raise ValueError("Stock glow shape varies beyond the reviewed tolerance.")

    changes = [step for step in candidate if not low <= ratios[step] <= high]
    summary = ", ".join(f"{k}={v:.4f}" for k, v in ratios.items())
    if changes:
        return 1, f"Glow proportions changed at {', '.join(changes)}. {summary}"
    return 0, f"Measured glow proportions within {tolerance:.2%} of stock. {summary}"
