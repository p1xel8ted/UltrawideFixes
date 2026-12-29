#include <windows.h>
#include <cmath>
#include <initializer_list>
#include "minhook/include/MinHook.h"
#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"

#define FIX_VERSION "0.1.0"

// Hands the engine the camera's view to build the picture from.
static Target ViewPoint = { "camera view", "4C 8B DC 53 55 56 57 48 81 EC 88 06 00 00" };
// Where that view keeps its angle, the switch that holds it to 16:9 with bars at the sides, and
// whether it has perspective.
static Target CameraFields = { "view copy", "8B 48 ? 89 4F ? 8B 40 ? 89 47 ? 8B 43 ? 89 47 ? 8B 43 ? 89 47 ? 8B 43 ? 89 47 ? 8B 43 ? 89 47 ? 8B 47 ? 33 43 ? 83 E0 01 31 47 ? 8B 4F ? 33 4B ? 83 E1 02 31 4F ? 48 8D 4F ? 0F B6 43 ? 88 47 ?" };
static DWORD ViewAngle, ViewHeldToShape, ViewIsFlat;

// Works out where on the window the picture goes. Everything drawn over it (HUD, menus, fades) is
// placed in its second rectangle each frame by the layout code below, which also keeps how much
// the engine shrinks or grows those for the window's size.
static Target Projection = { "picture area", "40 55 56 41 54 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC A0 08 00 00" };
static Target MenuLayout = { "menu layout", "48 8B C4 4C 89 48 ? 48 89 50 ? 55 56 41 54" };
static Target RectFields = { "layout rectangle", "89 96 ? ? ? ? 89 86 ? ? ? ? 44 89 8E ? ? ? ? 44 89 86 ? ? ? ? E8 ? ? ? ? 49 8B 06" };
static Target ScaleField = { "layout scale", "44 0F 2E 96 ? ? ? ? 74 ? 48 8B CE E8 ? ? ? ? B2 01 48 8B CE E8 ? ? ? ? F3 44 0F 11 96 ? ? ? ?" };
static DWORD MenuRect, LayoutScale;

// Each HUD, menu or fade on screen is asked here every frame how far in from the edges it sits.
static Target WidgetEdges = { "widget edges", "48 89 74 24 ? 57 48 83 EC 50 0F 29 74 24 ? 0F 57 C0" };
static Target AnchorsField = { "widget anchors", "F3 0F 10 81 ? ? ? ? 0F 2E 81 ? ? ? ? 75 ? 48 8D 54 24 ? 48 89 5C 24 ?" };
static DWORD WidgetAnchors;
// What kind of thing an object is, and the name of that kind.
static const DWORD ObjectClass = 0x10;
static const DWORD ObjectName = 0x18;
static Target NameToText = { "name to text", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 8B 01 48 8B DA 8B F8 44 0F B7 C0 C1 EF 10 48 8B F1 80 3D ? ? ? ? ? "
    "89 7C 24 ? 44 89 44 24 ? 74 ? 4C 8D 05 ? ? ? ? EB ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05 ? ? ? ? ? 48 8B 44 24 ? "
    "48 8B D3 48 C1 E8 20 8D 0C 00 49 03 4C F8 ? E8 ? ? ? ? 83 7E" };

// The title screen reads the confirm button here every frame.
static Target TitleInput = { "title screen buttons", "48 89 5C 24 ? 57 48 83 EC 30 48 8B 01 48 8B F9 0F 29 74 24" };
// What the title screen is showing: 2 the logos, 6 the autosave notice, 10 the opening movie.
static Target TitleField = { "title state", "C6 83 ? ? ? ? 06 EB ? 48 8B CB E8 ? ? ? ? 84 C0 EB ? 48 8D 54 24 ?" };
static Target ConfirmField = { "confirm button", "88 87 ? ? ? ? 48 8B CB 44 8D 42 04 E8 ? ? ? ? 80 BF ? ? ? ? 00 88 87 ? ? ? ?" };
static Target NoticeFields = { "autosave state", "C6 83 ? ? ? ? 03 E9 ? ? ? ? 80 BB ? ? ? ? 00 0F 84 ? ? ? ? F3 0F 10 0D ? ? ? ? 48 8B CB" };
static DWORD TitleStep, TitleConfirm, NoticeStep, NoticeDone;

// The game types "t.MaxFPS 60" into the engine's console at start-up and whenever the graphics
// options are applied. All three places use this one piece of text.
static Target FrameCapText = { "frame rate text", "74 00 2E 00 4D 00 61 00 78 00 46 00 50 00 53 00 20 00 36 00 30 00 00 00", true };
// The three places: start-up, the VSync option, and applying all the graphics options. Each also
// applies the engine's settings, which puts the limit back to none.
static Target StartUp = { "start-up options", "40 55 48 83 EC 40 48 89 5C 24 ? 48 8B D9" };
static Target SetVSync = { "VSync option", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 40 48 8B F9 0F B6 F2" };
static Target ApplyGraphics = { "graphics options", "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 40 48 8B 41" };
// Runs a console command for the player, and the engine's "free this memory" for its answer.
static Target ControllerField = { "local controller", "48 83 79 ? 00 0F 84 ? ? ? ? 48 8B 02 49 8B CF 48 8D 55 ?" };
static DWORD PlayerController;
static Target CommandField = { "VSync console call", "49 8B 06 4C 8D 44 24 ? 45 33 C9 48 8D 54 24 ? 49 8B CE FF 90 ? ? ? ? 48 8B 4C 24 ? 48 85 C9 74 ? E8 ? ? ? ? 48 8B 4C 24 ? 48 85 C9 74 ? E8 ? ? ? ? 4C 8B 74 24 ? 48 85 ED 74 ?" };
static DWORD RunCommand;
static Target FreeMemory = { "free memory", "48 85 C9 74 ? 53 48 83 EC 20 48 8B D9 48 8B 0D" };

// Works out where on screen a place in the world is, for the markers the HUD draws over play.
static Target MarkerPlace = { "marker position", "48 8B C4 55 56 41 54 41 57 48 8D 68 ? 48 81 EC 88 00 00 00" };
static Target MarkerFields = { "marker scale and lens link", "F3 0F 11 56 ? 48 8D 4E ? E8 ? ? ? ? 48 8B F8 48 85 C0 0F 85 ? ? ? ?" };
static DWORD MarkerScale;

// The marker code keeps a link to the level's lens distortion effect, and which entry in the
// level's effect list it is. Each entry starts with how strongly it is applied.
static Target LinkedObject = { "linked object", "44 8B 41 ? 45 85 C0 74 ? 8B 01 85 C0 78 ? 3B 05 ? ? ? ? 7D ? 99 0F B7 D2 03 C2 8B C8 0F B7 C0 2B C2 "
    "C1 F9 10 48 98 48 63 C9 48 8D 14 40 48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1 48 85 C0 74 ? 44 39 40 ? 75 ? F7 40 ? ? ? ? ? 75 ? 48 8B 00" };
static Target MarkerOwner = { "marker owner", "48 83 EC 28 E8 ? ? ? ? 48 85 C0 74 ? 48 8B C8 48 83 C4 28 E9 ? ? ? ? 48 83 C4 28 C3 CC 48 89 5C 24 ? 57 "
    "48 83 EC 20 C6 02 00" };
static Target EffectFields = { "lens index and blendable array", "48 63 46 ? 4C 8B AC 24 ? ? ? ? 85 C0 0F 88 ? ? ? ? 48 8B C8 0F 29 74 24 ? 48 8B 87 ? ? ? ? 48 03 C9 0F 57 C0 F3 0F 10 34 C8" };
static Target CameraManagerField = { "marker camera manager", "49 8B 8C 24 ? ? ? ? 44 0F 29 44 24 ? 48 8B 01 FF 90 ? ? ? ? 0F 2E 46 ? 74 ?" };
static DWORD LensEffects, LensEntry, EffectList, CameraManager;
static const DWORD EffectEntrySize = 16;
static Target WidgetPlace = { "widget position", "48 89 5C 24 ? 57 48 83 EC 40 49 8B F8 48 8B D9 48 85 C9" };

// Applies the Screen Mode option, and sets the size it picked from the game's list.
static Target ApplyWindow = { "screen mode option", "40 55 53 57 41 54 41 55 41 57 48 8D 6C 24 ? 48 81 EC 38 01 00 00" };
static Target SetResolution = { "resolution", "39 91 ? ? ? ? 75 ? 48 8B C2" };
static const unsigned int Windowed = 2;

// UUserWidget::GetRootWidget, UPanelWidget::GetChildAt and UWidget::SetRenderScale.
static Target RootWidget = { "widget root", "48 8B 81 ? ? ? ? 48 85 C0 74 05 48 8B 40 ? C3 C3 CC CC CC CC CC CC CC CC CC CC CC CC CC CC 48 89 5C 24 ? 55 56 57" };
static Target ChildWidget = { "panel child", "85 D2 78 20 3B 91 ? ? ? ? 7D 18 48 8B 81 ? ? ? ? 48 63 D2 48 8B 04 D0 48 85 C0 74 05 48 8B 40 ? C3 33 C0 C3" };
static Target RenderScale = { "widget scale", "48 89 91 ? ? ? ? E9 ? ? ? ? CC CC CC CC 48 89 91 ? ? ? ? E9 ? ? ? ? CC CC CC CC 48 83 EC 48 F3 0F 10 42 08 F3 0F 10 2A" };
static DWORD ScaleOffset;

// UJumpAction counts down a rise timer. The controller's GetPawn accessor
// identifies which action belongs to the local player.
static Target JumpTick = { "jump update", "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 70 0F 29 74 24 ? 48 8B F2 44 0F 29 44 24 ? 0F 28 F2 48 8B D9 E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? 48 8B 7B ? 48 85 FF" };
static Target JumpClock = { "jump countdown", "F3 0F 10 83 ? ? ? ? 45 0F 57 C0 F3 0F 5C C6 41 0F 2F C0 F3 0F 11 83 ? ? ? ? 73 ? 80 7B ? 00" };
static Target PawnField = { "controlled pawn", "48 8B 81 ? ? ? ? C3 CC CC CC CC CC CC CC CC 48 8B 81 ? ? ? ? C3 CC CC CC CC CC CC CC CC 48 8B 81 ? ? ? ? C3 CC CC CC CC CC CC CC CC 48 8B 89 ? ? ? ? 48 8B 01 48 FF A0 ? ? ? ?" };
static DWORD JumpOwner, JumpRemaining, ControllerPawn;

static Target* const Targets[] = { &RootWidget, &ChildWidget, &RenderScale, &ViewPoint, &Projection, &MenuLayout, &TitleInput, &FrameCapText, &StartUp, &SetVSync,
    &ApplyGraphics, &FreeMemory, &ApplyWindow, &SetResolution, &WidgetEdges, &NameToText,
    &MarkerPlace, &WidgetPlace, &LinkedObject,
    &MarkerOwner, &CameraFields, &RectFields, &ScaleField, &AnchorsField, &ControllerField, &CommandField,
    &TitleField, &ConfirmField, &NoticeFields, &MarkerFields, &EffectFields, &CameraManagerField,
    &JumpTick, &JumpClock, &PawnField };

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
static bool g_lensReady;
static bool g_markersReady;
static char g_iniPath[MAX_PATH];

static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;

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
    Log("Applied t.MaxFPS %ld after a limit change or graphics reset. Zero removes the cap.", limit);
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
    unsigned int requested = mode;
    if (mode == 0) mode = 1;
    Log("Screen mode %u was requested. Using %u (1 borderless, 2 windowed), list entry %d.", requested, mode, size);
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
    if (g_inGameApply)
    {
        g_windowListPick = size;
        Log("The game selected %lux%lu. Window Size override is %s.", (DWORD)size, (DWORD)(size >> 32),
            g_inApplyWindow ? "active" : "inactive");
    }
    if (g_inApplyWindow)
    {
        size = ((unsigned long long)HIWORD(g_windowSizeApplied) << 32) | LOWORD(g_windowSizeApplied);
    }

    g_setResolution(settings, size);
}

static BYTE* g_lastPlayer;
static DWORD g_gameThread;
static BYTE* g_localPawn;
using JumpTickFn = char (*)(BYTE*, void*, float);
static JumpTickFn g_jumpTick;

// The game leaves the jump when its timer becomes negative. At 60 Hz a
// 119.643 ms timer therefore gives eight frames of rise. Aim for the nearest
// frame to that duration at higher rates, without changing speed or gravity.
static float JumpDuration(float seconds, float delta)
{
    if (!(seconds > 0 && seconds < 10 && delta > 0 && delta < 1.0f / 60)) return seconds;
    float end = (floorf(seconds * 60) + 1) / 60;
    return max(seconds, end - delta * 0.5f);
}

static char JumpTickHook(BYTE* action, void* context, float delta)
{
    if (GetCurrentThreadId() != g_gameThread || !g_localPawn || *(BYTE**)(action + JumpOwner) != g_localPawn)
        return g_jumpTick(action, context, delta);

    // A suit can reuse its action. A fresh timer distinguishes the next jump
    // even if the previous one was interrupted before it finished.
    static BYTE* lastAction;
    static float lastRemaining;
    float& remaining = *(float*)(action + JumpRemaining);
    if (action != lastAction || remaining != lastRemaining)
    {
        float adjusted = JumpDuration(remaining, delta);
        Log("Player jump timer %.6f to %.6f seconds at a %.6f second step.", remaining, adjusted, delta);
        remaining = adjusted;
    }
    char active = g_jumpTick(action, context, delta);
    lastAction = active ? action : nullptr;
    if (active) lastRemaining = remaining;
    return active;
}

// A change to Window Size while the game is running. Turning it off goes back to the size the
// game last picked from its own list.
static void ApplyWindowSize(BYTE* player)
{
    LONG size = g_windowSize;
    if (!RunCommand || !g_applyWindow || !g_windowOptions || g_windowMode != Windowed || size == g_windowSizeApplied) return;
    BYTE* controller = *(BYTE**)(player + PlayerController);
    if (!controller) return;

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

// Ctrl+U cycles only HUD widths that fit inside the current game window.
static void CycleHudAspect(float screen)
{
    const float current = g_hudAspect;
    const char* next = "Auto";
    float shape = 0;
    for (int width : { 16, 21, 32 })
    {
        float candidate = width / 9.0f;
        if (candidate > current + 0.01f && candidate < screen - 0.01f)
        {
            next = width == 16 ? "16:9" : width == 21 ? "21:9" : "32:9";
            shape = candidate;
            break;
        }
    }

    if (current == shape) return;
    if (!WritePrivateProfileStringA("Display", "HUDAspect", next, g_iniPath))
    {
        Log("Ctrl+U could not save HUD Aspect (Windows error %lu).", GetLastError());
        return;
    }
    g_hudAspect = shape;
    Log("Ctrl+U set HUD Aspect to %s.", next);
}

// The game reads its Windows messages once a frame before anything is drawn. The window can only
// be resized safely then: doing it while a frame is being drawn stops the game.
typedef BOOL (WINAPI *PeekMessageFn)(MSG* message, HWND window, UINT first, UINT last, UINT remove);
static PeekMessageFn g_peekMessage;

static BOOL WINAPI PeekMessageHook(MSG* message, HWND window, UINT first, UINT last, UINT remove)
{
    BOOL result = g_peekMessage(message, window, first, last, remove);
    // Ignore key repeats and messages peeked without removing them from the queue.
    if (result && (remove & PM_REMOVE) && message->message == WM_KEYDOWN && message->wParam == 'U'
        && !(message->lParam & (1L << 30)) && g_markersReady && GetCurrentThreadId() == g_gameThread
        && message->hwnd && message->hwnd == GetForegroundWindow() && (GetKeyState(VK_CONTROL) & 0x8000))
    {
        RECT client = {};
        if (GetClientRect(message->hwnd, &client) && client.right > 0 && client.bottom > 0)
            CycleHudAspect((float)client.right / client.bottom);
    }
    if (g_lastPlayer != nullptr && GetCurrentThreadId() == g_gameThread)
    {
        BYTE* player = g_lastPlayer;
        g_lastPlayer = nullptr;
        ApplyWindowSize(player);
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
    if (ControllerPawn)
    {
        BYTE* controller = *(BYTE**)(player + PlayerController);
        g_localPawn = controller ? *(BYTE**)(controller + ControllerPawn) : nullptr;
    }
    CheckLensDistortion(player);
    bool held = (view[ViewHeldToShape] & 1) != 0;
    view[ViewHeldToShape] &= ~1;
    const float original = *(float*)(view + ViewAngle);

    float wider = Wider();
    if (wider > 1.005f && view[ViewIsFlat] == 0)
    {
        const float radians = 3.14159265f / 180.0f;
        float angle = *(float*)(view + ViewAngle);
        *(float*)(view + ViewAngle) = 2.0f * atanf(tanf(angle * radians / 2.0f) * wider) / radians;
    }
    static int previousAngle = -1;
    static float previousWidth;
    static bool previousHeld;
    if (previousAngle != (int)original || previousWidth != wider || held != previousHeld)
    {
        Log("Camera %.2f to %.2f degrees at %ldx%ld. The aspect lock was %s.", original,
            *(float*)(view + ViewAngle), g_windowWidth, g_windowHeight, held ? "removed" : "already off");
        previousAngle = (int)original;
        previousWidth = wider;
        previousHeld = held;
    }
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
    if (result && g_layoutThread == GetCurrentThreadId())
    {
        int* rect = (int*)(out + MenuRect);
        g_layoutWidth = (float)(rect[2] - rect[0]);
        g_layoutHeight = (float)(rect[3] - rect[1]);
    }

    return result;
}

enum WidgetKind { Menu, Hud, FullWidth, Conversation, Options, Dialog };

// Sorts what the game puts on screen by the name of its kind.
static WidgetKind KindOf(const wchar_t* name)
{
    if (!wcscmp(name, L"WB_Adventure_Main_C")) return Conversation;
    if (!wcscmp(name, L"WB_Option_Main_C")) return Options;
    if (!wcscmp(name, L"WB_Common_Dialog_C")) return Dialog;
    if (wcsncmp(name, L"WB_FadeWidget", 13) == 0) return FullWidth;
    // The movie player has HUD in its name but shows 16:9 video.
    if (wcsncmp(name, L"WB_HUD_Movie", 12) == 0) return Menu;
    // Telop widgets are the banners shown over play, such as Mission Start.
    if (wcsncmp(name, L"WB_HUD_", 7) == 0 || wcsncmp(name, L"WB_Telop_", 9) == 0) return Hud;

    return Menu;
}

static bool Named(BYTE* object, const wchar_t* expected)
{
    if (!object) return false;
    GameText name = {};
    ((NameToTextFn)NameToText.at)(object + ObjectName, &name);
    if (!name.letters) return false;
    bool same = wcscmp(name.letters, expected) == 0;
    ((FreeMemoryFn)FreeMemory.at)(name.letters);
    return same;
}

// These panels use a centred pivot and a separate first child behind the
// controls. Check the actual child before resizing it, even on a known screen.
static void FitBackdrop(BYTE* widget, WidgetKind kind, float ratio)
{
    if (!ScaleOffset || (kind != Conversation && kind != Options && kind != Dialog)) return;
    using RootFn = BYTE* (*)(BYTE*);
    using ChildFn = BYTE* (*)(BYTE*, int);
    using ScaleFn = void (*)(BYTE*, unsigned long long);
    BYTE* root = ((RootFn)RootWidget.at)(widget);
    if (!root || !Named(*(BYTE**)(root + ObjectClass), L"CanvasPanel")) return;
    BYTE* layer = ((ChildFn)ChildWidget.at)(root, 0);
    if (kind == Conversation)
    {
        if (!layer || !Named(*(BYTE**)(layer + ObjectClass), L"CanvasPanel")) return;
        layer = ((ChildFn)ChildWidget.at)(layer, 0);
    }
    const wchar_t* expected = kind == Options ? L"WB_Option_BG" : kind == Dialog ? L"Black" : L"BG";
    if (!Named(layer, expected) || !Named(*(BYTE**)(layer + ObjectClass),
        kind == Options ? L"WB_Option_BG_C" : L"Image")) return;
    float* current = (float*)(layer + ScaleOffset);
    if (fabsf(current[0] - ratio) < 0.001f || ratio < 1 || !std::isfinite(ratio)) return;
    float scale[2] = { ratio, current[1] };
    unsigned long long packed;
    memcpy(&packed, scale, sizeof(scale));
    Log("The %ls backdrop changes horizontal scale from %.3f to %.3f.", expected, current[0], ratio);
    ((ScaleFn)RenderScale.at)(layer, packed);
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
    Log("The game displayed %ls. Using %s.", name.letters ? name.letters : L"?",
        result == FullWidth ? "the full window" : result == Hud ? "HUD Aspect" : "UI Aspect");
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
    float shape = kind == Hud ? (g_markersReady ? g_hudAspect : 0) : g_uiAspect;
    float* anchors = (float*)(widget + WidgetAnchors);
    float spare = (g_layoutWidth - g_layoutHeight * shape) / 2 * g_unitsPerPixel;
    bool narrowed = kind != FullWidth && shape > 0 && spare > 0 && anchors[0] == 0 && anchors[2] == 1;
    FitBackdrop(widget, kind, narrowed && g_layoutHeight > 0 ? g_layoutWidth / (g_layoutHeight * shape) : 1);
    if (narrowed)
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
static int g_lensEntry;
static float g_lensStrength;

static void SetLensDistortion(BYTE* self)
{
    if (!g_lensReady || !self) return;

    BYTE* level = ((LinkedObjectFn)LinkedObject.at)(self + LensEffects);
    int entry = *(int*)(self + LensEntry);
    if (level == nullptr || entry < 0) return;

    // FWeightedBlendables stores a TArray of weight/object pairs.
    BYTE* array = level + EffectList;
    BYTE* items = *(BYTE**)array;
    int count = *(int*)(array + sizeof(void*));
    int capacity = *(int*)(array + sizeof(void*) + sizeof(int));
    if (!items || entry >= count || count > capacity || capacity > 65536) return;
    float* strength = (float*)(items + EffectEntrySize * entry);
    bool wide = Wider() > 1.005f;
    if (wide && *strength != 0)
    {
        g_lensLevel = level;
        g_lensEntry = entry;
        g_lensStrength = *strength;
        *strength = 0;
        Log("Lens distortion off for this level (it was %.2f)", g_lensStrength);
    }
    else if (!wide && *strength == 0 && g_lensLevel == level && entry == g_lensEntry)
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
    // The controller outlives its camera manager during shutdown. The game
    // dereferences the manager without a null check when projecting a marker.
    if (!g_lensReady || !controller || now - lastCheck < 500 || !*(BYTE**)(controller + CameraManager)) return;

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
    if (!g_markersReady || !self || !spot) return result;
    SetLensDistortion(self);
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
    float shape = g_hudAspect;
    float spare = (g_layoutWidth - g_layoutHeight * shape) / 2 * g_unitsPerPixel;
    if (g_markersReady && result != 0 && spot && shape > 0 && spare > 0)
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
    static int lastStep = -1;
    if (lastStep != title[TitleStep])
    {
        lastStep = title[TitleStep];
        Log("Title step %d started. Skip Intro is %s.", lastStep, g_skipIntro ? "enabled" : "disabled");
    }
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
    NativeDisplay::WindowMonitor monitor;
    LogGameAndSystem();
    FILETIME lastSaved = {};
    GetSystemTimeAsFileTime(&lastSaved);
    for (;;)
    {
        HWND window = nullptr;
        EnumWindows(&FindGameWindow, (LPARAM)&window);
        monitor.report(window, Log, L"UnrealWindow");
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

// Read only displacements from instructions matched exactly once. Repeated
// operands must describe the same field before any hook can use them.
static DWORD Field(const Target& target, int offset, DWORD low, DWORD high, bool byteOperand = false)
{
    if (!Found(target)) return 0;
    DWORD value = 0;
    memcpy(&value, target.at + offset, byteOperand ? 1 : sizeof(value));
    bool valid = value >= low && value <= high;
    Log("%s at instruction block +0x%llX, operand %d gives field 0x%lX (%s).", target.name,
        (unsigned long long)(target.at - g_base), offset, value, valid ? "in range" : "rejected");
    return valid ? value : 0;
}

static bool ReadCameraFields()
{
    ViewAngle = Field(CameraFields, 5, 0x18, 0x28, true);
    ViewHeldToShape = Field(CameraFields, 38, 0x28, 0x48, true);
    ViewIsFlat = Field(CameraFields, 70, 0x30, 0x50, true);
    PlayerController = Field(ControllerField, 3, 0x20, 0x78, true);
    return ViewAngle && ViewHeldToShape && ViewIsFlat && PlayerController && !(PlayerController % 8)
        && ViewHeldToShape == ViewAngle + 24 && ViewIsFlat == ViewHeldToShape + 4
        && CameraFields.at[47] == ViewHeldToShape;
}

static bool ReadLayoutFields()
{
    MenuRect = Field(RectFields, 2, 0x80, 0x180);
    LayoutScale = Field(ScaleField, 4, 0x100, 0x1000);
    WidgetAnchors = Field(AnchorsField, 11, 0x100, 0x500);
    return MenuRect && LayoutScale && WidgetAnchors && !((MenuRect | LayoutScale | WidgetAnchors) % 4)
        && Field(RectFields, 8, 0x80, 0x190) == MenuRect + 4
        && Field(RectFields, 15, 0x80, 0x190) == MenuRect + 8
        && Field(RectFields, 22, 0x80, 0x190) == MenuRect + 12
        && Field(ScaleField, 33, 0x100, 0x1000) == LayoutScale
        && Field(AnchorsField, 4, 0x100, 0x510) == WidgetAnchors + 8;
}

static bool ReadTitleFields()
{
    TitleStep = Field(TitleField, 2, 0x100, 0x500);
    TitleConfirm = Field(ConfirmField, 2, 0x100, 0x500);
    NoticeStep = Field(NoticeFields, 2, 0x400, 0x900);
    NoticeDone = Field(NoticeFields, 14, 0x400, 0x900);
    return TitleStep && TitleConfirm == TitleStep + 8 && NoticeStep && NoticeDone == NoticeStep + 1
        && Field(ConfirmField, 20, 0x100, 0x500) == TitleConfirm;
}

static bool ReadLensFields()
{
    LensEffects = Field(MarkerFields, 8, 0x20, 0x70, true);
    LensEntry = Field(EffectFields, 3, 0x28, 0x78, true);
    EffectList = Field(EffectFields, 31, 0x400, 0x1000);
    CameraManager = Field(CameraManagerField, 4, 0x180, 0x500);
    return LensEffects && LensEntry == LensEffects + 8 && EffectList && !(EffectList % 8)
        && CameraManager && !(CameraManager % sizeof(void*));
}

static bool ReadJumpFields()
{
    if (!AllFound("Player jump timing", { &JumpTick, &JumpClock, &PawnField })) return false;
    if (JumpClock.at < JumpTick.at || JumpClock.at - JumpTick.at > 512) return false;
    JumpOwner = Field(JumpTick, 51, 0x28, 0x78, true);
    JumpRemaining = Field(JumpClock, 4, 0x100, 0x400);
    DWORD pawn = Field(PawnField, 35, 0x100, 0x500);
    if (!JumpOwner || JumpOwner % 8 || !JumpRemaining || JumpRemaining % 4 || !pawn || pawn % 8
        || Field(JumpClock, 24, 0x100, 0x400) != JumpRemaining) return false;
    ControllerPawn = pawn;
    return true;
}

static void InstallGameHooks()
{
    LogTargets(Targets, _countof(Targets));

    // Everything else is driven from the camera, so without it there is no fix.
    if (!ReadCameraFields() || !Hook(ViewPoint, &ViewPointHook, &g_viewPoint))
    {
        Log("The fix is off: the camera could not be changed");
        return;
    }

    Log("Black bars removed, wider picture: on");
    if (AllFound("Full-width backgrounds", { &RootWidget, &ChildWidget, &RenderScale }))
    {
        DWORD scale = Field(RenderScale, 3, 0x40, 0x180);
        if (scale && !(scale % 4) && Field(RenderScale, 19, 0x40, 0x190) == scale + 8)
        {
            ScaleOffset = scale;
        }
    }
    bool on = ReadLayoutFields() && AllFound("UI Aspect and HUD Aspect", { &Projection, &MenuLayout, &WidgetEdges, &NameToText, &FreeMemory })
        && Hook(Projection, &ProjectionHook, &g_projection) && Hook(MenuLayout, &MenuLayoutHook, &g_menuLayout)
        && Hook(WidgetEdges, &WidgetEdgesHook, &g_widgetEdges);
    Log("UI Aspect and HUD Aspect: %s", on ? "on" : "off");
    if (on)
    {
        MarkerScale = Field(MarkerFields, 4, 0x20, 0x78, true);
        g_markersReady = MarkerScale && !(MarkerScale % 4) && AllFound("HUD markers", { &MarkerPlace, &WidgetPlace }) && Hook(MarkerPlace, &MarkerPlaceHook, &g_markerPlace)
            && Hook(WidgetPlace, &WidgetPlaceHook, &g_widgetPlace);
        g_lensReady = g_markersReady && Found(LinkedObject) && Found(MarkerOwner) && ReadLensFields();
        Log("HUD markers follow HUD Aspect: %s", g_markersReady ? "on" : "off");
        Log("Lens distortion off on wide screens: %s", g_lensReady ? "on" : "off");
    }

    if (!ReadJumpFields() || !Hook(JumpTick, &JumpTickHook, &g_jumpTick))
    {
        ControllerPawn = 0;
        Log("Player jump timing is unchanged because the jump hook or its fields could not be verified.");
    }

    on = ReadTitleFields() && AllFound("Skip Intro", { &TitleInput }) && Hook(TitleInput, &TitleInputHook, &g_titleInput);
    Log("Skip Intro: %s", on ? "on" : "off");

    RunCommand = Field(CommandField, 21, 0x600, 0x1800);
    if (!RunCommand || RunCommand % sizeof(void*) != 0)
    {
        RunCommand = 0;
        Log("Frame limit and live window changes are off because the console call could not be verified.");
    }
    g_frameLimitWorks = RunCommand && AllFound("Frame Rate Limit", { &FrameCapText, &StartUp, &SetVSync, &ApplyGraphics, &FreeMemory })
        && Hook(StartUp, &StartUpHook, &g_startUp) && Hook(SetVSync, &SetVSyncHook, &g_setVSync)
        && Hook(ApplyGraphics, &ApplyGraphicsHook, &g_applyGraphics) && RemoveFrameCap();
    Log("Frame Rate Limit: %s", g_frameLimitWorks ? "on" : "off");

    on = AllFound("Window Size", { &ApplyWindow, &SetResolution, &FreeMemory }) && Hook(SetResolution, &SetResolutionHook, &g_setResolution)
        && Hook(ApplyWindow, &ApplyWindowHook, &g_applyWindow);
    Log("Window Size: %s", on ? "on" : "off");
    void* peekMessage = (void*)GetProcAddress(GetModuleHandleA("user32.dll"), "PeekMessageW");
    if (MH_CreateHook(peekMessage, (void*)&PeekMessageHook, (void**)&g_peekMessage) != MH_OK || MH_EnableHook(peekMessage) != MH_OK)
    {
        Log("Live Window Size changes and Ctrl+U are off because the message hook failed.");
    }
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
    if (!StartLog(self)) return;
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\SDGundamBA.Ultrawide.ini", folder);
    Log("SD Gundam Battle Alliance ultrawide fix " FIX_VERSION ", release build of " __DATE__);

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    ReadSettings();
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
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(FileName(exe), "SDGundamBA-Win64-Shipping.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
