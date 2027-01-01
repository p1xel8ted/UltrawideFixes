"""Refresh the owner-only inbox. Read both sources without editing either."""
from collections import defaultdict
from difflib import SequenceMatcher
from pathlib import Path
import os
import re
import sys
import urllib.parse

if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
import nexus_bugs as nexus


def caption(text):
    return " ".join(nexus.clean(text).split())[:220]


def identify(issue, repo, registry):
    body = issue.get("body") or ""
    url = re.search(r"(?im)^Page: https://www\.p1xel8ted\.dev/(?:mods/\?mod=|#game/)(\S+)", body)
    if url:
        key = urllib.parse.unquote(url[1])
        key = "mod:" + key if "/" in key else key
        if key in registry["pages"]:
            return key
    heading = re.split(r"\]|: | - ", issue["title"], 1)[0].lstrip("[")
    label = nexus.normalize(heading)
    matches = []
    for key, page in registry["pages"].items():
        project = registry["projects"][page["project"]]
        if project.get("repository") != repo:
            continue
        if label in {nexus.normalize(name) for name in (page["name"], project["game"],
                                                       project["game"] + " " + page["name"])}:
            matches.append(key)
    return matches[0] if len(matches) == 1 else ""


def duplicates(items):
    groups = defaultdict(list)
    for item in items:
        if not item["title"]:
            continue
        title = nexus.normalize(re.sub(r"^\[[^\]]+\]\s*", "", item["title"]))
        if len(title) < 12:
            continue
        group = item["page"] or item["github"].split("#")[0]
        for other, text in groups[group]:
            if title == text or (item["page"] and len(title) >= 20 and
                                 SequenceMatcher(None, title, text).ratio() >= .9):
                for a, b in ((item, other), (other, item)):
                    if len(a["similar"]) < 10:
                        a["similar"].append(b["id"])
        groups[group].append((item, title))


def collect(registry, bugs, repositories):
    items = {}
    routes = {}
    nexus.summary(bugs)  # Reject unknown statuses before replacing the snapshot.
    for bug in bugs:
        key = "n:" + bug["id"]
        routes[key] = nexus.route(bug, registry)
        items[key] = dict(id=key, nexus=bug["id"], status=bug["status"],
                          title=caption(bug["title"]) if bug.get("is_private") is False else "",
                          page="mod:" + nexus.slug(bug), github="", state="", similar=[],
                          updated=bug.get("updated_at") or bug["created_at"])
    for repo, issues in repositories.items():
        for issue in issues:
            if "pull_request" in issue or any(label["name"] == "request" for label in issue["labels"]):
                continue
            ref = repo.split("/")[1] + "#" + str(issue["number"])
            body = issue.get("body") or ""
            marker = re.search(r"<!-- nexus-bug:(\d+) -->", body)
            linked = "n:" + marker[1] if marker else None
            # Only trusted importer accounts can collapse a GitHub issue into a Nexus row.
            if (linked and routes.get(linked) == repo and issue["user"]["id"] in (nexus.BOT, 10510767)
                    and not items[linked]["github"]):
                item = items[linked]
                item.update(github=ref, state=issue["state"], updated=max(item["updated"], issue["updated_at"]))
                continue
            key = "g:" + ref
            items[key] = dict(id=key, nexus="", status="", github=ref, state=issue["state"],
                              title=caption(issue["title"]), updated=issue["updated_at"], similar=[],
                              page=identify(issue, repo, registry))
            if linked and routes.get(linked) == repo:
                items[key]["similar"].append(linked)
                items[linked]["similar"].append(key)
    duplicates(items.values())
    for row in items.values():
        row["similar"] = sorted(set(row["similar"]))[:10]
    return list(items.values())


def run():
    headers = {"apikey": os.environ["NEXUS_API_KEY"], "Application-Name":"p1xel8ted.dev",
               "Application-Version":"1.0", "User-Agent":"p1xel8ted.dev/1.0"}
    bugs = nexus.reports(headers)
    if not bugs:
        raise ValueError("Empty Nexus feed")
    repositories = {repo: list(nexus.existing(repo)) for repo in sorted(nexus.REPOS)}
    items = collect(nexus.request(nexus.REGISTRY), bugs, repositories)
    result = nexus.request(nexus.HOST + "/admin/issues",
                           {"Authorization":"Bearer " + os.environ["BUG_SYNC_TOKEN"]}, {"items":items})
    if result.get("ok") is not True:
        raise ValueError("Upload failed")
    print("Inbox entries", len(items), "linked", sum(bool(i["github"] and i["nexus"]) for i in items),
          "possible duplicates", sum(bool(i["similar"]) for i in items))


if __name__ == "__main__":
    run()
