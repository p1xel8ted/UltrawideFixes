"""Import Nexus reports once. No Nexus writes. Run on one Windows host."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import subprocess
import time
import urllib.request
import xml.etree.ElementTree as ET

OPEN = {"new", "investigating", "known_issue", "needs_more_info"}
CLOSED = {"fixed", "not_a_bug", "duplicate", "wont_fix"}
ROOT = "https://api.nexusmods.com/v3/mod-bugs"
REGISTRY = "https://www.p1xel8ted.dev/UltrawideFixes/project-registry.json"
HOST = "https://ultrawide-requests.ultrawide-requests.workers.dev"
REPOS = {"p1xel8ted/" + name for name in (
    "UltrawideFixes", "Game-Mods", "Graveyard-Keeper-Mods", "Sun-Haven-Mods",
    "BepInExPackager", "SpecialKLocalUpdater")}
GAME = "p1xel8ted/Game-Mods"
GH = r"C:\Program Files\GitHub CLI\gh.exe"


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
    cmd = [GH, "api", "--hostname", "github.com", path]
    if data is not None:
        cmd += ["-X", method, "--input", "-"]
        time.sleep(1.2)
    result = subprocess.run(cmd, input=json.dumps(data).encode() if data else None,
                            capture_output=True, timeout=60, check=True,
                            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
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


def run(args):
    key = ET.parse(args.props).findtext(".//NexusModsApiKey").strip()
    headers = {"apikey": key, "Application-Name": "p1xel8ted.dev", "Application-Version": "1.0",
               "User-Agent": "p1xel8ted.dev/1.0"}
    items = reports(headers)
    counts = summary(items)
    if args.upload:
        token = subprocess.check_output(["pwsh.exe", "-NoProfile", "-NonInteractive", "-Command",
            "$s=Get-Content -LiteralPath ./upload.dpapi | ConvertTo-SecureString; [Net.NetworkCredential]::new('', $s).Password"],
            cwd=args.work, creationflags=subprocess.CREATE_NO_WINDOW, timeout=15).decode().strip()
        if not token:
            raise ValueError("Upload unavailable")
        result = request(HOST + "/admin/bugs", {"Authorization": "Bearer " + token}, counts)
        if result.get("ok") is not True:
            raise ValueError("Upload failed")
    registry = request(REGISTRY)
    if gh("user")["id"] != 10510767:
        raise ValueError("Incorrect GitHub account")
    inventory = {}
    stats = Counter()
    journal = args.work / "imports.json"
    saved = json.loads(journal.read_text()) if journal.exists() else {}

    def save():
        tmp = journal.with_suffix(".tmp")
        tmp.write_text(json.dumps(saved))
        tmp.replace(journal)

    for bug in sorted(items, key=lambda b: b["status"] in CLOSED):
        number = bug["id"]
        repo = route(bug, registry)
        if not repo:
            stats["excluded"] += 1
            continue
        if saved.get(number) == "done":
            stats["previous"] += 1
            continue
        if repo not in inventory:
            inventory[repo] = list(existing(repo))
        issues = inventory[repo]
        issue = match(bug, issues)
        if issue and saved.get(number) != "pending":
            stats["matched"] += 1
            continue
        if not args.publish:
            stats[repo] += 1
            continue
        fresh = request(ROOT + "/" + number, headers)["data"]
        if fresh["id"] != number or route(fresh, registry) != repo or slug(fresh) != slug(bug):
            stats["changed"] += 1
            continue
        if not issue:
            if match(fresh, issues):
                stats["matched"] += 1
                continue
            saved[number] = "pending"
            save()
            issue = gh(f"repos/{repo}/issues", "POST", draft(fresh))
            issues.append(issue)
        if (issue["state"] == "open" and fresh["status"] in CLOSED
                and issue["user"]["id"] == 10510767 and marker(fresh) in issue["body"]):
            reason = "completed" if fresh["status"] == "fixed" else "not_planned"
            gh(f'repos/{repo}/issues/{issue["number"]}', "PATCH", {"state": "closed", "state_reason": reason})
        saved[number] = "done"
        save()
        stats["imported"] += 1
    return {"reports": len(items), "mods": len(counts), **stats}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--props", required=True)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--publish", action="store_true")
    parser.add_argument("--upload", action="store_true")
    args = parser.parse_args()
    try:
        result = run(args)
    except Exception as error:
        if args.publish or args.upload:
            (args.work / "last-run.json").write_text(json.dumps({
                "time": int(time.time()), "error": type(error).__name__, "code": getattr(error, "code", None)
            }))
        raise
    if args.publish or args.upload:
        (args.work / "last-run.json").write_text(json.dumps({"time": int(time.time()), **result}))
    print(result)
