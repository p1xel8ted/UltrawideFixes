"""Player help for the native fighting game fixes."""
from common import FRINGE, VIGNETTE, VSYNC, console, startup


def movement(modes, details, shortcut=""):
    return {
        "widewalkarea": (
            "Let fighters move farther apart",
            f"Allows wider spacing in {modes}. Turn off to keep normal spacing and the wider view.",
            details, shortcut,
        ),
        "walkareapercent": (
            "Extra movement space (%)",
            "Use 0% for normal spacing or 100% for all the extra room beyond 16:9. "
            "The stage walls stay in place.",
            "Only affects windows wider than 16:9.",
        ),
    }


def smoothing(limits, modes="offline Training, Versus and Arcade"):
    return {
        "visualinterpolation": (
            "Smooth motion in local fights",
            f"Smooths motion above 60 FPS in {modes}. Adds up to 17 ms of "
            "visual delay. Turn off to restore the game's frame limit and VSync.",
            "Extra frames blend the last two positions. At 60 updates per second, the picture can trail "
            f"the fight by one update (16.7 ms). {limits} "
            "Sustained drops below 60 FPS can slow the fight.",
        ),
        "battlefps": (
            "Battle frame limit",
            "Sets the frame limit during smoothing. Enter 61 to 500 FPS or Unlimited.",
            "An invalid limit turns smoothing off.",
        ),
        "battlevsync": VSYNC,
    }


HELP = {
    "MVCI": {
        "monitorresolution": (
            "Use desktop resolution",
            "Uses your current desktop resolution, including ultrawide sizes missing from the game's "
            "settings. Turn off to use the game's selection.",
            "Fullscreen stays borderless either way.",
        ),
        "enableconsole": console(
            "Offline only. Unavailable during Fight Request, pending invitations, spectating and replays."
        ),
        "disablechromaticaberration": FRINGE,
        "disablevignette": VIGNETTE,
        **movement(
            "offline Training, Versus and Arcade",
            "Turn off Fight Request. Online play, invitations, spectators, replays and special camera "
            "angles keep the usual limits. Attacks still have the same reach. Reducing the space can "
            "move fighters closer immediately.",
        ),
        **smoothing("Fight Request must be off. Flashes can still jump."),
    },
    "Lion": {
        "enableconsole": console("Menus and local fights in disconnected tournament mode only. Removed everywhere else."),
        "disablechromaticaberration": FRINGE,
        "disablevignette": VIGNETTE,
        **movement(
            "local fights in disconnected tournament mode",
            "Online sessions, "
            "spectating and replays keep the original limits.", "F7",
        ),
        **smoothing(
            "Online sessions, spectating and replays keep the game's timing. Flashes can still jump.",
            "disconnected tournament mode",
        ),
    },
    "GranblueFantasyVersusRising": {
        "enableconsole": console(
            "Only in offline Training, Versus, Arcade and Survival. Removed everywhere else. "
            "The fight still reacts to the keys you type."
        ),
        "disablechromaticaberration": FRINGE,
        "disablevignette": VIGNETTE,
        "lobbyfps": (
            "Public lobby frame limit",
            "Enter a whole number from 30 to 1000 frames per second, or Unlimited for no cap. "
            "Use 30 for the game's original timing.",
            "Jumps and dives still update 30 times per "
            "second. Matches and private rooms keep their usual timing.",
        ),
        **movement(
            "offline fights such as Arcade, Versus and Training",
            "Also works in Survival. Online matches, replays, Story, tutorials and challenges keep "
            "the original limits. Some shots travel farther and assists can start farther away. "
            "Other attacks may fall short.",
        ),
        **smoothing(
            "Also works in Survival. Online matches, replays, Story, tutorials and challenges keep "
            "the usual 60 FPS. "
            "Flashes can still jump."
        ),
    },
    "GuiltyGearStrive": {
        "skipintro": startup("the opening notice, logos and save warning"),
        **movement(
            "offline fights and practice modes",
            "Works in Arcade, Versus, Survival, Training, Tutorial, Mission, Combo and local Team of 3 "
            "practice. Online play, matchmaking, network training and replays keep normal spacing. "
            "Attacks keep their usual reach. Reducing the space can move fighters closer immediately.",
        ),
        "enableconsole": console("Menus and offline fights only. Unavailable while waiting for a match, online and in replays."),
        "disablechromaticaberration": FRINGE,
        **smoothing(
            "Also works in the other offline fights and practice modes. Online play, matchmaking, "
            "network training and replays keep the usual 60 FPS."
        ),
    },
}
