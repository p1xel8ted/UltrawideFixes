"""Player help for the native fixes with their own display and layout controls."""

from common import VSYNC, combined, frame_limit, hud, menu, prompts, startup

SKIP_LOGOS = startup("the studio logos")

HELP = {
    "9thDawnII": {
        "enabled": (
            "Fit the game to widescreen",
            "Fits the fullscreen view and title menu without stretching. Turn off for the original "
            "view and panel positions.",
            "This also lets you change the zoom and centre the side panels. "
            "Borderless fullscreen and the logo skip work independently.",
        ),
        "nativescale": (
            "Draw at full screen resolution",
            "In fullscreen, each game pixel fills one screen pixel. Turn off to keep the zoom "
            "from the launcher.",
            "If your screen has more pixels than the launcher setting, you see more of the world "
            "but characters and text look smaller.",
        ),
        "centredhud": (
            "Bring side panels closer",
            "Keeps the gauges and panels in the middle 16:9 area. Turn off to leave them at the screen edges.",
            "Only changes the layout on screens wider than 16:9.",
        ),
        "borderlesswindow": (
            "Use borderless fullscreen",
            "Uses a borderless window to reduce flashing when you press Alt+Tab. "
            "Turn off for the game's usual fullscreen mode.",
            "This leaves windowed mode alone.",
        ),
        "skipsplash": (
            "Shorten the Valorware logo",
            "Shows the startup logo for just a moment. Turn off to play the full animation.",
            "",
        ),
    },
    "BladesAndBattles": {
        "uiaspect": combined("Affects the main menu and player bars.", "Ctrl+U"),
        "nativeresolution": (
            "Add the desktop resolution",
            "Adds your desktop size to the game's resolution list and selects it the first time. "
            "Turn off for the original list.",
            "After the first launch, the game remembers your selection.",
        ),
        "followscreensize": (
            "Refit the view after resizing",
            "Redraws the 3D view to fit the resized window. Turn off to keep the old shape, "
            "which can stretch the picture.",
            "The game already updates the view when a scene loads or you change resolution in its settings.",
        ),
        "frameratelimit": frame_limit(
            "Accepts whole numbers from 0 to 2,147,483,647. Zero also removes the cap.",
            "Enter a frame rate or Unlimited for no cap. Turn off VSync in the game to use this limit."
        ),
        "skipintro": startup("the logos and the 'Press any button' prompt"),
    },
    "CastlevaniaDominusCollection": {
        "largerlayouts": (
            "Enlarge the DS screens",
            "Uses extra space in windows wider than 16:9 to make the screens and touch hints larger. "
            "Turn off for the original sizes.",
            "Each layout grows until it meets a window edge. The stacked DS layout already fills "
            "the height, so it stays the same.",
        ),
        "skiplogos": startup("the rating, company logos and warnings"),
    },
    "DawnOfWar4": {
        "uiaspect": combined("Affects the menu tabs, minimap and battle panels.", "Ctrl+U"),
        "nativeresolution": (
            "List all monitor resolutions",
            "Lists all supported sizes and uses your desktop resolution until you pick one. "
            "Turn off for the game's usual list and starting size.",
            "The game normally limits the starting size to 2560x1440.",
        ),
        "wholebackgroundartwork": (
            "Show full title and loading art",
            "Fits the whole picture on ultrawide screens. Turn off to fill the width and crop "
            "the top and bottom.",
            "Fitting the artwork can leave space on either side. This only affects windows wider than 16:9.",
        ),
        "wholevideos": (
            "Show videos without cropping",
            "Shows the full video frame with bars at the sides. Turn off to fill the width and "
            "crop the top and bottom.",
            "Only affects videos that normally fill the width of a window wider than 16:9.",
        ),
        "skipintro": startup("the logos, health warning and 'Press any key' prompt"),
    },
    "DrunkenGoddessReflux": {
        "uiaspect": menu(
            "Also affects story pictures. Framed scenes such as the title movie stay at 16:9.",
            "Ctrl+U"
        ),
        "hudaspect": hud("Affects panels during exploration and card games. Hand position is separate."),
        "handsaspect": (
            "Hand position at the table",
            "Auto moves your hands towards the screen edges. Choose 16:9 to keep them close "
            "to the goddess.",
            "The Change and Lock In banners and the drinking hand move too. The hands stay between "
            "16:9 and the full width.", "Ctrl+H",
        ),
        "frameratelimit": frame_limit("Replaces the game's 30 or 60 FPS limit. VSync can still cap the frame rate."),
        "vsync": VSYNC,
        "skipintro": startup(
            "the logos, notice and opening movie",
            "The first startup plays normally so you can choose a language."
        ),
    },
    "HyperLightDrifter": {
        "aspect": (
            "Shape of the game view",
            "Auto follows the window as you resize it. Pick a ratio to lock the view, "
            "such as 16:9 for the original framing.",
            "Wider ratios reveal more to the sides. Taller ratios reveal more above and below. "
            "Custom ratios require whole numbers.",
        ),
        "hudaspect": hud(
            "Moves the player gauges. The width must fit the game view and the window.",
            "Left Alt+U (alternatives: Left Alt+Y or F6)"
        ),
        "uiaspect": prompts(
            "Moves map and inventory prompts. The width must fit the game view and the window.",
            "Left Alt+I (alternatives: Left Alt+O or F7)"
        ),
        "skipintrologos": SKIP_LOGOS,
    },
    "MegaManZeroZX": {
        "zeroview": (
            "View in Mega Man Zero 1 to 4",
            "Wide reveals 8 extra pixels on each side. Full also reveals 16 above and below. "
            "Original keeps the Game Boy Advance view.",
            "Original is 240x160, Wide is 256x160 and Full is 256x192, drawn a little smaller to fit. "
            "Z Chaser keeps the original size to fit its frames. The ZX games are unaffected.", "Ctrl+V",
        ),
        "skipintro": SKIP_LOGOS,
    },
    "SDGundamBA": {
        "uiaspect": menu("Also affects conversations and the movie player."),
        "hudaspect": hud("Affects mission panels and banners.", "Ctrl+U"),
        "windowsize": (
            "Window resolution in pixels",
            "In windowed mode, enter a size like 2560x1080. Leave it blank to use the game's selected resolution.",
            "Use a width of 640 to 30000 pixels and a height of 360 to 30000 pixels. "
            "Fullscreen uses the desktop resolution.",
        ),
        "frameratelimit": frame_limit(
            "60 FPS is the original limit. Above 60 FPS the fix adjusts jump timing to keep jump height close to normal. VSync can still cap the frame rate."
        ),
        "skipintro": startup("the logos, autosave notice and opening movie"),
    },
    "WarriorsAbyss": {
        "uiaspect": hud(
            "Affects the battle display only. Menus stay centred. Ratios below 16:9 use the full width.",
            "Ctrl+U"
        ),
        "skipintro": SKIP_LOGOS,
    },
}
