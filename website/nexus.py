"""Build a small index of p1xel8ted's public Nexus listings. Downloads stay on Nexus."""
from collections import Counter
from html import escape, unescape
from http.client import HTTPException
import json
import re
import sys
from urllib.parse import urlsplit
from urllib.request import Request, urlopen

from registry import SOURCES, mod_key, steam_ids

MEMBER = 4404677
QUERY = """
query Portfolio($offset: Int!) {
  mods(filter: {uploaderId: {value: "4404677", op: EQUALS}},
       sort: [{createdAt: {direction: ASC}}], count: 50, offset: $offset) {
    totalCount
    nodes {
      uploader { memberId }
      game { domainName name }
      status adultContent gameId modId uid name summary version downloads endorsements updatedAt
      thumbnailLargeUrl pictureUrl
      modRequirements {
        nexusRequirements { nodes { gameId modId modName notes externalRequirement url } }
        dlcRequirements { gameExpansion { name } notes }
      }
    }
  }
}
"""


def fetch_page(offset):
    body = json.dumps({"query": QUERY, "variables": {"offset": offset}}).encode()
    req = Request("https://api.nexusmods.com/v2/graphql", data=body, headers={
        "Content-Type": "application/json", "Application-Name": "p1xel8ted.dev",
        "Application-Version": "1.0", "User-Agent": "p1xel8ted.dev/1.0",
    })
    with urlopen(req, timeout=15) as response:
        result = json.load(response)
    if result.get("errors"):
        raise ValueError(result["errors"][0]["message"])
    return result["data"]["mods"]


def image(url):
    parsed = urlsplit(url or "")
    if parsed.scheme == "https" and parsed.netloc in ("images.nexusmods.com", "staticdelivery.nexusmods.com"):
        return url
    return ""


def listing(row):
    game = row["game"]
    domain = game["domainName"]
    if not re.fullmatch(r"[a-z0-9-]+", domain) or not isinstance(row["modId"], int):
        raise ValueError("Unexpected Nexus game or mod ID")
    requirements = row.get("modRequirements") or {}
    nexus = (requirements.get("nexusRequirements") or {}).get("nodes") or []
    dlcs = requirements.get("dlcRequirements") or []
    required = []
    urls = {}
    for req in nexus:
        same_game = not req["externalRequirement"] and req["gameId"] == str(row["gameId"])
        target = int(req["modId"]) if same_game and req["modId"] else None
        url = req.get("url") or ""
        if req["externalRequirement"] and req["modName"] and re.fullmatch(r"https://[a-zA-Z0-9.-]+/[^\s\\]*", url):
            urls[unescape(req["modName"])] = url
        required.append((req["modName"], req["notes"], target))
    required += [(r["gameExpansion"]["name"], r["notes"], None) for r in dlcs]
    # More Jewelry declares this hard dependency in Plugin.cs and its README.
    if domain == "sunhaven" and row["modId"] == 224 and not any(r[2] == 31 for r in required):
        required.append(("Keep Alive", "", 31))
    return {
        "game": game["name"], "domain": domain, "id": row["modId"], "uid": row["uid"],
        "name": unescape(row["name"]),
        "summary": unescape(row["summary"] or "").strip(), "version": row["version"],
        "downloads": row["downloads"], "endorsements": row["endorsements"], "updated": row["updatedAt"],
        "thumbnail": image(row["thumbnailLargeUrl"]), "picture": image(row["pictureUrl"]),
        "requirements": [[unescape(name), unescape(notes or ""), target] for name, notes, target in required if name],
        **({"requirementUrls": urls} if urls else {}),
    }


def catalog():
    mods = []
    seen = set()
    total = None
    while total is None or len(seen) < total:
        page = fetch_page(len(seen))
        if total is None:
            total = page["totalCount"]
        if total != page["totalCount"] or not page["nodes"]:
            raise ValueError("Incomplete Nexus result")
        for row in page["nodes"]:
            key = (row["game"]["domainName"], row["modId"])
            if key in seen or row["uploader"]["memberId"] != MEMBER:
                raise ValueError("Unexpected owner or repeated Nexus listing")
            seen.add(key)
            if row["status"] == "published" and row["adultContent"] is False:
                mods.append(listing(row))
    return mods


def build_mods(output, games, descriptions=None):
    """A Nexus outage must not block a fix release. Keep the last public index when available."""
    try:
        mods = catalog()
    except (OSError, HTTPException, ValueError, TypeError, KeyError) as error:
        print(f"::warning::Nexus refresh failed: {error}", file=sys.stderr)
        try:
            with urlopen("https://www.p1xel8ted.dev/UltrawideFixes/mods.json", timeout=10) as response:
                mods = json.load(response)
            if not isinstance(mods, list) or not all(isinstance(m, dict) and
                    re.fullmatch(r"[a-z0-9-]+", m.get("domain", "")) and isinstance(m.get("game"), str)
                    and type(m.get("id")) is int
                    for m in mods):
                raise ValueError("Invalid previous mod list")
        except (OSError, HTTPException, ValueError, TypeError):
            mods = []
        # A stale listing must not authorise publication of new private content.
        descriptions = None
    for mod in mods:
        mod.pop("hasDescription", None)
    if descriptions is not None:
        from descriptions import write_descriptions
        write_descriptions(output, mods, descriptions)
    steam = steam_ids(games)
    by_name = {g["name"]: g["steam"] for g in games if g.get("steam")}
    # Only hide a listing while the collection has a downloadable GitHub fix.
    fixes = {
        g["nexusMod"]: g.get("page", g["tag"]) for g in games
        if g.get("nexusMod") and g.get("packages") and not g.get("retired") and not g.get("external")
    }
    for mod in mods:
        mod["steam"] = steam.get(mod["domain"], by_name.get(mod["game"]))
        target = SOURCES["listings"].get(mod_key(mod), {})
        hub = steam.get(target.get("gameDomain")) or target.get("steam")
        mod.pop("hub", None)
        if hub:
            mod["hub"] = str(hub)
        mod.pop("ultrawidePage", None)  # Recheck even when reusing a cached index.
        page = fixes.get(mod_key(mod))
        if page:
            mod["ultrawidePage"] = page
    (output / "mods.json").write_text(json.dumps(mods, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
    print(f"Included {len(mods)} public Nexus mods")
    return mods


def render_mod_menu(page, mods):
    counts = Counter((mod["domain"], mod["game"]) for mod in mods if not mod.get("ultrawidePage"))
    links = [f'<a href="/mods/?game={domain}" target="_self">{escape(name)} <span>{count}</span></a>'
             for (domain, name), count in counts.most_common(5)]
    return page.replace("<!-- mod shortcuts -->", "\n              ".join(links))
