#include <windows.h>
#include <cmath>
#include <initializer_list>
#include "minhook/include/MinHook.h"
#include "../Native/NativeFix.h"

#define FIX_VERSION "0.1.0"

// Hands the engine the camera's view to build the picture from.
static Target ViewPoint = { "camera view", "4C 8B DC 53 55 56 57 48 81 EC 88 06 00 00" };
// Where that view keeps its angle, the switch that holds it to 16:9 with bars at the sides, and
// whether it has perspective.
static const DWORD ViewAngle = 0x18;
static const DWORD ViewHeldToShape = 0x30;
static const DWORD ViewIsFlat = 0x34;

// Works out where on the window the picture goes. Everything drawn over it (HUD, menus, fades) is
// placed in its second rectangle each frame by the layout code below, which also keeps how much
// the engine shrinks or grows those for the window's size.
static Target Projection = { "picture area", "40 55 56 41 54 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC A0 08 00 00" };
static Target MenuLayout = { "menu layout", "48 8B C4 4C 89 48 ? 48 89 50 ? 55 56 41 54" };
static const DWORD MenuRect = 0xA0;
static const DWORD LayoutScale = 1196;

// Each HUD, menu or fade on screen is asked here every frame how far in from the edges it sits.
static Target WidgetEdges = { "widget edges", "48 89 74 24 ? 57 48 83 EC 50 0F 29 74 24 ? 0F 57 C0" };
static const DWORD WidgetAnchors = 528;
// What kind of thing an object is, and the name of that kind.
static const DWORD ObjectClass = 0x10;
static const DWORD ObjectName = 0x18;
static Target NameToText = { "name to text", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 8B 01 48 8B DA 8B F8 44 0F B7 C0 C1 EF 10 48 8B F1 80 3D ? ? ? ? ? "
    "89 7C 24 ? 44 89 44 24 ? 74 ? 4C 8D 05 ? ? ? ? EB ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05 ? ? ? ? ? 48 8B 44 24 ? "
    "48 8B D3 48 C1 E8 20 8D 0C 00 49 03 4C F8 ? E8 ? ? ? ? 83 7E" };

// The title screen reads the confirm button here every frame.
static Target TitleInput = { "title screen buttons", "48 89 5C 24 ? 57 48 83 EC 30 48 8B 01 48 8B F9 0F 29 74 24" };
// What the title screen is showing: 2 the logos, 6 the autosave notice, 10 the opening movie.
static const DWORD TitleStep = 560;
static const DWORD TitleConfirm = 568;
static const DWORD NoticeStep = 1616;
static const DWORD NoticeDone = 1617;

// The game types "t.MaxFPS 60" into the engine's console at start-up and whenever the graphics
// options are applied. All three places use this one piece of text.
static Target FrameCapText = { "frame rate text", "74 00 2E 00 4D 00 61 00 78 00 46 00 50 00 53 00 20 00 36 00 30 00 00 00", true };
// The three places: start-up, the VSync option, and applying all the graphics options. Each also
// applies the engine's settings, which puts the limit back to none.
static Target StartUp = { "start-up options", "40 55 48 83 EC 40 48 89 5C 24 ? 48 8B D9" };
static Target SetVSync = { "VSync option", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 40 48 8B F9 0F B6 F2" };
static Target ApplyGraphics = { "graphics options", "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 40 48 8B 41" };
// Runs a console command for the player, and the engine's "free this memory" for its answer.
static const DWORD PlayerController = 0x30;
static const DWORD RunCommand = 3144;
static Target FreeMemory = { "free memory", "48 85 C9 74 ? 53 48 83 EC 20 48 8B D9 48 8B 0D" };

// Works out where on screen a place in the world is, for the markers the HUD draws over play.
static Target MarkerPlace = { "marker position", "48 8B C4 55 56 41 54 41 57 48 8D 68 ? 48 81 EC 88 00 00 00" };
static const DWORD MarkerScale = 68;

// The marker code keeps a link to the level's lens distortion effect, and which entry in the
// level's effect list it is. Each entry starts with how strongly it is applied.
static Target LinkedObject = { "linked object", "44 8B 41 ? 45 85 C0 74 ? 8B 01 85 C0 78 ? 3B 05 ? ? ? ? 7D ? 99 0F B7 D2 03 C2 8B C8 0F B7 C0 2B C2 "
    "C1 F9 10 48 98 48 63 C9 48 8D 14 40 48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1 48 85 C0 74 ? 44 39 40 ? 75 ? F7 40 ? ? ? ? ? 75 ? 48 8B 00" };
static Target MarkerOwner = { "marker owner", "48 83 EC 28 E8 ? ? ? ? 48 85 C0 74 ? 48 8B C8 48 83 C4 28 E9 ? ? ? ? 48 83 C4 28 C3 CC 48 89 5C 24 ? 57 "
    "48 83 EC 20 C6 02 00" };
static const DWORD LensEffects = 40;
static const DWORD LensEntry = 48;
static const DWORD EffectList = 1968;
static const DWORD EffectEntrySize = 16;
static Target WidgetPlace = { "widget position", "48 89 5C 24 ? 57 48 83 EC 40 49 8B F8 48 8B D9 48 85 C9" };

// Applies the Screen Mode option, and sets the size it picked from the game's list.
static Target ApplyWindow = { "screen mode option", "40 55 53 57 41 54 41 55 41 57 48 8D 6C 24 ? 48 81 EC 38 01 00 00" };
static Target SetResolution = { "resolution", "39 91 ? ? ? ? 75 ? 48 8B C2" };
static const unsigned int Windowed = 2;

static Target* const Targets[] = { &ViewPoint, &Projection, &MenuLayout, &TitleInput, &FrameCapText, &StartUp, &SetVSync,
    &ApplyGraphics, &FreeMemory, &ApplyWindow, &SetResolution, &WidgetEdges, &NameToText,
    &MarkerPlace, &WidgetPlace, &LinkedObject,
    &MarkerOwner };

struct GameText
{
    wchar_t* letters;
    int count;
    int room;
};

typedef GameText* (*RunCommandFn)(BYTE* controller, GameText* answer, GameText* command, bool log);
typedef void (*FreeMemoryFn)(void* memory);
typedef __int64 (*OptionsFn)(void* options, __int64 value);
typedef void (*ViewPointFn)(BYTE* player, BYTE* view, int stereo);
typedef char (*ProjectionFn)(BYTE* player, void* viewport, int stereo, BYTE* out);
typedef void (*MenuLayoutFn)(BYTE* layers, float* size, void* viewport, void* players);
typedef char (*TitleInputFn)(BYTE* title, float delta);
typedef float* (*WidgetEdgesFn)(BYTE* widget, float* edges);
typedef void (*NameToTextFn)(void* name, GameText* text);
typedef char (*ApplyWindowFn)(void* options, unsigned int mode, char size);
typedef void (*SetResolutionFn)(BYTE* settings, unsigned long long size);

static ViewPointFn g_viewPoint;
static ProjectionFn g_projection;
static MenuLayoutFn g_menuLayout;
static TitleInputFn g_titleInput;
static WidgetEdgesFn g_widgetEdges;
static ApplyWindowFn g_applyWindow;
static SetResolutionFn g_setResolution;
static volatile DWORD g_layoutThread;
static volatile float g_uiAspect;
static volatile float g_hudAspect;
static volatile bool g_skipIntro;
static volatile LONG g_frameLimit;
static volatile LONG g_windowSize;
static bool g_frameLimitWorks;
static bool g_installed;
static char g_iniPath[MAX_PATH];

static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;

#ifdef TEST_BUILD
#include "testing.inl"
#endif

// How many times wider than 16:9 the window is.
static float Wider()
{
    LONG height = g_windowHeight;
    if (height <= 0) return 1.0f;

    return ((float)g_windowWidth / height) / (16.0f / 9.0f);
}

static OptionsFn g_startUp;
static OptionsFn g_setVSync;
static OptionsFn g_applyGraphics;
static volatile LONG g_limitApplied = -1;

static __int64 StartUpHook(void* options, __int64 value)
{
    __int64 result = g_startUp(options, value);
    g_limitApplied = -1;
    return result;
}

static __int64 SetVSyncHook(void* options, __int64 value)
{
    __int64 result = g_setVSync(options, value);
    g_limitApplied = -1;
    return result;
}

static __int64 ApplyGraphicsHook(void* options, __int64 value)
{
    __int64 result = g_applyGraphics(options, value);
    g_limitApplied = -1;
    return result;
}

// Runs a console command as the player. The engine acts on these between frames.
static void RunConsoleCommand(BYTE* controller, wchar_t* text)
{
    int count = (int)wcslen(text) + 1;
    GameText command = { text, count, count };
    GameText answer = {};
    (*(RunCommandFn*)(*(BYTE**)controller + RunCommand))(controller, &answer, &command, false);
    if (answer.letters != nullptr)
    {
        ((FreeMemoryFn)FreeMemory.at)(answer.letters);
    }
}

// Sets the engine's frame rate limit the way the game does: when the setting changes, and again
// after the game has applied its own options.
static void ApplyFrameLimit(BYTE* player)
{
    LONG limit = g_frameLimit;
    BYTE* controller = *(BYTE**)(player + PlayerController);
    if (!g_frameLimitWorks || limit == g_limitApplied || controller == nullptr) return;

    g_limitApplied = limit;
    wchar_t text[32];
    swprintf_s(text, L"t.MaxFPS %ld", limit);
    RunConsoleCommand(controller, text);
    Log("Frame rate limit: %ld", limit);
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

// The last Screen Mode the game applied, so a change to Window Size can be applied the same way.
static void* g_windowOptions;
static unsigned int g_windowMode;
static unsigned long long g_windowListPick;
static bool g_inApplyWindow;
static bool g_inGameApply;
static LONG g_windowSizeApplied;

static char ApplyWindowHook(void* options, unsigned int mode, char size)
{
#ifdef TEST_BUILD
    mode = TestWindowMode(mode, size);
#endif
    g_windowOptions = options;
    g_windowMode = mode;
    g_windowSizeApplied = g_windowSize;
    g_inApplyWindow = mode == Windowed && g_windowSizeApplied != 0;
    g_inGameApply = true;
    char result = g_applyWindow(options, mode, size);
    g_inGameApply = false;
    if (!g_inApplyWindow) return result;

    g_inApplyWindow = false;

    // The game centres the window for the size from its list, so it is centred again.
    HWND window = nullptr;
    EnumWindows(&FindGameWindow, (LPARAM)&window);
    RECT rect = {};
    MONITORINFO monitor = { sizeof(monitor) };
    if (window != nullptr && GetWindowRect(window, &rect) && GetMonitorInfoA(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
    {
        LONG left = (monitor.rcWork.left + monitor.rcWork.right - (rect.right - rect.left)) / 2;
        LONG top = (monitor.rcWork.top + monitor.rcWork.bottom - (rect.bottom - rect.top)) / 2;
        SetWindowPos(window, nullptr, max(left, monitor.rcWork.left), max(top, monitor.rcWork.top), 0, 0,
            SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    return result;
}

// In windowed mode the Window Size setting replaces the size picked from the game's list.
static void SetResolutionHook(BYTE* settings, unsigned long long size)
{
    if (g_inGameApply) g_windowListPick = size;
    if (g_inApplyWindow)
    {
        size = ((unsigned long long)HIWORD(g_windowSizeApplied) << 32) | LOWORD(g_windowSizeApplied);
    }

    g_setResolution(settings, size);
}

static BYTE* g_lastPlayer;
static DWORD g_gameThread;

// A change to Window Size while the game is running. Turning it off goes back to the size the
// game last picked from its own list.
static void ApplyWindowSize(BYTE* player)
{
    LONG size = g_windowSize;
    BYTE* controller = *(BYTE**)(player + PlayerController);
    if (g_applyWindow == nullptr || g_windowOptions == nullptr || g_windowMode != Windowed
        || size == g_windowSizeApplied || controller == nullptr) return;

    int width = size != 0 ? LOWORD(size) : (int)(g_windowListPick & 0xFFFFFFFF);
    int height = size != 0 ? HIWORD(size) : (int)(g_windowListPick >> 32);
    g_windowSizeApplied = size;
    if (width <= 0 || height <= 0) return;

    wchar_t text[48];
    swprintf_s(text, L"r.SetRes %dx%dw", width, height);
    RunConsoleCommand(controller, text);
    Log("Window size: %dx%d", width, height);
}

static void CheckLensDistortion(BYTE* player);

// The game reads its Windows messages once a frame before anything is drawn. The window can only
// be resized safely then: doing it while a frame is being drawn stops the game.
typedef BOOL (WINAPI *PeekMessageFn)(MSG* message, HWND window, UINT first, UINT last, UINT remove);
static PeekMessageFn g_peekMessage;

static BOOL WINAPI PeekMessageHook(MSG* message, HWND window, UINT first, UINT last, UINT remove)
{
    BOOL result = g_peekMessage(message, window, first, last, remove);
    if (g_lastPlayer != nullptr && GetCurrentThreadId() == g_gameThread)
    {
        ApplyWindowSize(g_lastPlayer);
        CheckLensDistortion(g_lastPlayer);
    }

    return result;
}

// The game holds every camera to 16:9 and fills the rest of the window with black. The hold is
// taken off, and on a wider window the angle is opened up so the picture keeps its height.
static void ViewPointHook(BYTE* player, BYTE* view, int stereo)
{
    g_viewPoint(player, view, stereo);
    ApplyFrameLimit(player);
    g_lastPlayer = player;
    g_gameThread = GetCurrentThreadId();
#ifdef TEST_BUILD
    TestEachView(player, view);
    if (g_testLeaveCamera) return;
#endif
    view[ViewHeldToShape] &= ~1;

    float wider = Wider();
    if (wider > 1.005f && view[ViewIsFlat] == 0)
    {
        const float radians = 3.14159265f / 180.0f;
        float angle = *(float*)(view + ViewAngle);
        *(float*)(view + ViewAngle) = 2.0f * atanf(tanf(angle * radians / 2.0f) * wider) / radians;
    }
#ifdef TEST_BUILD
    g_testLastAngle = *(float*)(view + ViewAngle);
#endif
}

// The area the HUD and menus are laid out in, in pixels, and how many of the engine's layout
// units there are to a pixel.
static float g_layoutWidth;
static float g_layoutHeight;
static float g_unitsPerPixel;

static void MenuLayoutHook(BYTE* layers, float* size, void* viewport, void* players)
{
    g_layoutThread = GetCurrentThreadId();
    g_menuLayout(layers, size, viewport, players);
    g_layoutThread = 0;
    g_unitsPerPixel = *(float*)(layers + LayoutScale);
}

static char ProjectionHook(BYTE* player, void* viewport, int stereo, BYTE* out)
{
    char result = g_projection(player, viewport, stereo, out);
#ifdef TEST_BUILD
    static ULONGLONG lastSaid;
    static float lastAcross;
    float across = *(float*)(out + 0x50);
    float down = *(float*)(out + 0x64);
    if (result && fabsf(across - lastAcross) > 0.01f && GetTickCount64() - lastSaid >= 1000)
    {
        lastSaid = GetTickCount64();
        lastAcross = across;
        int* area = (int*)(out + 0x90);
        Log("test: picture across %.4f down %.4f, drawn in %d,%d to %d,%d, last angle given %.2f", across, down, area[0], area[1],
            area[2], area[3], g_testLastAngle);
    }
#endif
    if (result && g_layoutThread == GetCurrentThreadId())
    {
        int* rect = (int*)(out + MenuRect);
        g_layoutWidth = (float)(rect[2] - rect[0]);
        g_layoutHeight = (float)(rect[3] - rect[1]);
    }

    return result;
}

enum WidgetKind { Menu, Hud, FullWidth };

// Sorts what the game puts on screen by the name of its kind.
static WidgetKind KindOf(const wchar_t* name)
{
    if (wcsncmp(name, L"WB_FadeWidget", 13) == 0) return FullWidth;
    // The movie player has HUD in its name but shows 16:9 video.
    if (wcsncmp(name, L"WB_HUD_Movie", 12) == 0) return Menu;
    // Telop widgets are the banners shown over play, such as Mission Start.
    if (wcsncmp(name, L"WB_HUD_", 7) == 0 || wcsncmp(name, L"WB_Telop_", 9) == 0) return Hud;

    return Menu;
}

static WidgetKind KindOfWidget(BYTE* widget)
{
    static void* known[256];
    static WidgetKind kinds[256];
    static int count;
    void* kind = *(void**)(widget + ObjectClass);
    for (int i = 0; i < count; i++)
    {
        if (known[i] == kind) return kinds[i];
    }

    GameText name = {};
    ((NameToTextFn)NameToText.at)((BYTE*)kind + ObjectName, &name);
    WidgetKind result = name.letters != nullptr ? KindOf(name.letters) : Menu;
#ifdef TEST_BUILD
    Log("test: on screen: %ls (kind %d)", name.letters != nullptr ? name.letters : L"?", result);
#endif
    if (name.letters != nullptr)
    {
        ((FreeMemoryFn)FreeMemory.at)(name.letters);
    }

    if (count < 256)
    {
        known[count] = kind;
        kinds[count++] = result;
    }

    return result;
}

// Menus are kept in the middle of the window at the UI Aspect shape and the HUD at the HUD Aspect
// shape. Fades and dims are left to cover the whole window.
static float* WidgetEdgesHook(BYTE* widget, float* edges)
{
    g_widgetEdges(widget, edges);
    WidgetKind kind = KindOfWidget(widget);
    float shape = kind == Hud ? g_hudAspect : g_uiAspect;
    float* anchors = (float*)(widget + WidgetAnchors);
    float spare = (g_layoutWidth - g_layoutHeight * shape) / 2 * g_unitsPerPixel;
    if (kind != FullWidth && shape > 0 && spare > 0 && anchors[0] == 0 && anchors[2] == 1)
    {
        edges[0] += spare;
        edges[2] += spare;
    }

    return edges;
}

// The game measures marker positions from the left edge of the window. A narrowed HUD starts
// further in, so its left margin is taken off.
typedef char (*MarkerPlaceFn)(BYTE* self, void* player, void* place, float* spot, char inMenuUnits);
static MarkerPlaceFn g_markerPlace;

// The lens distortion effect enlarges the picture to hide its bent corners, by more the wider the
// view is: 4% at 16:9 but more than double at 48:9. On a wider window it is switched off.
typedef BYTE* (*LinkedObjectFn)(BYTE* link);
static BYTE* g_lensLevel;
static float g_lensStrength;

static void SetLensDistortion(BYTE* self)
{
    if (!Found(LinkedObject)) return;

    BYTE* level = ((LinkedObjectFn)LinkedObject.at)(self + LensEffects);
    int entry = *(int*)(self + LensEntry);
    if (level == nullptr || entry < 0) return;

    float* strength = (float*)(*(BYTE**)(level + EffectList) + EffectEntrySize * entry);
    bool wide = Wider() > 1.005f;
    if (wide && *strength != 0)
    {
        g_lensLevel = level;
        g_lensStrength = *strength;
        *strength = 0;
        Log("Lens distortion off for this level (it was %.2f)", g_lensStrength);
    }
    else if (!wide && *strength == 0 && g_lensLevel == level)
    {
        *strength = g_lensStrength;
        g_lensLevel = nullptr;
        Log("Lens distortion back on");
    }
}

// The marker code only finds a level's lens effect when it is asked for a position, which the
// game does not do until play starts. It is asked twice a second so cutscenes are covered too.
typedef BYTE* (*MarkerOwnerFn)();

static void CheckLensDistortion(BYTE* player)
{
    static ULONGLONG lastCheck;
    ULONGLONG now = GetTickCount64();
    BYTE* controller = *(BYTE**)(player + PlayerController);
    if (g_markerPlace == nullptr || !Found(MarkerOwner) || !Found(LinkedObject) || controller == nullptr || now - lastCheck < 500) return;

    lastCheck = now;
    BYTE* owner = ((MarkerOwnerFn)MarkerOwner.at)();
    if (owner == nullptr) return;

    float place[3] = {};
    float spot[2] = {};
    g_markerPlace(owner, controller, place, spot, 0);
    SetLensDistortion(owner);
}

static char MarkerPlaceHook(BYTE* self, void* player, void* place, float* spot, char inMenuUnits)
{
    char result = g_markerPlace(self, player, place, spot, inMenuUnits);
    SetLensDistortion(self);
#ifdef TEST_BUILD
    InterlockedIncrement(&g_testMarkerCalls[inMenuUnits != 0 ? 1 : 0]);
#endif
    float shape = g_hudAspect;
    float spare = (g_layoutWidth - g_layoutHeight * shape) / 2;
    if (shape > 0 && spare > 0)
    {
        spot[0] -= inMenuUnits != 0 ? spare * *(float*)(self + MarkerScale) : spare;
    }

    return result;
}

// The engine's own version of the same thing, used by the game's HUD scripts.
typedef char (*WidgetPlaceFn)(void* player, void* place, float* spot);
static WidgetPlaceFn g_widgetPlace;

static char WidgetPlaceHook(void* player, void* place, float* spot)
{
    char result = g_widgetPlace(player, place, spot);
#ifdef TEST_BUILD
    InterlockedIncrement(&g_testMarkerCalls[2]);
#endif
    float shape = g_hudAspect;
    float spare = (g_layoutWidth - g_layoutHeight * shape) / 2 * g_unitsPerPixel;
    if (result != 0 && shape > 0 && spare > 0)
    {
        spot[0] -= spare;
    }

    return result;
}

// The logos and the opening movie already end when confirm is pressed, so it is pressed for them.
// The autosave notice is told its time is up.
static char TitleInputHook(BYTE* title, float delta)
{
    char result = g_titleInput(title, delta);
#ifdef TEST_BUILD
    TestEachTitleFrame(title);
#endif
    if (!g_skipIntro) return result;

    BYTE step = title[TitleStep];
    if (step == 2 || step == 10)
    {
        title[TitleConfirm] = 1;
    }
    else if (step == 6 && title[NoticeStep] == 1)
    {
        title[NoticeDone] = 1;
    }

    return result;
}

// "16:9" gives 1.78. Auto, or anything else, gives 0: out to the edges of the window.
static float ReadAspect(const char* text)
{
    float across = 0;
    float down = 0;
    return sscanf_s(text, "%f:%f", &across, &down) == 2 && across > 0 && down > 0 ? across / down : 0;
}

static void ReadSettings()
{
    char aspect[32] = {};
    char hud[32] = {};
    GetPrivateProfileStringA("Display", "UIAspect", "16:9", aspect, sizeof(aspect), g_iniPath);
    GetPrivateProfileStringA("Display", "HUDAspect", "Auto", hud, sizeof(hud), g_iniPath);
    float shape = ReadAspect(aspect);
    float hudShape = ReadAspect(hud);

    char size[32] = {};
    GetPrivateProfileStringA("Display", "WindowSize", "", size, sizeof(size), g_iniPath);
    int width = 0;
    int height = 0;
    bool sized = sscanf_s(size, "%dx%d", &width, &height) == 2 && width >= 640 && width <= 30000 && height >= 360 && height <= 30000;

    int frameLimit = GetPrivateProfileIntA("Display", "FrameRateLimit", 0, g_iniPath);
    g_uiAspect = shape;
    g_hudAspect = hudShape;
    g_windowSize = sized ? MAKELONG(width, height) : 0;
    g_frameLimit = frameLimit < 0 ? 0 : frameLimit;
    g_skipIntro = GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0;
    Log("Settings: UI Aspect %s, HUD Aspect %s, Window Size %s, Frame Rate Limit %ld, Skip Intro %d", shape > 0 ? aspect : "Auto",
        hudShape > 0 ? hud : "Auto", sized ? size : "from the game's list", g_frameLimit, g_skipIntro);
}

// The game's own frame rate command is cut short to "t.MaxFPS", which only asks for the value.
static bool RemoveFrameCap()
{
    wchar_t* text = (wchar_t*)FrameCapText.at;
    DWORD old = 0;
    if (!VirtualProtect(text, 24, PAGE_READWRITE, &old)) return false;

    text[8] = L'\0';
    VirtualProtect(text, 24, old, &old);
    return true;
}

// Keeps the window's size and the settings current. The ini is read again whenever it is saved.
static DWORD WINAPI WatchWindow(LPVOID)
{
    LogGameAndSystem();
    FILETIME lastSaved = {};
    GetSystemTimeAsFileTime(&lastSaved);
    for (;;)
    {
        HWND window = nullptr;
        EnumWindows(&FindGameWindow, (LPARAM)&window);
        RECT client = {};
        if (window != nullptr && GetClientRect(window, &client) && client.bottom > 0)
        {
            if (client.right != g_windowWidth || client.bottom != g_windowHeight)
            {
                if (g_windowHeight == 0)
                {
                    LogWhatIsLoaded();
                }

                Log("Game resolution: %ldx%ld, %s", client.right, client.bottom,
                    (GetWindowLongA(window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION ? "in a window" : "no window border");
            }

            g_windowWidth = client.right;
            g_windowHeight = client.bottom;
        }

        WIN32_FILE_ATTRIBUTE_DATA ini = {};
        if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &ini) && CompareFileTime(&ini.ftLastWriteTime, &lastSaved) > 0)
        {
            lastSaved = ini.ftLastWriteTime;
            ReadSettings();
        }

        Sleep(500);
    }
}

// Says what a part of the fix needed and did not get.
static bool AllFound(const char* part, std::initializer_list<const Target*> needed)
{
    bool all = true;
    for (const Target* target : needed)
    {
        if (!Found(*target))
        {
            Log("%s: off, \"%s\" was not found", part, target->name);
            all = false;
        }
    }

    return all;
}

static void InstallGameHooks()
{
    g_installed = true;
    LogTargets(Targets, _countof(Targets));

    // Everything else is driven from the camera, so without it there is no fix.
    if (!Hook(ViewPoint, &ViewPointHook, &g_viewPoint))
    {
        Log("The fix is off: the camera could not be changed");
        return;
    }

    Log("Black bars removed, wider picture: on");
    bool on = AllFound("UI Aspect and HUD Aspect", { &Projection, &MenuLayout, &WidgetEdges, &NameToText, &FreeMemory })
        && Hook(Projection, &ProjectionHook, &g_projection) && Hook(MenuLayout, &MenuLayoutHook, &g_menuLayout)
        && Hook(WidgetEdges, &WidgetEdgesHook, &g_widgetEdges);
    Log("UI Aspect and HUD Aspect: %s", on ? "on" : "off");
    if (on)
    {
        bool markers = AllFound("HUD markers", { &MarkerPlace, &WidgetPlace }) && Hook(MarkerPlace, &MarkerPlaceHook, &g_markerPlace)
            && Hook(WidgetPlace, &WidgetPlaceHook, &g_widgetPlace);
        Log("HUD markers follow HUD Aspect: %s", markers ? "on" : "off");
        Log("Lens distortion off on wide screens: %s", markers && Found(LinkedObject) && Found(MarkerOwner) ? "on" : "off");
    }

    on = AllFound("Skip Intro", { &TitleInput }) && Hook(TitleInput, &TitleInputHook, &g_titleInput);
    Log("Skip Intro: %s", on ? "on" : "off");

    g_frameLimitWorks = AllFound("Frame Rate Limit", { &FrameCapText, &StartUp, &SetVSync, &ApplyGraphics, &FreeMemory })
        && Hook(StartUp, &StartUpHook, &g_startUp) && Hook(SetVSync, &SetVSyncHook, &g_setVSync)
        && Hook(ApplyGraphics, &ApplyGraphicsHook, &g_applyGraphics) && RemoveFrameCap();
    Log("Frame Rate Limit: %s", g_frameLimitWorks ? "on" : "off");

    on = AllFound("Window Size", { &ApplyWindow, &SetResolution, &FreeMemory }) && Hook(SetResolution, &SetResolutionHook, &g_setResolution)
        && Hook(ApplyWindow, &ApplyWindowHook, &g_applyWindow);
    Log("Window Size: %s", on ? "on" : "off");
    void* peekMessage = (void*)GetProcAddress(GetModuleHandleA("user32.dll"), "PeekMessageW");
    if (MH_CreateHook(peekMessage, (void*)&PeekMessageHook, (void**)&g_peekMessage) != MH_OK || MH_EnableHook(peekMessage) != MH_OK)
    {
        Log("Live Window Size changes and the lens distortion check are off: the message hook failed");
    }
#ifdef TEST_BUILD
    InstallTestHooks();
#endif
}

static bool FindGameCode()
{
    FindTargets(Targets, _countof(Targets));
    if (!Found(ViewPoint)) return false;

    InstallGameHooks();
    return true;
}

static void Install(HMODULE self)
{
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\SDGundamBA.Ultrawide.ini", folder);
    sprintf_s(g_logPath, "%s\\SDGundamBA.Ultrawide.log", folder);
    DeleteFileA(g_logPath);
#ifdef TEST_BUILD
    Log("SD Gundam Battle Alliance ultrawide fix " FIX_VERSION ", test build of " __DATE__);
#else
    Log("SD Gundam Battle Alliance ultrawide fix " FIX_VERSION ", release build of " __DATE__);
#endif

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    ReadSettings();
    CreateThread(nullptr, 0, &WatchWindow, nullptr, 0, nullptr);
    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("The fix is off: MinHook did not start (%s). Nothing in the game was changed", MH_StatusToString(status));
        return;
    }

#ifdef TEST_BUILD
    InstallEarlyTestHooks();
#endif
    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(FileName(exe), "SDGundamBA-Win64-Shipping.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
