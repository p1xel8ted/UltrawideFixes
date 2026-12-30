"""Count removed downloads once and publish the same totals for the README."""

import json
import re


def read_history(path):
    # The default JSON decoder silently replaces an earlier tag or asset ID.
    def unique(pairs):
        fields = {}
        for key, value in pairs:
            if key in fields:
                raise ValueError(f"Duplicate download history key: {key}")
            fields[key] = value
        return fields

    return json.loads(path.read_bytes(), object_pairs_hook=unique)


def validate_history(history, tags):
    unknown = history.keys() - tags
    if unknown:
        raise ValueError(f"Unknown download history tags: {sorted(unknown)}")
    seen = set()
    for tag, record in history.items():
        if not isinstance(record, dict) or not record or record.keys() - {"prior", "approximate", "assets"}:
            raise ValueError(f"Invalid download history for {tag}")
        assets = record.get("assets", {})
        if not isinstance(assets, dict):
            raise ValueError(f"Invalid historical assets for {tag}")
        if type(record.get("approximate", False)) is not bool:
            raise ValueError(f"Invalid estimate flag for {tag}")
        for number in [record.get("prior", 0), *assets.values()]:
            if type(number) is not int or number < 0:
                raise ValueError(f"Invalid historical download count for {tag}")
        for key in assets:
            if not re.fullmatch(r"[1-9][0-9]*", key) or key in seen:
                raise ValueError(f"Invalid or repeated asset ID for {tag}: {key}")
            seen.add(key)


def total_downloads(assets, record):
    # GitHub may still list an asset during cleanup. Its live count takes precedence.
    live = {str(a["id"]): a["download_count"] for a in assets}
    return record.get("prior", 0) + sum((record.get("assets", {}) | live).values())


def write_badges(output, library):
    folder = output / "downloads"
    folder.mkdir(exist_ok=True)
    # Both titles of a shared release link to the same badge.
    for tag, game in {g["tag"]: g for g in library}.items():
        number = f'{game["downloads"]:,}'
        value = ("≈" if game.get("approximate") else "") + number
        width = 12 + 8 * len(value)
        label = f"{value} downloads"
        svg = (
            f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="20" '
            f'role="img" aria-label="{label}"><title>{label}</title>'
            '<rect width="100%" height="20" rx="3" fill="#23763c"/>'
            '<text x="50%" y="14" text-anchor="middle" fill="white" '
            f'font-family="Verdana,DejaVu Sans,sans-serif" font-size="11">{value}</text></svg>\n'
        )
        (folder / f"{tag}.svg").write_text(svg, encoding="utf-8")
