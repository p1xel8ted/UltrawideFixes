"""Build the native settings panel from the project's shipped INI, never the player's copy."""
from dataclasses import dataclass
import json
from pathlib import Path
import re
import sys
from typing import Union

# Build-Native invokes this script with -I (no implicit script directory).
sys.path.insert(0, str(Path(__file__).resolve().parent))
import camera
import display
import fighters

HELP = {**camera.HELP, **display.HELP, **fighters.HELP}


# The local FIXES.md is absent from public checkouts. Most INIs name the game.
TITLES = {
    "Conscript": "CONSCRIPT: Director's Cut",
    "FIST": "F.I.S.T.: Forged In Shadow Torch",
    "Kena": "Kena: Bridge of Spirits",
    "KyotoXanadu": "Kyoto Xanadu Demo",
    "Lion": "2XKO",
    "LiveALive": "LIVE A LIVE",
    "MarvelsMidnightSuns": "Marvel's Midnight Suns",
    "WarriorsAbyss": "WARRIORS: Abyss",
}

# Only mark settings that the running fix reads again after a file change.
WIDTHS = {"hudaspect", "uiaspect"}
CAMERA = WIDTHS | {"fovmultiplier"}
WALK = {"widewalkarea", "walkareapercent"}
LIVE = {
    "BladesAndBattles": {"uiaspect", "frameratelimit"},
    "Conscript": {"hudaspect"},
    "DawnOfWar4": {"uiaspect"},
    "DrunkenGoddessReflux": WIDTHS | {"handsaspect", "frameratelimit", "vsync"},
    "FIST": CAMERA | {"disablechromaticaberration", "disablevignette"},
    "GranblueFantasyVersusRising": WALK | {"lobbyfps", "enableconsole", "disablechromaticaberration", "disablevignette"},
    "GuiltyGearStrive": WALK,
    "HyperLightDrifter": WIDTHS,
    "Kena": CAMERA,
    "KyotoXanadu": CAMERA,
    "Lion": WALK | {"enableconsole", "disablechromaticaberration", "disablevignette"},
    "LiveALive": CAMERA | {"disabledepthoffield", "disablechromaticaberration", "disablevignette"},
    "MVCI": WALK,
    "MarvelsMidnightSuns": CAMERA | {"removecutscenebars", "disablechromaticaberration", "disablevignette"},
    "MegaManZeroZX": {"zeroview"},
    "SDGundamBA": WIDTHS | {"windowsize", "frameratelimit"},
    "WarriorsAbyss": {"uiaspect"},
}

RATIOS = "Auto|16:9|21:9|32:9"
PRESETS = {
    "Conscript": RATIOS, "FIST": RATIOS, "HyperLightDrifter": RATIOS,
    "Kena": RATIOS + "|Full",
    "KyotoXanadu": "Auto|16:9|21:9|21.5:9|24:10|32:10|32:9|48:9",
    "LiveALive": RATIOS, "MarvelsMidnightSuns": RATIOS,
}
# Opt in only for fixed ratios that use the full client until a saved width fits again.
FIT_WIDTHS = {"FateExtraRecord", "LiveALive", "VampireSurvivors"}
# Require an earlier checkbox in the same section. The panel never writes a
# different value to an inactive setting.
REQUIRES = {
    "9thDawnII": {"nativescale": "Enabled", "centredhud": "Enabled"},
    **{game: {"walkareapercent": "WideWalkArea"} for game in fighters.HELP},
}
for game in ("GranblueFantasyVersusRising", "GuiltyGearStrive", "Lion", "MVCI"):
    REQUIRES[game].update(battlefps="VisualInterpolation", battlevsync="VisualInterpolation")


def words(name):
    """Split ordinary INI keys and folder names, preserving acronyms such as HUD."""
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])", " ", name.replace("_", " "))


def normalized(text):
    return re.sub(r"[\W_]", "", text).casefold()


def describe(game, key, metadata):
    label, hint, detail, *shortcut = HELP.get(game, {}).get(normalized(key), ("", "", ""))
    label = metadata.get("@label", label)
    hint = metadata.get("@help", hint)
    detail = metadata.get("@detail", detail)
    if not label or normalized(label) in {normalized(key), "", "enabled", "enable", "toggle", "setting"}:
        raise ValueError(f"{game}: give {key} a descriptive @label instead of repeating the INI key")
    if not hint or normalized(hint) in {"", normalized(label), normalized(key)}:
        raise ValueError(f"{game}: explain {key} with @help")
    return label, hint, detail, metadata.get("@shortcut", shortcut[0] if shortcut else "")


def infer(game, name, value):
    if name in WIDTHS and game in PRESETS:
        return "choice " + PRESETS[game]
    if name in WIDTHS | {"handsaspect", "aspect"}:
        return "aspect"
    if name == "fovmultiplier":
        return "decimal 0.5 2"
    if name == "walkareapercent":
        return "integer 0 100"
    if name == "frameratelimit":
        return "text" if value.lower() == "unlimited" else "integer 0 1000"
    if name == "zeroview":
        return "choice Original|Wide|Full"
    return "boolean" if value in ("0", "1") else "text"


def control(spec, key, value):
    kind, _, args = spec.partition(" ")
    low, high, options = 0, 1, ""
    if kind in ("integer", "decimal"):
        convert = int if kind == "integer" else float
        low, high = map(convert, args.split())
        # The panel stores both bounds in floats. Every integer up to 2**24 is exact.
        limit = 2**24 if kind == "integer" else 1.7e38
        valid = r"-?[0-9]+" if kind == "integer" else r"-?(?:[0-9]+\.?[0-9]*|\.[0-9]+)"
        if not re.fullmatch(valid, value) or not (-limit <= low < high <= limit and low <= convert(value) <= high):
            raise ValueError("invalid slider range or default")
        if kind == "decimal":
            low, high = f"{low}f", f"{high}f"
    elif kind == "choice":
        choices = [s.strip() for s in args.split("|")]
        if ("" in choices or value not in choices or len(set(choices)) != len(choices)
                or any(len(item.encode("utf-8")) >= 128 for item in choices)):
            raise ValueError("invalid choices or default")
        options = "|".join(choices)
    elif kind == "aspect" and not args:
        options = RATIOS
        if value not in options.split("|"):
            parts = value.split(":")
            component = r"[0-9]{1,6}" if key.lower() == "aspect" else r"(?:[0-9]+\.?[0-9]*|\.[0-9]+)"
            if (len(value) >= 32 or len(parts) != 2
                    or not all(re.fullmatch(component, p) and 0.001 <= float(p) <= 999999 for p in parts)):
                raise ValueError("invalid aspect ratio")
    elif kind == "boolean" and not args:
        if value not in ("0", "1"):
            raise ValueError("boolean requires 0 or 1")
    elif kind != "text" or args:
        raise ValueError(f"unknown control {spec!r}")
    return kind.capitalize(), low, high, options


def quote(text):
    if any(ord(ch) < 32 for ch in text):
        raise ValueError("unexpected control character")
    return json.dumps(text, ensure_ascii=False)


@dataclass
class Control:
    section: str
    key: str
    label: str
    value: str
    kind: str
    low: Union[int, str]
    high: Union[int, str]
    options: str
    live: bool
    hint: str
    detail: str
    parent: int
    experimental: bool
    shortcut: str
    heading: str


# Keep the same F5 layout across games without renaming or moving any INI keys.
HEADINGS = ("Display", "General", "Camera", "Visual effects", "Experimental")


def heading(section, name, experimental):
    if experimental:
        return "Experimental"
    if name in WIDTHS:
        return "Display"
    if name == "fovmultiplier":
        return "Camera"
    if name in {"disabledepthoffield", "disablechromaticaberration", "disablevignette"}:
        return "Visual effects"
    if name in {"skipintro", "skiplogos", "skipintrologos", "enableconsole"}:
        return "General"
    title = section.lstrip("0123456789. ") or section
    return "Visual effects" if title.casefold() == "post-processing" else title


def controls(game, text):
    section = ""
    metadata = {}
    checkboxes = {}
    seen = set()
    items = []
    positions = []
    for line in text.splitlines():
        line = line.strip()
        if not line:
            continue
        if line.startswith((";", "#")):
            comment = line[1:].strip()
            tag, _, body = comment.partition(" ")
            if tag in {"@ui", "@label", "@help", "@detail", "@shortcut", "@requires", "@experimental"}:
                metadata[tag] = body.strip()
            continue
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip()
            metadata = {}
            continue
        key, equals, value = line.partition("=")
        key, value = key.strip(), value.strip()
        # Win32 profile readers strip matching quotes from a string value.
        if len(value) >= 2 and value[0] in "\"'" and value[0] == value[-1]:
            value = value[1:-1]
        if not section or not key.strip("_ ") or not equals:
            raise ValueError(f"expected [section] and key=value for {key!r}")
        group = re.sub(r"^\d+\.\s*", "", section).casefold()
        name = re.sub(r"[\s_-]", "", key).casefold()
        current, metadata = metadata, {}
        spec = current.get("@ui", "")
        if group in {"internal", "online", "probe", "debug"} or spec == "hidden":
            continue
        if name in {"firstlaunchdone", "monitorresolutionset", "nativeresolutionset", "offline"}:
            continue
        identity = section.casefold(), key.casefold()
        if identity in seen:
            raise ValueError(f"duplicate [{section}] {key}")
        seen.add(identity)
        if len(value.encode("utf-8")) >= 128:
            raise ValueError(f"[{section}] {key} default exceeds 127 bytes")
        live = name in LIVE.get(game, ())
        if spec.split()[:1] == ["live"]:
            live, spec = True, spec[4:].strip()
        try:
            kind, low, high, options = control(spec or infer(game, name, value), key, value)
        except ValueError as error:
            raise ValueError(f"[{section}] {key} has {error}") from error
        if name in WIDTHS and value != "16:9":
            raise ValueError(f"[{section}] {key} must default to 16:9. Auto uses the full window.")
        if game in FIT_WIDTHS and name in WIDTHS and kind == "Choice":
            kind = "Width"
        label, hint, detail, shortcut = describe(game, key, current)
        parent = current.get("@requires", REQUIRES.get(game, {}).get(name))
        dependency = -1
        if parent is not None:
            dependency = checkboxes.get((identity[0], parent.casefold()), -1)
            if dependency < 0:
                raise ValueError(f"[{section}] {key} requires an earlier checkbox named {parent}")
        if kind == "Boolean":
            checkboxes[identity] = len(seen) - 1
        experimental = (group == "experimental" or "@experimental" in current or
                        (game in fighters.HELP and name in WALK | {"lobbyfps"}))
        title = heading(section, name, experimental)
        # Keep dependent settings beside their parent even when the parent moves.
        if dependency >= 0:
            title = items[dependency].heading
            position = positions[dependency]
        else:
            group_index = HEADINGS.index(title) if title in HEADINGS else len(HEADINGS)
            priority = {"aspect": 0, "hudaspect": 1, "uiaspect": 2}.get(name, 3)
            position = (group_index, title, priority, len(items))
        positions.append(position)
        items.append(Control(section, key, label, value, kind, low, high, options, live,
                             hint, detail, dependency, experimental, shortcut, title))

    order = sorted(range(len(items)), key=positions.__getitem__)
    indices = {old: new for new, old in enumerate(order)}
    for index in order:
        item = items[index]
        if item.parent >= 0:
            item.parent = indices[item.parent]
        yield item


def rows(game, text):
    for c in controls(game, text):
        yield (f"    {{{quote(c.section)}, {quote(c.key)}, {quote(c.label)}, {quote(c.value)}, "
               f"Kind::{c.kind}, {c.low}, {c.high}, {quote(c.options)}, {str(c.live).lower()}, "
               f"{quote(c.hint)}, {quote(c.detail)}, {c.parent}, {str(c.experimental).lower()}, "
               f"{quote(c.shortcut)}, {quote(c.heading)}}},")


def generate(project):
    game = project.name
    ini = project / f"{game}.Ultrawide.ini"
    text = ini.read_text(encoding="utf-8-sig") if ini.exists() else ""
    heading = re.match(r"^;\s*(.+?) ultrawide fix\s*$", text, re.I | re.M)
    title = TITLES.get(game, heading[1] if heading else words(game))
    return "\n".join([f"static const char* const GameTitle = {quote(title)};",
                      "static const Setting Settings[] = {", *rows(game, text), "    {}", "};", ""])


if __name__ == "__main__":
    project, output = map(Path, sys.argv[1:])
    try:
        output.write_text(generate(project.resolve(strict=True)), encoding="utf-8")
    except (OSError, ValueError) as error:
        sys.exit(f"{project.name} native settings: {error}")
