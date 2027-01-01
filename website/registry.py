"""Join public distribution pages without changing their account or release IDs."""
import argparse
import json
from pathlib import Path
import re
from urllib.parse import quote

from readme import REPOSITORY

OWNER = REPOSITORY.split("/")[0]
SOURCES = json.loads(Path(__file__).with_name("project-sources.json").read_bytes())
NEXUS = "https://www.nexusmods.com"
SITE = "https://www.p1xel8ted.dev"


def mod_key(mod):
    return f'{mod["domain"]}/{mod["id"]}'


def external_key(game):
    match = re.fullmatch(r"https://www\.nexusmods\.com/([a-z0-9-]+)/mods/([1-9][0-9]*)/?", game.get("external", ""))
    return "/".join(match.groups()) if match else None


def steam_ids(games):
    """Join by Nexus domain even when the Steam and Nexus titles differ."""
    ids = {key: value["steam"] for key, value in SOURCES["domains"].items() if "steam" in value}
    for game in games:
        key = game.get("nexusMod") or external_key(game)
        if key and game.get("steam"):
            domain = key.split("/")[0]
            if ids.setdefault(domain, game["steam"]) != game["steam"]:
                raise ValueError(f"Conflicting Steam IDs for {domain}")
    return ids


def packages(game, release):
    result = []
    for asset in release["assets"]:
        if asset["id"] not in game["packages"]:
            continue
        name = asset["name"]
        # A single tag can contain different versions for different platforms.
        versions = re.findall(r"[_-]v?(\d+(?:\.\d+)+)(?=[_.-])", name)
        result.append(dict(id=asset["id"], name=name, version=versions[0] if len(versions) == 1 else None))
    if sorted(a["id"] for a in result) != game["packages"]:
        raise ValueError(f'Package mismatch for {game["tag"]}')
    return result


def requirements(mod, pages):
    results = []
    for name, notes, number in mod.get("requirements", []):
        req = dict(name=name, notes=notes)
        if number:
            key = f'mod:{mod["domain"]}/{number}'
            req["url"] = f'{NEXUS}/{mod["domain"]}/mods/{number}'
            if key in pages:
                req["page"] = key
                req["project"] = pages[key]["project"]
        elif name in mod.get("requirementUrls", {}):
            req["url"] = mod["requirementUrls"][name]
        results.append(req)
    return results


def build_registry(games, library, releases, mods):
    """Inputs have already passed the release guard and public Nexus listing checks."""
    projects, pages, aliases = {}, {}, {}
    catalog = {g.get("page", g["tag"]): g for g in games}
    if len(catalog) != len(games) or catalog.keys() != {item["page"] for item in library}:
        raise ValueError("Fix pages do not match the verified catalog")
    for item in library:
        page = item["page"]
        game = catalog[page]
        tag = game["tag"]
        key = "fix:" + page
        if page in pages:
            raise ValueError(f"Duplicate fix page {page}")
        if game.get("nexusMod"):
            if game["nexusMod"] in aliases:
                raise ValueError("Duplicate Nexus mapping")
            aliases[game["nexusMod"]] = key
        projects[key] = dict(kind="fix", name=game["name"], game=game["name"], steam=game.get("steam"),
                             engine=game["engine"], loader=game["loader"], repository=REPOSITORY,
                             status="retired" if game.get("retired") else "external" if game.get("external") else "listed",
                             pages=[page])
        pages[page] = dict(project=key, name=item["name"], updated=item["updated"],
                           url=f"{SITE}/#game/{page}", tag=tag,
                           release=f"https://github.com/{REPOSITORY}/releases/tag/{tag}",
                           description=f"/UltrawideFixes/releases/{page}.js",
                           packages=packages(game, releases[tag]))
        if game.get("external"):
            pages[page]["external"] = game["external"]

    steam = steam_ids(games)
    domains = {m["domain"]: m["game"] for m in mods}
    for mod in mods:
        ref = mod_key(mod)
        page = "mod:" + ref
        if page in pages:
            raise ValueError(f"Duplicate mod page {page}")
        domain = mod["domain"]
        key = aliases.get(ref, page)
        if mod.get("ultrawidePage") and key != "fix:" + mod["ultrawidePage"]:
            raise ValueError(f"Incorrect collection link for {ref}")
        if key == page:
            source = {**SOURCES["domains"].get(domain, {}), **SOURCES["listings"].get(ref, {})}
            target = source.get("gameDomain", domain)
            game = source.get("game") or (domains.get(target) if target != "site" else None)
            repo = source.get("repository")
            projects[key] = dict(kind="tool" if domain == "site" else "mod", name=mod["name"],
                                 game=game, steam=steam.get(target) or source.get("steam") or mod.get("steam"),
                                 engine=source.get("engine"), loader=source.get("loader"),
                                 repository=f"{OWNER}/{repo}" if repo else None,
                                 status=source.get("status", "listed"), pages=[])
        projects[key]["pages"].append(page)
        pages[page] = dict(project=key, name=mod["name"], game=mod["game"], updated=mod["updated"],
                           url=f"{SITE}/mods/?mod={quote(ref, safe='')}",
                           nexus=f'{NEXUS}/{domain}/mods/{mod["id"]}', uid=mod.get("uid"),
                           version=mod.get("version"), listed=not bool(mod.get("ultrawidePage")),
                           description=f"/UltrawideFixes/descriptions/{ref}.json" if mod.get("hasDescription") else None)

    for mod in mods:
        pages["mod:" + mod_key(mod)]["requirements"] = requirements(mod, pages)
    for page, game in catalog.items():
        target = external_key(game)
        if target and "mod:" + target in pages:
            pages[page]["downloadPage"] = "mod:" + target

    for repo, tool in SOURCES["tools"].items():
        projects["tool:" + repo] = dict(kind="tool", name=tool["name"], repository=f"{OWNER}/{repo}",
                                        status="listed", pages=[])
    return dict(schemaVersion=1, projects=projects, pages=pages)


def follow_pages(registry):
    """Project only the public fields the account menu needs."""
    return [dict(page=page, **{k: item[k] for k in ("name", "game", "updated") if k in item})
            for page, item in registry["pages"].items()]


def lookup(registry, identifier):
    """Resolve a project or distribution page and include its direct dependants."""
    pages = registry["pages"]
    key = pages[identifier]["project"] if identifier in pages else identifier
    project = registry["projects"][key]
    dependants = sorted({p["project"] for p in pages.values()
                         if any(r.get("project") == key for r in p.get("requirements", []))})
    return dict(id=key, **project, distributions={page: pages[page] for page in project["pages"]},
                requiredBy=dependants)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Look up a built project by ID, page ID or Steam app ID.")
    parser.add_argument("identifier")
    parser.add_argument("--registry", type=Path, default=Path(__file__).parent / "_site/project-registry.json")
    args = parser.parse_args()
    try:
        data = json.loads(args.registry.read_bytes())
        if args.identifier.isdecimal():
            result = {k: v["name"] for k, v in data["projects"].items() if v.get("steam") == int(args.identifier)}
            if not result:
                parser.error("No projects for this Steam app ID")
        else:
            result = lookup(data, args.identifier)
    except FileNotFoundError:
        parser.error("Build the website first or supply --registry PATH")
    except KeyError:
        parser.error("Unknown project or page ID")
    print(json.dumps(result, ensure_ascii=False, indent=2))
