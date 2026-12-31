"""Choose wording by effect. For example, UIAspect can control just the HUD."""


def startup(screens, detail=""):
    return "Skip startup screens", f"Skips {screens}. Turn off for the normal startup.", detail


def hud(detail="", shortcut=""):
    return "HUD width", "16:9 brings the HUD closer to the centre. Auto uses the full window.", detail, shortcut


def menu(detail="", shortcut=""):
    return "Menu width", "16:9 centres the menus. Auto uses the full window.", detail, shortcut


def combined(detail, shortcut):
    return ("Menu and HUD width", "16:9 centres the menus and HUD. Auto uses the full window.",
            detail, shortcut)


def prompts(detail, shortcut):
    return ("Button prompt spacing", "16:9 brings button prompts closer together. Auto uses the full window.",
            detail, shortcut)


def console(detail):
    return ("Allow console commands", "Press ~ to enter Unreal Engine commands. Turn off to disable the shortcut.",
            detail)


def frame_limit(detail, hint="Set a limit from 1 to 1000 frames per second, or 0 for no cap."):
    return "Maximum frames per second", hint, detail


VSYNC = (
    "Sync frames to the display",
    "Enables VSync to reduce screen tearing. Turn off to show frames without waiting for a refresh.",
    "VSync can add input delay and limit the frame rate to the display refresh rate.",
)

FRINGE = (
    "Remove coloured outlines",
    "Removes coloured fringes along object edges in the 3D view. Turn off to keep the game's effect.",
    "Controls chromatic aberration.",
)
VIGNETTE = (
    "Remove dark corners",
    "Stops the game from darkening the corners of the 3D view. Turn off to keep the original shading.",
    "Controls the vignette effect.",
)
