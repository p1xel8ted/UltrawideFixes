"""Build The Ultra-Wide Collection from the tracked catalog and public GitHub releases."""

import argparse
from collections import Counter
import html as html_text
from http.client import HTTPException
from io import BytesIO
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from urllib.parse import quote, urlencode
from urllib.request import urlopen

from downloads import read_history, total_downloads, validate_history, write_badges
from nexus import build_mods, render_mod_menu
from projects import pinned_projects, render_projects
from readme import REPOSITORY, render_readme
from registry import build_registry, follow_pages
from release_html import render_release

HERE = Path(__file__).resolve().parent
CATALOG = HERE / "games.json"
HISTORY = HERE / "downloads.json"
README = HERE.parent / "README.md"
STEAM = "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/"
FIELDS = ("name", "tag", "page", "engine", "loader", "steam", "cover", "hero", "artwork", "retired", "external", "nexusMod", "packages")
REACTIONS = ("+1", "heart", "hooray", "rocket", "eyes", "laugh", "confused", "-1")


class PendingRelease(ValueError):
    """The public assets and the reviewed catalog have not caught up with each other."""


def read_json(path):
    return json.loads(path.read_bytes())


def configure_requests(page):
    api = os.getenv("REQUESTS_API", "").rstrip("/")
    key = os.getenv("TURNSTILE_SITE_KEY", "")
    if not api and not key:
        return page
    if not re.fullmatch(r"https://[a-z0-9.-]+\.workers\.dev|http://127\.0\.0\.1:8787", api):
        raise ValueError("Set REQUESTS_API to the Worker origin")
    if not re.fullmatch(r"[a-zA-Z0-9_-]{10,100}", key):
        raise ValueError("Set TURNSTILE_SITE_KEY to the public widget key")
    client = os.getenv("UW_LOGIN_CLIENT_ID", "")
    if client and not re.fullmatch(r"[A-Za-z0-9_-]{10,100}", client):
        raise ValueError("Set UW_LOGIN_CLIENT_ID to the public GitHub App client ID")
    login = f' data-client="{client}"' if client else ""
    page = page.replace('id="requestPanel"', f'id="requestPanel" data-api="{api}" data-sitekey="{key}"')
    return page.replace('id="accountButton"', f'id="accountButton" data-api="{api}"{login}')


def catalog_text(games):
    rows = [
        json.dumps({k: game[k] for k in FIELDS if k in game}, ensure_ascii=False)
        for game in sorted(games, key=lambda g: g["name"].casefold())
    ]
    return "[\n  " + ",\n  ".join(rows) + "\n]\n"


def validate(games):
    names = set()
    pages = set()
    nexus_mods = set()
    if not games:
        raise ValueError("Empty game list")
    for g in games:
        if set(g) - set(FIELDS):
            raise ValueError(f"Unknown fields: {set(g) - set(FIELDS)}")
        for key in ("name", "tag", "engine", "loader", "retired", "cover", "page", "external"):
            if key in ("retired", "cover", "page", "external") and key not in g:
                continue
            value = g.get(key)
            if not isinstance(value, str) or not value.strip() or not value.isprintable():
                raise ValueError(f"Missing or invalid {key} in {g.get('name')}")
        name = g["name"]
        if name.casefold() in names:
            raise ValueError(f"Duplicate game: {name}")
        names.add(name.casefold())
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]*", g["tag"]):
            raise ValueError(f"Invalid release tag for {name}")
        page = g.get("page", g["tag"])
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}", page):
            raise ValueError(f"Invalid game page for {name}")
        if page.casefold() in pages:
            raise ValueError(f"Duplicate game page {page}. Set a distinct page for games sharing a tag.")
        pages.add(page.casefold())
        if "external" in g and not re.fullmatch(r"https://www\.nexusmods\.com/[a-z0-9]+/mods/\d+", g["external"]):
            raise ValueError(f"Invalid external download for {name}")
        if "nexusMod" in g:
            mod = g["nexusMod"]
            if not isinstance(mod, str) or not re.fullmatch(r"[a-z0-9-]+/[1-9][0-9]*", mod):
                raise ValueError(f"Invalid Nexus mod for {name}")
            if mod in nexus_mods:
                raise ValueError(f"Duplicate Nexus mod: {mod}")
            nexus_mods.add(mod)
        if "steam" in g and (type(g["steam"]) is not int or g["steam"] <= 0):
            raise ValueError(f"Invalid Steam App ID for {name}")
        if "cover" in g and not g["cover"].startswith("https://"):
            raise ValueError(f"Use an HTTPS cover for {name}")
        if "hero" in g and (type(g["hero"]) is not bool or not g.get("steam")):
            raise ValueError(f"Banner needs a Steam App ID for {name}")
        if "artwork" in g and type(g["artwork"]) is not bool:
            raise ValueError(f"Invalid artwork setting for {name}")
        ids = g["packages"]
        if not isinstance(ids, list) or any(type(i) is not int or i <= 0 for i in ids) or ids != sorted(set(ids)):
            raise ValueError(f"Invalid current package IDs for {name}")


def github_pages(endpoint, **params):
    query = urlencode({"per_page": 100, **params})
    command = ["gh", "api", "--hostname", "github.com", "--paginate", "--slurp"]
    if endpoint == "releases":
        command += ["-H", "Accept: application/vnd.github.full+json"]
    command.append(f"repos/{REPOSITORY}/{endpoint}?{query}")
    data = json.loads(subprocess.check_output(command, timeout=120))
    return [row for page in data for row in page]


def game_requests():
    try:
        return build_requests(github_pages("issues", state="open", labels="request"))
    except (OSError, subprocess.SubprocessError, ValueError, TypeError, KeyError) as exc:
        # A failed lookup shouldn't delay a release. Distinguish it from an empty list.
        print(f"::warning::Could not read game requests ({type(exc).__name__}).", file=sys.stderr)
        return None


def build_requests(issues):
    requests = []
    for issue in issues:
        if "pull_request" in issue or issue["state"] != "open":
            continue
        labels = {label["name"].casefold() for label in issue["labels"]}
        if "request" not in labels:
            continue
        status = "Requested"
        if labels & {"declined", "wontfix", "unable to fix"}:
            status = "Declined"
        elif "in progress" in labels:
            status = "In progress"
        elif "planned" in labels:
            status = "Planned"

        number = issue["number"]
        title = issue["title"].strip()
        name = re.sub(r"^\[game request\]\s*", "", title, flags=re.I)
        if name == title:
            # Earlier requests used "[Game] Request" or "Game fix request".
            legacy = re.fullmatch(r"\[(.+)\]\s+(?:request|feature suggestion)", title, re.I)
            name = legacy[1] if legacy else re.sub(r"\s+fix request$", "", title, flags=re.I)
        requests.append(dict(number=number, name=name.strip() or f"Request #{number}",
                             votes=issue["reactions"]["+1"], status=status))
    return sorted(requests, key=lambda r: (-r["votes"], r["number"]))


def releases():
    rows = github_pages("releases")
    for row in rows:
        if len(row["assets"]) >= 30:
            # Older games can have more archives than fit in an embedded page.
            row["assets"] = github_pages(f"releases/{row['id']}/assets")
    return rows


def public_releases(rows):
    result = {}
    for row in rows:
        if row["draft"] or row["prerelease"]:
            continue
        tag = row["tag_name"]
        if tag in result:
            raise ValueError(f"Duplicate release tag: {tag}")
        result[tag] = row
    return result


def steam_hero_url(app_id):
    return f"{STEAM}{app_id}/library_hero.jpg"


def has_steam_hero(app_id):
    """Check the wide artwork once on the release machine. Pages builds read the saved choice."""
    try:
        from PIL import Image
    except ImportError:
        print(f"Skipping Steam background for {app_id}: Pillow is not installed", file=sys.stderr)
        return False

    try:
        limit = 5 * 1024 * 1024
        with urlopen(steam_hero_url(app_id), timeout=5) as response:
            data = response.read(limit + 1)
        if len(data) > limit:
            raise ValueError("image exceeds 5 MiB")
        with Image.open(BytesIO(data), formats=["JPEG"]) as image:
            width, height = image.size
            if not (1600 <= width <= 4096 and height >= 500 and 2.8 <= width / height <= 3.4):
                raise ValueError(f"unsuitable size {width}x{height}")
            image.load()
    except (OSError, HTTPException, ValueError, SyntaxError, Image.DecompressionBombError) as exc:
        print(f"Skipping Steam background for {app_id}: {exc}", file=sys.stderr)
        return False
    return True


def github_reactions(row):
    counts = row.get("reactions") or {}
    return {key: counts[key] for key in REACTIONS if counts.get(key, 0) > 0}


def build_catalog(games, rows, history=None):
    validate(games)
    by_tag = public_releases(rows)
    tags = {g["tag"] for g in games}
    if history is None:
        history = {}
    validate_history(history, tags)
    if tags != by_tag.keys():
        raise PendingRelease(f"Missing catalog entries: {sorted(by_tag.keys() - tags)}. "
                             f"Missing public releases: {sorted(tags - by_tag.keys())}")
    result = []
    for g in games:
        tag = g["tag"]
        row = by_tag[tag]
        record = history.get(tag, {})
        assets = row["assets"]
        current = [a for a in assets if a["name"].startswith("01.")]
        if (sorted(a["id"] for a in current) != g["packages"]
                or any(a["state"] != "uploaded" for a in assets)):
            raise PendingRelease(f"{tag}: waiting for verified package IDs. Run sync after verification.")
        steam = f"{STEAM}{g['steam']}/" if "steam" in g else ""
        retired = g.get("retired")
        artwork = g.get("artwork", True)
        entry = dict(
            hub=str(g.get("steam") or g.get("page", tag)),
            name=g["name"], tag=tag, page=g.get("page", tag), engine=g["engine"], loader=g["loader"],
            downloads=total_downloads(assets, record),
            approximate=record.get("approximate", False),
            updated=max((a["created_at"] for a in current), default=row["published_at"]),
            cover=g.get("cover", steam + "header.jpg" if steam else "") if artwork else "",
            hero=steam_hero_url(g["steam"]) if artwork and g.get("hero") else "",
            retired=bool(retired),
        )
        reactions = github_reactions(row)
        if reactions:
            entry["reactions"] = reactions
        result.append(entry)
    return result


def latest_changes(notes):
    """Read only the first change list from the rendered release, as plain text."""
    section = notes.partition('id="release-changes">')[2]
    section = re.split(r"<h[12]\b", section, maxsplit=1)[0]
    bullets = re.search(r"<ul>(.*?)</ul>", section, re.S)
    if not bullets:
        return []
    lines = re.findall(r"<li>(.*?)</li>", bullets[1], re.S)
    return [" ".join(html_text.unescape(re.sub("<[^>]+>", "", line)).split()) for line in lines[:3]]


def write_game_pages(output, games, rows):
    # Only the selected game loads its release. Classic scripts also work from file:// previews.
    folder = output / "releases"
    changes = {}
    folder.mkdir(exist_ok=True)
    by_tag = public_releases(rows)
    tag_counts = Counter(game["tag"] for game in games)
    for game in games:
        tag = game["tag"]
        page = game.get("page", tag)
        row = by_tag[tag]
        body = row.get("body") or ""
        rendered = row.get("body_html") or ""
        if body.strip() and not rendered.strip():
            raise ValueError(f"Missing rendered GitHub release for {tag}")
        notes = render_release(rendered, tag, artwork=game.get("artwork", True), body=body)
        changes[page] = latest_changes(notes)
        files = []
        if not game.get("retired"):
            for asset in row["assets"]:
                if asset["id"] in game["packages"] and asset["name"].startswith("01."):
                    filename = asset["name"]
                    url = f"https://github.com/{REPOSITORY}/releases/download/{tag}/{quote(filename, safe='')}"
                    files.append(dict(name=filename, url=url))
        archive = []
        if files and tag_counts[tag] == 1 and not game.get("external"):
            for asset in row["assets"]:
                name = asset["name"]
                if asset.get("state") == "uploaded" and re.fullmatch(r"999\.[^/\\]+\.(?:zip|7z)", name, re.I):
                    url = f"https://github.com/{REPOSITORY}/releases/download/{tag}/{quote(name, safe='')}"
                    archive.append(dict(name=name, url=url, uploaded=asset["created_at"]))
            archive.sort(key=lambda a: a["uploaded"], reverse=True)
        detail = dict(notes=notes, files=files, archive=archive, reactions=github_reactions(row),
                      external=game.get("external", ""), retired=game.get("retired", ""))
        data = json.dumps(detail, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
        (folder / f"{page}.js").write_text(f"document.currentScript.release = {data};\n", encoding="utf-8")
    # The Worker checks new reactions against the published games, including shared-tag aliases.
    (output / "feed-changes.json").write_text(json.dumps(changes, ensure_ascii=False), encoding="utf-8")
    pages = [game.get("page", game["tag"]) for game in games]
    (output / "reaction-pages.json").write_text(json.dumps(pages) + "\n", encoding="utf-8")
    releases_by_page = {g.get("page", g["tag"]): by_tag[g["tag"]]["id"] for g in games}
    (output / "reaction-releases.json").write_text(json.dumps(releases_by_page) + "\n", encoding="utf-8")


def sync_release(games, rows, run, *, name=None, engine=None, loader=None, steam=None, cover=None):
    """Use only the public fields of the release guard's local evidence."""
    state = read_json(run / "expected.json")
    plan = read_json(run / "plan.json")
    tag = state["tag"]
    row = public_releases(rows)[tag]
    assets = {a["name"]: a["id"] for a in row["assets"]}
    current = {n: i for n, i in assets.items() if n.startswith("01.")}
    receipt = read_json(run / "verified.json")
    if receipt != dict(tag=tag, id=row["id"], packages=current):
        raise ValueError(f"{tag}: no matching verification receipt for these packages")
    if (row["id"] != state["id"] or assets != state["assets"] or not current
            or current.keys() != plan.keys() or (row["body"] or "") != state["body"]):
        raise ValueError(f"{tag}: release has changed or the guard plan is incomplete")
    matched = [g for g in games if g["tag"] == tag]
    first_release = not matched
    if first_release:
        game = dict(name=name or row["name"], tag=tag, engine=engine, loader=loader)
        games.append(game)
        matched.append(game)
        # Only infer IDs from the published header, never a fuzzy store search.
        header = (row["body"] or "").split("####", 1)[0]
        art = re.search(r'https://shared\.(?:akamai|fastly)\.steamstatic\.com/store_item_assets/steam/apps/(\d+)/[^\s")]*header[^\s")]*\.jpg', header)
        if art and (steam is None or steam == int(art[1])) and not cover:
            steam = int(art[1])
            if art[0] != f"{STEAM}{steam}/header.jpg":
                cover = art[0]
    elif name and (len(matched) != 1 or matched[0]["name"] != name):
        raise ValueError("Edit game names in games.json explicitly")
    if len(matched) > 1 and (steam or cover):
        raise ValueError("Edit each game's artwork separately for a shared tag")
    for game in matched:
        if steam and steam != game.get("steam"):
            game.pop("cover", None)
        for key, value in dict(engine=engine, loader=loader, steam=steam, cover=cover).items():
            if value is not None:
                game[key] = value
        game["packages"] = sorted(current.values())
    validate(games)
    if first_release and steam and has_steam_hero(steam):
        matched[0]["hero"] = True
        print(f"Added {tag} to the header backgrounds")
    return tag


def write_changed(path, text):
    previous = path.read_bytes()
    newline = "\r\n" if b"\r\n" in previous else "\n"
    updated = text.replace("\r\n", "\n").replace("\n", newline).encode("utf-8")
    if previous != updated:
        path.write_bytes(updated)
        print("Updated", path.name)


def render_detail(page, kind):
    template = (HERE / "detail.html").read_text(encoding="utf-8")
    template = re.sub(
        r"<!-- (fixes|mods) -->\n(.*?)<!-- /\1 -->\n",
        lambda match: match[2] if match[1] == kind else "",
        template, flags=re.S,
    )
    account = (HERE / "account.html").read_text(encoding="utf-8")
    page = page.replace("    <!-- account dialog -->\n", account)
    return page.replace("    <!-- detail page -->\n", template)


def build_management(output):
    # Same admin client, but the site copy accepts only the existing GitHub session.
    api = os.getenv("REQUESTS_API", "").rstrip("/")
    if not api or not os.getenv("UW_LOGIN_CLIENT_ID"):
        return
    source = HERE / "worker" / "admin"
    target = output / "manage"
    target.mkdir(exist_ok=True)
    for name in ("moderation.js", "maintenance.js", "inbox.js", "priority.js", "roadmap.js", "moderation.css"):
        shutil.copyfile(source / name, target / name)
    html = (source / "index.html").read_text(encoding="utf-8")
    client = os.environ["UW_LOGIN_CLIENT_ID"]
    html = html.replace("<body>", f'<body data-api="{api}" data-client="{client}">')
    html = html.replace("Continue with GitHub</a>", "Continue with GitHub</a>"
                        "<p>Remember this dashboard on this browser for 30 days. Sign out on shared devices.</p>")
    html = re.sub(r'<!-- token only -->.*?<!-- /token only -->', '', html, flags=re.S)
    policy = f"default-src 'none'; script-src 'self'; style-src 'self'; connect-src {api}; img-src blob:; base-uri 'none'; form-action 'none'"
    html = html.replace("<head>", f'<head>\n    <meta http-equiv="Content-Security-Policy" content="{policy}" />')
    (target / "index.html").write_text(html, encoding="utf-8")


def issue_targets(registry, mods):
    targets = {}
    for key, page in registry["pages"].items():
        if ("nexus" in page) != mods:
            continue
        project = registry["projects"][page["project"]]
        # The Roots of Pacha extension has no known source repo. Use the other extensions' tracker.
        repo = project["repository"] or "p1xel8ted/Game-Mods"
        versions = sorted({p["version"] for p in page.get("packages", []) if p["version"]})
        targets[key] = [repo, page.get("version") or " / ".join(versions)]
    return targets


def starter_collections(registry):
    # Explicit picks in reading order. Dependency packs come from the planner.
    picks = {
        "graveyardkeeper": ([41, 52, 43], "Save anywhere, get daily reminders and move New Game below your saves."),
        "sunhaven": ([7, 199], "Resize the interface and switch tools automatically as you aim."),
        "cultofthelamb": ([15, 64], "Give followers new names and open menus with keyboard shortcuts."),
        "moonlighter": ([27, 28], "Carry larger stacks and track the loot you need for quests."),
    }
    result = {}
    for domain, (ids, summary) in picks.items():
        pages = [registry["pages"].get(f"mod:{domain}/{i}") for i in ids]
        if not all(page and page.get("listed") for page in pages):
            continue
        projects = [registry["projects"][page["project"]] for page in pages]
        if not all(p["kind"] == "mod" and p["status"] == "listed" for p in projects):
            continue
        result[domain] = dict(ids=ids, summary=summary, steam=projects[0]["steam"])
    return result


def build_details(output, registry=None):
    # Both homepage loaders adopt the page body and load a single classic script.
    # Include the shared code at build time so local previews work over file: too.
    shared = (HERE / "detail.js").read_text(encoding="utf-8")
    preferences = (HERE / "public" / "preferences.js").read_text(encoding="utf-8")
    starters = starter_collections(registry) if registry else {}
    hubs = {v["steam"]: domain for domain, v in starters.items() if v["steam"]}
    preferences = preferences.replace('"__STARTER_HUBS__"', json.dumps(hubs))
    # Standalone game hubs have no account button to carry the public API origin.
    api = os.getenv("REQUESTS_API", "").rstrip("/")
    preferences = preferences.replace('"__ACCOUNT_API__"', json.dumps(api))
    preferences = preferences.replace('"__HUB_CLIENT__"', json.dumps(os.getenv("UW_LOGIN_CLIENT_ID", "")))
    (output / "preferences.js").write_text(preferences, encoding="utf-8")
    shared += "\n" + preferences
    shared += "\n" + (HERE / "reactions.js").read_text(encoding="utf-8")
    shared += "\n" + (HERE / "guide.js").read_text(encoding="utf-8")
    shared += "\n" + (HERE / "personal.js").read_text(encoding="utf-8")
    for kind, html, script in (("fixes", "index.html", "library.js"), ("mods", "mods.html", "mods.js")):
        page = (output / html).read_text(encoding="utf-8")
        code = (output / script).read_text(encoding="utf-8")
        if kind == "mods":
            code = (HERE / "my-library.js").read_text(encoding="utf-8") + "\n" + code
            code = (HERE / "community.js").read_text(encoding="utf-8") + "\n" + code
            code = "const starterPicks = " + json.dumps(starters) + ";\n" + code
            plan = (HERE / "install.js").read_text(encoding="utf-8")
            paths = (HERE / "worker/src/dependencies.js").read_text(encoding="utf-8")
            plan = paths.replace("export function dependencyPaths", "function dependencyPaths") + "\n" + plan
            code = (output / "checklist.js").read_text(encoding="utf-8") + "\n" + plan + "\n" + code
        write_changed(output / html, configure_requests(render_detail(page, kind)))
        targets = issue_targets(registry, kind == "mods") if registry else {}
        routing = "const issueTargets = " + json.dumps(targets, separators=(",", ":")) + ";"
        guide = {}
        for key in targets:
            page_info = registry["pages"][key]
            project = registry["projects"][page_info["project"]]
            guide[key] = {k: project.get(k) for k in ("engine", "loader", "status")}
            if page_info.get("downloadPage"):
                guide[key]["redirect"] = registry["pages"][page_info["downloadPage"]]["url"]
        routing += "\nconst guideInfo = " + json.dumps(guide, separators=(",", ":")) + ";"
        write_changed(output / script, shared + "\n" + routing + "\n" + code)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("readme", help="Update the README using only games.json")
    sync = commands.add_parser("sync", help="Record a guard-verified release and regenerate the README")
    sync.add_argument("--run", required=True, type=Path)
    for key in ("name", "engine", "loader", "cover"):
        sync.add_argument("--" + key)
    sync.add_argument("--steam", type=int)
    build = commands.add_parser("build", help="Check the README and build the public site")
    build.add_argument("--output", type=Path, default=HERE / "_site")
    build.add_argument("--descriptions", type=Path, help="Local checkout of the mod description repository")
    build.add_argument("--defer-pending", action="store_true", help="Skip an early release event")
    args = parser.parse_args()
    games = read_json(CATALOG)
    validate(games)
    if args.action == "sync":
        rows = releases()
        tag = sync_release(games, rows, args.run, name=args.name, engine=args.engine, loader=args.loader,
                           steam=args.steam, cover=args.cover)
        # Other games may be releasing concurrently. Only sync the requested tag.
        build_catalog([g for g in games if g["tag"] == tag], [r for r in rows if r["tag_name"] == tag])
    original = README.read_text(encoding="utf-8")
    rendered = render_readme(original, games)
    if args.action != "build":
        write_changed(CATALOG, catalog_text(games))
        write_changed(README, rendered)
        return
    if original != rendered:
        raise ValueError("Stale README game index. Run python website/generate.py readme")
    try:
        rows = releases()
        library = build_catalog(games, rows, read_history(HISTORY))
    except PendingRelease as exc:
        if not args.defer_pending:
            raise
        print(f"Deferring until release sync: {exc}")
        return
    output = args.output
    if output.exists() and any(output.iterdir()):
        if not (output / "games.js").is_file() or output.resolve() == (HERE / "public").resolve():
            raise ValueError("Use a dedicated empty output directory")
    shutil.copytree(HERE / "public", output, dirs_exist_ok=True)
    write_game_pages(output, games, rows)
    write_badges(output, library)
    index = output / "index.html"
    page = render_projects(index.read_text(encoding="utf-8"), pinned_projects())
    mods = build_mods(output, games, args.descriptions)
    write_changed(index, render_mod_menu(page, mods))
    registry = build_registry(games, library, public_releases(rows), mods)
    from news import publish
    publish(output, registry, library, mods)
    # Public per-listing totals. Never combine GitHub and Nexus downloads.
    counts = {item["page"]: [item["downloads"], item.get("approximate", False)] for item in library}
    counts.update({f'mod:{mod["domain"]}/{mod["id"]}': [mod["downloads"], False] for mod in mods})
    (output / "download-counts.json").write_text(json.dumps(counts, separators=(",", ":")), encoding="utf-8")
    build_details(output, registry)
    build_management(output)
    from translate_site import build_packs
    build_packs(output)
    payload = json.dumps(registry, ensure_ascii=False, separators=(",", ":"))
    (output / "project-registry.json").write_text(payload + "\n", encoding="utf-8")
    print(f'Indexed {len(registry["projects"])} projects and {len(registry["pages"])} pages')
    following = json.dumps(follow_pages(registry), ensure_ascii=False, separators=(",", ":"))
    (output / "follow-pages.json").write_text(following + "\n", encoding="utf-8")
    (output / "requests.json").write_text(json.dumps(game_requests(), ensure_ascii=False) + "\n", encoding="utf-8")
    payload = json.dumps(library, ensure_ascii=False, separators=(",", ":"))
    (output / "games.js").write_text(f"const games = {payload};\n", encoding="utf-8")
    print(f"Built {len(library)} games, {len(set(g['tag'] for g in library))} public releases")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
