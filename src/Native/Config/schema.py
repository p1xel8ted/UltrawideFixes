"""Build the native settings panel from the project's shipped INI, never the player's copy."""
import json
from pathlib import Path
import re
import sys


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
    "FIST": CAMERA,
    "GranblueFantasyVersusRising": WALK | {"lobbyfps"},
    "GuiltyGearStrive": WALK,
    "HyperLightDrifter": WIDTHS,
    "Kena": CAMERA,
    "KyotoXanadu": CAMERA,
    "Lion": WALK,
    "LiveALive": CAMERA | {"disabledepthoffield"},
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
LABELS = {
    "aspect": "Game aspect ratio",
    "centredhud": "Centre the HUD",
    "hudaspect": "HUD width",
    "uiaspect": "Menu width",
    "handsaspect": "Hand placement",
    "fovmultiplier": "Field of view",
    "vsync": "VSync",
    "zeroview": "Game Boy Advance view",
    "widewalkarea": "Wider movement",
    "lobbyfps": "Public lobby FPS",
    "walkareapercent": "Extra width (%)",
    "wholebackgroundartwork": "Show full backgrounds",
    "wholevideos": "Show full videos",
    "largerlayouts": "Enlarge DS screens",
    "skipsplash": "Skip startup logo",
    "removecutscenebars": "Remove cutscene bars",
    "disablechromaticaberration": "Remove colour fringes",
    "disablevignette": "Remove dark corners",
    "disabledepthoffield": "Disable depth of field",
}
HINTS = {
    "showdescriptions": "Show extra help below each setting.",
    "lobbyfps": "Experimental. Enter Unlimited or 30 to 1000. Matches and private rooms stay unchanged.",
    "aspect": "Auto follows the shape of the game window.",
    "fovmultiplier": "1.00 keeps the original field of view.",
    "frameratelimit": "Set to 0 for no frame rate limit.",
    "windowsize": "For windowed mode, enter a size like 2560x1080 or leave blank for the game default.",
    "nativescale": "Show more of the world at the cost of smaller characters.",
    "centredhud": "Keep the HUD and side panels in the middle 16:9 area.",
    "zeroview": "Wide adds eight pixels on each side in Mega Man Zero 1 to 4.",
    "widewalkarea": "Experimental. Allow fighters to move farther apart in supported offline modes.",
    "walkareapercent": "How much extra space to use when wider movement is on.",
}


def words(name):
    """Split ordinary INI keys and folder names, preserving acronyms such as HUD."""
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])", " ", name.replace("_", " "))


def describe(game, name, key):
    first, *rest = words(key).split()
    label = " ".join([first] + [part if part.isupper() else part.lower() for part in rest])
    label = LABELS.get(name, label)
    hint = HINTS.get(name, "")
    if name == "uiaspect":
        label = {"WarriorsAbyss": "HUD width", "BladesAndBattles": "Menu and HUD width",
                 "DawnOfWar4": "Menu and HUD width", "FIST": "Title menu width",
                 "HyperLightDrifter": "Prompt width"}.get(game, label)
    if name in WIDTHS | {"handsaspect"}:
        if game == "Kena":
            hint = "Auto keeps the original centred layout. Full uses the entire window."
        elif name == "handsaspect":
            hint = "Choose 16:9 to keep the cards close together. Auto moves them to the edges."
        elif game == "DrunkenGoddessReflux" and name == "uiaspect":
            hint = "Also sets the width of story pictures."
        elif game == "SDGundamBA" and name == "uiaspect":
            hint = "Applies to menus and conversations."
        elif game not in PRESETS:
            hint = "Auto uses the full screen. Choose a narrower ratio to bring the edges closer."
    if game == "BladesAndBattles" and name == "frameratelimit":
        hint = "Enter Unlimited or a frame rate. Turn off VSync in the game to use this limit."
    if game == "GuiltyGearStrive" and name == "widewalkarea":
        hint = "Experimental. Only applies to offline Training entered from the main menu."
    return label, hint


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
        return "choice Wide|Original"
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


def rows(game, text):
    section = directive = ""
    seen = set()
    for line in text.splitlines():
        line = line.strip()
        if not line:
            continue
        if line.startswith((";", "#")):
            comment = line[1:].strip()
            if comment.startswith("@ui "):
                directive = comment[4:].strip()
            continue
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip()
            directive = ""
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
        spec, directive = directive, ""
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
        label, hint = describe(game, name, key)
        try:
            kind, low, high, options = control(spec or infer(game, name, value), key, value)
        except ValueError as error:
            raise ValueError(f"[{section}] {key} has {error}") from error
        yield (f"    {{{quote(section)}, {quote(key)}, {quote(label)}, {quote(value)}, "
               f"Kind::{kind}, {low}, {high}, {quote(options)}, {str(live).lower()}, {quote(hint)}}},")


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
