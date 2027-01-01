"""Keep GitHub's rendered release formatting, with permanent public image URLs."""

from html import escape
from html.parser import HTMLParser
import re
from urllib.parse import quote, unquote, urljoin, urlsplit

from readme import REPOSITORY

# Historical release notes and imported descriptions predate these folder moves.
_MOVED = {
    "/p1xel8ted/UltrawideFixes/tree/main/NierReplicant": "/p1xel8ted/UltrawideFixes/tree/main/src/NierReplicant",
    "/p1xel8ted/UltrawideFixes/tree/main/TrainValley": "/p1xel8ted/UltrawideFixes/tree/main/src/TrainValley",
    "/p1xel8ted/Godsworn/tree/master/Silence!": "/p1xel8ted/Game-Mods/tree/main/Godsworn/Silence!",
    "/p1xel8ted/Godsworn/tree/master/Vortex Extension": "/p1xel8ted/Game-Mods/tree/main/Vortex%20Extensions/Godsworn",
}

_HEADINGS = {"h1", "h2", "h3", "h4", "h5", "h6"}
_TAGS = _HEADINGS | set("""
    a blockquote code pre kbd samp var em strong b i s strike del ins mark sub sup
    p div span ul ol li dl dt dd table caption thead tbody tfoot tr th td details summary
""".split())
_ASSET_ID = r"[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}"
_ASSET = re.compile(
    rf"https://github\.com/(?:user-attachments/assets|{re.escape(REPOSITORY)}/assets/\d+)/({_ASSET_ID})",
    re.I,
)


def _fragment(text):
    return "release-" + re.sub(r"[^\w -]", "", text.strip().lower()).replace(" ", "-")


class _Release(HTMLParser):
    def __init__(self, body, tag, artwork):
        super().__init__()
        self.base = f"https://github.com/{REPOSITORY}/releases/tag/{quote(tag, safe='')}" if tag else ""
        self.artwork = artwork
        self.assets = {m[1].lower(): m[0] for m in _ASSET.finditer(body)}
        self.parts = []
        self.skip = self.anchor = self.heading = None
        self.ids = set()
        self.screenshots = 0
        self.banner = bool(tag)

    def url(self, value):
        if not value or re.search(r"[\x00-\x1f\\]", value):
            return ""
        try:
            url = urljoin(self.base, value.strip())
            parsed = urlsplit(url)
            if parsed.scheme != "https" or not parsed.hostname or parsed.username is not None:
                return ""
            if parsed.netloc == "github.com" and (moved := _MOVED.get(unquote(parsed.path))):
                return parsed._replace(path=moved).geturl()
            if parsed.hostname == "private-user-images.githubusercontent.com":
                # The API signs both the image and its enclosing link for a few minutes.
                # Publish only an attachment that also occurs in the original Markdown.
                match = re.search(_ASSET_ID, parsed.path, re.I)
                return self.assets.get(match[0].lower(), "") if match else ""
            return url
        except ValueError:
            return ""

    def image(self, attrs):
        if not self.artwork:
            return
        src = self.url(attrs.get("src"))
        if not src:
            return
        if urlsplit(src).hostname == "camo.githubusercontent.com":
            original = self.url(attrs.get("data-canonical-src"))
            if original:
                if self.anchor and self.anchor[1] == src:
                    self.anchor = (self.anchor[0], original)
                src = original
        label = ""
        if urlsplit(src).hostname == "img.shields.io":
            label = "release-badge"
        elif self.banner:
            label = "release-banner"
            self.banner = False
        elif self.screenshots and self.base:
            label = "release-shot"
        extra = f' class="{label}"' if label else ""
        for key in ("width", "height"):
            value = attrs.get(key) or ""
            if re.fullmatch(r"[1-9][0-9]{0,4}", value):
                extra += f' {key}="{value}"'
        alt = escape(attrs.get("alt") or "")
        self.parts.append(f'<img src="{escape(src)}" alt="{alt}"{extra} loading="lazy">')

    def handle_starttag(self, tag, attrs):
        if self.skip:
            return
        attrs = dict(attrs)
        if tag in {"script", "style", "iframe", "object", "template", "svg", "math"}:
            self.skip = tag
        elif tag == "img":
            self.image(attrs)
        elif tag == "a":
            href = attrs.get("href") or ""
            url = "#" + _fragment(unquote(href[1:])) if href.startswith("#") else self.url(href)
            # Defer until the closing tag so disabled artwork leaves no empty links.
            self.anchor = (len(self.parts), url)
            self.parts.append("")
        elif tag in _HEADINGS:
            self.banner = False
            self.heading = (len(self.parts), [])
            self.parts.append(f"<{tag}>")
        elif tag in _TAGS or tag in {"br", "hr"}:
            extra = ""
            if tag in {"th", "td", "div", "p"} and attrs.get("align") in {"left", "center", "right"}:
                extra = f' align="{attrs["align"]}"'
            if tag == "ol" and re.fullmatch(r"\d{1,6}", attrs.get("start") or ""):
                extra = f' start="{attrs["start"]}"'
            if tag == "details" and "open" in attrs:
                extra = " open"
            self.parts.append(f"<{tag}{extra}>")

    def handle_data(self, data):
        if not self.skip:
            if self.heading:
                self.heading[1].append(data)
            self.parts.append(escape(data, quote=False))

    def handle_endtag(self, tag):
        if self.skip:
            if tag == self.skip:
                self.skip = None
            return
        if tag == "a":
            if not self.anchor:
                return
            start, url = self.anchor
            self.anchor = None
            if not url or len(self.parts) == start + 1:
                return
            target = 'target="_self"' if url.startswith("#") else 'target="_blank" rel="noopener noreferrer"'
            self.parts[start] = f'<a href="{escape(url)}" {target}>'
        if tag in _HEADINGS and self.heading:
            start, words = self.heading
            self.heading = None
            title = "".join(words)
            level = int(tag[1])
            if title.strip().rstrip(":").lower() == "screenshots":
                self.screenshots = level
            elif level <= self.screenshots:
                self.screenshots = 0
            base = ident = _fragment(title)
            suffix = 0
            while ident in self.ids:
                suffix += 1
                ident = f"{base}-{suffix}"
            self.ids.add(ident)
            self.parts[start] = f'<{tag} id="{ident}">'
        if tag in _TAGS:
            self.parts.append(f"</{tag}>")


def render_release(body_html, tag, *, artwork=True, body=""):
    parser = _Release(body, tag, artwork)
    parser.feed(body_html)
    parser.close()
    # GitHub places assets below the notes. Our sidebar, guide and clipboard
    # each put downloads in different places, so describe the file itself.
    html = "".join(parser.parts)
    html = re.sub(
        r"(<li>|<p>)Grab the latest (?:preferred )?release from below\. ?"
        r"(?:<strong>Ensure you grab the relevant Steam/GamePass version\.</strong>)?",
        r'\1<span class="archiveStep">Download the archive that matches your version of the game.</span> ',
        html,
    )
    html = html.replace("<li>Grab the latest release from below, <strong>", "<li>Download <strong>")
    return re.sub(
        r"<li>(?:Grab|Download) (<code>[^<]+\.(?:7z|zip)</code>) (?:from )?below\.",
        r"<li>Download \1.",
        html,
    )
