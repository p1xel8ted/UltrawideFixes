"""Offline evidence checks. See README.md for capture requirements."""
import argparse
from collections import Counter
import json
from pathlib import Path
import sys


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON field {key}")
        result[key] = value
    return result


def fields(record, names):
    if not isinstance(record, dict) or set(record) != set(names.split()):
        raise ValueError(f"expected exactly {names}")


def label(value):
    if not isinstance(value, str) or not value or value.strip() != value or not value.isprintable():
        raise ValueError("expected nonempty text without outer whitespace or control characters")
    return value


def array(value):
    if not isinstance(value, list):
        raise ValueError("expected an array")
    return value


def tick(value):
    if type(value) is not int or value < 0:
        raise ValueError("expected a nonnegative integer tick")
    return value


def road(runs, kind):
    sizes = {"1920x1080": "16:9", "1920x1200": "16:10", "3200x600": "48:9"}
    matched = set()
    sources = set()
    results = {}
    for run in array(runs):
        fields(run, "kind build fix route landmark camp beyond single_player size source forced complete "
                    "scenery_tick visible cue_tick spawn_ticks continued_tick")
        size = label(run["size"])
        if size not in sizes or size in results:
            raise ValueError(f"unexpected or duplicate client size {size}")
        if run["kind"] != kind or run["single_player"] is not True:
            raise ValueError(f"{size}: wrong evidence kind or mode")
        if run["forced"] is not False or run["complete"] is not True:
            raise ValueError(f"{size}: forced or incomplete capture")
        matched.add(tuple(label(run[k]) for k in ("build", "fix", "route", "landmark", "camp", "beyond")))
        sources.add(label(run["source"]))
        start = tick(run["scenery_tick"])
        cue = tick(run["cue_tick"])
        end = tick(run["continued_tick"])
        events = [tick(t) for t in array(run["spawn_ticks"])]
        if not start < cue < end or any(t > end for t in events):
            raise ValueError(f"{size}: invalid checkpoint order or no continuation")
        if type(run["visible"]) is not bool:
            raise ValueError(f"{size}: missing visibility observation")
        results[size] = {
            "scenery": "pass" if run["visible"] else "failed",
            "progression": "pass" if events == [cue] else "failed",
            "expected": [cue], "observed": events,
        }
    if results.keys() != sizes.keys() or len(matched) != 1 or len(sources) != 3:
        raise ValueError("need three distinct captures with matched build, fix, route and checkpoints")
    passed = all(r["scenery"] == r["progression"] == "pass" for r in results.values())
    return {"comparison": "match" if passed else "failed",
            "runs": {sizes[k]: results[k] for k in sizes}}, 0 if passed else 1


def screens(manifest, review, kind):
    fields(manifest, "kind build source independent complete ids")
    fields(review, "kind build rows")
    if manifest["kind"] != kind or review["kind"] != kind:
        raise ValueError("wrong evidence kind")
    if label(manifest["build"]) != label(review["build"]):
        raise ValueError("build mismatch")
    label(manifest["source"])
    if manifest["independent"] is not True or manifest["complete"] is not True or not array(manifest["ids"]):
        raise ValueError("need a complete independent nonempty inventory")

    errors = []
    ids = Counter()
    rows = Counter()
    visuals = []
    for index, value in enumerate(manifest["ids"]):
        try:
            ids[label(value)] += 1
        except ValueError as error:
            errors.append(f"ids[{index}]: {error}")
    for index, row in enumerate(array(review["rows"])):
        try:
            if not isinstance(row, dict) or "id" not in row:
                raise ValueError("missing screen ID")
            name = label(row["id"])
            rows[name] += 1
            fields(row, "id class result evidence")
            label(row["evidence"])
            if row["class"] == "layout":
                if row["result"] != "unverified":
                    raise ValueError(f"{name}: layout requires unverified")
            elif row["class"] == "observed":
                if row["result"] not in ("pass", "failed", "stretched"):
                    raise ValueError(f"{name}: invalid observation")
            else:
                raise ValueError(f"{name}: invalid class")
            status = "failed" if row["result"] == "stretched" else row["result"]
            visuals.append({**row, "status": status})
        except ValueError as error:
            errors.append(f"rows[{index}]: {error}")
    for side, counts in (("inventory", ids), ("review", rows)):
        errors.extend(f"duplicate {side}: {name}" for name, n in counts.items() if n > 1)
    errors.extend(f"missing: {name}" for name in sorted(ids.keys() - rows.keys()))
    errors.extend(f"stale: {name}" for name in sorted(rows.keys() - ids.keys()))
    return {"inventory": "invalid" if errors else "match", "errors": errors,
            "visuals": visuals}, 1 if errors else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--synthetic", action="store_true", help="accept only synthetic fixtures")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("road").add_argument("runs", type=Path)
    inventory = commands.add_parser("screens")
    inventory.add_argument("manifest", type=Path)
    inventory.add_argument("review", type=Path)
    args = parser.parse_args()
    kind = "synthetic" if args.synthetic else "recorded"

    def read(path):
        return json.loads(path.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_object)

    try:
        if args.command == "road":
            report, code = road(read(args.runs), kind)
        else:
            report, code = screens(read(args.manifest), read(args.review), kind)
    except (OSError, ValueError) as error:
        report, code = {"status": "unverified", "reason": str(error)}, 2
    print(json.dumps({"expected_kind": kind, **report}, indent=2))
    return code


if __name__ == "__main__":
    sys.exit(main())
