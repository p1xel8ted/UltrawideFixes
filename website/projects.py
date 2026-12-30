"""Render the public repositories pinned on the collection owner's profile."""

from html import escape
import json
import re
import subprocess
import sys

from readme import REPOSITORY

PINS = """
query($login: String!) {
  user(login: $login) {
    pinnedItems(first: 6, types: [REPOSITORY]) {
      nodes { ... on Repository { nameWithOwner visibility description } }
    }
  }
}
"""

# Only the presentation is customised here. GitHub determines membership and order.
LABELS = {
    "p1xel8ted/game-mods": ("Game Mods", "Mod source for Dredge, Cult of the Lamb and more", "pad"),
    "p1xel8ted/specialklocalupdater": (
        "Special K Local Updater", "Update Special K across multiple games at once", "update"),
    "p1xel8ted/bepinexpackager": ("BepInEx Packager", "Build BepInEx packs for Steam games", "pack"),
    "p1xel8ted/graveyard-keeper-mods": (
        "Graveyard Keeper Mods", "Quick saves, camera zoom and HUD tweaks", "grave"),
    "p1xel8ted/sun-haven-mods": (
        "Sun Haven Mods", "Automatic tool switching, UI scaling and farming tweaks", "farm"),
}


def pinned_projects():
    owner = REPOSITORY.split("/")[0]
    try:
        response = json.loads(subprocess.check_output(
            ["gh", "api", "--hostname", "github.com", "graphql", "-f", f"query={PINS}", "-f", f"login={owner}"],
            timeout=20,
        ))
        if not isinstance(response, dict) or response.get("errors"):
            raise ValueError("Incomplete GraphQL response")
        nodes = response["data"]["user"]["pinnedItems"]["nodes"]
        if not isinstance(nodes, list):
            raise ValueError("Missing pins")
        return nodes
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError) as exc:
        # A profile lookup should never hold up a game update.
        print(f"::warning::Could not read GitHub pins ({type(exc).__name__}). Omitting the sidebar.", file=sys.stderr)
        return []


def render_projects(page, nodes):
    marker = "<!-- pinned projects -->"
    if page.count(marker) != 1:
        raise ValueError("Missing or duplicate pinned projects marker")
    links = []
    for node in nodes:
        if not isinstance(node, dict) or node.get("visibility") != "PUBLIC":
            continue
        path = node.get("nameWithOwner")
        if not isinstance(path, str) or not re.fullmatch(r"[\w-]+/(?!\.{1,2}$)[\w.-]+", path, re.ASCII):
            continue
        if path.casefold() == REPOSITORY.casefold():
            continue
        title, summary, icon = LABELS.get(
            path.casefold(), (path.split("/")[1], node.get("description"), "generic"))
        description = f"<small>{escape(summary)}</small>" if isinstance(summary, str) and summary else ""
        links.append(
            f'<li><a href="https://github.com/{path}">'
            f'<img src="assets/projects/{icon}.svg" width="36" height="36" alt="" />'
            f'<span>{escape(title)}{description}</span></a></li>'
        )
    print(f"Included {len(links)} pinned projects")
    return page.replace(marker, "\n".join(links))
