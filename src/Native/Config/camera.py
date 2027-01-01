"""Player help for the fixes with separate gameplay camera or HUD controls."""

from common import FRINGE, VIGNETTE, console, hud, menu, prompts, startup


def camera(details, shortcut="Ctrl+Plus / Minus (0.05 steps), Ctrl+0 to reset"):
    return (
        "Gameplay field of view",
        "Higher values show more of the scene. Lower values zoom in. 1.00 keeps the usual view.",
        "Scales the vertical viewing angle from 0.50x to 2.00x. " + details, shortcut,
    )


HELP = {
    "FIST": {
        "disablechromaticaberration": FRINGE,
        "disablevignette": VIGNETTE,
        "enableconsole": console("Use the key below Esc on a US keyboard. Restart after changing this setting."),
        "hudaspect": hud(
            "Affects the main bar, skills, counters and quest text. Boss bars and prompts stay put.",
            "Ctrl+H"
        ),
        "uiaspect": menu("Affects the title menu and logo. The pause menu stays inside its TV screen.", "Ctrl+I"),
        "fovmultiplier": camera(
            "Only applies while the camera follows your character. Automatic screen fitting stays on."
        ),
    },
    "Kena": {
        "hudaspect": hud("Full also uses the entire window. Left Ctrl is bound to Dodge.", "Right Ctrl+U"),
        "uiaspect": menu(
            "Affects the title and pause menus and the Back prompt in Options. Full works like Auto.",
            "Right Ctrl+I"
        ),
        "fovmultiplier": camera(
            "Only affects gameplay, up to 175 degrees. Cutscenes and photo mode keep their own framing.",
            "Right Ctrl+Plus / Minus, Right Ctrl+Numpad 0 to reset"
        ),
        "skipintro": startup("the opening movie", "Movies during levels still play."),
    },
    "LiveALive": {
        "hudaspect": hud("Affects the field icons and battle panels.", "Ctrl+U"),
        "uiaspect": prompts("Applies to Present Day fighter selection and tutorials.", "Ctrl+I"),
        "enableconsole": console(
            "Use the grave accent key (`) without Shift. On a US keyboard it sits below Esc. "
            "Press it again to expand the console, then again to close it."
        ),
        "fovmultiplier": camera(
            "Applies during free roam and normal battle turns. Very wide views can reveal the edges of scenery."
        ),
        "disabledepthoffield": (
            "Keep nearby and distant scenery sharp",
            "Removes the blur in front of and behind the subject. Turn off to let the game decide what stays in focus.",
            "Controls depth of field.", "Ctrl+O",
        ),
        "disablechromaticaberration": FRINGE,
        "disablevignette": VIGNETTE,
    },
    "KyotoXanadu": {
        "hudaspect": hud(
            "Affects the minimap, battle panels, date, objectives and some tutorial guides.",
            "Right Ctrl+U (default)"
        ),
        "uiaspect": menu(
            "Also moves button prompts and the autosave and high-speed indicators.",
            "Right Ctrl+I (default)"
        ),
        "skipintro": startup("both studio logos", "The opening film still plays."),
        "fovmultiplier": camera(
            "Applies after the game's own field of view setting, up to 175 degrees. Story scenes keep their own angles.",
            "Right Ctrl+Plus / Minus, Right Ctrl+0 to reset (defaults)"
        ),
    },
    "MarvelsMidnightSuns": {
        "hudaspect": hud(shortcut="Right Ctrl+U"),
        "uiaspect": menu("Also moves dialogue choices.", "Right Ctrl+I"),
        "removecutscenebars": (
            "Fill the screen during cutscenes",
            "Shows more of the scene in conversations and cutscenes. Turn off to keep the original black bars.",
            "Recorded videos keep their original shape and may still have bars.",
        ),
        "skipintro": startup(
            "logos, notices and the title screen",
            "Agreements still appear if you need to accept them."
        ),
        "enableconsole": console("The game controls the key binding and available commands."),
        "fovmultiplier": camera(
            "Applies while you control the camera, up to 170 degrees. Cutscenes, card animations, photo mode and inspection keep their own zoom.",
            "Right Ctrl+Plus / Minus, Right Ctrl+0 to reset"
        ),
        "disablechromaticaberration": (*FRINGE, "Right Ctrl+J"),
        "disablevignette": (*VIGNETTE, "Right Ctrl+K"),
    },
    "Conscript": {
        "hudaspect": hud(
            "Affects health, stamina, ammo, quick selection and notifications. Game bindings take priority.",
            "Alt+U"
        ),
        "skipintro": startup("the logos and warnings"),
    },
}
