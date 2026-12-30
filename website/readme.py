"""Build the game index without rewriting the hand-maintained parts of README.md."""

import re
from collections import defaultdict
from html import escape
from string import ascii_uppercase
from urllib.parse import quote


START = "<!-- games:start -->"
END = "<!-- games:end -->"
REPOSITORY = "p1xel8ted/UltrawideFixes"


def _entry(game):
    # In a GFM table, even a pipe inside link text starts a new column.
    title = escape(game["name"], quote=False)
    title = re.sub(r"([\\|\[\]*_~`])", r"\\\1", title)
    tag = quote(game["tag"], safe="")
    url = f"https://github.com/{REPOSITORY}/releases/tag/{tag}"
    badge = f"https://p1xel8ted.github.io/UltrawideFixes/downloads/{tag}.svg"
    status = " (retired)" if game.get("retired") else ""
    return f"| [{title}]({url}){status} | ![Downloads]({badge}) |"


def _directory(games):
    groups = defaultdict(list)
    for game in sorted(games, key=lambda item: item["name"].casefold()):
        initial = game["name"][0].upper()
        if initial.isdigit():
            initial = "Numbers"
        elif len(initial) != 1 or initial not in ascii_uppercase:
            initial = "Other"
        groups[initial].append(_entry(game))

    headings = [key for key in ("Numbers", *ascii_uppercase, "Other") if key in groups]
    links = ["[0–9](#numbers)" if key == "Numbers" else f"[{key}](#{key.lower()})" for key in headings]
    count = f"{len(games)} game" + ("" if len(games) == 1 else "s")
    lines = [f"## {count}", "", "Download totals include previous versions. ≈ marks an estimate.",
             "", " · ".join(links)]
    for key in headings:
        lines.extend(["", f"### {key}", "", "| Game | Downloads |", "| --- | ---: |"])
        lines.extend(groups[key])
    return "\n".join(lines)


def render_readme(existing: str, games: list[dict]) -> str:
    """Replace exactly one marked index. Refuse to destroy an index on bad input."""
    if not games:
        raise ValueError("Refusing to generate an empty game index")
    if existing.count(START) != 1 or existing.count(END) != 1 or existing.index(START) > existing.index(END):
        raise ValueError("Expected one ordered pair of README game index markers")
    head, _, rest = existing.partition(START)
    _, _, tail = rest.partition(END)
    newline = "\r\n" if "\r\n" in existing else "\n"
    directory = _directory(games).replace("\n", newline)
    return head + START + newline * 2 + directory + newline * 2 + END + tail
