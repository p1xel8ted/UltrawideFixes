"""Publish only the summaries and Markdown bodies of matching public mods."""

import json
import re

from markdown_it import MarkdownIt

from release_html import render_release


_MARKDOWN = MarkdownIt("commonmark", {"html": False}).enable(["table", "strikethrough"])


def render_description(markdown):
    # The first line is the title for browsing on GitHub. The website has its own h1.
    body = re.sub(r"\A# [^\n]*\n", "", markdown, count=1).strip()
    if not body:
        raise ValueError("Empty mod description")
    return render_release(_MARKDOWN.render(body), tag=None, body=body)


def write_descriptions(output, mods, source):
    public = {(m["domain"], m["id"]): m for m in mods}
    published = set()
    for meta in source.glob("*/*/mod.json"):
        page = meta.with_name("README.md")
        if any(p.is_symlink() for p in (meta.parent.parent, meta.parent, meta, page)):
            raise ValueError("Mod descriptions must be regular files")
        record = json.loads(meta.read_bytes())
        key = (record["domain"], record["modId"])
        mod = public.get(key)
        if not mod:
            continue
        if key in published or not mod["uid"] or record["uid"] != mod["uid"]:
            raise ValueError(f"Ambiguous description for {key}")
        summary = record["summary"].strip()
        if not summary:
            raise ValueError(f"Missing summary for {key}")
        html = render_description(page.read_text(encoding="utf-8-sig"))
        # Use the validated public identifiers, never paths from the private checkout.
        target = output / "descriptions" / mod["domain"] / f"{mod['id']}.json"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(json.dumps({"html": html}, ensure_ascii=False), encoding="utf-8")
        mod.update(summary=summary, hasDescription=True)
        published.add(key)
    if mods and not published:
        raise ValueError("No mod descriptions matched the public catalogue. Check the source checkout.")
    print(f"Rendered {len(published)} descriptions for {len(mods)} public listings")
