"""Import Nexus reports once. No Nexus writes. Run in each destination repository."""
import argparse
from collections import Counter, defaultdict
import json
import os
import re
import subprocess
import time
import urllib.request


OPEN = {"new", "investigating", "known_issue", "needs_more_info"}
CLOSED = {"fixed", "not_a_bug", "duplicate", "wont_fix"}
ROOT = "https://api.nexusmods.com/v3/mod-bugs"
REGISTRY = "https://www.p1xel8ted.dev/UltrawideFixes/project-registry.json"
HOST = "https://ultrawide-requests.ultrawide-requests.workers.dev"
REPOS = {"p1xel8ted/" + name for name in (
    "UltrawideFixes", "Game-Mods", "Graveyard-Keeper-Mods", "Sun-Haven-Mods",
    "BepInExPackager", "SpecialKLocalUpdater")}
GAME = "p1xel8ted/Game-Mods"
BOT = 41898282
PENDING = "<!-- nexus-close-pending -->"


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def request(url, headers=None, payload=None):
    req = urllib.request.Request(url, headers={"User-Agent": "p1xel8ted.dev/1.0", **(headers or {})})
    if payload is not None:
        req.method = "PUT"
        req.add_header("Content-Type", "application/json")
        req.data = json.dumps(payload).encode()
    with urllib.request.build_opener(NoRedirect).open(req, timeout=45) as response:
        return json.load(response)


def reports(headers):
    items = {}
    page = 1
    while True:
        data = request(f"{ROOT}?sort=oldest&page_size=100&page={page}", headers)
        for bug in data["data"]["bugs"]:
            if not re.fullmatch("[0-9]+", bug["id"]) or bug["id"] in items:
                raise ValueError("Unstable feed")
            items[bug["id"]] = bug
        if len(items) == data["meta"]["total_count"]:
            return list(items.values())
        if not data["data"]["bugs"] or page > 100:
            raise ValueError("Incomplete feed")
        page += 1


def slug(b):
    m = b["mod"]
    key = m["game"]["domain_name"] + "/" + m["game_scoped_id"]
    if not re.fullmatch("[a-z0-9_-]+/[0-9]+", key):
        raise ValueError("Invalid mod")
    return key


def summary(items):
    result = defaultdict(Counter)
    for b in items:
        if b["status"] not in OPEN | CLOSED:
            raise ValueError("Unknown status")
        counts = result[slug(b)]
        counts[b["status"]] += 1
        if b.get("is_private") is not False:
            counts["private"] += 1
        if b["mod"].get("status") != "published":
            counts["hidden"] = 1
    return dict(result)


def route(b, registry):
    if b.get("is_private") is not False or b.get("status") not in OPEN | CLOSED:
        return None
    m = b["mod"]
    key = slug(b)
    if m.get("status") == "hidden" and (key, m["id"]) == ("cuisineer/1", "25293062406145"):
        return GAME
    if m.get("status") != "published":
        return None
    page = registry["pages"].get("mod:" + key)
    if not page or page["uid"] != m["id"]:
        return None
    repo = registry["projects"][page["project"]].get("repository")
    if not repo and key == "site/580":
        repo = GAME
    return repo if repo in REPOS else None


def gh(path, method="GET", data=None):
    cmd = ["gh", "api", "--hostname", "github.com", path]
    if data is not None:
        cmd += ["-X", method, "--input", "-"]
        time.sleep(1.2)
    result = subprocess.run(cmd, input=json.dumps(data).encode() if data else None,
                            capture_output=True, timeout=60, check=True,
                            env={k: v for k, v in os.environ.items() if k not in {"NEXUS_API_KEY", "BUG_SYNC_TOKEN"}})
    return json.loads(result.stdout)


def existing(repo):
    page = 1
    while True:
        batch = gh(f"repos/{repo}/issues?state=all&per_page=100&page={page}")
        yield from (i for i in batch if "pull_request" not in i)
        if len(batch) < 100:
            return
        page += 1


def clean(text):
    text = re.sub(r"[\x00-\x08\x0b-\x1f\u202a-\u202e\u2066-\u2069]", "", text)
    text = re.sub(r"[\w.+-]+@[\w.-]+\.\w+", "[email removed]", text)
    text = re.sub(r"(?i)([a-z]:[\\/]users[\\/]|/home/|/users/)[^\\/\n]+", "[user]", text)
    text = re.sub(r"(?i)https?://\S+", "[link on Nexus]", text)
    return text.replace("@", "＠").replace("#", "＃")


def marker(b):
    return "<!-- nexus-bug:" + b["id"] + " -->"


def draft(b):
    game, mod = slug(b).split("/")
    url = f"https://www.nexusmods.com/{game}/mods/{mod}?tab=bugs"
    status = b["status"].replace("_", " ").replace("wont fix", "won’t fix")
    title = " ".join(clean(f'[{b["mod"]["name"]}] {b["title"]}').split())[:200]
    body = (f'[Nexus report {b["id"]}]({url}) · {b["created_at"][:10]} · {status} at import\n\n'
            "Automatically copied from Nexus Mods. The original discussion is on the Bugs tab.")
    # Do not mirror replies, author profiles, attachments or logs with potential credentials.
    description = clean(b["description"]).strip()
    if description and not re.search(r"(?i)password|api.?key|bearer |gh[pousr]_|token|secret|-----BEGIN|\b[\w-]{45,}\b", description):
        body += "\n\n" + "\n".join("    " + line for line in description[:3000].splitlines())
        if len(description) > 3000:
            body += "\n\nContinued on Nexus."
    return {"title": title, "body": body + "\n\n" + marker(b)}


def normalize(text):
    return re.sub(r"[\W_]", "", text.casefold())


def match(b, issues):
    target = normalize(draft(b)["title"])
    for issue in issues:
        body = issue.get("body") or ""
        if marker(b) in body or re.search(r"(?i)\bnexus (?:bug|report) #?" + b["id"] + r"\b", body):
            return issue
        if "<!-- nexus-bug:" in body:
            continue
        title = normalize(issue["title"])
        if title == target or (len(normalize(b["title"])) >= 16 and title == normalize(b["title"])):
            return issue
    return None


def import_reports(items, registry, repo, headers, publish):
    issues = list(existing(repo))
    stats = Counter()
    for bug in items:
        destination = route(bug, registry)
        if not destination:
            stats["excluded"] += 1
            continue
        if destination != repo:
            continue
        issue = match(bug, issues)
        if issue:
            body = issue.get("body") or ""
            if (issue["user"]["id"] != BOT or marker(bug) not in body or
                    not body.endswith(PENDING) or issue["state"] != "open"):
                stats["matched"] += 1
                continue
        if not publish:
            stats["pending"] += 1
            continue
        number = bug["id"]
        fresh = request(ROOT + "/" + number, headers)["data"]
        if fresh["id"] != number or route(fresh, registry) != repo or slug(fresh) != slug(bug):
            stats["changed"] += 1
            continue
        if not issue:
            if match(fresh, issues):
                stats["matched"] += 1
                continue
            data = draft(fresh)
            # A fresh runner can finish an interrupted close without undoing manual reopens.
            if fresh["status"] in CLOSED:
                data["body"] += "\n" + PENDING
            issue = gh(f"repos/{repo}/issues", "POST", data)
            issues.append(issue)
            stats["imported"] += 1
        if issue["body"].endswith(PENDING):
            update = {"body": issue["body"].removesuffix(PENDING).rstrip()}
            if fresh["status"] in CLOSED:
                reason = "completed" if fresh["status"] == "fixed" else "not_planned"
                update.update(state="closed", state_reason=reason)
            gh(f'repos/{repo}/issues/{issue["number"]}', "PATCH", update)
            stats["finalized"] += 1
    return dict(stats)


def run(publish):
    repo = os.environ["GITHUB_REPOSITORY"]
    if repo not in REPOS or os.environ["GITHUB_REF"] != "refs/heads/main":
        raise ValueError("Unexpected repository or branch")
    headers = {"apikey": os.environ["NEXUS_API_KEY"], "Application-Name": "p1xel8ted.dev",
               "Application-Version": "1.0", "User-Agent": "p1xel8ted.dev/1.0"}
    items = reports(headers)
    counts = summary(items)
    if not counts:
        raise ValueError("Empty team feed. Check the Nexus account.")
    if publish and repo == "p1xel8ted/UltrawideFixes":
        token = os.environ["BUG_SYNC_TOKEN"]
        result = request(HOST + "/admin/bugs", {"Authorization": "Bearer " + token}, counts)
        if result.get("ok") is not True:
            raise ValueError("Upload failed")
    stats = import_reports(items, request(REGISTRY), repo, headers, publish)
    stats.pop("excluded", None)
    print("Repository issue check", stats)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--publish", action="store_true")
    run(parser.parse_args().publish)
