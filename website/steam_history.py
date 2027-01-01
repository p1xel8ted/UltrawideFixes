"""Collect public Steam update signals. No user library or ownership data is used."""
from concurrent.futures import ThreadPoolExecutor
from http.client import HTTPException
import json
from pathlib import Path
import re
import sys
import time
from urllib.request import Request, urlopen

DAY = 86400
SITE = "https://www.p1xel8ted.dev/UltrawideFixes/"
PATCH = re.compile(r"\b(?:hot\s*fix|micro\s*patch|patch(?:es)?|update|version|bug\s*fix(?:es)?|changelog)\b|\bv?\d+\.\d+", re.I)
PREVIEW = re.compile(r"\b(?:preview|beta|playtest|PBE|PTR|teaser|roadmap|upcoming|coming soon|coming to|sneak peek|planned|tomorrow|next week|experimental|public test|devlog|development update|community update|sale|wishlist)\b", re.I)


def get(url):
    request = Request(url, headers={"User-Agent": "p1xel8ted.dev/1.0 (game update monitor)"})
    with urlopen(request, timeout=10) as response:
        return json.load(response)


def updates(events, app, now):
    posts = {}
    for event in events:
        title = event.get("event_name") or ""
        kind = event["event_type"]
        when = int(event["rtime32_start_time"])
        if (str(event["appid"]) != app or not event.get("published") or event.get("hidden")
                or event.get("unlisted") or not 0 < when <= now or PREVIEW.search(title)
                or event.get("build_branch") not in ("public", "", None)):
            continue
        # Type 13 includes advance notices, but several games also publish their patches there.
        if kind != 14 and not (kind in (12, 13) and (PATCH.search(title) or event.get("build_id"))):
            continue
        if kind == 13 and not re.search(r"\d+\.\d+|\b(?:live|released|out now|available now)\b", title, re.I):
            continue
        gid = str(event["gid"])
        if gid.isdecimal():
            posts[gid] = [when, gid, title[:150]]
    return sorted(posts.values(), reverse=True)


def collect(app, previous, now):
    row = dict(previous)
    if now - row.get("newsAt", 0) >= DAY:
        try:
            url = f"https://store.steampowered.com/events/ajaxgetpartnereventspageable/?appid={app}&offset=0&count=100"
            payload = get(url)
            events = payload["events"]
            if payload.get("success") != 1 or not isinstance(events, list):
                raise ValueError()
            news = updates(events, app, now)
            earliest = min((e["rtime32_start_time"] for e in events), default=0)
            if len(events) >= 100:
                news.extend(post for post in row.get("posts", []) if post[0] < earliest)
            row.update(posts=news, newsAt=now, cutoff=earliest if len(events) >= 100 else 0)
        except (OSError, HTTPException, ValueError, TypeError, KeyError, AttributeError):
            pass
    if now - row.get("buildAt", 0) >= DAY:
        try:
            info = get("https://api.steamcmd.net/v1/info/" + app)["data"][app]
            public = info["depots"]["branches"]["public"]
            build, when = int(public["buildid"]), int(public["timeupdated"])
            if build > 0 and 0 < when <= now:
                seen = {i: t for t, i in row.get("builds", [])}
                seen[build] = when
                row.update(builds=sorted([[t, i] for i, t in seen.items()], reverse=True), buildAt=now)
        except (OSError, HTTPException, ValueError, TypeError, KeyError, AttributeError):
            pass
    return app, row


def main(root):
    path = root / "steam-history.json"
    registry = json.loads((root / "project-registry.json").read_bytes())
    apps = sorted({str(p["steam"]) for p in registry["projects"].values() if p.get("steam")})
    try:
        previous = json.loads(path.read_bytes()) if path.exists() else get(SITE + path.name)
    except (OSError, HTTPException, ValueError):
        previous = {}
    # Keep the last public snapshot available even if the refresh step times out.
    if not isinstance(previous, dict):
        previous = {}
    path.write_text(json.dumps(previous), encoding="utf-8")
    now = int(time.time())
    with ThreadPoolExecutor(max_workers=4) as pool:
        data = dict(pool.map(lambda app: collect(app, previous.get(app, {}), now), apps))
    for key in ("newsAt", "buildAt"):
        fresh = sum(now - r.get(key, 0) < DAY for r in data.values())
        print(f"{key}: {fresh}/{len(apps)} games refreshed")
    path.write_text(json.dumps(data, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
