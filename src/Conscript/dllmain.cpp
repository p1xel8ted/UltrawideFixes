#include <windows.h>
#include <shlobj.h>
#pragma comment(lib, "shell32.lib")
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>
#include <intrin.h>
#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>
#include "Runner.h"
#include "Layout.h"

// CONSCRIPT ultrawide fix.
// The game keeps two sizes: renderW x renderH for the world and GAME_WIDTH x GAME_HEIGHT for menus.
// The world gets the window's shape. Menus keep the shape they were drawn for and sit in the middle.

static NativeDisplay::MonitorTimer g_monitor;
static char g_ini[MAX_PATH];

static Builtin b_guiSize{ "display_set_gui_size" }, b_guiMaximise{ "display_set_gui_maximise" },
    b_windowSize{ "window_set_size" }, b_stretched{ "draw_sprite_stretched" }, b_stretchedExt{ "draw_sprite_stretched_ext" },
    b_surfaceStretched{ "draw_surface_stretched" }, b_surfaceStretchedExt{ "draw_surface_stretched_ext" },
    b_matrixBuild{ "matrix_build" }, b_matrixSet{ "matrix_set" }, b_rectangleColour{ "draw_rectangle_color" },
    b_borderless{ "window_enable_borderless_fullscreen" }, b_string{ "string" }, b_replace{ "string_replace" },
    b_keyDown{ "keyboard_check" }, b_getBorderless{ "window_get_borderless_fullscreen" },
    b_drawPart{ "draw_surface_part_ext" }, b_assetIndex{ "asset_get_index" },
    b_spriteWidth{ "sprite_get_width" }, b_spriteHeight{ "sprite_get_height" }, b_drawSprite{ "draw_sprite_ext" },
    b_spritePart{ "draw_sprite_part_ext" };

static Target t_release{ "GameMaker temporary value cleanup",
    "48 83 EC 28 4C 8B C1 8B 49 0C 83 E1 1F BA 01 00 00 00 D3 E2 F6 C2 46 74 09 49 8B C8 E8 ?? ?? ?? ?? 90 48 83 C4 28 C3" };

static void ReleaseValue(RValue& value)
{
    using ReleaseFn = void (*)(RValue*);
    reinterpret_cast<ReleaseFn>(t_release.at)(&value);
}

static int *v_gameWidth, *v_gameHeight, *v_renderW, *v_renderH, *v_zoom, *v_guiScale, *v_mapScale, *v_inventory, *v_optionName, *v_resolution, *v_savedResolution,
    *v_splashCount, *v_roomLock;

static HWND g_window;
static int g_hudChoice = 1, g_uiChoice = 1;
static Builtin b_getSpeed{ "game_get_speed" }, b_setSpeed{ "game_set_speed" };
static int g_rate;
static bool g_rateAvailable;
static double g_presetWidth, g_presetHeight;
static double g_clientWidth, g_clientHeight;
static double g_screenWidth, g_screenHeight;
static Layout g_layout;
static Placement g_place;
static bool g_fittingPage, g_pauseDrawn, g_slotsDrawn;
static Section g_pauseCalls, g_storageCalls, g_upgradeCalls, g_tradeCalls;
static bool g_drawing;
static bool g_inPicture, g_extendTitle, g_titleDrawn;
static Target t_mainMenu;
static Scenery g_scenery;

static BOOL CALLBACK FindGameWindow(HWND window, LPARAM)
{
    DWORD process = 0;
    char name[32] = {};
    GetWindowThreadProcessId(window, &process);
    GetClassNameA(window, name, sizeof(name));
    if (process != GetCurrentProcessId() || strcmp(name, "YYGameMakerYY")) return TRUE;
    g_window = window;
    return FALSE;
}

static bool ReadClient(double& width, double& height)
{
    if (!g_window || !IsWindow(g_window))
    {
        g_window = nullptr;
        EnumThreadWindows(GetCurrentThreadId(), &FindGameWindow, 0);
        if (!g_window) EnumWindows(&FindGameWindow, 0);
    }
    RECT r{};
    if (!g_window || IsIconic(g_window) || !GetClientRect(g_window, &r) || r.right < 100 || r.bottom < 100) return false;
    width = r.right;
    height = r.bottom;
    return true;
}

static void ReadMonitor(double& width, double& height)
{
    MONITORINFO info{ sizeof(info) };
    HMONITOR monitor = MonitorFromWindow(g_window, MONITOR_DEFAULTTOPRIMARY);
    if (!GetMonitorInfoA(monitor, &info)) return;
    width = info.rcMonitor.right - info.rcMonitor.left;
    height = info.rcMonitor.bottom - info.rcMonitor.top;
}

// Put the interface layer in the middle of the window. The pointer follows the same offset.
static void PlaceInterface(void* self, void* other)
{
    if ((!g_layout.changed && !g_fittingPage) || !(g_clientHeight > 0)) return;
    g_place = Place(g_layout, g_clientWidth, g_clientHeight, g_fittingPage);
    RValue result{}, args[4]{};
    args[0].real = args[1].real = g_place.pixels;
    args[2].real = g_place.left;
    args[3].real = g_place.top;
    b_guiMaximise.Fn()(&result, self, other, 4, args);
}

static BuiltinFn o_guiSize;
static void GuiSize(RValue* result, void* self, void* other, int argc, RValue* args)
{
    o_guiSize(result, self, other, argc, args);
    PlaceInterface(self, other);
}

// The game asks for a window the size of its menus. Ask for one the size of the picture instead.
static BuiltinFn o_windowSize;
static void WindowSize(RValue* result, void* self, void* other, int argc, RValue* args)
{
    if (argc == 2 && Number(&args[0]) == g_layout.menu && Number(&args[1]) == g_layout.height)
    {
        // A menu selection requests the advertised window. A subsequent manual
        // resize changes the view without changing the saved preset.
        double screenWidth = 0, screenHeight = 0;
        ReadMonitor(screenWidth, screenHeight);
        if (!(screenWidth > 0 && screenHeight > 0)) return o_windowSize(result, self, other, argc, args);
        Layout selected = DisplayLayout(g_presetWidth, g_presetHeight, screenWidth, screenHeight, screenWidth, screenHeight, 0);
        double width = selected.view, height = selected.height;
        if (width > screenWidth || height > screenHeight)
        {
            width = screenWidth;
            height = screenHeight;
        }
        Log("Window size %.0fx%.0f changed to %.0fx%.0f.", g_layout.menu, g_layout.height, width, height);
        RValue size[2]{ { width }, { height } };
        o_windowSize(result, self, other, 2, size);
        return;
    }
    o_windowSize(result, self, other, argc, args);
}

static ScriptFn o_setRes;
static RValue* SetRes(void* self, void* other, RValue* result, int argc, RValue** args)
{
    if (argc != 2 || !args) return o_setRes(self, other, result, argc, args);
    g_presetWidth = Number(args[0]);
    g_presetHeight = Number(args[1]);
    ReadMonitor(g_screenWidth, g_screenHeight);
    double width = g_clientWidth > 0 ? g_clientWidth : g_screenWidth;
    double height = g_clientHeight > 0 ? g_clientHeight : g_screenHeight;
    if (!(width > 0 && height > 0 && g_presetWidth > 0 && g_presetHeight > 0))
        return o_setRes(self, other, result, argc, args);
    Layout next = DisplayLayout(g_presetWidth, g_presetHeight, width, height, g_screenWidth, g_screenHeight, g_hudChoice);
    g_fittingPage = false;
    g_layout = next;
    g_scenery = {};
    if (!next.changed)
    {
        Log("Resolution %.0fx%.0f suits the %.0fx%.0f window, left alone.", g_presetWidth, g_presetHeight, width, height);
        return o_setRes(self, other, result, argc, args);
    }
    Log("Resolution %.0fx%.0f for a %.0fx%.0f window: world %.0fx%.0f, menus %.0f wide, HUD %.0f wide, interface scale %.3f.",
        g_presetWidth, g_presetHeight, width, height, next.view, next.height, next.menu, next.hud, next.scale);
    RValue w{ next.menu }, h{ next.height };
    RValue* sized[2]{ &w, &h };
    return o_setRes(self, other, result, 2, sized);
}

static ScriptFn o_renderSize;
static RValue* RenderSize(void* self, void* other, RValue* result, int argc, RValue** args)
{
    if (!g_layout.changed || argc != 2) return o_renderSize(self, other, result, argc, args);
    RValue w{ g_layout.view }, h{ g_layout.height };
    RValue* sized[2]{ &w, &h };
    RValue* value = o_renderSize(self, other, result, 2, sized);
    // The game works the zoom out from the width, which would crop a wide view.
    double before = GlobalNumber(v_zoom), zoom = std::round(g_layout.scale);
    SetGlobal(v_zoom, zoom);
    Log("World zoom %.0f changed to %.0f.", before, zoom);
    return value;
}

// Runs the game's resolution switch, then sets the interface scale from its last lines.
static EventFn o_chooseSize;
static void ChooseSize(void* self, void* other)
{
    o_chooseSize(self, other);
    if (!g_layout.changed) return;
    double before = GlobalNumber(v_guiScale);
    SetGlobal(v_guiScale, g_layout.scale);
    SetGlobal(v_mapScale, g_layout.scale);
    if (before != g_layout.scale) Log("Interface scale %.3f changed to %.3f.", before, g_layout.scale);
}

// Close-up pictures are placed with the ratio of menu width to world width, so they need the menu width twice.
template <int Index>
struct CloseUp
{
    static ScriptFn original;
    static RValue* Run(void* self, void* other, RValue* result, int argc, RValue** args)
    {
        double width = GlobalNumber(v_renderW);
        if (!g_layout.changed || width != g_layout.view || width == g_layout.menu) return original(self, other, result, argc, args);
        SetGlobal(v_renderW, g_layout.menu);
        RValue* value = original(self, other, result, argc, args);
        if (GlobalNumber(v_renderW) == g_layout.menu) SetGlobal(v_renderW, width);
        return value;
    }
};
template <int Index> ScriptFn CloseUp<Index>::original;

// Anything stretched over the whole menu width (the picture, fades, dims, blood) covers the window.
static bool Cover(double& x, double& width)
{
    if (!g_drawing || !g_layout.changed || g_place.side <= 0 || std::fabs(x) > 1 || width < g_layout.menu - 1) return false;
    if (std::fabs(width - g_layout.menu) > 2) return false;
    x = -g_place.side - 1;
    width = g_place.right + 1 - x;
    return true;
}

template <int First>
static bool CoverArgs(int argc, RValue* args, RValue* wide)
{
    if (argc < First + 4 || argc > 9) return false;
    double x = Number(&args[First]), width = Number(&args[First + 2]);
    if (!Cover(x, width)) return false;
    memcpy(wide, args, argc * sizeof(RValue));
    wide[First] = { x };
    wide[First + 2] = { width };
    return true;
}

// Draw_74 presents the colour-corrected scene before any of the menu text.
// Use the same surface while it is live. The GUI and the world stay where they are.
static void ExtendTitle(void* self, void* other, const RValue* picture)
{
    if (!g_extendTitle || !g_inPicture || g_scenery.margin <= 0) return;
    RValue title{};
    ((ScriptFn)t_mainMenu.at)(self, other, &title, 0, nullptr);
    if (!(Number(&title) > 0)) return;

    double w = GlobalNumber(v_renderW), h = GlobalNumber(v_renderH);
    double x = Number(picture + 1), y = Number(picture + 2);
    double width = Number(picture + 3), height = Number(picture + 4);
    if (!(w == g_layout.view && h == g_layout.height && width > 0 && height > 0 &&
        std::isfinite(x) && std::isfinite(y))) return;
    double span = width * g_scenery.width;
    RepeatSides(x + width / 2, span, x, x + width, [&](double centre, int direction) {
        double start = centre - direction * span / 2;
        RValue result{}, args[] = { picture[0], { w * g_scenery.margin }, { 0 },
            { w * g_scenery.width }, { h }, { start }, { y }, { direction * width / w },
            { height / h }, { 0xFFFFFF }, { 1 } };
        b_drawPart.Fn()(&result, self, other, _countof(args), args);
        g_titleDrawn = true;
    });
}

static bool FindSprite(void* self, void* other, const char* name, double w, double h, RValue& sprite)
{
    // asset_get_index reads the character pointer from a borrowed GameMaker string.
    RValue arg{};
    arg.kind = 1;
    arg.pointer = &name;
    b_assetIndex.Fn()(&sprite, self, other, 1, &arg);
    if (sprite.kind != 15 && !(Number(&sprite) >= 0))
    {
        Log("Sprite %s not found. Keeping the original drawing.", name);
        return false;
    }
    RValue width{}, height{};
    b_spriteWidth.Fn()(&width, self, other, 1, &sprite);
    b_spriteHeight.Fn()(&height, self, other, 1, &sprite);
    bool match = Number(&width) == w && Number(&height) == h;
    Log("Sprite %s %.0fx%.0f. %s", name, Number(&width), Number(&height),
        match ? "Size verified." : "Unexpected size, keeping the original drawing.");
    return match;
}

#include "Effects.h"
#include "Scenery.h"

static void RunWith(double width, bool draws, EventFn event, void* self, void* other);

static void DrawMenu(EventFn event, void* self, void* other)
{
    if (!g_layout.changed || g_layout.view <= g_layout.menu || !(g_layout.height > 0))
        return event(self, other);
    double width = Narrower(g_uiChoice, g_layout.view / g_layout.height)
        ? EvenWidth(g_layout.height, Aspects[g_uiChoice].across / 9.0) : g_layout.view;
    if (width == g_layout.menu) return event(self, other);
    RunWith(width, true, event, self, other);
}

static EventFn o_skipPrompt;
static void SkipPrompt(void* self, void* other) { DrawMenu(o_skipPrompt, self, other); }
static EventFn o_heading;
static void Heading(void* self, void* other) { DrawMenu(o_heading, self, other); }

// The main menu draws a separate black fade under its controls. Its sprite
// has a bottom-centre origin and extends 70 art pixels below the screen.
static EventFn o_titleMenu;
static void TitleMenu(void* self, void* other)
{
    if (g_layout.changed && g_place.side > 0)
    {
        static RValue sprite{};
        static const bool found = FindSprite(self, other, "spr_executionRoom_gradient", 556, 160, sprite);
        double scale = GlobalNumber(v_guiScale);
        if (found && scale > 0)
        {
            RepeatSides(g_layout.menu / 2, 556 * scale, -g_place.side, g_place.right, [&](double centre, int direction) {
                RValue result{}, args[] = { sprite, { 0 }, { centre }, { g_layout.height + 70 * scale },
                    { direction * scale }, { scale }, { 0 }, { 0 }, { 1 } };
                b_drawSprite.Fn()(&result, self, other, _countof(args), args);
            });
        }
    }
    DrawMenu(o_titleMenu, self, other);
}

template <int First, int Index>
struct Stretch
{
    static BuiltinFn original;
    static void Run(RValue* result, void* self, void* other, int argc, RValue* args)
    {
        if constexpr (Index == 1)
        {
            if (argc == 8 && args && HideShading(self, other, args[0])) return;
        }
        RValue wide[9];
        bool covered = CoverArgs<First>(argc, args, wide);
        original(result, self, other, argc, covered ? wide : args);
        if (Index == 2 && covered && argc == 5) ExtendTitle(self, other, wide);
    }
};
template <int First, int Index> BuiltinFn Stretch<First, Index>::original;

typedef void (*RectangleFn)(float x1, float y1, float x2, float y2, bool outline);
static RectangleFn o_rectangle;
static void Rectangle(float x1, float y1, float x2, float y2, bool outline)
{
    double x = x1, width = (double)x2 - x1;
    if (!outline && Cover(x, width))
    {
        x1 = (float)x;
        x2 = (float)(x + width);
    }
    o_rectangle(x1, y1, x2, y2, outline);
}

static void MoveDrawing(void* self, void* other, double x)
{
    RValue matrix{}, args[9]{};
    args[0].real = x;
    args[6].real = args[7].real = args[8].real = 1;
    b_matrixBuild.Fn()(&matrix, self, other, 9, args);
    RValue result{}, world[2]{ { 2 }, matrix };
    b_matrixSet.Fn()(&result, self, other, 2, world);
    ReleaseValue(matrix);
}

// Runs an event with a wider screen width, drawing from that width's left edge.
static void RunWith(double width, bool draws, EventFn event, void* self, void* other)
{
    double previous = GlobalNumber(v_gameWidth);
    if (!std::isfinite(previous) || !SetGlobal(v_gameWidth, width)) return event(self, other);
    if (draws) MoveDrawing(self, other, (g_layout.menu - width) / 2);
    event(self, other);
    if (draws) MoveDrawing(self, other, 0);
    if (GlobalNumber(v_gameWidth) == width) SetGlobal(v_gameWidth, previous);
}

// HUD pieces read the screen width when they appear and when they draw. Give them the HUD's own width.
template <int Index, bool Draws>
struct HudEvent
{
    static EventFn original;
    static void Run(void* self, void* other)
    {
        // The health and stamina bars are also part of the inventory page.
        bool move = g_layout.changed && g_layout.hud != g_layout.menu && !(GlobalNumber(v_inventory) > 0);
        if (move) RunWith(g_layout.hud, Draws, original, self, other);
        else original(self, other);
    }
};
template <int Index, bool Draws> EventFn HudEvent<Index, Draws>::original;

// Blood from a hit comes in from the side of the screen the hit came from.
static EventFn o_bloodPlace, o_bloodDraw;
static void BloodPlace(void* self, void* other)
{
    if (g_layout.changed) RunWith(g_layout.view, false, o_bloodPlace, self, other);
    else o_bloodPlace(self, other);
}

static void BloodDraw(void* self, void* other)
{
    if (g_layout.changed) RunWith(g_layout.view, true, o_bloodDraw, self, other);
    else o_bloodDraw(self, other);
}

// The game paints black borders just outside the menu area. They would cover the sides of the picture.
static EventFn o_blackBorders;
static void BlackBorders(void* self, void* other)
{
    if (!g_layout.changed && !g_fittingPage) o_blackBorders(self, other);
}

// Cover overflow from the paper pages when there is no title scene behind them.
static void DrawSides(void* self, void* other)
{
    if (!g_layout.changed || g_place.side <= 0) return;
    double right = g_place.right + 1;
    const double sides[2][2] = { { -g_place.side - 1, -1 }, { g_layout.menu, right } };
    for (auto& side : sides)
    {
        RValue result{}, args[9]{};
        args[0].real = side[0];
        args[2].real = side[1];
        args[3].real = g_layout.height;
        b_rectangleColour.Fn()(&result, self, other, 9, args);
    }
}

// Match the artwork as well as the compiled page event. Other sprites in
// the same event include the text, selection boxes and photographs.
struct PaperLayer
{
    const char* name;
    Sample first = { 160, 320 }, second = {};
    int height = 300, originY = 150, storageShift = 0;
    RValue sprite{};
    bool checked = false, valid = false;

    bool Matches(void* self, int id)
    {
        if (!checked)
        {
            valid = FindSprite(self, self, name, 480, height, sprite);
            checked = true;
        }
        if (!valid) return false;
        return (sprite.kind == 15 ? *(const int*)&sprite : Number(&sprite)) == id;
    }
};

// Sell uses the equipped bag until the player switches to selling from
// storage. Keep the same pattern and trim on both appearances of each bag.
static PaperLayer g_bags[] = {
    { "spr_inv_bg_english" }, { "spr_inv_bg_french" }, { "spr_inv_bg_german" }, { "spr_inv_bg_khaki" },
    { "spr_inv_bg_gold", { 100, 124 }, { 356, 388 }, 300, 150, 114 },
    { "spr_inv_bg_silver", { 100, 124 }, { 356, 388 }, 300, 150, 114 },
    { "spr_inv_bg_patriot", { 4, 44 }, { 404, 476 } }
};

struct PaperPage
{
    const char* event;
    Target background;
    PaperLayer layers[5];
    bool usesBag = false;
    Section* track = nullptr;
    Section calls;
};

// The two empty samples on a shadow mean its opacity varies vertically,
// so it can scale across.
static PaperPage g_pages[] = {
    { "gml_Object_obj_save_file_control_Draw_64",
      { "Load paper", "F3 0F 11 54 24 28 F3 0F 11 64 24 20 0F 57 D2 49 8B CD E8 ?? ?? ?? ??" },
      { { "spr_load_bg" }, { "spr_map_overlay", {}, {}, 270, 0 } } },
    { "gml_Object_obj_options_control_Draw_64",
      { "Options paper", "F3 0F 11 64 24 20 F3 44 0F 10 15 ?? ?? ?? ?? 41 0F 28 D2 49 8B CC E8 ?? ?? ?? ??" },
      { { "spr_options_background" }, { "spr_map_overlay", {}, {}, 270, 0 } } },
    { "gml_Object_obj_results_control_Draw_64",
      { "Records paper", "F3 0F 11 54 24 28 F3 0F 11 64 24 20 41 0F 28 D3 49 8B CF E8 ?? ?? ?? ??" },
      { { "spr_ranking_bg" } } },
    { "gml_Object_obj_challenge_control_Draw_64",
      { "Challenges board", "F3 0F 11 64 24 20 F3 44 0F 10 2D ?? ?? ?? ?? 41 0F 28 D5 49 8B CE E8 ?? ?? ?? ??" },
      { { "spr_challenge_screen" } } },
    { "gml_Object_obj_param_control_Draw_64",
      { "New game paper", "F3 44 0F 11 5C 24 38 F3 0F 11 4C 24 30 F3 0F 11 54 24 28 F3 0F 11 64 24 20 41 0F 28 D6 49 8B CD E8 ?? ?? ?? ??" },
      { { "spr_gameDifficulty" }, { "spr_gameDifficulty_DLC" }, { "spr_gameParameters" }, { "spr_gameParameters_DLC" },
        { "spr_map_overlay", {}, {}, 270, 0 } } },
    { "gml_Object_obj_pause_control_Draw_64",
      { "Pause notebook", "F3 0F 11 64 24 20 F3 44 0F 10 25 ?? ?? ?? ?? 41 0F 28 D4 49 8B CF E8 ?? ?? ?? ??" },
      { { "spr_pause_bg", { 60, 188 }, { 292, 420 } } }, false, &g_pauseCalls },
    { "gml_Object_obj_costumeSelect_control_Draw_64",
      { "Costumes", "F3 0F 11 64 24 20 F3 44 0F 10 2D ?? ?? ?? ?? 41 0F 28 D5 49 8B CF E8 ?? ?? ?? ??" },
      { { "spr_costumeSelect_bg", { 48, 176 }, { 288, 416 } } } },
    { "gml_Object_obj_inv_control_Draw_64",
      { "Inventory cloth", "45 0F 57 ED F3 44 0F 11 6C 24 38 F3 0F 11 4C 24 30 F3 0F 11 54 24 28 F3 0F 11 64 24 20 41 0F 28 D4 49 8B CF E8 ?? ?? ?? ??" },
      { { "spr_inv_beltbuckle", { 144, 336 }, {}, 26, 13 },
        { "spr_itembox_shadows", {}, {}, 95, 0 }, { "spr_map_overlay", {}, {}, 270, 0 } }, true },
    { "gml_Object_obj_itembox_shadows_Draw_64",
      { "Storage shadow", "F3 0F 11 64 24 20 F3 44 0F 10 15 ?? ?? ?? ?? 41 0F 28 D2 48 8B CE E8 ?? ?? ?? ??" },
      { { "spr_itembox_shadows", {}, {}, 95, 0 }, { "spr_inv_beltbuckle", { 144, 336 }, {}, 26, 13 } }, false, &g_storageCalls },
    { "gml_Object_obj_notes_control_Draw_64",
      { "Files paper", "45 0F 57 E4 F3 44 0F 11 64 24 38 F3 0F 11 4C 24 30 F3 0F 11 54 24 28 F3 0F 11 64 24 20 41 0F 28 D3 49 8B CF E8 ?? ?? ?? ??" },
      { { "spr_notes_bg", { 126, 326 } }, { "spr_map_overlay", {}, {}, 270, 0 } } },
    { "gml_Object_obj_notes_viewControl_Draw_64",
      { "Document paper", "F3 0F 11 64 24 28 F3 0F 11 6C 24 20 48 8B 8D ?? ?? ?? ?? E8 ?? ?? ?? ??" },
      { { "spr_notes_view" } } },
    { "gml_Object_obj_trade_control_Draw_64",
      { "Trade paper", "F3 0F 11 64 24 20 F2 0F 5A DE 41 0F 28 D3 F2 48 0F 2C D0 48 8B 8D ?? ?? ?? ?? E8 ?? ?? ?? ??" },
      { { "spr_trade_bg", { 72, 200 }, { 288, 416 } }, { "spr_sell_bg", { 60, 125 }, { 310, 400 } },
        { "spr_map_overlay", {}, {}, 270, 0 } }, true, &g_tradeCalls },
    { "gml_Object_obj_upgrade_control_Draw_64",
      { "Upgrade paper", "F3 0F 11 7C 24 20 0F 28 DE 41 0F 28 D5 4C 8B BD ?? ?? ?? ?? 49 8B CF E8 ?? ?? ?? ??" },
      { { "spr_upgrade_bg" }, { "spr_upgrade_bottom", { 48, 176 }, { 288, 416 }, 107, 107 },
        { "spr_map_overlay", {}, {}, 270, 0 } }, false, &g_upgradeCalls }
};

static PaperLayer* PageLayer(void* self, ULONG_PTR caller, int id)
{
    for (PaperPage& page : g_pages)
    {
        if (!page.calls.Contains(caller)) continue;
        for (PaperLayer& layer : page.layers)
        {
            if (!layer.name) break;
            if (layer.Matches(self, id)) return &layer;
        }
        if (page.usesBag)
        {
            for (PaperLayer& bag : g_bags)
                if (bag.Matches(self, id)) return &bag;
        }
        break;
    }
    return nullptr;
}

using SpriteFn = void (*)(void*, int, float, float, float, float, float, float, int, float);
static SpriteFn o_sprite;
static void PageSprite(void* self, int id, float frame, float x, float y, float xs, float ys, float angle, int tint, float alpha)
{
    ULONG_PTR caller = (ULONG_PTR)_ReturnAddress();
    if (g_pauseCalls.Contains(caller)) g_pauseDrawn = true;
    bool storage = g_storageCalls.Contains(caller);
    if (storage || g_upgradeCalls.Contains(caller) || g_tradeCalls.Contains(caller)) g_slotsDrawn = true;
    bool taller = g_fittingPage && g_place.top > 0;
    if ((g_layout.changed || g_fittingPage) && (g_place.side > 0 || taller) && angle == 0 && xs != 0 && ys != 0 &&
        std::isfinite(xs) && std::isfinite(ys))
    {
        PaperLayer* layer = PageLayer(self, caller, id);
        double dx = x - g_layout.menu / 2;
        double shift = layer && std::fabs(dx) >= 1 ? layer->storageShift : 0;
        bool belt = layer && storage && layer->height == 26 && xs > 0 && std::fabs(dx - 231 * xs) < 1;
        if (layer && (belt || std::fabs(dx - shift * xs) < 1))
        {
            double extra = (g_place.right + g_place.side - g_layout.menu) / g_layout.scale;
            // Categories turns the sheet over. Keep the spare pixel on the
            // correct side of the page when the client has an odd width.
            double margin = xs > 0 ? g_place.side : g_place.right - g_layout.menu;
            double origin = x - (240 + shift + margin / g_layout.scale) * xs;
            // Storage starts its belt at the divider. Keep the buckle there
            // and only extend the leather when the right tip is visible.
            if (belt)
            {
                origin = x - 240.0 * xs;
                extra = (g_place.right - x) / xs - 240;
            }
            if (!layer->first.right)
            {
                double span = (480 + extra) * xs;
                x = (float)(origin + span / 2);
                xs = (float)(span / 480);
                // A 16:9 page fitted to a taller client reveals the top and
                // bottom of the cloth. Fit its shadows to those edges too.
                if (taller)
                {
                    double stretch = g_clientHeight / (g_place.pixels * g_layout.height);
                    y = (float)(y * stretch - g_place.top / g_place.pixels);
                    ys = (float)(ys * stretch);
                }
            }
            else if (PaperStrips(extra, [&](double source, double width, double dest, int direction) {
                RValue result{}, args[] = { layer->sprite, { 0 }, { source }, { 0 }, { width }, { (double)layer->height },
                    { origin + dest * xs }, { y - layer->originY * ys }, { direction * xs }, { ys }, { (double)(tint & 0xFFFFFF) }, { alpha } };
                b_spritePart.Fn()(&result, self, self, _countof(args), args);
            }, layer->first, layer->second, shift)) return;
        }
    }
    o_sprite(self, id, frame, x, y, xs, ys, angle, tint, alpha);
}

static EventFn o_optionsPage, o_savePage, o_mapEnd;
static void OptionsPage(void* self, void* other)
{
    if (!g_titleDrawn) DrawSides(self, other);
    o_optionsPage(self, other);
}

static void SavePage(void* self, void* other)
{
    if (!g_titleDrawn) DrawSides(self, other);
    o_savePage(self, other);
}

// Cover stray markers outside the movable sheet with the game's blank
// grid. Draw it last so we never repeat labels, paths or the floor switch.
static void MapEnd(void* self, void* other)
{
    if ((g_layout.changed || g_fittingPage) && g_place.side > 0)
    {
        static RValue grid{};
        static const bool found = FindSprite(self, other, "spr_map_bg", 480, 300, grid);
        if (found)
        {
            double scale = g_layout.scale;
            for (int side : { -1, 1 })
            {
                double edge = side < 0 ? 0 : g_layout.menu;
                double margin = side < 0 ? g_place.side : g_place.right - edge;
                MapStrips(margin / scale, [&](double source, double width, double dest, int direction) {
                    RValue result{}, args[] = { grid, { 0 }, { source }, { 0 }, { width }, { 300 },
                        { edge + side * dest * scale }, { g_layout.height / 2 - 150 * scale },
                        { side * direction * scale }, { scale }, { 0xFFFFFF }, { 1 } };
                    b_spritePart.Fn()(&result, self, other, _countof(args), args);
                });
            }
        }
        else DrawSides(self, other);
    }
    o_mapEnd(self, other);
}

static EventFn o_drawPicture;
static void DrawPicture(void* self, void* other)
{
    g_drawing = true;
    g_titleDrawn = false;
    g_inPicture = true;
    o_drawPicture(self, other);
    g_inPicture = false;
}

// The game only keeps the camera inside the room in some rooms. The rest have just enough scenery for
// 16:9, so a wide view would run past the end. Turn the limit on for them too, sideways only.
static EventFn o_cameraStep;
static bool g_cameraStep, g_limitAdded;
static void CameraStep(void* self, void* other)
{
    double limited = Number(Field(self, v_roomLock));
    g_cameraStep = g_layout.changed;
    g_limitAdded = g_cameraStep && limited <= 0 && SetField(self, v_roomLock, 1);
    o_cameraStep(self, other);
    ExtendGround(self, other);
    if (g_limitAdded && Number(Field(self, v_roomLock)) == 1) SetField(self, v_roomLock, limited);
    g_cameraStep = g_limitAdded = false;
}

typedef double (*ClampFn)(double value, double low, double high);
static ClampFn o_clamp;
static double Clamp(double value, double low, double high)
{
    if (!g_cameraStep) return o_clamp(value, low, high);
    // Half the width of a wide view is over 240. The other limits here are the height and a fixed 480x270 view.
    if (low > 241)
    {
        static double last;
        double room = low + high;
        g_roomSpan = room;
        g_scenery = TitleScenery(room, 2 * low);
        if (std::fabs(last - room) > 0.5) Log("Room %.0f wide, view %.0f wide: %s.", room, 2 * low, low > high ? "the room is centred" : "the camera stops at the room's sides");
        last = room;
        // In a room narrower than the view the limits cross, so use the middle.
        return low > high ? room / 2 : o_clamp(value, low, high);
    }
    return g_limitAdded && low > 100 ? value : o_clamp(value, low, high);
}

static Target t_resolutionSet, t_refresh, t_realign;

static int ReadChoice(const char* key)
{
    char value[32];
    GetPrivateProfileStringA("01. Display", key, "16:9", value, sizeof(value), g_ini);
    for (int i = 0; i < AspectCount; i++)
    {
        if (!_stricmp(value, Aspects[i].text)) return i;
    }
    return 1;
}

static void ReadSettings()
{
    static ULONGLONG next;
    ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 500;
    int hud = ReadChoice("HUD Aspect");
    if (hud != g_hudChoice) Log("HUD Aspect changed from %s to %s in the settings file.", Aspects[g_hudChoice].text, Aspects[hud].text);
    g_hudChoice = hud;
    int ui = ReadChoice("UI Aspect");
    if (ui != g_uiChoice) Log("UI Aspect changed to %s.", Aspects[ui].text);
    g_uiChoice = ui;
    g_noFringe = GetPrivateProfileIntA("02. Post-Processing", "DisableChromaticAberration", 1, g_ini) != 0;
    g_noVignette = GetPrivateProfileIntA("02. Post-Processing", "DisableVignette", 1, g_ini) != 0;
    g_rate = GetPrivateProfileIntA("01. Display", "FrameRateLimit", 0, g_ini);
    if (g_rate < 60 || g_rate > 240) g_rate = 0;
}

// The runner also uses this target for alarm lengths and as an animation
// divisor. Never pass zero. Leave the runner alone until it sets its own rate.
static void ApplyRate(void* self, void* other)
{
    static int applied;
    static double original;
    if (!g_rateAvailable || applied == g_rate) return;
    RValue speed{}, units{};
    b_getSpeed.Fn()(&speed, self, other, 1, &units);
    double before = Number(&speed);
    if (!(before > 0 && before <= 240)) return;
    if (!applied) original = before;
    if (applied && std::abs(before - applied) > 0.05)
    {
        Log("The game changed its frame limit to %.2f. Keeping its limit.", before);
        g_rateAvailable = false;
        return;
    }
    RValue out{}, args[]{ { g_rate ? double(g_rate) : original }, {} };
    b_setSpeed.Fn()(&out, self, other, 2, args);
    b_getSpeed.Fn()(&speed, self, other, 1, &units);
    Log("Frame limit %.2f -> %.2f FPS.", before, Number(&speed));
    if (!(std::abs(Number(&speed) - args[0].real) <= 0.05)) g_rateAvailable = false;
    applied = g_rate;
}

// The game treats Ctrl as its walk key, so the HUD key uses Alt. If the player has given Alt or the
// letter to something else, the next free key is used.
struct HudKey { int key; bool alt; const char* text; };
static constexpr HudKey HudKeys[] = { { 'U', true, "Alt+U" }, { 'Y', true, "Alt+Y" }, { VK_F6, false, "F6" }, { VK_F7, false, "F7" } };
static constexpr const char* BindingNames[] = { "kb_up", "kb_down", "kb_left", "kb_right", "kb_confirm", "kb_aim", "kb_attack",
    "kb_reload", "kb_run", "kb_cancel", "kb_inventory", "kb_pause", "kb_map", "kb_roll", "kb_quickSelect1", "kb_quickSelect2",
    "kb_quickSelect3", "kb_quickSelect4", "kb_walk", "kb_torch" };
static int* v_bindings[_countof(BindingNames)];

static bool KeyDown(void* self, void* other, int key)
{
    RValue result{}, arg{ (double)key };
    b_keyDown.Fn()(&result, self, other, 1, &arg);
    return Number(&result) > 0;
}

static EventFn o_controls;
static void Controls(void* self, void* other)
{
    o_controls(self, other);
    bool alt = false;
    bool taken[_countof(HudKeys)]{};
    for (int* id : v_bindings)
    {
        double bound = Number(Field(self, id));
        alt = alt || bound == VK_MENU || bound == VK_LMENU || bound == VK_RMENU;
        for (int i = 0; i < _countof(HudKeys); i++) taken[i] = taken[i] || bound == HudKeys[i].key;
    }
    int choice = 0;
    while (choice < _countof(HudKeys) && (taken[choice] || (alt && HudKeys[choice].alt))) choice++;
    static int last = -1;
    if (choice != last)
    {
        last = choice;
        if (choice == _countof(HudKeys)) Log("HUD Aspect key: all of the choices are bound in the game. The settings file still works.");
        else Log("HUD Aspect key: %s.", HudKeys[choice].text);
    }
    if (choice == _countof(HudKeys)) return;

    static bool held;
    // Right Alt counts as Ctrl and Alt on some keyboards.
    bool down = KeyDown(self, other, HudKeys[choice].key);
    bool pressed = down && !held;
    held = down;
    if (!pressed || !g_window || GetForegroundWindow() != g_window || !(g_clientHeight > 0) ||
        KeyDown(self, other, VK_MENU) != HudKeys[choice].alt || KeyDown(self, other, VK_CONTROL) ||
        KeyDown(self, other, VK_SHIFT)) return;
    double window = g_clientWidth / g_clientHeight;
    int next = NextAspect(g_hudChoice, window);
    if (next == g_hudChoice)
    {
        Log("HUD Aspect key pressed. A %.0fx%.0f window has no other choice.", g_clientWidth, g_clientHeight);
        return;
    }
    bool saved = WritePrivateProfileStringA("01. Display", "HUD Aspect", Aspects[next].text, g_ini) != 0;
    Log("HUD Aspect changed from %s to %s with the key%s.", Aspects[g_hudChoice].text, Aspects[next].text, saved ? "" : ", but it could not be saved");
    g_hudChoice = next;
}

// A resolution now only sets the height, so show the size the player really gets.
static EventFn o_optionName;
static void OptionName(void* self, void* other)
{
    o_optionName(self, other);
    RValue* name = Field(self, v_optionName);
    if (!name || (name->kind & 0xFFFFFF) != 1 || !name->pointer) return;
    const char* text = *(const char**)name->pointer;
    int width = 0, height = 0;
    if (!text || sscanf_s(text, "%d%*[ xX]%d", &width, &height) != 2) return;
    for (const Preset& p : Presets)
    {
        if (p.width != width || p.height != height) continue;
        double screenWidth = g_clientWidth, screenHeight = g_clientHeight;
        ReadMonitor(screenWidth, screenHeight);
        Layout l = DisplayLayout(width, height, screenWidth, screenHeight, screenWidth, screenHeight, 0);
        if (!l.changed) return;
        const double values[4] = { (double)width, l.view, (double)height, l.height };
        for (int i = 0; i < 4; i += 2)
        {
            if (values[i] == values[i + 1]) continue;
            RValue args[3]{ *name }, from{ values[i] }, to{ values[i + 1] };
            b_string.Fn()(&args[1], self, other, 1, &from);
            b_string.Fn()(&args[2], self, other, 1, &to);
            RValue result{};
            b_replace.Fn()(&result, self, other, 3, args);
            ReleaseValue(args[1]);
            ReleaseValue(args[2]);
            if ((result.kind & 0xFFFFFF) != 1 || !result.pointer)
            {
                ReleaseValue(result);
                return;
            }
            ReleaseValue(*name);
            *name = result;
        }
        Log("Resolution list: %dx%d shown as %s.", width, height, *(const char**)name->pointer);
        return;
    }
}

// Exclusive fullscreen is not used. The game's Fullscreen option becomes borderless.
static BuiltinFn o_borderless;
static void Borderless(RValue* result, void* self, void* other, int argc, RValue* args)
{
    RValue on{ 1 };
    bool overrideMode = argc == 1 && Number(args) == 0;
    if (overrideMode) args = &on;
    o_borderless(result, self, other, argc, args);
    if (b_getBorderless.Fn())
    {
        RValue readback{};
        b_getBorderless.Fn()(&readback, self, other, 0, nullptr);
        Log("Borderless preference %s. GameMaker reports %.0f.", overrideMode ? "changed from off to on" : "left as requested", Number(&readback));
    }
}

static bool SavedPreset(int preset)
{
    wchar_t folder[MAX_PATH], file[MAX_PATH], text[64];
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, folder)) ||
        wcslen(folder) + _countof(L"\\CONSCRIPT\\config.ini") > MAX_PATH) return false;
    swprintf_s(file, L"%s\\CONSCRIPT\\config.ini", folder);
    if (!GetPrivateProfileStringW(L"Options", L"Resolution", L"", text, _countof(text), file)) return false;
    wchar_t* end = nullptr;
    double saved = wcstod(text, &end);
    return end != text && !*end && saved == preset;
}

// Straight after the settings file is read, once: use the resolution as tall as the monitor.
static ScriptFn o_readOptions;
static Target t_saveOptions;
static RValue* ReadOptions(void* self, void* other, RValue* result, int argc, RValue** args)
{
    RValue* value = o_readOptions(self, other, result, argc, args);
    if (GetPrivateProfileIntA("99. Internal", "First Launch Done", 0, g_ini)) return value;
    double width = 0, height = 0;
    ReadMonitor(width, height);
    double before = Number(Field(self, v_resolution));
    if (std::isnan(before) || !(height > 0))
    {
        Log("First launch: the game's resolution setting could not be read, so it was left alone.");
        return value;
    }
    const Preset& preset = PresetFor(height);
    if (before != preset.id || !SavedPreset(preset.id))
    {
        if (!SetField(self, v_resolution, preset.id)) return value;
        RValue saved{};
        ((ScriptFn)t_saveOptions.at)(self, other, &saved, 0, nullptr);
    }
    double stored = Number(Field(self, v_savedResolution));
    bool done = stored == preset.id && SavedPreset(preset.id);
    Log("First launch: resolution number %.0f to %d for a %.0fx%.0f monitor, %s.", before, preset.id,
        width, height, done ? "verified on disk" : "save not confirmed");
    if (done && !WritePrivateProfileStringA("99. Internal", "First Launch Done", "1", g_ini))
        Log("Could not save First Launch Done. The next launch will retry.");
    return value;
}

// The start-up screens count up through a list and the last step opens the title screen.
// Going to that step also stops the logo video and its sound.
static EventFn o_splashStep;
static Target t_splashNext;
static void SplashStep(void* self, void* other)
{
    static bool skipped;
    if (!skipped && SetField(self, v_splashCount, 5))
    {
        skipped = true;
        Log("Start-up screens skipped, going to the title screen.");
        ((EventFn)t_splashNext.at)(self, other);
        return;
    }
    o_splashStep(self, other);
}

static void ReportDisplay()
{
    static NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    frame.client = { 0, 0, g_clientWidth, g_clientHeight };
    double renderW = GlobalNumber(v_renderW), renderH = GlobalNumber(v_renderH);
    double menuW = GlobalNumber(v_gameWidth), menuH = GlobalNumber(v_gameHeight);
    if (renderW > 0 && renderH > 0) frame.render = { 0, 0, renderW, renderH };
    if (menuW > 0 && menuH > 0)
    {
        if (g_layout.changed || g_fittingPage)
        {
            double scale = g_place.pixels;
            double hudLeft = g_place.left + (menuW - g_layout.hud) * scale / 2;
            frame.menu = { { 0, 0, menuW, menuH }, { g_place.left, g_place.top, menuW * scale, menuH * scale } };
            frame.hud = { { 0, 0, g_layout.hud, menuH }, { hudLeft, g_place.top, g_layout.hud * scale, menuH * scale } };
        }
        else
        {
            frame.hud = frame.menu = NativeDisplay::fitted(frame.client, { 0, 0, menuW, menuH });
        }
    }
    display.report(frame, Log);
}

// Once a frame: follow the window and the settings.
static EventFn o_step;
static void Step(void* self, void* other)
{
    g_drawing = false;
    g_titleDrawn = false;
    bool fringe = g_noFringe;
    ReadSettings();
    if (g_heatAvailable && fringe != g_noFringe) RefreshHeat(self, other);
    ApplyRate(self, other);
    double width, height;
    if (ReadClient(width, height))
    {
        bool resized = width != g_clientWidth || height != g_clientHeight;
        g_clientWidth = width;
        g_clientHeight = height;
        ReadMonitor(g_screenWidth, g_screenHeight);
        Layout next = DisplayLayout(g_presetWidth, g_presetHeight, width, height, g_screenWidth, g_screenHeight, g_hudChoice);
        // Realigning rebuilds the slots at their ordinary inventory positions.
        // Storage and Gunsmith offset them on entry and undo the offset on exit.
        // Fit these pages until they close, even if only the world width changes.
        bool cached = g_pauseDrawn || (v_inventory && (resized || g_fittingPage) && GlobalNumber(v_inventory) > 0);
        if (HoldPage(g_layout, next, g_slotsDrawn, g_fittingPage, cached))
        {
            if (!g_fittingPage) Log("Fitting the open %s until it closes.",
                g_slotsDrawn ? "shop or storage" : g_pauseDrawn ? "notebook" : "inventory");
            g_fittingPage = true;
        }
        else if (g_fittingPage || !(next == g_layout) || !(g_presetWidth > 0))
        {
            bool was = g_layout.changed;
            RValue result{};
            ((ScriptFn)t_resolutionSet.at)(self, other, &result, 0, nullptr);
            ((ScriptFn)t_refresh.at)(self, other, &result, 0, nullptr);
            ((ScriptFn)t_realign.at)(self, other, &result, 0, nullptr);
            if (was && !g_layout.changed) Log("Back to the game's own layout.");
        }
        if (resized) PlaceInterface(self, other);
        ReportDisplay();
    }
    g_pauseDrawn = g_slotsDrawn = false;
    o_step(self, other);
}

template <int Index, bool Draws>
static NativeChange HudChange(const char* name)
{
    return Detour(Gml(name), &HudEvent<Index, Draws>::Run, &HudEvent<Index, Draws>::original);
}

static bool Install()
{
    if (!ReadSections())
    {
        Log("This does not look like the game this fix was made for. Nothing was changed.");
        return false;
    }
    Builtin* builtins[] = { &b_guiSize, &b_guiMaximise, &b_windowSize, &b_stretched, &b_stretchedExt, &b_surfaceStretched,
        &b_surfaceStretchedExt, &b_matrixBuild, &b_matrixSet, &b_rectangleColour,
        &b_borderless, &b_string, &b_replace, &b_keyDown, &b_getBorderless, &b_drawPart,
        &b_assetIndex, &b_spriteWidth, &b_spriteHeight, &b_drawSprite, &b_spritePart,
        &b_layerId, &b_getFx, &b_layerExists, &b_fxName, &b_getParam, &b_setParam, &b_getSpeed, &b_setSpeed,
        &b_floorMap, &b_tileSet, &b_tileWidth, &b_columns, &b_rows, &b_tile,
        &b_makeMap, &b_fill, &b_depth, &b_makeLayer, &b_removeLayer, &b_tree };
    FindBuiltins(builtins, _countof(builtins));
    InstallFeature("Borderless fullscreen", { Detour(b_borderless.AsTarget(), &Borderless, &o_borderless) });
    v_splashCount = FindVariable("splashScreenCount");
    t_splashNext = Gml("gml_Object_obj_splashScreen_control_Other_10");
    InstallFeature("Skip intro", {
        Require("start-up screen counter", v_splashCount != nullptr), Require(t_splashNext),
        Detour(Gml("gml_Object_obj_splashScreen_control_Step_0"), &SplashStep, &o_splashStep) });
    if (!FindGlobals()) return false;
    v_gameWidth = FindVariable("GAME_WIDTH");
    v_gameHeight = FindVariable("GAME_HEIGHT");
    v_renderW = FindVariable("renderW");
    v_renderH = FindVariable("renderH");
    v_zoom = FindVariable("baseCamZoom");
    v_guiScale = FindVariable("GUI_SCALE");
    v_mapScale = FindVariable("MAP_SCALE");
    v_inventory = FindVariable("VIEWING_INVENTORY");
    v_optionName = FindVariable("options_name");
    v_resolution = FindVariable("gameResolution");
    v_savedResolution = FindVariable("ini_read_resolution");
    v_roomLock = FindVariable("camRoomLock");
    for (int i = 0; i < _countof(BindingNames); i++) v_bindings[i] = FindVariable(BindingNames[i]);
    t_saveOptions = Gml("gml_Script_ini_file_write_all");
    t_resolutionSet = Gml("gml_Script_resolution_set");
    t_refresh = Gml("gml_Script_resolution_refresh_render");
    t_realign = Gml("gml_Script_resolution_realign_assets");
    t_mainMenu = Gml("gml_Script_room_is_mainmenu");
    g_extendTitle = InstallFeature("Title scenery", { Require(t_mainMenu), Require(b_drawPart.AsTarget()) });

    static Target rectangle{ "Filled rectangle", "48 83 EC 58 0F B6 84 24 80 00 00 00 88 44 24 40 8B 05 ?? ?? ?? ?? 89 44 24 38 89 44 24 30 89 44 24 28 89 44 24 20 E8" };
    static Target clamp{ "Clamp", "F2 0F 5F C8 F2 0F 5D D1 0F 28 C2 C3 CC CC CC CC" };
    static Target sprite{ "Compiled sprite drawing",
        "48 89 5C 24 10 57 48 83 EC 70 0F 29 74 24 60 0F 57 C0 0F 2F C2 8B FA 48 8B D9 0F 29 7C 24 50 0F 28 F2 0F 28 FB" };
    Target* targets[] = { &rectangle, &clamp, &t_release, &sprite };
    FindTargets(targets, _countof(targets));
    LogTargets(targets, _countof(targets));

    if (!InstallFeature("Wide view", {
        Require("sizes", v_gameWidth && v_gameHeight && v_renderW && v_renderH && v_zoom && v_guiScale && v_mapScale),
        Require(t_resolutionSet), Require(t_refresh), Require(t_realign), Require("camera limit", v_roomLock != nullptr), Require(b_guiMaximise.AsTarget()),
        Detour(b_guiSize.AsTarget(), &GuiSize, &o_guiSize),
        Detour(b_windowSize.AsTarget(), &WindowSize, &o_windowSize),
        Detour(Gml("gml_Script_set_res@gml_Object_Game_Create_0"), &SetRes, &o_setRes),
        Detour(Gml("gml_Script_render_set_size"), &RenderSize, &o_renderSize),
        Detour(Gml("gml_Object_Game_Other_10"), &ChooseSize, &o_chooseSize),
        Detour(Gml("gml_Script_inspect_view_zoom"), &CloseUp<0>::Run, &CloseUp<0>::original),
        Detour(Gml("gml_Script_overlay_art_scale"), &CloseUp<1>::Run, &CloseUp<1>::original),
        Detour(Gml("gml_Script_overlay_art_scale_fit"), &CloseUp<2>::Run, &CloseUp<2>::original),
        Detour(Gml("gml_Script_overlay_snap"), &CloseUp<3>::Run, &CloseUp<3>::original),
        Detour(b_stretched.AsTarget(), &Stretch<2, 0>::Run, &Stretch<2, 0>::original),
        Detour(b_stretchedExt.AsTarget(), &Stretch<2, 1>::Run, &Stretch<2, 1>::original),
        Detour(b_surfaceStretched.AsTarget(), &Stretch<1, 2>::Run, &Stretch<1, 2>::original),
        Detour(b_surfaceStretchedExt.AsTarget(), &Stretch<1, 3>::Run, &Stretch<1, 3>::original),
        Detour(rectangle, &Rectangle, &o_rectangle),
        Detour(Gml("gml_Object_obj_offscreenBugFix_Draw_64"), &BlackBorders, &o_blackBorders),
        Detour(clamp, &Clamp, &o_clamp),
        Detour(Gml("gml_Object_obj_camera_Step_0"), &CameraStep, &o_cameraStep),
        Detour(Gml("gml_Object_obj_shader_start_Draw_74"), &DrawPicture, &o_drawPicture),
        Detour(Gml("gml_Object_Game_Step_1"), &Step, &o_step) })) return false;

    g_rateAvailable = InstallFeature("Frame limit", { Require(b_getSpeed.AsTarget()), Require(b_setSpeed.AsTarget()) });
    InstallFeature("Outdoor ground", {
        Require(b_layerExists.AsTarget()), Require(b_floorMap.AsTarget()), Require(b_tileSet.AsTarget()),
        Require(b_tileWidth.AsTarget()), Require(b_columns.AsTarget()), Require(b_rows.AsTarget()),
        Require(b_tile.AsTarget()), Require(b_makeMap.AsTarget()), Require(b_fill.AsTarget()),
        Require(b_depth.AsTarget()), Require(b_makeLayer.AsTarget()), Require(b_removeLayer.AsTarget()),
        Detour(Gml("gml_Object_obj_camera_Other_4"), &RoomStart, &o_roomStart) });
    g_heatAvailable = InstallFeature("Heat haze", {
        Require(t_release), Require(b_getFx.AsTarget()), Require(b_layerExists.AsTarget()),
        Require(b_fxName.AsTarget()), Require(b_getParam.AsTarget()), Require(b_setParam.AsTarget()),
        Require(b_layerId.AsTarget()),
        Detour(Gml("gml_Script_lfx_heathaze_init@gml_Object_obj_layerEffect_heat_Create_0"), &HeatInit, &o_heatInit) });
    g_checkShading = InstallFeature("Corner shading", {
        Require(b_assetIndex.AsTarget()), Require(b_spriteWidth.AsTarget()), Require(b_spriteHeight.AsTarget()) });
    InstallFeature("Cutscene prompts", {
        Require(t_release), Require(b_matrixBuild.AsTarget()), Require(b_matrixSet.AsTarget()),
        Detour(Gml("gml_Object_obj_cutscene_skipper_Draw_64"), &SkipPrompt, &o_skipPrompt) });
    InstallFeature("Menu prompts", {
        Require(t_release), Require(b_matrixBuild.AsTarget()), Require(b_matrixSet.AsTarget()),
        Detour(Gml("gml_Object_obj_menu_heading_Draw_64"), &Heading, &o_heading) });
    InstallFeature("Title fade", {
        Require(t_release), Require(b_matrixBuild.AsTarget()), Require(b_matrixSet.AsTarget()),
        Require(b_assetIndex.AsTarget()), Require(b_spriteWidth.AsTarget()), Require(b_spriteHeight.AsTarget()),
        Require(b_drawSprite.AsTarget()),
        Detour(Gml("gml_Object_obj_mainMenu_control_Draw_64"), &TitleMenu, &o_titleMenu) });
    bool paper = false;
    for (PaperPage& page : g_pages)
    {
        page.calls = PageDraw(Gml(page.event), page.background, sprite);
        if (page.track) *page.track = page.calls;
        if (page.calls.size) paper = true;
        else Log("Skipping %s. Could not verify its background draw.", page.event);
    }
    InstallFeature("Menu paper", {
        Require("verified page drawing", paper),
        Require(b_assetIndex.AsTarget()), Require(b_spriteWidth.AsTarget()), Require(b_spriteHeight.AsTarget()),
        Require(b_spritePart.AsTarget()), Detour(sprite, &PageSprite, &o_sprite) });
    InstallFeature("Page sides", {
        Require(b_rectangleColour.AsTarget()),
        Detour(Gml("gml_Object_obj_options_control_Draw_64"), &OptionsPage, &o_optionsPage),
        Detour(Gml("gml_Object_obj_save_file_control_Draw_64"), &SavePage, &o_savePage) });
    InstallFeature("Map backing", {
        Require(b_rectangleColour.AsTarget()), Require(b_spritePart.AsTarget()),
        Require(b_assetIndex.AsTarget()), Require(b_spriteWidth.AsTarget()), Require(b_spriteHeight.AsTarget()),
        Detour(Gml("gml_Object_obj_map_control_Draw_75"), &MapEnd, &o_mapEnd) });
    InstallFeature("First launch resolution", {
        Require("resolution setting", v_resolution && v_savedResolution), Require(t_saveOptions),
        Detour(Gml("gml_Script_ini_file_read_options"), &ReadOptions, &o_readOptions) });
    InstallFeature("Resolution names", {
        Require(t_release),
        Require("option name", v_optionName != nullptr), Require(b_string.AsTarget()), Require(b_replace.AsTarget()),
        Detour(Gml("gml_Object_obj_options_option_Other_10"), &OptionName, &o_optionName) });
    bool bindings = true;
    for (int* id : v_bindings) bindings = bindings && id;
    InstallFeature("HUD key", {
        Require("key bindings", bindings), Require(b_keyDown.AsTarget()),
        Detour(Gml("gml_Object_Controls_Step_1"), &Controls, &o_controls) });
    InstallFeature("Hit blood", {
        Require(t_release),
        Require(b_matrixBuild.AsTarget()), Require(b_matrixSet.AsTarget()),
        Detour(Gml("gml_Object_obj_screenBlood_Other_10"), &BloodPlace, &o_bloodPlace),
        Detour(Gml("gml_Object_obj_screenBlood_Draw_64"), &BloodDraw, &o_bloodDraw) });
    InstallFeature("HUD", {
        Require(t_release),
        Require("inventory page", v_inventory != nullptr), Require(b_matrixBuild.AsTarget()), Require(b_matrixSet.AsTarget()),
        HudChange<0, true>("gml_Object_obj_healthbar_Draw_64"),
        HudChange<1, true>("gml_Object_obj_staminabar_Draw_64"),
        HudChange<2, false>("gml_Object_obj_bar_vertical_Create_0"),
        HudChange<3, true>("gml_Object_obj_ammoCounter_Draw_64"),
        HudChange<4, false>("gml_Object_obj_quickSelect_overlay_Create_0"),
        HudChange<5, true>("gml_Object_obj_quickSelect_overlay_Draw_64"),
        HudChange<6, false>("gml_Object_obj_item_pickup_notif_Create_0"),
        HudChange<7, true>("gml_Object_obj_item_pickup_notif_Draw_64"),
        HudChange<8, true>("gml_Object_obj_tutorial_Draw_64"),
        HudChange<9, true>("gml_Object_obj_objective_Draw_64"),
        HudChange<10, true>("gml_Object_obj_save_notification_Draw_64"),
        HudChange<11, true>("gml_Object_obj_loading_indicator_Draw_64"),
        HudChange<12, true>("gml_Object_obj_achievement_popup_Draw_64") });
    return true;
}

static DWORD WINAPI Start(void* module)
{
    if (!StartLog((HMODULE)module)) return 0;
#ifdef _DEBUG
    Log("CONSCRIPT Ultrawide 0.1.0 Debug, built " __DATE__);
#else
    Log("CONSCRIPT Ultrawide 0.1.0 Release, built " __DATE__);
#endif
    char folder[MAX_PATH];
    DWORD length = GetModuleFileNameA((HMODULE)module, folder, MAX_PATH);
    if (!length || length >= MAX_PATH || !strrchr(folder, '\\')) return 0;
    *strrchr(folder, '\\') = 0;
    sprintf_s(g_ini, "%s\\Conscript.Ultrawide.ini", folder);
    g_base = (BYTE*)GetModuleHandleA(nullptr);
    ReadSettings();
    Log("UI Aspect %s, remove coloured outlines %d, remove dark corners %d.",
        Aspects[g_uiChoice].text, g_noFringe, g_noVignette);
    MH_STATUS status = MH_Initialize();
    if (status != MH_OK) Log("MinHook failed: %s. Nothing was changed.", MH_StatusToString(status));
    else Install();
    LogGameAndSystem();
    LogWhatIsLoaded();
    Log("Settings: HUD Aspect %s, First Launch Done %d.", Aspects[g_hudChoice].text,
        GetPrivateProfileIntA("99. Internal", "First Launch Done", 0, g_ini));
    g_monitor.start((HMODULE)module, L"YYGameMakerYY", Log);
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && !reserved) g_monitor.stop();
    if (reason == DLL_PROCESS_ATTACH)
    {
        char exe[MAX_PATH];
        DWORD length = GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (!length || length >= MAX_PATH || _stricmp(FileName(exe), "CONSCRIPT.exe")) return FALSE;
        HANDLE thread = CreateThread(nullptr, 0, Start, module, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}
