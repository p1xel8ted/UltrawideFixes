// Test build only (build.ps1 -Probe). Logs what the game does.
// [Probe] Size=3200x900 keeps the game in a window of that size, whatever screen mode it picks.
// [Probe] Widen=0 leaves the game drawing at 480 wide, to see the game as it is.

#include <intrin.h>
#include <cstdlib>

static int g_probeWidth;
static int g_probeHeight;

static bool ProbeSize(int* width, int* height)
{
    if (g_probeWidth <= 0) return false;
    *width = g_probeWidth;
    *height = g_probeHeight;
    return true;
}

static bool ProbeWiden()
{
    return GetPrivateProfileIntA("Probe", "Widen", 1, g_iniPath) != 0;
}

static RValue Real(double value)
{
    RValue result = {};
    result.real = value;
    result.kind = KindReal;
    return result;
}

static BuiltinFn g_setFullscreen;
static BuiltinFn g_setSize;
static BuiltinFn g_setRectangle;

static void SetTestWindow(void* self, void* other)
{
    RValue result = {};
    RValue args[4] = { Real((3440 - g_probeWidth) / 2), Real((1440 - g_probeHeight) / 2), Real(g_probeWidth), Real(g_probeHeight) };
    g_setRectangle(&result, self, other, 4, args);
}

static void SetFullscreenHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    Log("window_set_fullscreen(%.0f), kept windowed", argc > 0 ? args[0].real : -1.0);
    RValue windowed = Real(0);
    g_setFullscreen(result, self, other, 1, &windowed);
    SetTestWindow(self, other);
}

static void SetSizeHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    Log("window_set_size(%.0f, %.0f), made %dx%d", args[0].real, args[1].real, g_probeWidth, g_probeHeight);
    SetTestWindow(self, other);
}

static void SetRectangleHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    static int logged;
    if (logged++ < 3) Log("window_set_rectangle(%.0f, %.0f, %.0f, %.0f), made %dx%d", args[0].real, args[1].real, args[2].real, args[3].real, g_probeWidth, g_probeHeight);
    SetTestWindow(self, other);
}

// One value as text, by its kind (real, int32, int64, bool and so on).
static void ValueText(const RValue* value, char* text, size_t size)
{
    switch (value->kind & 0xFFFFFF)
    {
    case 0: sprintf_s(text, size, "%g", value->real); break;
    case 7: sprintf_s(text, size, "%d", *(const int*)&value->real); break;
    case 10: sprintf_s(text, size, "%lld", *(const long long*)&value->real); break;
    case 13: sprintf_s(text, size, "%s", value->real != 0 ? "true" : "false"); break;
    default: sprintf_s(text, size, "<kind %u>", value->kind & 0xFFFFFF); break;
    }
}

static void ArgsText(int argc, const RValue* const* args, char* text, size_t size)
{
    size_t used = 0;
    text[0] = 0;
    for (int i = 0; i < argc && used + 32 < size; i++)
    {
        char one[64];
        ValueText(args[i], one, sizeof(one));
        used += sprintf_s(text + used, size - used, "%s%s", i ? ", " : "", one);
    }
}

static void BuiltinArgsText(int argc, const RValue* args, char* text, size_t size)
{
    const RValue* pointers[8];
    for (int i = 0; i < argc && i < 8; i++) pointers[i] = &args[i];
    ArgsText(argc < 8 ? argc : 8, pointers, text, size);
}

static uint64_t Rva(void* address) { return (uint64_t)address - (uint64_t)GetModuleHandleA(nullptr); }

static ScriptFn g_viewSetShim;
static double g_lastRoom = -1;
static int g_viewSetLogged;

static RValue* ViewSetHook(void* self, void* other, RValue* result, int argc, RValue** args)
{
    double room = BuiltinReal(self, g_roomId);
    if (room != g_lastRoom)
    {
        g_lastRoom = room;
        g_viewSetLogged = 0;
        Log("Room %g, room_width %g", room, BuiltinReal(self, g_roomWidthId));
    }

    if (g_viewSetLogged < 16)
    {
        g_viewSetLogged++;
        char text[256];
        ArgsText(argc, args, text, sizeof(text));
        Log("HLD_view_set(%s) from +%llx", text, Rva(_ReturnAddress()));
    }

    return CentredViewSet(self, other, result, argc, args);
}

static int g_shimLogged;

static RValue* ViewSetShimHook(void* self, void* other, RValue* result, int argc, RValue** args)
{
    if (g_shimLogged < 40)
    {
        g_shimLogged++;
        char text[256];
        ArgsText(argc, args, text, sizeof(text));
        Log("__view_set(%s) from +%llx", text, Rva(_ReturnAddress()));
    }

    return g_viewSetShim(self, other, result, argc, args);
}

static BuiltinFn g_guiSize;
static BuiltinFn g_guiMaximize;

static void GuiSizeHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    char text[256];
    BuiltinArgsText(argc, args, text, sizeof(text));
    Log("display_set_gui_size(%s) from +%llx", text, Rva(_ReturnAddress()));
    g_guiSize(result, self, other, argc, args);
}

static void GuiMaximizeHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    char text[256];
    BuiltinArgsText(argc, args, text, sizeof(text));
    Log("display_set_gui_maximize(%s) from +%llx", text, Rva(_ReturnAddress()));
    g_guiMaximize(result, self, other, argc, args);
}

// The engine's own view and GUI values, as opposed to the game's copies of them.
static BuiltinFn g_viewGetCamera, g_cameraX, g_cameraY, g_cameraW, g_cameraH, g_viewXport, g_viewWport, g_viewHport, g_guiWidth, g_guiHeight, g_surfaceWidth;
static int* g_gameSurfaceId;

static double CallBuiltin(BuiltinFn function, void* self, void* other, int argc = 0, double arg = 0)
{
    if (function == nullptr) return NAN;
    RValue result = {};
    RValue argument = Real(arg);
    function(&result, self, other, argc, &argument);
    RValue* pointer = &result;
    char text[64];
    ValueText(pointer, text, sizeof(text));
    return atof(text);
}

static void LogEngineView(void* self, void* other, const char* why)
{
    double camera = CallBuiltin(g_viewGetCamera, self, other, 1, 0);
    Log("%s: room %g (width %g), camera %g at %g,%g size %gx%g, port x %g size %gx%g, gui %gx%g, game surface width %g", why,
        BuiltinReal(self, g_roomId), BuiltinReal(self, g_roomWidthId), camera,
        CallBuiltin(g_cameraX, self, other, 1, camera), CallBuiltin(g_cameraY, self, other, 1, camera),
        CallBuiltin(g_cameraW, self, other, 1, camera), CallBuiltin(g_cameraH, self, other, 1, camera),
        CallBuiltin(g_viewXport, self, other, 1, 0), CallBuiltin(g_viewWport, self, other, 1, 0), CallBuiltin(g_viewHport, self, other, 1, 0),
        CallBuiltin(g_guiWidth, self, other), CallBuiltin(g_guiHeight, self, other),
        CallBuiltin(g_surfaceWidth, self, other, 1, GlobalReal(g_gameSurfaceId)));
}

static const char* const ProbeNames[] = { "vw", "vh", "vscale", "maxvscale", "appScale", "appW", "appH", "guiW", "guiH", "guiRatio", "screenMode", "WView_0", "HView_0", "app_back_buffer_w", "app_back_buffer_h", "appSurfaceScale", "overscanScaling", "camLockX", "camLockY", "camLimitX", "camLimitY", "camState", "camx", "camy", "camOffsetX", "focus", "zoomtarget" };
static int* g_probeIds[sizeof(ProbeNames) / sizeof(ProbeNames[0])];

static ULONGLONG g_nextProbe;
static BuiltinFn g_roomGoto;

// [Probe] Room=61 and RoomAt=25 jump to that room that many seconds in, to see a level without playing to it.
static void ProbeRoomJump(void* self, void* other)
{
    static const ULONGLONG started = GetTickCount64();
    static bool done;
    int room = GetPrivateProfileIntA("Probe", "Room", -1, g_iniPath);
    if (done || room < 0 || g_roomGoto == nullptr) return;
    if (GetTickCount64() - started < 1000ull * GetPrivateProfileIntA("Probe", "RoomAt", 25, g_iniPath)) return;
    done = true;
    Log("Probe: room_goto(%d)", room);
    RValue result = {};
    RValue argument = Real(room);
    g_roomGoto(&result, self, other, 1, &argument);
}

// [Probe] GuiOffset=240 moves everything drawn in the GUI layer right by that much, from 20 seconds in.
static void ProbeGuiOffset(void* self, void* other)
{
    static const ULONGLONG started = GetTickCount64();
    static bool done;
    int offset = GetPrivateProfileIntA("Probe", "GuiOffset", 0, g_iniPath);
    if (done || offset == 0 || g_guiMaximize == nullptr || GetTickCount64() - started < 20000) return;
    done = true;
    Log("Probe: display_set_gui_maximize(1, 1, %d, 0)", offset);
    RValue result = {};
    RValue args[4] = { Real(1), Real(1), Real(offset), Real(0) };
    g_guiMaximize(&result, self, other, 4, args);
}

// Logs what each surface draw to the screen is given, a few frames' worth every 10 seconds.
static BuiltinFn g_drawSurfaceExt, g_drawSurface, g_surfaceResize, g_surfaceCreate, g_surfaceHeight;
static ULONGLONG g_drawLogUntil;
static ULONGLONG g_drawLogNext;

static void LogDraw(const char* name, void* self, void* other, int argc, RValue* args)
{
    if (GetTickCount64() > g_drawLogUntil) return;
    char text[256];
    BuiltinArgsText(argc, args, text, sizeof(text));
    double surface = argc > 0 ? args[0].real : -1;
    Log("%s(%s), surface is %gx%g, from +%llx", name, text, CallBuiltin(g_surfaceWidth, self, other, 1, surface), CallBuiltin(g_surfaceHeight, self, other, 1, surface), Rva(_ReturnAddress()));
}

static void DrawSurfaceExtHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    LogDraw("draw_surface_ext", self, other, argc, args);
    g_drawSurfaceExt(result, self, other, argc, args);
}

static void DrawSurfaceHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    LogDraw("draw_surface", self, other, argc, args);
    g_drawSurface(result, self, other, argc, args);
}

static void SurfaceResizeHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    char text[256];
    BuiltinArgsText(argc, args, text, sizeof(text));
    Log("surface_resize(%s) from +%llx", text, Rva(_ReturnAddress()));
    g_surfaceResize(result, self, other, argc, args);
}

static void SurfaceCreateHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    char text[256];
    BuiltinArgsText(argc, args, text, sizeof(text));
    g_surfaceCreate(result, self, other, argc, args);
    Log("surface_create(%s) = %g from +%llx", text, result->real, Rva(_ReturnAddress()));
}

static void ProbeEndStep(void* self, void* other)
{
    if (GetTickCount64() > g_drawLogNext)
    {
        g_drawLogNext = GetTickCount64() + 10000;
        g_drawLogUntil = GetTickCount64() + 40;
    }

    ProbeRoomJump(self, other);
    ProbeGuiOffset(self, other);
    static double lastRoom = -1;
    double room = BuiltinReal(self, g_roomId);
    bool newRoom = room != lastRoom;
    lastRoom = room;
    if (newRoom) LogEngineView(self, other, "room change");
    if (GetTickCount64() < g_nextProbe) return;
    g_nextProbe = GetTickCount64() + 2000;
    LogEngineView(self, other, "engine");

    char line[1024];
    RECT client = {};
    GetClientRect(GameWindow(), &client);
    int used = sprintf_s(line, "window %ldx%ld:", client.right, client.bottom);
    for (int i = 0; i < (int)(sizeof(ProbeNames) / sizeof(ProbeNames[0])); i++)
    {
        used += sprintf_s(line + used, sizeof(line) - used, " %s=%g", ProbeNames[i], GlobalReal(g_probeIds[i]));
    }

    Log("%s", line);
}

// Logs what the menus test the mouse against, a few calls every 5 seconds.
static BuiltinFn g_pointInRectangle;

static void PointInRectangleHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    g_pointInRectangle(result, self, other, argc, args);
    if (g_inMenus == 0) return;

    static ULONGLONG until, next;
    ULONGLONG now = GetTickCount64();
    if (now > next)
    {
        next = now + 5000;
        until = now + 30;
    }

    if (now > until) return;
    char text[256];
    BuiltinArgsText(argc, args, text, sizeof(text));
    POINT cursor = {};
    GetCursorPos(&cursor);
    ScreenToClient(GameWindow(), &cursor);
    Log("menu %s point_in_rectangle(%s) = %g, cursor in window %ld,%ld", g_inMenus == 1 ? "draw" : "step", text, result->real, cursor.x, cursor.y);
}

// Finds what draws the mouse pointer in the menus: any sprite drawn at the mouse's position.
static BuiltinFn g_drawSprite, g_drawSpriteExt;

static void LogPointerSprite(const char* name, int argc, RValue* args)
{
    if (g_inMenus != 1 || argc < 4) return;
    POINT cursor = {};
    GetCursorPos(&cursor);
    HWND window = GameWindow();
    ScreenToClient(window, &cursor);
    RECT client = {};
    GetClientRect(window, &client);
    if (client.right == 0) return;
    double guiX = cursor.x * GlobalReal(g_vw) / client.right;
    if (std::fabs(args[2].real - guiX) > 3) return;
    static int logged;
    if (logged++ > 20) return;
    char text[256];
    BuiltinArgsText(argc, args, text, sizeof(text));
    Log("menu %s(%s) at the mouse (gui x %.1f), from +%llx", name, text, guiX, Rva(_ReturnAddress()));
}

static void DrawSpriteHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    LogPointerSprite("draw_sprite", argc, args);
    g_drawSprite(result, self, other, argc, args);
}

static void DrawSpriteExtHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    LogPointerSprite("draw_sprite_ext", argc, args);
    g_drawSpriteExt(result, self, other, argc, args);
}

// ScreenMode=0 or 1 in the ini makes the game use that window mode, to test them.
static ScriptFn g_engageScreenMode;

static RValue* EngageScreenModeHook(void* self, void* other, RValue* result, int argc, RValue** args)
{
    static int* id = FindVariable("screenMode");
    int mode = GetPrivateProfileIntA("Probe", "ScreenMode", -1, g_iniPath);
    RValue* value = Global(id);
    if (mode >= 0 && value != nullptr)
    {
        value->real = mode;
    }

    return g_engageScreenMode(self, other, result, argc, args);
}

static void InstallProbe()
{
    if (!Hook(FindGml("gml_Script___view_set"), &ViewSetShimHook, &g_viewSetShim)) Log("Probe: __view_set not hooked");
    Hook(FindBuiltin("display_set_gui_size"), &GuiSizeHook, &g_guiSize);
    Hook(FindBuiltin("display_set_gui_maximize"), &GuiMaximizeHook, &g_guiMaximize);
    g_viewGetCamera = FindBuiltin("view_get_camera");
    g_cameraX = FindBuiltin("camera_get_view_x");
    g_cameraY = FindBuiltin("camera_get_view_y");
    g_cameraW = FindBuiltin("camera_get_view_width");
    g_cameraH = FindBuiltin("camera_get_view_height");
    g_viewXport = FindBuiltin("view_get_xport");
    g_viewWport = FindBuiltin("view_get_wport");
    g_viewHport = FindBuiltin("view_get_hport");
    g_guiWidth = FindBuiltin("display_get_gui_width");
    g_guiHeight = FindBuiltin("display_get_gui_height");
    g_surfaceWidth = FindBuiltin("surface_get_width");
    g_gameSurfaceId = FindVariable("app_game_surface");

    char size[64] = {};
    GetPrivateProfileStringA("Probe", "Size", "", size, sizeof(size), g_iniPath);
    if (sscanf_s(size, "%dx%d", &g_probeWidth, &g_probeHeight) == 2)
    {
        bool hooked = Hook(FindBuiltin("window_set_fullscreen"), &SetFullscreenHook, &g_setFullscreen);
        hooked &= Hook(FindBuiltin("window_set_size"), &SetSizeHook, &g_setSize);
        hooked &= Hook(FindBuiltin("window_set_rectangle"), &SetRectangleHook, &g_setRectangle);
        Log("Probe: test window %dx%d%s", g_probeWidth, g_probeHeight, hooked ? "" : ", NOT all window functions hooked");
    }

    for (int i = 0; i < (int)(sizeof(ProbeNames) / sizeof(ProbeNames[0])); i++)
    {
        g_probeIds[i] = FindVariable(ProbeNames[i]);
    }

    g_roomGoto = FindBuiltin("room_goto");
    Hook(FindGml("gml_Script_EngageScreenMode"), &EngageScreenModeHook, &g_engageScreenMode);
    Hook(FindBuiltin("point_in_rectangle"), &PointInRectangleHook, &g_pointInRectangle);
    Hook(FindBuiltin("draw_sprite"), &DrawSpriteHook, &g_drawSprite);
    Hook(FindBuiltin("draw_sprite_ext"), &DrawSpriteExtHook, &g_drawSpriteExt);
    g_surfaceHeight = FindBuiltin("surface_get_height");
    Hook(FindBuiltin("draw_surface_ext"), &DrawSurfaceExtHook, &g_drawSurfaceExt);
    Hook(FindBuiltin("draw_surface"), &DrawSurfaceHook, &g_drawSurface);
    Hook(FindBuiltin("surface_resize"), &SurfaceResizeHook, &g_surfaceResize);
    Hook(FindBuiltin("surface_create"), &SurfaceCreateHook, &g_surfaceCreate);
}
