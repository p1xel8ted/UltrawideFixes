#pragma once
#include "Settings.h"
#include "Widgets.h"
#include "PostProcessing.h"
#include "Layout.h"
#include "OpenCode.h"
#include "Intro.h"
#include "Console.h"

// The game's own camera maths: view, which side keeps its angle, viewport, result.
static Target projection = { "camera projection", "48 8B C4 48 89 58 08 48 89 78 10 55 48 8D 68 E8 48 81 EC ? ? ? ? F6 41 30 01 49 8B F9 0F 29 78 D8 48 8B D9" };
static Target playerView = { "player view", "40 55 56 41 54 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC 20 0A 00 00" };
static Target viewCall = { "player projection call", "41 0F B6 96 94 00 00 00 48 8D 8D ? ? ? ? 4C 8B CE 4D 8B C7 E8 ? ? ? ? 48 8B 0D ? ? ? ? 48 8D 54 24 ? 45 33 C0" };
static constexpr int ProjectionOperand = 22;
static Target nameTable = { "name table", "4C 8D 05 ? ? ? ? EB ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05 ? ? ? ? 01 48 8B 44 24 30 48 C1 E8 20 8D 14 00 49 03 54 F0 10 0F B7 02 48 8D 4A 02 8B F0 48 8B D7 48 C1 EE 06 4C 8B C6 A8 01 74 ? E8 ? ? ? ? EB ? E8 ? ? ? ? 85 C0 75 ? 0F B6 04 3E" };
static Target windowMode = { "window mode", "40 55 56 57 48 8B EC 48 83 EC 70 8B F2 48 8B F9 39 91 B8 00 00 00 0F 84 ? ? ? ? 48 89 5C 24 68" };
static Target sizes = { "resolution list", "40 53 41 54 41 57 48 83 EC 60 48 83 3D ? ? ? ? 00 45 8B E0 48 8B DA 4C 63 F9 0F 84" };
static Target resizeList = { "list growth", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 63 DA 41 8B F0 48 8B F9 85 D2 74 ? 48 8B CB 33 D2 48 C1 E1 03" };
static Target frameLimit = { "frame limit", "48 89 5C 24 10 57 48 83 EC 60 0F 29 74 24 50 48 8B D9 44 0F 29 4C 24 30 45 0F 57 C9 0F 29 7C 24 40 0F 28 F9 0F 57 F6 45 84 C0 74 ? 48 8B 01 FF 90" };
static Target* const Targets[] = { &projection, &playerView, &viewCall, &nameTable, &windowMode, &sizes, &resizeList, &objects,
    &canvas, &overlay, &rows, &sized, &wrapped, &scaled, &holder, &finishView, &finishCall, &frameLimit };

struct ViewInfo
{
    BYTE start[0x18];
    float fov;              // top to bottom, in degrees
    BYTE more[0x10];
    float aspect;           // 0x2C
    BYTE flags;             // 0x30, bit 0 keeps the picture at that shape and adds the bars
    BYTE pad[3];
    BYTE orthographic;      // 0x34
};
static_assert(offsetof(ViewInfo, fov) == 0x18 && offsetof(ViewInfo, aspect) == 0x2C &&
    offsetof(ViewInfo, flags) == 0x30 && offsetof(ViewInfo, orthographic) == 0x34);

struct ProjectionData
{
    BYTE originAndRotation[0x50];
    float matrix[16];
    RECT full, fitted;
};
static_assert(offsetof(ProjectionData, full) == 0x90 && offsetof(ProjectionData, fitted) == 0xA0);

static thread_local bool drawing;      // working out the picture itself
static thread_local bool playing;      // the player is steering the camera now drawn

static void (*calculate)(ViewInfo*, BYTE, void*, ProjectionData*);
static void Calculate(ViewInfo* view, BYTE axis, void* viewport, ProjectionData* data)
{
    settings.Read();
    StartShortcuts();
    const RECT full = data->full;
    const float width = float(full.right - full.left), height = float(full.bottom - full.top);
    if (width > 0 && height > 0)
    {
        screenWidth = int(width);
        screenHeight = int(height);
    }
    const bool boxed = (view->flags & 1) && !view->orthographic && view->aspect > 0 && width > 0 && height > 0;
    const int percent = playing && !boxed && !view->orthographic ? settings.fov.load() : 100;
    const float fov = view->fov;
    if (boxed)
    {
        view->flags &= ~1;
        // On a narrower screen keep the full width of the shot and show more above and below.
        const float screen = width / height;
        if (screen < view->aspect)
        {
            view->fov = 2 * atanf(tanf(fov * 0.00872664626f) * view->aspect / screen) * 57.2957795f;
        }
    }
    else if (percent != 100) view->fov = min(170.f, fov * percent / 100);
    calculate(view, boxed ? 0 : axis, viewport, data);

    static thread_local int lastState = -1, lastPercent = 100;
    static thread_local float lastAspect, lastWidth, lastHeight;
    if (!drawing)
    {
        // The game also asks how much a camera would see before choosing it.
        static bool asked;
        if (!asked) Log("The game measured a camera without drawing it, angle %.1f, %s.", fov, boxed ? "bars removed" : "left alone");
        asked = true;
        view->fov = fov;
        if (boxed) view->flags |= 1;
        return;
    }
    static thread_local NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    const RECT& out = data->fitted;
    frame.viewport = { double(out.left), double(out.top), double(out.right - out.left), double(out.bottom - out.top) };
    HWND window = GetActiveWindow();
    RECT client{};
    if (window && !IsIconic(window) && GetClientRect(window, &client))
    {
        frame.client = { 0, 0, double(client.right), double(client.bottom) };
    }
    display.report(frame, Log);

    const int state = boxed ? 1 : playing ? 2 : 0;
    if (state != lastState || percent != lastPercent || (boxed && view->aspect != lastAspect) || width != lastWidth || height != lastHeight)
    {
        lastState = state;
        lastPercent = percent;
        lastAspect = view->aspect;
        lastWidth = width;
        lastHeight = height;
        if (!boxed) Log("%s fills the %.0fx%.0f screen already, angle %.1f, drawn at %.1f.", playing ? "Gameplay camera" : "Camera",
            width, height, fov, view->fov);
        else Log("Camera held at %.3f:1 on a %.0fx%.0f screen, angle %.1f. Bars removed, angle %.1f, picture %ldx%ld.", view->aspect,
            width, height, fov, view->fov, out.right - out.left, out.bottom - out.top);
    }

    view->fov = fov;
    if (boxed) view->flags |= 1;
}

// The game copies the camera in use into one final camera. Close-ups and cutscenes replace that camera with their own.
static bool PlayerSteers(BYTE* player)
{
    BYTE* controller = player ? At<BYTE*>(player, 0x30) : nullptr;
    BYTE* manager = controller ? At<BYTE*>(controller, 0x2B8) : nullptr;
    BYTE* target = manager ? At<BYTE*>(manager, 0x11B0) : nullptr;
    BYTE* system = target ? At<BYTE*>(target, 0xE0) : nullptr;
    const bool shared = system && Inherits(ClassOf(system), "CodaCameraSystem") && At<BYTE*>(system, 0x298) == target;
    BYTE* camera = shared ? At<BYTE*>(system, 0x288) : target;
    BYTE* type = ClassOf(camera);
    static thread_local BYTE* last;
    static thread_local bool lastShared, steers;
    if (type == last && shared == lastShared) return steers;
    last = type;
    lastShared = shared;
    // Enemy turns and card animations also use the battle camera system.
    // Only its input camera takes the player's zoom. Photo and inspection have their own zoom.
    steers = shared && Inherits(type, "CodaInputCameraActor") &&
        !Inherits(type, "FreeFlyCamera_BP_C") && !Inherits(type, "InspectionModeCamera_BP_C");
    int length = 0;
    const char* text = type ? NameOf(type, length) : nullptr;
    Log("Camera \"%.*s\": %s.", text ? length : 0, text ? text : "", steers ? "used in play, the view multiplier applies" :
        shared ? "not used in play, view multiplier off" : "a scripted shot, view multiplier off");
    return steers;
}

static bool (*getView)(BYTE*, void*, int, ProjectionData*);
static bool GetView(BYTE* player, void* viewport, int eye, ProjectionData* data)
{
    playing = PlayerSteers(player);
    drawing = true;
    const bool drawn = getView(player, viewport, eye, data);
    drawing = playing = false;
    if (drawn && consoleReady) EnsureConsole(player);
    return drawn;
}

static void (*setMode)(BYTE*, int);
static void SetMode(BYTE* user, int mode)
{
    Log("Window mode %d asked for, %s.", mode, mode ? "passed on" : "borderless used instead of exclusive fullscreen");
    setMode(user, mode ? mode : 1);
}

// Unlimited in the game's Max FPS menu is really a limit of 200. The other choices are 30, 60, 120 and VSync.
static float WithoutHiddenLimit(float limit)
{
    return limit == 200 ? 0 : limit;
}

static float (*getFrameLimit)(BYTE*, float, bool);
static float GetFrameLimit(BYTE* engine, float time, bool smoothing)
{
    const float asked = getFrameLimit(engine, time, smoothing), limit = WithoutHiddenLimit(asked);
    static float last = -1;
    if (asked != last)
    {
        last = asked;
        if (limit != asked) Log("Frame limit: the game's Unlimited setting stops at %.0f fps, limit removed.", asked);
        else if (limit > 0) Log("Frame limit: the game asks for %.0f fps, left alone.", asked);
        else Log("Frame limit: the game sets none.");
    }
    return limit;
}

struct Size { int width, height; };
struct SizeList { Size* data; int count, capacity; };
static bool (*getSizes)(unsigned, SizeList*, int);
static bool GetSizes(unsigned monitor, SizeList* list, int mode)
{
    const bool ok = getSizes(monitor, list, mode);
    if (!ok || !list || mode == 2) return ok;       // the game keeps windows smaller than the desktop
    DEVMODEW screen{};
    screen.dmSize = sizeof(screen);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &screen)) return ok;
    Size size = { (int)screen.dmPelsWidth, (int)screen.dmPelsHeight };
    bool there = false;
    for (int i = 0; i < list->count; ++i)
    {
        there |= list->data[i].width == size.width && list->data[i].height == size.height;
    }
    if (!there)
    {
        const int capacity = list->capacity;
        if (list->count == capacity)
        {
            list->capacity = capacity + 4;
            reinterpret_cast<void(*)(SizeList*, int, int)>(resizeList.at)(list, list->capacity, capacity);
        }
        list->data[list->count++] = size;
    }
    static Size last;
    if (last.width != size.width || last.height != size.height)
    {
        last = size;
        Log("Main monitor %dx%d %s the game's list of %d sizes.", size.width, size.height, there ? "is already in" : "added to", list->count);
    }
    return ok;
}

static bool FindNames()
{
    if (!names) names = AddressIn(nameTable, 3, 24);
    return names != nullptr;
}

static bool FindHolder()
{
    if (!screenVtable) screenVtable = reinterpret_cast<void**>(AddressIn(holder, 34, (ArrangeSlot + 1) * sizeof(void*)));
    return screenVtable != nullptr;
}

struct Feature
{
    const char* name;
    std::initializer_list<Target*> needs;
    bool (*install)(const char*);
    bool done;
    bool (*ready)();
};

static Feature features[] =
{
    { "Intro skip", { &objects, &nameTable }, &InstallSkip, false, []() { return FindNames() && FindSkip(); } },
    { "Cutscene bars", { &projection }, [](const char* name) {
        return InstallFeature(name, { Detour(projection, &Calculate, &calculate) }); } },
    { "Lens effects", { &finishView, &finishCall }, &InstallLensSettings },
    { "Gameplay view multiplier", { &playerView, &nameTable, &projection, &viewCall }, [](const char* name) {
        return InstallFeature(name, { Require("camera projection hook", calculate != nullptr),
            Require("player projection call", CallsTarget(viewCall, ProjectionOperand, projection)),
            Require("name table", FindNames()), Detour(playerView, &GetView, &getView) }); } },
    { "Unreal console", { &objects, &playerView, &nameTable, &projection, &viewCall }, [](const char* name) {
        if (!settings.enableConsole)
        {
            Log("%s: EnableConsole is off.", name);
            return true;
        }
        consoleReady = InstallFeature(name, { Require("player view hook", getView != nullptr),
            Require("game objects", consoleObjects.Init()) });
        return consoleReady.load(); } },
    { "Whole videos", { &scaled, &nameTable, &holder }, [](const char* name) {
        return InstallFeature(name, { Require("name table", FindNames()), Require("screen holder", FindHolder()),
            Detour(scaled, reinterpret_cast<ArrangeFn>(&ArrangeScaled), &arrangeScaled) }); } },
    { "HUD and menu width", { &canvas, &overlay, &rows, &sized, &nameTable, &holder, &projection }, [](const char* name) {
        return InstallFeature(name, { Require("camera projection hook", calculate != nullptr), Require(sized), Require("name table", FindNames()),
            Require("screen holder", FindHolder()), Detour(canvas, &ArrangeCanvas, &arrangeCanvas),
            Detour(overlay, &ArrangeOverlay, &arrangeOverlay), Detour(rows, &ArrangeRows, &arrangeRows) }); } },
    { "Borderless instead of exclusive fullscreen", { &windowMode }, [](const char* name) {
        return InstallFeature(name, { Detour(windowMode, &SetMode, &setMode) }); } },
    { "Unlimited frame rate", { &frameLimit }, [](const char* name) {
        return InstallFeature(name, { Detour(frameLimit, &GetFrameLimit, &getFrameLimit) }); } },
    { "Monitor size in the resolution list", { &sizes, &resizeList }, [](const char* name) {
        return InstallFeature(name, { Require(resizeList), Detour(sizes, &GetSizes, &getSizes) }); } },
};

static void InstallGameFeatures(HMODULE module)
{
    const DWORD length = GetModuleFileNameW(module, ini, MAX_PATH);
    if (length < 4 || length >= MAX_PATH) return;
    wcscpy_s(ini + length - 4, 5, L".ini");
    settings.Read(true);

    Log("Waiting for the game to open its code. Each feature starts once its parts have been found.");
    static OpenCode code;
    int left = _countof(features);
    for (int round = 0; left; ++round)
    {
        code.Search(Targets, _countof(Targets));
        for (Feature& feature : features)
        {
            if (feature.done) continue;
            bool ready = true;
            for (Target* target : feature.needs) ready &= Found(*target);
            if (!ready || (feature.ready && !feature.ready())) continue;
            feature.done = true;
            --left;
            feature.install(feature.name);
        }
        if (left && round == 480)
        {
            Log("%d features are still waiting for game code that has not run yet:", left);
            for (const Feature& feature : features)
            {
                if (!feature.done) Log("  %s", feature.name);
            }
        }
        Sleep(round < 480 ? 250 : 2000);
    }
}
