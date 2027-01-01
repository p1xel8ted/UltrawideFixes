"""Compare published interface and content packs with current English sources."""
from collections import defaultdict
import json
from pathlib import Path
import re

from translate_site import HERE, MODELS, Strings, collect, preserves_details

NAMES = set("""Atom|Cult of the Lamb|Epic Games|GOG|Game Mods by p1xel8ted|GitHub|GitHub Sponsors|Graveyard Keeper|Graveyard Keeper Mods|Ko-fi|Linktree|Linux|Nexus Mods|Patreon|Pharaoh: A New Era|RSS|Steam|Steam Deck / Proton|Sun Haven|Sun Haven Mods|The Ultra-Wide Collection|The Ultra-Wide Collection by p1xel8ted|Ultra-Wide Collection|Windows|Xbox / Game Pass|macOS|p1xel8ted""".split("|"))


def numbers(text):
    return sorted(re.findall(r"\d+", re.sub(r"(?<=\d)[.,\s](?=\d{3}(?!\d))", "", text)))


def problems(source, result):
    if not isinstance(result, str) or not any(c.isalpha() for c in result):
        return "empty or unreadable"
    if any(token in result for token in ["<unk>", "\ufffd", "⁄4 ̄"]):
        return "damaged characters"
    if numbers(source) != numbers(result) and not ("six hours" in source and numbers(result) == ["6"]):
        return "changed number"
    if sorted(re.findall(r"https?://\S+|\{[\w.]+\}", source)) != sorted(re.findall(r"https?://\S+|\{[\w.]+\}", result)):
        return "changed link or placeholder"


def inspect(pack, keys, sources, seed):
    ui = pack["ui"]
    errors = defaultdict(list)
    for s in sorted(keys - ui.keys()):
        errors["missing label"].append(s)
    translations = defaultdict(list)
    for s, result in ui.items():
        if reason := problems(s, result):
            errors[reason].append(s)
        elif isinstance(result, str):
            translations[result].append(s)
    for labels in translations.values():
        if len(labels) >= 4:
            errors["repeated label"].extend(labels)
    for s, result in pack["content"].items():
        if s not in sources:
            errors["stale published text"].append(s)
        elif not preserves_details(s, result):
            errors["changed technical details"].append(s)
    pending = sources - seed.keys() - ui.keys() - pack["content"].keys()
    return dict(alerts=dict(errors), pending=sorted(pending), staleSeed=sorted(seed.keys() - sources))


def audit(root):
    html = Strings(ui=True)
    for page in ("index.html", "mods.html"):
        html.feed((root / page).read_text("utf8"))
    sources = collect(root)
    packs = {code: json.loads((root / "locales" / (code + ".json")).read_text("utf8")) for code in MODELS}
    keys = (html.result - NAMES).union(*(pack["ui"].keys() for pack in packs.values()))
    result = {}
    for code, pack in packs.items():
        seed = json.loads((HERE / "translations" / (code + ".json")).read_text("utf8"))
        result[code] = inspect(pack, keys, sources, seed)
    return result


if __name__ == "__main__":
    report = audit(HERE / "_site")
    Path("translations-report.json").write_text(json.dumps(report, indent=2, ensure_ascii=False), "utf8")
    print("## Translation checks\n\nLanguage | Alerts | New English fallbacks | Unused seed entries")
    print("---|---:|---:|---:")
    for code, row in report.items():
        n = sum(map(len, row["alerts"].values()))
        print(f"{code} | {n} | {len(row['pending'])} | {len(row['staleSeed'])}")
    print("\nUnused seeds are excluded from the published site. See the translation report artifact for details.")
