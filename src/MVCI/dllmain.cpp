#include <windows.h>
#include <cmath>
#include <cwchar>
#include "minhook/include/MinHook.h"
#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"
#include "Host.h"

#define FIX_VERSION "0.1.4"

// Runs every console command the game sends. The game applies its resolution with r.SetRes.
static Target ConsoleCommand = { "console commands", "40 53 48 83 EC 30 49 8B C0 48 8B DA 4D 85 C0 75 ? 33 D2 E8 ? ? ? ? 48 85 C0 74 ? 4C 8B 10" };
// The engine's own resolution change (width, height, window mode), used at start-up and by Alt+Enter.
static Target ResolutionChange = { "resolution change", "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 4C 89 74 24 ? 55 48 8B EC 48 83 EC 60 33 DB" };
// Hands the engine the camera's view to build the picture from. The battle HUD reads the camera's
// angle elsewhere and must keep the 16:9 value or it ends up outside the screen.
static Target ViewPoint = { "camera view", "48 89 5C 24 ? 48 89 6C 24 ? 56 57 41 56 48 83 EC 30 45 8B F0" };
// Where that view keeps its angle, and the switch that holds it to 16:9 with bars at the sides
// (menus, loading, cutscenes).
static const DWORD ViewAngle = 0x18;
static const DWORD ViewLockedTo169 = 0x2C;
// The game's map loading. The first map it asks for comes after the logos.
static Target LoadMap = { "map loading", "4C 8B DC 55 56 57 41 54 49 8D 6B ? 48 81 EC B8 00 00 00 8B 41 40 45 33 E4" };

// Hands the engine the screen area a menu widget is stretched over, every frame.
static Target MenuAnchors = { "menu area", "0F 10 81 E0 01 00 00 48 8B C2 0F 11 02 C3" };
// A line of engine code that reads its list of names: mov rdi, [list]. The list's address is read
// out of it.
static Target NameListUse = { "name list", "48 8B 3D ? ? ? ? 48 85 FF 75 ? B9 08 04 00 00" };

// UCanvasPanelSlot::SetAnchors updates both the saved anchors and the live Slate slot.
static Target SetSlotAnchors = { "canvas slot anchors", "48 81 EC 98 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 80 00 00 00 0F 10 02 0F 11 41 ? 48 8B 49 ? 48 85 C9 74 54 0F 10 02" };
#include "WalkArea.h"

// The engine's text string: the letters, how many are used including the ending zero, and room.
struct FString
{
    wchar_t* letters;
    int count;
    int room;
};

typedef void (*ConsoleCommandFn)(void* world, FString* command, void* player);
typedef void (*ResolutionChangeFn)(unsigned int width, unsigned int height, int mode);
typedef void (*ViewPointFn)(void* player, BYTE* view, int stereo);
typedef bool (*LoadMapFn)(void* flow, FString* name, bool fullPath);
typedef float* (*MenuAnchorsFn)(BYTE* widget, float* anchors);

static BYTE* g_nameList;
static ConsoleCommandFn g_consoleCommand;
static ResolutionChangeFn g_resolutionChange;
static ViewPointFn g_viewPoint;
static LoadMapFn g_loadMap;
static MenuAnchorsFn g_menuAnchors;
static volatile bool g_hooked;

static bool g_monitorResolution;
static bool g_skipIntro;
static bool g_enableConsole;
static volatile bool g_introOver;
static volatile bool g_flatScenes;
static volatile HWND g_window;
static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;

#include "Console.h"
#include "Pose.h"
#include "Interpolation.h"
#include "PostProcessing.h"
#include "MenuBlur.h"
static Target* const Targets[] = { &ConsoleCommand, &ResolutionChange, &ViewPoint, &LoadMap, &MenuAnchors, &NameListUse, &SetSlotAnchors,
    &MenuBlur::Output, &MenuBlur::Swap,
    &FightStep, &FlowInstance, &LocalMode, &Replay, &OnlineReplay, &Spectator, &CameraDefaults, &FighterEdge,
    &BattleSettings, &TeamCPU, &AutoMatch,
    &Console::Spawn, &Console::CanSpawn, &Console::ViewportReset,
    &PostProcessing::FinishView, &PostProcessing::PlayerCall,
    &Pose::Skin, &Pose::Upload, &Pose::Bones, &Pose::Bind, &Pose::Dirty,
    &Interpolation::Emitters::Projectile, &Interpolation::Emitters::Effect,
    &Interpolation::Hud::Place, &Interpolation::Hud::Call,
    &Interpolation::Particles::Tick, &Interpolation::Particles::Copy, &Interpolation::Particles::Layout,
    &Interpolation::Particles::Sprite, &Interpolation::Particles::SpriteCall,
    &Interpolation::Particles::Mesh, &Interpolation::Particles::MeshCall,
    &Interpolation::GpuParticles::Build, &Interpolation::GpuParticles::Emitter, &Interpolation::GpuParticles::Packet,
    &Interpolation::GpuParticles::Layout, &Interpolation::GpuParticles::Submit, &Interpolation::GpuParticles::Pass,
    &Interpolation::GpuParticles::Draw, &Interpolation::GpuParticles::Construct, &Interpolation::GpuParticles::Raw,
    &Interpolation::Rate, &Interpolation::Tick, &Interpolation::Present, &Interpolation::Visual, &Interpolation::Motion, &Interpolation::Player,
    &Interpolation::Mesh, &Interpolation::Render, &Interpolation::Submit, &Interpolation::Dirty, &Interpolation::Limiter };

static wchar_t g_command[64];

// Swaps the size in the game's r.SetRes for the monitor's, as the game's own list only offers 16:9
// sizes. Fullscreen ("f") always becomes borderless ("wf"); the game never gets exclusive fullscreen.
static bool ChangedSizeCommand(FString* command, FString& changed)
{
    if (command == nullptr || command->letters == nullptr) return false;

    Log("Game console command: %ls", command->letters);
    if (_wcsnicmp(command->letters, L"r.setres ", 9) != 0) return false;

    unsigned int width = 0;
    unsigned int height = 0;
    wchar_t mode[8] = {};
    if (swscanf_s(command->letters + 9, L"%ux%u%7s", &width, &height, mode, (unsigned)_countof(mode)) < 2)
    {
        Log("Resolution command could not be read, left as it is");
        return false;
    }

    unsigned int newWidth = width;
    unsigned int newHeight = height;
    HMONITOR monitor = MonitorFromWindow(g_window, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info = { sizeof(info) };
    if (g_monitorResolution && GetMonitorInfoA(monitor, &info))
    {
        newWidth = info.rcMonitor.right - info.rcMonitor.left;
        newHeight = info.rcMonitor.bottom - info.rcMonitor.top;
    }

    bool exclusive = _wcsicmp(mode, L"f") == 0;
    if (newWidth == width && newHeight == height && !exclusive)
    {
        Log("Game asked for %ux%u%ls, left as it is (%s)", width, height, mode, g_monitorResolution ? "already the monitor's size" : "MonitorResolution is off");
        return false;
    }

    swprintf_s(g_command, L"r.SetRes %ux%u%s", newWidth, newHeight, exclusive ? L"wf" : mode);
    changed.letters = g_command;
    changed.count = (int)wcslen(g_command) + 1;
    changed.room = changed.count;
    Log("Game asked for %ux%u%ls, using %ux%u%ls (MonitorResolution %d%s)", width, height, mode, newWidth, newHeight, exclusive ? L"wf" : mode,
        g_monitorResolution, exclusive ? ", fullscreen made borderless" : "");
    return true;
}

// Window mode 0 is exclusive fullscreen, 1 borderless, 2 a window.
static void ResolutionChangeHook(unsigned int width, unsigned int height, int mode)
{
    Log("Engine resolution change: %ux%u, mode %d (%s)", width, height, mode, mode == 0 ? "fullscreen" : mode == 1 ? "borderless" : "window");
    if (mode == 0)
    {
        Log("Engine asked for %ux%u fullscreen, using borderless", width, height);
        mode = 1;
    }

    g_resolutionChange(width, height, mode);
}

static void ConsoleCommandHook(void* world, FString* command, void* player)
{
    FString changed = {};
    if (ChangedSizeCommand(command, changed))
    {
        g_consoleCommand(world, &changed, player);
        return;
    }

    g_consoleCommand(world, command, player);
}

// One line whenever what happens to the camera changes, not one per frame.
static void LogCamera(bool held, bool flat, LONG width, LONG height, float angle, float widened)
{
    static int lines;
    static LONG lastWidth = -1;
    static LONG lastHeight = -1;
    static int lastKind = -1;
    int kind = (held ? 1 : 0) | (flat ? 2 : 0) | (widened != angle ? 4 : 0);
    if (kind == lastKind && width == lastWidth && height == lastHeight) return;

    lastKind = kind;
    lastWidth = width;
    lastHeight = height;
    if (lines >= 400) return;
    if (++lines == 400)
    {
        Log("Camera: 400 changes logged, no more camera lines");
        return;
    }

    const char* did = held && flat ? "left alone, this map's backdrop is a flat 16:9 picture"
        : widened != angle ? "widened" : "angle kept, the window is not wider than 16:9";
    Log("Camera: game angle %.2f, %s, window %ldx%ld: %s%s, angle used %.2f", angle, held ? "held to 16:9 by the game" : "not held to 16:9",
        width, height, held && !flat ? "16:9 hold removed, " : "", did, widened);
}

// The game's camera angle is a 16:9 width. On a wider screen the picture gets the angle that
// keeps the 16:9 height and shows more at the sides, cutscenes included. Story cutscenes and
// character select keep the game's 16:9: their backdrops are flat pictures whose edges show when
// widened.
static void ViewPointHook(void* player, BYTE* view, int stereo)
{
    g_viewPoint(player, view, stereo);
    Console::Ensure(static_cast<BYTE*>(player));
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    float* fov = (float*)(view + ViewAngle);
    bool held = (view[ViewLockedTo169] & 1) != 0;
    bool flat = g_flatScenes;
    Interpolation::View((BYTE*)player, view, stereo, flat);
    if (held && flat)
    {
        LogCamera(held, flat, width, height, *fov, *fov);
        return;
    }

    view[ViewLockedTo169] &= ~1;
    if (height <= 0) return;

    float angle = *fov;
    float wider = ((float)width / (float)height) / (16.0f / 9.0f);
    if (wider > 1.005f)
    {
        const float radians = 3.14159265f / 180.0f;
        *fov = 2.0f * atanf(tanf(angle * radians / 2.0f) * wider) / radians;
    }

    LogCamera(held, flat, width, height, angle, *fov);
}

// The engine's list of names. A game object keeps its class at 0x10 and a name's number at 0x18.
static void ObjectName(BYTE* object, char* name, size_t room)
{
    name[0] = '\0';
    BYTE*** chunks = *(BYTE****)g_nameList;
    if (object == nullptr || chunks == nullptr) return;

    int index = *(int*)(object + 0x18);
    BYTE** chunk = chunks[index / 0x4000];
    BYTE* entry = chunk != nullptr ? chunk[index % 0x4000] : nullptr;
    if (entry == nullptr) return;
    if ((entry[0] & 1) != 0) sprintf_s(name, room, "%ls", (wchar_t*)(entry + 0x10));
    else strncpy_s(name, room, (char*)(entry + 0x10), _TRUNCATE);
}

static void ClassName(BYTE* object, char* name, size_t room)
{
    ObjectName(*(BYTE**)(object + 0x10), name, room);
}

enum class MenuFit
{
    Training,
    Versus,
    Arcade,
    Collection,
    CommandList,
    Controller,
    Centred,
    FullWidth,
    Hidden,
    CornerPanel,
    Count,
};

static const char* const CollectionPages[] = { "WD_CollectionTop_C", "WD_ArtTop_New_C", "WD_MovisTop_C",
    "WD_DBTop_C", "WD_VoiceTop_C", "WD_BgmTop_C" };
static const char* const FullWidthMenus[] = { "WD_Fade_C", "WD_OnePoint_C", "WD_WindowBase_C" };
// The start-up logos and the health warning, hidden when the intro is skipped.
static const char* const IntroMenus[] = { "WD_EyeProtect_C", "WD_LogoCapcom_C", "WD_LogoMarvel_C", "WD_UE4_C", "WD_LogoCRIWare_C" };

struct MenuKind
{
    BYTE* type;
    MenuFit fit;
};

static MenuKind g_menuKinds[256];
static int g_menuKindCount;

static BYTE* volatile g_fadeType;
static BYTE* volatile g_mainMenuType;
static volatile ULONGLONG g_titleShownAt;
static volatile bool g_titleOver;

static bool NameIn(const char* name, const char* const* list, size_t count)
{
    for (size_t i = 0; i < count; i++)
    {
        if (strcmp(name, list[i]) == 0) return true;
    }

    return false;
}

// The "press any button" screen is pressed through like the logos, once per launch. Pressing stops
// as soon as the fade or the main menu shows, so no press lands on the menu.
static void WatchTitle(BYTE* widget)
{
    if (!g_skipIntro || g_titleOver || g_titleShownAt == 0) return;

    BYTE* type = *(BYTE**)(widget + 0x10);
    if (type == nullptr || (type != g_fadeType && type != g_mainMenuType)) return;
    g_titleOver = true;
    Log("Title screen over after %.1f seconds: the %s showed", (GetTickCount64() - g_titleShownAt) / 1000.0, type == g_fadeType ? "fade" : "main menu");
}

static MenuFit FitOf(BYTE* widget, const float* anchors)
{
    BYTE* type = *(BYTE**)(widget + 0x10);
    for (int i = 0; i < g_menuKindCount; i++)
    {
        if (g_menuKinds[i].type == type) return g_menuKinds[i].fit;
    }

    char name[128];
    ClassName(widget, name, sizeof(name));
    MenuFit fit = MenuFit::Centred;
    if (NameIn(name, FullWidthMenus, _countof(FullWidthMenus))) fit = MenuFit::FullWidth;
    if (g_skipIntro && NameIn(name, IntroMenus, _countof(IntroMenus))) fit = MenuFit::Hidden;
    if (strncmp(name, "WD_BtnNavi", 10) == 0 || strcmp(name, "WD_KeyboardConf_C") == 0) fit = MenuFit::CornerPanel;
    if (strcmp(name, "WD_PauseMenu_Training_C") == 0) fit = MenuFit::Training;
    if (strcmp(name, "WD_PauseMenu_Versus_C") == 0) fit = MenuFit::Versus;
    if (strcmp(name, "WD_PauseMenu_Arcade_C") == 0) fit = MenuFit::Arcade;
    if (NameIn(name, CollectionPages, _countof(CollectionPages))) fit = MenuFit::Collection;
    if (strcmp(name, "WD_CommandList_C") == 0) fit = MenuFit::CommandList;
    if (strcmp(name, "WD_KeyConfBranch_C") == 0) fit = MenuFit::Controller;

    if (strcmp(name, "WD_Fade_C") == 0) g_fadeType = type;
    if (strcmp(name, "WD_MainMenu_C") == 0) g_mainMenuType = type;

    Log("Menu %s (game area %.2f %.2f to %.2f %.2f, window %ldx%ld): %s", name, anchors[0], anchors[1], anchors[2], anchors[3],
        g_windowWidth, g_windowHeight, fit == MenuFit::Hidden ? "start-up logo, hidden" : fit == MenuFit::FullWidth ? "kept full width"
        : fit == MenuFit::CornerPanel ? "aligned with the 16:9 middle"
        : fit == MenuFit::Controller ? "full-width blur" : "uses the current menu area");
    if (g_menuKindCount < _countof(g_menuKinds)) g_menuKinds[g_menuKindCount++] = { type, fit };
    WatchTitle(widget);
    return fit;
}

// The page arrows sit near the ends of a fixed 1920-unit panel. At 16:10 it
// needs a small negative inset to keep both visible. Never expand the backdrop.
static float MenuInset(LONG width, LONG height, bool pageArrows = false)
{
    if (height <= 0 || width <= 0) return 0;
    if (width * 9LL < height * 16LL && (!pageArrows || width * 10LL < height * 16LL)) return 0;
    return (1.0f - (16.0f * height) / (9.0f * width)) * 0.5f;
}

static void LogMenuArea()
{
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    float side = MenuInset(width, height);
    // Report the requested menu area only. Widget exceptions and actual draw bounds vary.
    static NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    frame.client = { 0, 0, double(width), double(height) };
    frame.menu.pixels = { side * width, 0, (1 - 2 * side) * width, double(height) };
    display.report(frame, Log);
    Log("Menus: centred 16:9 layout on %ldx%ld, horizontal bounds %.0f to %.0f pixels", width, height,
        side * width, (1 - side) * width);
}

static bool HasClass(BYTE* object, const char* expected)
{
    if (!object) return false;
    char name[128];
    ClassName(object, name, sizeof(name));
    return strcmp(name, expected) == 0;
}

// The setter lives in the main executable. If its lookup is lost after a fit,
// only use the original, unchanged entry to undo that fit.
struct MenuSetter
{
    BYTE* at;
    BYTE entry[44]; // Full SetSlotAnchors signature, including the build-specific bytes.

    BYTE* ForRestore() const
    {
        MEMORY_BASIC_INFORMATION page{};
        if (!at || !VirtualQuery(at, &page, sizeof(page)) || page.AllocationBase != GetModuleHandleW(nullptr) ||
            page.State != MEM_COMMIT || (page.Protect & PAGE_GUARD) ||
            !(page.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) ||
            (uintptr_t)at - (uintptr_t)page.BaseAddress + sizeof(entry) > page.RegionSize) return nullptr;
        return memcmp(at, entry, sizeof(entry)) == 0 ? at : nullptr;
    }
};

// Only compare identities. Never use an address from a previous layout to access a UObject.
template<size_t N>
struct MenuInsetHistory
{
    uintptr_t root;
    struct Control
    {
        uintptr_t slot, child;
        float left, right;
    } controls[N];
};

// The game slides the pause options by one panel width. Carry them across the
// extra margin too, including the cursor whose position the game updates separately.
static float PauseSlide(BYTE* panelSlot, float side)
{
    const BYTE* panel = *(BYTE**)(panelSlot + 0x30);
    const float width = *(const float*)(panelSlot + 0x40); // LayoutData.Offsets.Right on a fixed-size slot
    const float x = *(const float*)(panel + 0xB0); // UWidget::RenderTransform.Translation.X
    if (width != 1920 || !std::isfinite(x) || fabsf(x) > width) return side;
    return side * (1.f + x / width);
}

// Only inspect direct children of the current widget's root canvas.
struct MenuCanvas
{
    BYTE* root{};
    BYTE** slots{};
    int count{};

    explicit MenuCanvas(BYTE* widget)
    {
        BYTE* tree = *(BYTE**)(widget + 0x190);
        if (!tree) return;
        root = *(BYTE**)(tree + 0x28);
        if (!HasClass(root, "CanvasPanel")) return;
        slots = *(BYTE***)(root + 0x118);
        int n = *(int*)(root + 0x120);
        if (slots && n > 0 && n <= 128 && n <= *(int*)(root + 0x124)) count = n;
    }

    BYTE* Child(BYTE* slot) const
    {
        if (!HasClass(slot, "CanvasPanelSlot") || *(BYTE**)(slot + 0x28) != root) return nullptr;
        BYTE* child = *(BYTE**)(slot + 0x30);
        return child && *(BYTE**)(child + 0x30) == slot ? child : nullptr;
    }
};

// Keep each root full width. Move the left-pinned controls or stretch only the tint.
template<MenuFit fit, size_t N>
static bool PlaceMenuGroup(BYTE* widget, float side, const char* const (&names)[N])
{
    // Steam 18789511, UE 4.15. LayoutData (0x38) + FAnchorData::Anchors (0x10).
    constexpr unsigned offset = 0x48;
    static MenuSetter restore{};
    const bool canPlace = Found(SetSlotAnchors);
    BYTE* setter = SetSlotAnchors.at;
    if (!canPlace)
    {
        if (setter || SetSlotAnchors.matches || SetSlotAnchors.error) return false;
        setter = restore.ForRestore();
    }
    if (!setter || setter[31] != offset) return false;
    MenuCanvas canvas(widget);
    if (!canvas.count) return false;

    // RemoveChildAt leaves the other slots intact. Preflight the whole group before
    // applying an inset. On fallback undo only our own unchanged writes on live slots.
    // Keep a bounded history across menu rebuilds. Unknown nonzero anchors belong to the game.
    static MenuInsetHistory<N> recent[32]{};
    static unsigned next;
    MenuInsetHistory<N>* previous = nullptr;
    for (auto& group : recent)
    {
        if (group.root == (uintptr_t)canvas.root)
        {
            previous = &group;
            break;
        }
    }
    if (!canPlace && !previous) return false;
    BYTE* controls[N]{};
    bool complete = canPlace;
    constexpr bool matchPause = fit == MenuFit::Versus || fit == MenuFit::Arcade;
    bool backdrop = false;
    for (int i = 0; i < canvas.count; ++i)
    {
        BYTE* slot = canvas.slots[i];
        BYTE* child = canvas.Child(slot);
        if (!child) continue;
        char name[128];
        ObjectName(child, name, sizeof(name));
        if (matchPause && !strcmp(name, "WD_PauseCommon"))
        {
            // The blur already stretches over its parent. Leave its slot alone.
            const float full[] = { 0, 0, 0, 0, 0, 0, 1, 1 };
            if (backdrop || !HasClass(child, "WD_PauseCommon_C") || memcmp(slot + 0x38, full, sizeof(full)))
                complete = false;
            backdrop = true;
            continue;
        }
        for (size_t j = 0; j < N; ++j)
        {
            if (strcmp(name, names[j]) != 0) continue;
            if (fit == MenuFit::Controller)
            {
                const float* size = (const float*)(slot + 0x38);
                if (!HasClass(child, "Image") || size[0] || size[1] || size[2] != 1920 || size[3] != 1080) continue;
            }
            else if (matchPause)
            {
                if (!HasClass(child, j == N - 1 ? "WD_OptionListCursor_C" : "CanvasPanel")) continue;
                // The extra Versus panel has a generic name. Only centre the fixed 1920x1080 canvas.
                if (fit == MenuFit::Versus && j == 1)
                {
                    const float* size = (const float*)(slot + 0x38);
                    if (size[0] || size[1] || size[2] != 1920 || size[3] != 1080) continue;
                }
            }
            else if (j == 0 && !HasClass(child, "CanvasPanel")) continue;
            const float* a = (const float*)(slot + offset);
            bool ours = previous && previous->controls[j].slot == (uintptr_t)slot &&
                previous->controls[j].child == (uintptr_t)child &&
                previous->controls[j].left == a[0] && previous->controls[j].right == a[2];
            if (controls[j]) complete = false;
            if (a[1] != 0 || a[3] != 0 || ((a[0] != 0 || a[2] != 0) && !ours))
            {
                complete = false;
                continue;
            }
            if (!controls[j] || ours) controls[j] = slot;
        }
    }
    if (matchPause && !backdrop) complete = false;
    for (BYTE* control : controls)
    {
        if (!control) complete = false;
    }
    if (!complete && !previous) return false;
    if (!previous)
    {
        if (side == 0) return true;
        previous = &recent[next++ % _countof(recent)];
        previous->root = (uintptr_t)canvas.root;
    }

    if (complete && side != 0 && !restore.at)
    {
        restore.at = setter;
        memcpy(restore.entry, setter, sizeof(restore.entry));
    }
    const float centre = complete ? side : 0;
    const float fixed[] = { centre, 0, centre, 0 };
    float target = centre;
    if ((fit == MenuFit::Training || matchPause) && target != 0) target = PauseSlide(controls[0], target);
    float bounds[] = { target, 0, target, 0 };
    if (fit == MenuFit::Controller && target != 0)
    {
        // Slate treats the fixed width as a right margin when anchors stretch.
        // Compensate for that margin without overwriting the game's offsets.
        bounds[0] = 0;
        bounds[2] = 1.f + (1.f - 2.f * target);
    }
    using SetAnchorsFn = void (*)(BYTE*, const float*);
    for (int j = 0; j < _countof(controls); ++j)
    {
        BYTE* slot = controls[j];
        if (!slot) continue;
        // Only the menu and cursor slide. The extra Versus canvas stays centred.
        const float* placement = fit == MenuFit::Versus && j == 1 ? fixed : bounds;
        previous->controls[j] = { (uintptr_t)slot, (uintptr_t)*(BYTE**)(slot + 0x30), placement[0], placement[2] };
        if (!memcmp(slot + offset, placement, sizeof(bounds))) continue;
        ((SetAnchorsFn)setter)(slot, placement);
    }
    return complete;
}

static bool PlaceTrainingControls(BYTE* widget, float side)
{
    static const char* const names[] = { "CanvasPanel_Menu0", "CanvasPanel_Sub", "WD_OptionListCursor" };
    return PlaceMenuGroup<MenuFit::Training>(widget, side, names);
}

static bool PlaceMatchControls(BYTE* widget, float side, MenuFit fit)
{
    static const char* const versus[] = { "CanvasPanel_Menu0", "CanvasPanel", "WD_OptionListCursor" };
    static const char* const arcade[] = { "CanvasPanel_Menu0", "WD_OptionListCursor" };
    return fit == MenuFit::Versus ? PlaceMenuGroup<MenuFit::Versus>(widget, side, versus)
                                  : PlaceMenuGroup<MenuFit::Arcade>(widget, side, arcade);
}

static bool PlaceCommandControls(BYTE* widget, float side)
{
    // The move list already follows the centre. Only its page arrows are left-pinned.
    static const char* const names[] = { "CanvasPanel_PageNavi" };
    return PlaceMenuGroup<MenuFit::CommandList>(widget, side, names);
}

// The settings screen has two interchangeable canvases. Both already stretch
// the blur, but each has its own fixed-size Image_BG underneath the controls.
static void FitControllerBackground(BYTE* widget, float side)
{
    static const char* const names[] = { "Image_BG" };
    MenuCanvas branch(widget);
    int seen = 0, fitted = 0;
    for (int i = 0; i < branch.count; ++i)
    {
        BYTE* slot = branch.slots[i];
        BYTE* panel = branch.Child(slot);
        if (!HasClass(panel, "WD_KeyboardConfMain_C") && !HasClass(panel, "WD_KeyConfMain_C")) continue;
        ++seen;
        const float full[] = { 0, 0, 0, 0, 0, 0, 1, 1 };
        if (!memcmp(slot + 0x38, full, sizeof(full)) && PlaceMenuGroup<MenuFit::Controller>(panel, side, names)) ++fitted;
    }
    static int lastSeen = -1, lastFitted = -1;
    if (lastSeen != seen || lastFitted != fitted)
    {
        Log("Controller Settings: %d of %d background panels matched", fitted, seen);
        lastSeen = seen;
        lastFitted = fitted;
    }
}

#include "Collection.h"

// Centre full-screen menus inside the effective menu area.
static float* MenuAnchorsHook(BYTE* widget, float* anchors)
{
    g_menuAnchors(widget, anchors);
    WatchTitle(widget);
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    bool corner = anchors[0] == 0 && anchors[1] == 0 && anchors[2] == 0 && anchors[3] == 0;
    if (corner)
    {
        // Keep the keyboard panel and button hints at their authored offsets within the menu.
        if (height <= 0 || FitOf(widget, anchors) != MenuFit::CornerPanel) return anchors;
        anchors[0] = anchors[2] = MenuInset(width, height);
        return anchors;
    }

    if (anchors[0] != 0 || anchors[1] != 0 || anchors[2] != 1 || anchors[3] != 1) return anchors;

    MenuFit fit = FitOf(widget, anchors);
    if (fit == MenuFit::Hidden)
    {
        anchors[2] = 0;
        anchors[3] = 0;
        return anchors;
    }

    if (fit == MenuFit::FullWidth || fit == MenuFit::CornerPanel || height <= 0) return anchors;

    float side = MenuInset(width, height);
    if (fit == MenuFit::Collection)
    {
        char name[128];
        ClassName(widget, name, sizeof(name));
        struct Placement { float side = -1; bool worked = false; };
        static Placement pages[_countof(CollectionPages)];
        for (int i = 0; i < _countof(CollectionPages); ++i)
        {
            if (strcmp(name, CollectionPages[i])) continue;
            bool placed = PlaceCollection(widget, side, name);
            if (pages[i].worked != placed || pages[i].side != side)
            {
                Log("%s: %s, control inset %.3f", name, placed ? "full-width Collection background" : "using menu width", side);
                pages[i] = { side, placed };
            }
            if (placed) return anchors;
            break;
        }
    }
    if (fit == MenuFit::Controller)
    {
        FitControllerBackground(widget, side);
        return anchors;
    }
    if (fit == MenuFit::Training || fit == MenuFit::Versus || fit == MenuFit::Arcade || fit == MenuFit::CommandList)
    {
        float inset = fit == MenuFit::CommandList ? MenuInset(width, height, true) : side;
        bool placed = fit == MenuFit::Training ? PlaceTrainingControls(widget, inset)
                    : fit == MenuFit::CommandList ? PlaceCommandControls(widget, inset)
                    : PlaceMatchControls(widget, inset, fit);
        struct Placement { float side = -1; bool worked = false; };
        static Placement placements[static_cast<size_t>(MenuFit::Count)];
        auto& last = placements[static_cast<size_t>(fit)];
        if (last.side != inset || last.worked != placed)
        {
            const char* label = fit == MenuFit::Training ? "Training pause" : fit == MenuFit::Versus ? "Versus pause"
                              : fit == MenuFit::Arcade ? "Arcade pause" : "Command List";
            Log("%s: %s, control inset %.3f", label,
                placed ? "full-width shading" : "using menu width (setter, controls or anchors unavailable)", placed ? inset : side);
            last = { inset, placed };
        }
        if (placed) return anchors;
    }
    anchors[0] = side;
    anchors[2] = 1 - side;
    return anchors;
}

static bool LoadMapHook(void* flow, FString* name, bool fullPath)
{
    Interpolation::Reset();
    const wchar_t* map = name != nullptr && name->letters != nullptr ? name->letters : L"";
    MenuBlur::Map(map);
    if (!g_introOver)
    {
        g_introOver = true;
        Log("Logos over: the game asked for its first map");
    }

    // The "press any button" screen opens with the Title map.
    if (g_skipIntro && g_titleShownAt == 0 && _wcsicmp(map, L"Title") == 0)
    {
        g_titleShownAt = GetTickCount64();
        Log("Title screen: pressing Enter until the fade or the main menu shows");
    }

    // The maps the story cutscenes and character and stage select play in.
    g_flatScenes = _wcsicmp(map, L"MoviePlay") == 0 || _wcsicmp(map, L"CharaSelect") == 0;
    Log("Map loading: %ls%s", map, g_flatScenes ? " (flat 16:9 backdrops, cameras the game holds to 16:9 stay held)" : "");

    return g_loadMap(flow, name, fullPath);
}

static BOOL CALLBACK FindGameWindow(HWND window, LPARAM found)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    char name[32] = {};
    GetClassNameA(window, name, sizeof(name));
    if (process == GetCurrentProcessId() && strcmp(name, "UnrealWindow") == 0 && IsWindowVisible(window))
    {
        *(HWND*)found = window;
        return FALSE;
    }

    return TRUE;
}

// Keeps the window size for the camera, and presses Enter through the logos and the title screen at
// start-up: the game skips each one on a key press. Down and up go on separate passes so the game
// sees the key held.
static DWORD WINAPI WatchWindow(LPVOID)
{
    LogGameAndSystem();
    UINT scan = MapVirtualKeyA(VK_RETURN, MAPVK_VK_TO_VSC);
    int presses = 0;
    bool wasPressing = false;
    bool gaveUp = false;
    NativeDisplay::WindowMonitor monitor;
    for (;;)
    {
        HWND window = g_window;
        if (window == nullptr || !IsWindow(window))
        {
            window = nullptr;
            EnumWindows(&FindGameWindow, (LPARAM)&window);
            g_window = window;
        }

        monitor.report(window, Log);
        RECT client = {};
        bool valid = window && GetClientRect(window, &client) && client.bottom > 0;
        ReadWalkSettings(client.right, client.bottom);
        Interpolation::ReadSettings();
        PostProcessing::ReadSettings();
        if (valid)
        {
            bool first = g_windowHeight == 0;
            bool changed = client.right != g_windowWidth || client.bottom != g_windowHeight;
            g_windowWidth = client.right;
            g_windowHeight = client.bottom;
            if (first) LogWhatIsLoaded();
            if (changed)
            {
                Log("Game resolution: %ldx%ld (%.3f), %s", client.right, client.bottom, (double)client.right / client.bottom,
                    (GetWindowLongA(window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION ? "in a window" : "no window border");
                LogMenuArea();
            }
        }

        // Gives up on the title screen after 15 seconds in case it ignores the presses.
        ULONGLONG titleShownAt = g_titleShownAt;
        bool titleUp = titleShownAt != 0 && !g_titleOver;
        bool onTitle = titleUp && GetTickCount64() - titleShownAt < 15000;
        bool pressing = g_hooked && g_skipIntro && (!g_introOver || onTitle);
        if (titleUp && !onTitle && !gaveUp)
        {
            gaveUp = true;
            Log("Title screen: still up after 15 seconds of presses, giving up on it");
        }

        if (pressing != wasPressing)
        {
            wasPressing = pressing;
            if (pressing) Log("Skip intro: pressing Enter %s", g_introOver ? "on the title screen" : "through the logos");
            else Log("Skip intro: stopped pressing Enter after %d presses", (presses + 1) / 2);
        }

        // A last key up after pressing stops, so Enter is never left held.
        if (window != nullptr && (pressing || presses % 2 == 1))
        {
            if (presses % 2 == 0) PostMessageA(window, WM_KEYDOWN, VK_RETURN, 1 | (scan << 16));
            else PostMessageA(window, WM_KEYUP, VK_RETURN, 0xC0000001 | (scan << 16));
            presses++;
        }

        Sleep(pressing ? 100 : 250);
    }
}

static void InstallGameHooks()
{
    LogTargets(Targets, _countof(Targets));
    PostProcessing::Install();

    // The camera, the resolution command and the map loading work as one: the camera needs to know
    // which map is up.
    // The timing hook belongs to WaitForGameCode and stays independent.
    if (!InstallFeature("Wider picture", {
        Detour(ConsoleCommand, &ConsoleCommandHook, &g_consoleCommand),
        Detour(ViewPoint, &ViewPointHook, &g_viewPoint),
        Detour(LoadMap, &LoadMapHook, &g_loadMap)
    })) return;

    g_hooked = true;
    InstallWalkArea();
    Console::Install(g_enableConsole);
    Interpolation::Install();
    MenuBlur::Install();
    Log("Wider picture: on. Monitor resolution: %s. Skip intro: %s", g_monitorResolution ? "on" : "off (setting)", g_skipIntro ? "on" : "off (setting)");

    bool on = Hook(ResolutionChange, &ResolutionChangeHook, &g_resolutionChange);
    Log("Borderless for the engine's own fullscreen: %s", on ? "on" : "off, the game's code was not found or could not be hooked");

    g_nameList = AddressIn(NameListUse, 3, sizeof(BYTE***));
    on = InstallFeature("UI aspect", {
        Require(NameListUse),
        Require("name list pointer", g_nameList != nullptr),
        Detour(MenuAnchors, &MenuAnchorsHook, &g_menuAnchors)
    });
    Log("UI aspect, hidden logos and centred button hints: %s", on ? "on" : "off, \"menu area\" or \"name list\" was not found or could not be used");
}

// The camera code being found means the game's code is readable.
static bool FindGameCode()
{
    FindTargets(Targets, _countof(Targets));
    if (!Found(ViewPoint)) return false;

    InstallGameHooks();
    return true;
}

static void Install(HMODULE self)
{
    if (!StartLog(self)) return;
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    auto& iniPath = walkIni;
    sprintf_s(iniPath, "%s\\MVCI.Ultrawide.ini", folder);
    Log("Marvel vs. Capcom: Infinite ultrawide fix " FIX_VERSION ", release build of " __DATE__);

    bool iniThere = GetFileAttributesA(iniPath) != INVALID_FILE_ATTRIBUTES;
    g_monitorResolution = GetPrivateProfileIntA("Display", "MonitorResolution", 1, iniPath) != 0;
    g_skipIntro = GetPrivateProfileIntA("General", "SkipIntro", 1, iniPath) != 0;
    g_enableConsole = GetPrivateProfileIntA("General", "EnableConsole", 1, iniPath) != 0;
    PostProcessing::ReadSettings();
    Log("Settings from MVCI.Ultrawide.ini (%s): MonitorResolution=%d, SkipIntro=%d", iniThere ? "found" : "missing, using defaults",
        g_monitorResolution, g_skipIntro);

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    CreateThread(nullptr, 0, &WatchWindow, nullptr, 0, nullptr);
    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("The fix is off: MinHook did not start (%s). Nothing in the game was changed", MH_StatusToString(status));
        return;
    }

    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        if (!IsMVCIHost()) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
