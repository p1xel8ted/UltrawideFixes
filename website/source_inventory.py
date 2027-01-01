"""Inventory public source projects that lack a matching public Nexus listing."""
from pathlib import Path, PurePosixPath
from urllib.parse import quote
import json
import re
import subprocess

REPOS = {"Game-Mods": None, "Sun-Haven-Mods": "sunhaven", "Graveyard-Keeper-Mods": "graveyardkeeper"}
DOMAINS = {"Cult of the Lamb": "cultofthelamb", "Godsworn": "godsworn", "Moonlighter": "moonlighter",
           "PotionPermit": "potionpermit", "Roots of Pacha": "rootsofpacha"}
ALIASES = {"INeedSticks": "I Neeeed Sticks", "CultOfQoL": "The Cult of QoL Collection"}


def norm(name):
    return re.sub("[^a-z0-9]", "", name.lower())


def inventory(repo, paths, mods):
    matched = {(m["domain"],norm(m["name"])) for m in mods}
    for path in sorted(map(PurePosixPath, paths)):
        if path.suffix == ".csproj" and path.stem != "Shared":
            domain = REPOS[repo] or DOMAINS.get(path.parts[0],norm(path.parts[0]))
            name = path.stem
            if (domain, norm(ALIASES.get(name, name))) in matched:
                continue
            kind = "Archived" if "_archive" in path.parts else "Project"
        elif path.parts[0] == "Vortex Extensions" and path.name == "index.js":
            name = path.parts[1] + " Vortex Extension"
            if ("site", norm(name)) in matched:
                continue
            kind = "Extension"
        else:
            continue
        yield kind, name, str(path.parent)


def tree(repo):
    response = json.loads(subprocess.check_output([
        "gh", "api", f"repos/p1xel8ted/{repo}/git/trees/main?recursive=1"]))
    if response["truncated"]:
        raise ValueError("Incomplete GitHub tree")
    return [f["path"] for f in response["tree"] if f["type"] == "blob"]


def main():
    root = Path(__file__).parent
    mods = json.loads((root / "_site/mods.json").read_text("utf8"))
    if not mods:
        raise ValueError("Build the public catalogue first")
    lines = ["# GitHub source inventory", "",
             "These public source folders have no matching entry in the public Nexus catalogue.",
             "Some are experiments, development tools or older projects. A source folder alone",
             "doesn’t establish that a mod has a working download. Archived projects are marked separately.", "",
             "The inventory covers C# projects and Vortex extensions in the three game mod repositories.",
             "It compares game and project names with public listings and skips shared libraries.",
             "Regenerate it with `python website/source_inventory.py` after building the website.", ""]
    for repo in REPOS:
        entries = list(inventory(repo, tree(repo), mods))
        lines.extend([f"## {repo} ({len(entries)})", "", "Type | Project | Source folder", "---|---|---"])
        for kind, name, folder in entries:
            url = f"https://github.com/p1xel8ted/{repo}/tree/main/{quote(folder)}"
            lines.append(f"{kind} | {name} | [{folder}]({url})")
        lines.append("")
    (root / "github-sources.md").write_text("\n".join(lines), "utf8")


if __name__ == "__main__":
    main()
