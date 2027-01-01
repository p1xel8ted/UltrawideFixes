"""Read-only audit of the published catalogue. No private credentials required."""
import argparse
import hashlib
import ipaddress
import json
import re
import socket
import time
from http.client import HTTPException
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from html.parser import HTMLParser
from pathlib import Path
from urllib.error import HTTPError
from urllib.parse import urljoin, urlsplit, urldefrag
from urllib.request import HTTPRedirectHandler, Request, build_opener

import nexus

ROOT = "https://www.p1xel8ted.dev/UltrawideFixes/"
MAGIC = {".zip": b"PK\x03\x04", ".7z": b"7z\xbc\xaf\x27\x1c"}


def public(url):
    target = urlsplit(url)
    if (target.scheme != "https" or target.username is not None or not target.hostname
            or target.port not in (443, None)):
        raise ValueError("unsupported destination")
    for info in socket.getaddrinfo(target.hostname, 443, type=socket.SOCK_STREAM):
        if not ipaddress.ip_address(info[4][0]).is_global:
            raise ValueError("non-public destination")


class Redirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        public(newurl)
        redirected = super().redirect_request(req, fp, code, msg, headers, newurl)
        if redirected and req.get_method() == "HEAD":
            redirected.method = "HEAD"
        return redirected


def fetch(url, method="GET"):
    public(url)
    return build_opener(Redirect()).open(
        Request(url, method=method, headers={"User-Agent": "p1xel8ted-catalogue-check/1.0"}), timeout=15)


def version(text):
    if re.fullmatch(r"v?\d+(?:\.\d+){1,3}", text or ""):
        parts = tuple(map(int, text.lstrip("v").split(".")))
        return parts + (0,) * (4-len(parts))


def outdated(pin, releases):
    current = version(pin)
    if current:
        candidates = [(v, tag) for tag in releases if (v := version(tag))
                      and v[0] == current[0] and v > current]
        if candidates:
            return max(candidates)[1]


def archive(stream, name, size, digest):
    magic = MAGIC.get(Path(name).suffix.lower())
    if not magic:
        return "review", "Unknown archive format"
    total = 0
    sha = hashlib.sha256()
    while chunk := stream.read(262144):
        if not total and not chunk.startswith(magic):
            return "error", "Wrong archive signature"
        total += len(chunk)
        if total > size:
            break
        sha.update(chunk)
    if total != size:
        return "error", f"Expected {size} bytes, received {total}"
    if digest and digest != "sha256:" + sha.hexdigest():
        return "error", "Digest differs from GitHub"


def check(job):
    url, kind, metadata = job
    for attempt in range(2):
        try:
            headers_only = (not metadata[3] if kind == "package" else "/releases/download/" in url)
            with fetch(url, "HEAD" if headers_only else "GET") as response:
                if kind == "package":
                    if metadata[3]:
                        result = archive(response, *metadata[:3])
                    else:
                        length = response.headers.get("Content-Length")
                        if not length:
                            return "unknown", "No download size returned"
                        if int(length) != metadata[1]:
                            return "review", "Download size differs from release metadata"
                        return
                elif kind == "art" and not response.headers.get_content_type().startswith("image/"):
                    return "review", "Expected image, got " + response.headers.get_content_type()
                elif not headers_only and not response.read(1):
                    return "review", "Empty response"
                else:
                    return
                if not result or attempt:
                    return result
        except HTTPError as exc:
            exc.close()
            if exc.code in (401, 403, 429, 451):
                return "unknown", f"HTTP {exc.code}"
            if attempt:
                return ("error" if exc.code in (404, 410) else "unknown"), f"HTTP {exc.code}"
        except (OSError, ValueError, EOFError, HTTPException) as exc:
            if attempt:
                return "unknown", type(exc).__name__
        time.sleep(1)


class Notes(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = set()
        self.words = []

    def handle_starttag(self, tag, attrs):
        href = dict(attrs).get("href")
        if tag == "a" and href and not href.startswith(("#", "mailto:")):
            self.links.add(urljoin(ROOT, href))

    def handle_data(self, data):
        self.words.append(data)


class Audit:
    def __init__(self, releases, loaders, deep=False):
        self.deep = deep
        self.releases = {r["tag_name"]: r for r in releases if not r["draft"] and not r["prerelease"]}
        self.loaders = [r["tag_name"] for r in loaders if not r["draft"] and not r["prerelease"]]
        self.findings = []
        self.jobs = defaultdict(set)
        self.nexus_urls = set()

    def check_nexus(self, pages):
        try:
            listings = {"mod:{domain}/{id}".format(**m): m for m in nexus.catalog()}
        except (HTTPException, ValueError, KeyError, OSError):
            self.add("Nexus", "Public catalogue unavailable, trying direct links", "unknown")
            return
        for key, page in pages.items():
            if "nexus" not in page:
                continue
            listing = listings.get(key)
            if not listing:
                self.add(key, "Listing missing from public Nexus catalogue", "review")
                continue
            canonical = "https://www.nexusmods.com/{domain}/mods/{id}".format(**listing)
            if page["nexus"] != canonical or page["uid"] != listing["uid"]:
                self.add(key, "Nexus URL or ID differs from public listing")
                continue
            self.nexus_urls.add(canonical)
            if page.get("version") != listing["version"]:
                self.add(key, "Website version differs from Nexus " + str(listing["version"]), "review")

    def add(self, key, message, level="error", url=""):
        self.findings.append(dict(page=key, level=level, message=message, url=url))

    def queue(self, key, url, kind="link", metadata=()):
        if url and urldefrag(url).url.rstrip("/") not in self.nexus_urls:
            self.jobs[urldefrag(url).url, kind, metadata].add(key)

    def packages(self, key, page, data):
        release = self.releases.get(page["tag"])
        if not release:
            self.add(key, "Missing public release")
            return
        assets = {a["id"]: a for a in release["assets"] if a["name"].startswith("01.")}
        expected = {a["id"]: a["name"] for a in page["packages"]}
        if expected != {i: a["name"] for i, a in assets.items()}:
            self.add(key, "Published package IDs or filenames differ from GitHub")
        if data.get("retired"):
            if data["files"]:
                self.add(key, "Retired page still offers downloads")
            return
        if not assets and not page.get("external"):
            self.add(key, "No current download")
        if assets and page["updated"] != max(a["created_at"] for a in assets.values()):
            self.add(key, "Release date differs from current packages", "review")
        if sorted(f["name"] for f in data["files"]) != sorted(expected.values()):
            self.add(key, "Download list differs from registry")
        for a in assets.values():
            if a["state"] != "uploaded" or a["size"] <= 0:
                self.add(key, "Incomplete asset " + a["name"])
                continue
            url = a["browser_download_url"]
            if not any(f["name"] == a["name"] and f["url"] == url for f in data["files"]):
                self.add(key, "Missing or incorrect download URL", url=url)
            self.queue(key, url, "package", (a["name"], a["size"], a.get("digest"), self.deep))
        self.queue(key, page.get("external"))

    def loader(self, key, pin):
        if latest := outdated(pin, self.loaders):
            self.add(key, f"BepInEx {pin} listed, {latest} available in the same major", "review")

    def page(self, key, page, pages, data, art):
        if "tag" in page:
            self.packages(key, page, data)
        else:
            self.queue(key, page["nexus"])
            if "bepinex" in page["name"].lower():
                self.loader(key, page.get("version"))
        if not any(art) and art:
            self.add(key, "No cover artwork", "review")
        for url in art:
            self.queue(key, url, "art")
        for req in page.get("requirements", []):
            self.queue(key, req.get("url"))
            if pin := re.search(r"/BepInEx/BepInEx/releases/download/(v?[\d.]+)/", req.get("url", ""), re.I):
                self.loader(key, pin[1])
            if "page" in req:
                dep = pages.get(req["page"])
                if not dep or not dep.get("listed", True):
                    self.add(key, "Unavailable dependency " + req["name"], "review")
                elif (pin := re.search(r"\b(\d+\.\d+(?:\.\d+){0,2})\b", req["name"])) and (
                        latest := outdated(pin[1], [dep.get("version")])):
                    self.add(key, f"{req['name']} references older dependency than {latest}", "review")
            elif not req.get("url"):
                self.add(key, "Missing dependency link for " + req["name"], "review")
        notes = Notes()
        notes.feed(data.get("notes") or data.get("html") or "")
        text = " ".join(notes.words)
        if not data.get("retired") and not page.get("external"):
            if not re.search(r"\b(install\w*|extract|unzip|copy|place|puts .+ in the .+ folder)\b", text, re.I):
                self.add(key, "No installation guidance detected", "review")
            active = {f["name"] for f in data.get("files", [])}
            for filename in set(re.findall(r"\b01\.[\w.-]+\.(?:zip|7z)\b", text, re.I)):
                if active and filename not in active:
                    self.add(key, "Instructions reference a different package " + filename, "review")
            if re.search(r"(?:github\.io/UltrawideFixes|999\.[^\s]+\.(zip|7z))", text, re.I):
                self.add(key, "Old site address or archived package in instructions", "review")
        for url in notes.links:
            if re.search(r"/(?:999\.[^/]+|p1xel8ted\.github\.io/UltrawideFixes)", url, re.I):
                self.add(key, "Archived download or old site link", "review", url)
            if pin := re.search(r"/BepInEx/BepInEx/releases/(?:download|tag)/(v?[\d.]+)", url, re.I):
                self.loader(key, pin[1])
            self.queue(key, url)

    def run(self, read, online):
        pages = json.loads(read("project-registry.json"))["pages"]
        if not pages or not self.releases or not self.loaders:
            raise ValueError("Missing catalogue or upstream release data")
        if online:
            self.check_nexus(pages)
        games = {g["page"]: g for g in assignment(read("games.js"))}
        disabled = {g.get("page", g["tag"]) for g in json.loads(Path(__file__).with_name("games.json").read_text("utf-8"))
                    if g.get("artwork") is False}
        mods = {"mod:{domain}/{id}".format(**m): m for m in json.loads(read("mods.json"))}

        def details(key):
            page = pages[key]
            try:
                if "tag" in page:
                    game = games[key]
                    art = [] if key in disabled else [game.get("cover"), game.get("hero")]
                    return assignment(read(f"releases/{key}.js")), art
                mod = mods[key]
                path = page.get("description")
                return (json.loads(read(path.removeprefix("/UltrawideFixes/"))) if path else {},
                        [mod.get("thumbnail") or mod.get("picture")])
            except (OSError, ValueError, KeyError, HTTPException) as exc:
                return exc, []

        with ThreadPoolExecutor(max_workers=6) as pool:
            for key, (data, art) in zip(pages, pool.map(details, pages)):
                if isinstance(data, Exception):
                    level = "error" if not isinstance(data, OSError) or getattr(data, "code", 0) == 404 else "unknown"
                    self.add(key, "Page data unavailable " + type(data).__name__, level)
                else:
                    self.page(key, pages[key], pages, data, art)
            for url, kind, _ in list(self.jobs):
                if kind == "package":
                    self.jobs.pop((url, "link", ()), None)
            if online:
                for (url, kind, meta), result in zip(self.jobs, pool.map(check, self.jobs)):
                    if result:
                        level, message = result
                        self.add(", ".join(sorted(self.jobs[url, kind, meta])), kind + " — " + message, level, url)
        return len(pages)


def assignment(text):
    return json.loads(text.split("=", 1)[-1].strip().rstrip(";"))


def live(path):
    with fetch(urljoin(ROOT, path)) as response:
        return response.read().decode("utf-8")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("releases", type=Path)
    parser.add_argument("loaders", type=Path)
    parser.add_argument("--site", type=Path)
    parser.add_argument("--offline", action="store_true")
    parser.add_argument("--deep", action="store_true")
    args = parser.parse_args()
    audit = Audit([r for batch in json.loads(args.releases.read_text("utf-8")) for r in batch],
                  json.loads(args.loaders.read_text("utf-8")), args.deep)
    count = audit.run((lambda path: (args.site / path).read_text("utf-8")) if args.site else live,
                      not args.offline)
    stats = Counter(kind for _, kind, _ in audit.jobs)
    stats["nexus"] = len(audit.nexus_urls)
    stats["checksums"] = sum(bool(meta[2]) for _, kind, meta in audit.jobs if kind == "package")
    findings = sorted(audit.findings, key=lambda row: (row["level"], row["page"]))
    Path("audit.json").write_text(json.dumps(dict(pages=count, targets=stats, findings=findings),
                                             ensure_ascii=False, indent=2), "utf-8")
    counts = Counter(row["level"] for row in findings)
    mode = "Offline metadata" if args.offline else "Full downloads" if args.deep else "Download headers"
    print(f"## Catalogue audit\n\n{mode} · {count} pages · {stats['package']} packages "
          f"({stats['checksums']} checksums available) · {stats['art']} images · {stats['link']} links "
          f"· {stats['nexus']} Nexus listings via API\n")
    print(f"{counts['error']} errors · {counts['review']} for review · {counts['unknown']} inconclusive\n")
    for item in findings[:40]:
        line = f"{item['level']} | {item['page'][:72]} | {item['message']} | {item['url'][:135]}"
        print("    " + " ".join(line.split()))
    if findings:
        print("\nSee audit.json in the workflow artifacts for the full list.")


if __name__ == "__main__":
    main()
