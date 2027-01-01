"""Publish the latest dated release of each public listing."""
from datetime import datetime, timezone
from email.utils import format_datetime
from html import escape
from xml.etree import ElementTree as ET
import json

BASE = "https://www.p1xel8ted.dev/UltrawideFixes/whats-new/"
TITLE = "What’s new · p1xel8ted"
KINDS = {"fix": "Ultrawide fixes", "mod": "Game mods", "tool": "Tools"}
ATOM = "http://www.w3.org/2005/Atom"
LINKS = ('<link rel="alternate" type="application/rss+xml" title="RSS" href="' + BASE + 'rss.xml">'
         '<link rel="alternate" type="application/atom+xml" title="Atom" href="' + BASE + 'atom.xml">')


def entries(registry, library, mods, changes):
    art = {g["page"]: g.get("cover", "") for g in library}
    nexus = {f'mod:{m["domain"]}/{m["id"]}': m for m in mods}
    for key, page in registry["pages"].items():
        project = registry["projects"][page["project"]]
        if not page.get("updated") or project["status"] in ("retired", "deprecated"):
            continue
        game = project["game"] or ""
        hub = str(project["steam"] or (page["project"][4:] if project["kind"] == "fix" else "tools"))
        versions = sorted({p["version"] for p in page.get("packages", []) if p.get("version")})
        version = page.get("version") or " / ".join(versions)
        name = page["name"]
        if game and game.casefold() not in name.casefold():
            name = game + " · " + name
        mod = nexus.get(key, {})
        source = "Nexus Mods" if "nexus" in page else "GitHub"
        summary = mod.get("summary") or " · ".join(changes.get(key, [])[:2])
        stamp = page["updated"]
        yield dict(key=key, hub=hub, name=name, game=game, version=version, source=source,
                   title=" · ".join(filter(None, [name, version, source])), url=page["url"],
                   art=art.get(key) or mod.get("thumbnail"), kind=project["kind"], stamp=stamp,
                   date=datetime.fromisoformat(stamp.replace("Z", "+00:00")).astimezone(timezone.utc),
                   summary=summary, uid=BASE + "?listing=" + key + "&updated=" + stamp)


def feeds(root, rows):
    rss = ET.Element("rss", version="2.0")
    channel = ET.SubElement(rss, "channel")
    atom = ET.Element("feed", xmlns=ATOM)
    for node in (channel, atom):
        ET.SubElement(node, "title").text = TITLE
    ET.SubElement(channel, "link").text = BASE
    ET.SubElement(channel, "description").text = "Latest ultrawide fixes, game mods and tools"
    ET.SubElement(channel, "{" + ATOM + "}link", href=BASE+"rss.xml", rel="self", type="application/rss+xml")
    ET.SubElement(atom, "link", href=BASE+"atom.xml", rel="self")
    ET.SubElement(atom, "link", href=BASE)
    ET.SubElement(atom, "id").text = BASE
    ET.SubElement(atom, "updated").text = rows[0]["stamp"]
    ET.SubElement(ET.SubElement(atom, "author"), "name").text = "p1xel8ted"
    for r in rows:
        item = ET.SubElement(channel, "item")
        entry = ET.SubElement(atom, "entry")
        for node in (item, entry):
            ET.SubElement(node, "title").text = r["title"]
        ET.SubElement(item, "guid", isPermaLink="false").text = r["uid"]
        ET.SubElement(item, "link").text = r["url"]
        ET.SubElement(item, "pubDate").text = format_datetime(r["date"], usegmt=True)
        ET.SubElement(item, "description").text = escape(r["summary"] or KINDS[r["kind"]])
        ET.SubElement(entry, "id").text = r["uid"]
        ET.SubElement(entry, "link", href=r["url"])
        ET.SubElement(entry, "updated").text = r["stamp"]
        ET.SubElement(entry, "summary").text = r["summary"] or KINDS[r["kind"]]
    for name, node in [("rss", rss), ("atom", atom)]:
        ET.ElementTree(node).write(root / (name + ".xml"), encoding="utf-8", xml_declaration=True)


def article(row):
    r = {k: escape(str(v or "")) for k, v in row.items()}
    art = f'<img loading="lazy" alt="" src="{r["art"]}">' if r["art"] else ""
    return f'''<article data-kind="{r["kind"]}" data-hub="{r["hub"]}" data-page="{r["key"]}">
    <div class="newsArt">{art}</div><div><div class="newsMeta"><span>{KINDS[r["kind"]]}</span>
    <bdi>{r["source"]}</bdi><bdi>{r["version"]}</bdi></div>
    <h3><a href="{r["url"]}" translate="no">{r["name"]}</a></h3>
    <p>{r["summary"]}</p></div>
    <a class="gameLink" href="/games/{r["hub"]}/"><bdi>{r["game"]}</bdi> ↗</a></article>'''


def publish(output, registry, library, mods):
    root = output / "whats-new"
    root.mkdir(exist_ok=True)
    changes = json.loads((output / "feed-changes.json").read_text(encoding="utf8"))
    rows = sorted(entries(registry, library, mods, changes), key=lambda r: (-r["date"].timestamp(), r["key"]))
    if not rows:
        raise ValueError("Missing dated listings")
    feeds(root, rows)
    days = {}
    for row in rows:
        days.setdefault(row["stamp"][:10], []).append(article(row))
    stream = "".join(f'<section><h2><time datetime="{day}T00:00:00Z">{day}</time></h2>{"".join(items)}</section>'
                     for day, items in days.items())
    index = root / "index.html"
    index.write_text(index.read_text(encoding="utf8").replace("<!-- releases -->", stream), encoding="utf8")
    for file in (index, output / "index.html", output / "mods.html"):
        file.write_text(file.read_text(encoding="utf8").replace("</head>", LINKS + "</head>"), encoding="utf8")
