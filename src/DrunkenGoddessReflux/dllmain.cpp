#include <windows.h>
#include <shlobj.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include "minhook/include/MinHook.h"

#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"

#define FIX_VERSION "0.1.2"

static Target UpdateCamera = { "camera update", "40 55 48 8D AC 24 ? ? ? ? B8 ? ? ? ? E8 ? ? ? ? 48 2B E0 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 80 B9 ? ? ? ? 00 48 89 9C 24" };
static Target Letterbox = { "camera aspect lock", "44 38 BF ? ? ? ? 74 ? F3 0F 10 87 ? ? ? ? 41 0F 2F C3 76 ? 83 4D 38 01" };
static Target MenuLayout = { "player interface layout", "4C 8B DC 55 53 56 41 57 49 8D AB F8 FD FF FF" };
static Target ViewData = { "player view rectangle", "40 55 56 57 41 55 41 56 41 57 48 8D AC 24 B8 F5 FF FF" };
static Target ArrangeCanvas = { "canvas layout", "4C 8B DC 55 56 57 48 81 EC 00 02 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 83 B9 ? ? ? ? 00 49 8B E9" };
static Target SetClipping = { "widget clipping", "40 53 48 83 EC 20 48 8B D9 38 51 2D 74 ?" };
static Target NameText = { "widget name", "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 20 80 3D ? ? ? ? 00 48 8B F2 8B 19" };
static Target Relayout = { "overlay layout", "48 8B 49 08 48 85 C9 74 ? 48 8B 49 08 48 85 C9" };
static Target ResolutionOptions = { "resolution list", "48 8B C4 55 48 8D 68 D8 48 81 EC 20 01 00 00 48 89 58 F0" };
static Target WindowList = { "window size array", "49 8D BD ? ? ? ? 8B 47 0C 48 8D 77 0C 44 89 7F 08 85 C0" };
static Target MonitorField = { "monitor size comparison", "41 8B 85 ? ? ? ? 85 C0 7E ? 39 03 7F ? 41 8B 85 ? ? ? ? 39 43 04" };
static Target MakeRoom = { "resolution array growth", "48 89 6C 24 18 48 89 74 24 20 57 41 54 41 56 48 83 EC 30 41 8B 30 4D 8B F0 0F B7 E9" };
static Target ReadFrameRate = { "game settings load", "40 55 53 41 54 41 56 41 57 48 8D 6C 24 C9 48 81 EC E0 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 07 48 8B D9" };
static Target Defaults = { "first launch flag", "C6 83 ? ? ? ? 01 C6 83 ? ? ? ? 01 E9 ? ? ? ? 48 8B CB 0F 29 BC 24" };
static Target SetMode = { "fullscreen mode", "40 53 48 83 EC 20 48 8B D9 39 91 ? ? ? ? 74 ? 33 C0 85 D2 74 ? 83 FA 01" };
static Target PlayBoot = { "opening sequence", "48 89 5C 24 08 48 89 74 24 18 48 89 7C 24 20 55 41 56 41 57 48 8D 6C 24 B9 48 81 EC 90 00 00 00 45 33 FF" };
static Target DrawBox = { "frame and dimmers", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 30 48 8B F1 49 8B F9" };
static Target GlowWidth = { "glow width", "F2 0F 59 35 ? ? ? ? 41 0F 28 C3 F2 44 0F 11 64 24 38" };
static Target GlowHeight = { "glow height", "0F 28 FE F2 0F 59 3D ? ? ? ? F2 0F 5C C7" };
static Target GlowX = { "horizontal glow position", "0F 28 F5 F2 0F 59 35 ? ? ? ? 0F 29 3C 24" };
static Target GlowY = { "vertical glow position", "0F 28 E6 F2 0F 59 25 ? ? ? ? F2 0F 59 0D ? ? ? ?" };
static Target WidgetName = { "SObjectWidget name", "53 4F 62 6A 65 63 74 57 69 64 67 65 74 00", true };
static Target MenuBounds = { "menu rectangle writes", "48 89 8E ? ? ? ? 48 8D 8D ? ? ? ? 48 89 86 ? ? ? ? E8 ? ? ? ? 49 8B 06" };
static Target WidgetInit = { "widget class registration", "48 8D 15 ? ? ? ? 48 8D 4C 24 40 E8 ? ? ? ? 48 8B 10 33 C0 48 89 05 ? ? ? ? 48 89 05 ? ? ? ? 48 89 05 ? ? ? ? 89 05 ? ? ? ? C7 05 ? ? ? ? 01 00 00 00 48 89 15 ? ? ? ? E8 ? ? ? ? 48 8D 1D ? ? ? ? 4C 8B C0 48 8B D3 48 8D 4C 24 38" };

static Target OtherCall = { "apply non-display settings call", "0F B6 D3 48 8B CF E8 ? ? ? ? 48 8B 07 48 8B CF FF 90 ? ? ? ? 48 8D 4C 24 30 E8 ? ? ? ? 48 8D 8F" };

static Target* const Targets[] = {
    &OtherCall,
    &UpdateCamera, &Letterbox, &MenuLayout, &ViewData, &ArrangeCanvas,
    &SetClipping, &NameText, &Relayout, &ResolutionOptions, &WindowList,
    &MonitorField, &MakeRoom, &ReadFrameRate, &Defaults, &SetMode,
    &PlayBoot, &DrawBox, &GlowWidth, &GlowHeight, &GlowX,
    &GlowY, &WidgetName, &MenuBounds,
};

// The game's camera update, every frame. With its letterbox switch on it holds the picture to
// 16:9 with bars at the sides.
static DWORD LetterboxOn;
static DWORD LetterboxAspect;
// The view the camera update hands to the renderer: its shape and its "hold to this shape" switch.
static const DWORD FinalView = 0x15D0 + 0x10;
static const DWORD ViewShape = 0x5C;
static const DWORD ViewLocked = 0x68;

// The engine's layout of the player's screen area for menus and the HUD. It asks the local player
// for its view and puts the menus inside the view's rectangle.
// Where the view data keeps that rectangle: left, top, right, bottom.
static DWORD MenuRect;

// Places the children of an interface canvas. Some pieces are set to stretch between two points
// across the screen, which only looks right at 16:9 (the hands at the card table, the Lock In
// banner), so wider screens pull them out of shape.
static DWORD CanvasChildren;
static DWORD CanvasChildCount;
// Each child's place: left, top, right, bottom offsets, then its anchors (left, top, right, bottom
// as parts of the canvas) and how it lines up on its anchor.
static const DWORD ChildOffsets = 32;
static const DWORD ChildAnchors = 72;
static const DWORD ChildAlignment = 128;
// Screens drawn inside the ornate picture frame (the title menu, the card draw, settings) were made
// for 16:9 and stay in a 16:9 box in the middle. A child that is a game widget can be told apart by
// its type name, kept with the engine at this place, and points back to the widget it shows.
static const DWORD WidgetTypeSlot = 8;
static const DWORD WidgetTypeName = 48;
static const UINT64* g_widgetTypeName;
static const DWORD GameWidgetOwner = 624;
// The hand animation's "show the mirrored copy too" and "show only the mirrored copy" switches.
static const DWORD HandMirrored = 0x384;
static const DWORD HandMirroredOnly = 0x385;
// The engine's "clip to this widget's edges" switch for a piece of the interface. The hands screen
// has it on, so hands taken out past the menus would be cut off.
static DWORD WidgetClipping;
static const BYTE ClipInherit = 0;
static const BYTE ClipToBounds = 1;
static const BYTE ClipAlways = 3;
// Where a piece of the interface keeps a link to the piece holding it, and that link's counter.
static const DWORD ParentWidget = 440;
static const DWORD ParentCounter = 448;
// A game screen's list of its parts, the first part, and a panel's slots with what each one holds.
static const DWORD WidgetTree = 0x2C0;
static const DWORD TreeRoot = 0x30;
static const DWORD PanelSlots = 0x178;
static const DWORD SlotContent = 0x30;
// An overlay slot's side-to-side alignment, the on-screen slot it feeds, and that slot's copy.
static const DWORD OverlayShownSlot = 0x38;
static const DWORD OverlayAlign = 0x50;
static const DWORD ShownSlotAlign = 56;
static const BYTE AlignCenter = 2;
// Asks for an on-screen slot to be laid out again after a change.

// Builds the sizes the settings screen offers when it opens: for a window or full screen, the game's
// 16:9 sizes that fit the monitor plus the current size. The monitor's own size is not among them.
static DWORD WindowSizes;
static DWORD GameMonitorSize;
// The engine's helper that makes room for one more entry in a list, as the game uses it.
static const WORD SizeEntry = 0x408;

// Copies the game's saved frame rate choice (30, 60, or no limit with VSync) into the engine's
// settings, every time settings are applied. On the very first start it also puts in the game's
// defaults, a 1920x1080 window among them.
static const DWORD VSyncOn = 0x28;
static const DWORD FrameRateLimit = 0xF8;
static DWORD DefaultsApplied;
static const DWORD ResolutionSize = 0x88;
static const DWORD ConfirmedResolutionSize = 0x90;
static DWORD WindowMode;
static const DWORD ConfirmedWindowMode = 0xB4;
static const int Borderless = 1;
// Their places in the settings' list of functions: apply and save everything, and apply
// everything but the resolution.
static DWORD ApplyAllSlot;
static DWORD ApplyOthersSlot;

// Asks whether to play the logos, notice and opening movie. The game itself answers no when
// returning to the title from a game.

// Queues one picture to be drawn: where on screen, the brush (picture and settings), and its tint.
// Screens with the ornate picture frame stay in a 16:9 box in the middle, so this draws the frame out
// to the screen edges instead, and makes plain dimmers and fades over that box cover the whole screen.
// Where on screen: position in pixels, size in interface units, then the scale and pixel position
// that turn interface units into pixels.
static const DWORD PlacePosition = 0;
static const DWORD PlaceSize = 0x14;
static const DWORD PlaceScale = 0x1C;
static const DWORD PlaceOffset = 0x2C;
static const DWORD PlaceBytes = 0x38;
// How many areas pictures are currently cut off to, in the list being drawn. Each picture takes the
// newest one; with none it is drawn whole. With UI Aspect narrower than the screen, the menu box cuts
// off the widened frame, so the frame is drawn with none.
static const DWORD CutOffCount = 296;
// The brush's picture size, picture, and the part of the picture it shows.
static const DWORD BrushImageSize = 0x20;
static const DWORD BrushPicture = 0x38;
static const DWORD BrushPart = 0x80;
static const DWORD BrushPartBytes = 0x14;
// The frame picture's columns, in its own 1920 pixels: the left corner, a plain stretch, the middle
// with the skull, another plain stretch and the right corner. Only a strip from the middle of each
// plain stretch is widened; everything else is drawn at its true size.
static const float FrameColumns[] = { 0, 500, 560, 1360, 1420, 1920 };

// The screen glow effect lays its glows out in the biggest 16:9 box that fits the window, so on a
// wider screen they stop short of the sides. Each change below makes it use the window's own height
// or width instead of the box's: two where it sizes the glow area every frame, two where it places
// each glow on it. A glow keeps its size, only its place spreads out to the edges.
struct CodeChange
{
    Target* target;
    int length;
    BYTE after[11];
};
static const CodeChange GlowChanges[] = {
    { &GlowWidth, 8, { 0x41, 0x0F, 0x28, 0xF4, 0x90, 0x90, 0x90, 0x90 } },
    { &GlowHeight, 11, { 0x41, 0x0F, 0x28, 0xFB, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 } },
    { &GlowX, 11, { 0x0F, 0x28, 0xF1, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 } },
    { &GlowY, 11, { 0x0F, 0x28, 0xE5, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 } },
};

// The engine's text string: the letters, how many are used including the ending zero, and room.
struct FString
{
    wchar_t* letters;
    int count;
    int room;
};

struct Size
{
    int width;
    int height;
};

struct SizeList
{
    Size* items;
    int count;
    int room;
};

typedef void (*UpdateCameraFn)(BYTE* manager, float delta);
typedef void (*MenuLayoutFn)(void* manager, void* scale, void* viewport, void* players);
typedef bool (*ViewDataFn)(void* player, void* viewport, BYTE* data, int stereo);
typedef void (*ArrangeCanvasFn)(BYTE* canvas, float* area, void* placed, void* layers);
typedef BYTE* (*WidgetTypeFn)(BYTE* widget);
typedef void (*NameTextFn)(const void* name, FString* text);
typedef void (*SetClippingFn)(BYTE* widget, BYTE clipping);
typedef void (*RelayoutFn)(BYTE* slot, bool layout);
typedef void (*ResolutionOptionsFn)(BYTE* settingsScreen);
typedef int (*MakeRoomFn)(WORD entry, SizeList* list, int* room);
typedef void (*ReadFrameRateFn)(BYTE* settings);
typedef void (*ApplyOthersFn)(BYTE* settings);
typedef void (*ApplyAllFn)(BYTE* settings, bool commandLine);
typedef bool (*PlayBootFn)(void* flow, void* world);
typedef void* (*DrawBoxFn)(void* list, int layer, BYTE* place, BYTE* brush, BYTE effects, void* tint);

static UpdateCameraFn g_updateCamera;
static MenuLayoutFn g_menuLayout;
static ViewDataFn g_viewData;
static ArrangeCanvasFn g_arrangeCanvas;
static NameTextFn g_nameText;
static SetClippingFn g_setClipping;
static RelayoutFn g_relayout;
static ResolutionOptionsFn g_resolutionOptions;
static MakeRoomFn g_makeRoom;
static ReadFrameRateFn g_readFrameRate;
static PlayBootFn g_playBoot;
static DrawBoxFn g_drawBox;
static char g_iniPath[MAX_PATH];

static volatile float g_uiAspect;
static volatile float g_hudAspect;
static volatile float g_handsAspect;
static volatile int g_frameRateLimit;
static volatile bool g_vsync;
static bool g_skipIntro;
static thread_local bool g_inMenuLayout;
static BYTE* volatile g_settings;
static volatile bool g_applyAgain;
static volatile bool g_applyAll;
static int g_firstStartMode = Borderless;
static volatile HWND g_window;
static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;

static bool MonitorSize(LONG& width, LONG& height)
{
    HMONITOR monitor = MonitorFromWindow(g_window, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info = { sizeof(info) };
    if (!GetMonitorInfoA(monitor, &info)) return false;

    width = info.rcMonitor.right - info.rcMonitor.left;
    height = info.rcMonitor.bottom - info.rcMonitor.top;
    return true;
}

static float ScreenShape()
{
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    return height > 0 ? (float)width / (float)height : 0;
}

// Ctrl plus the key steps the setting to the next shape that fits (narrower than widest), back round
// to Auto, and saves it. The ini watcher then reads it back in.
static void CheckAspectKey(int key, bool& wasDown, const char* setting, float current, float widest)
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 && (GetAsyncKeyState(key) & 0x8000) != 0;
    bool pressed = down && !wasDown;
    wasDown = down;
    if (!pressed) return;

    const char* const names[] = { "16:9", "21:9", "32:9" };
    const float shapes[] = { 16.0f / 9, 21.0f / 9, 32.0f / 9 };
    const char* next = "Auto";
    for (int i = 0; i < 3; i++)
    {
        if (shapes[i] > current + 0.01f && shapes[i] < widest - 0.01f)
        {
            next = names[i];
            break;
        }
    }

    WritePrivateProfileStringA("Display", setting, next, g_iniPath);
}

// Ctrl+U for UI Aspect, Ctrl+H for Hands Aspect.
static void CheckAspectKeys()
{
    static bool uiDown;
    static bool handsDown;
    float screen = ScreenShape();
    CheckAspectKey('U', uiDown, "UIAspect", g_uiAspect, screen);
    CheckAspectKey('H', handsDown, "HandsAspect", g_handsAspect, screen);
}

// Wide screens keep the game's vertical field of view. On a taller screen, keep the
// horizontal field of view by giving the camera the window's own aspect.
// Settings changed in the ini are applied here too, since this runs on the game's own thread.
static void FirstStartSize(BYTE* settings);

static void UpdateCameraHook(BYTE* manager, float delta)
{
    CheckAspectKeys();
    if (g_applyAll && g_settings != nullptr)
    {
        // Loading settings again before the first frame can restore the previous
        // window size. Keep the monitor choice until ApplySettings finishes.
        FirstStartSize(g_settings);
        g_applyAgain = false;
        ApplyAllFn applyAll = *(ApplyAllFn*)(*(BYTE**)g_settings + ApplyAllSlot);
        applyAll(g_settings, false);
        g_applyAll = false;
        Log("First start after ApplySettings: %ux%u, mode %d", *(UINT*)(g_settings + ResolutionSize),
            *(UINT*)(g_settings + ResolutionSize + 4), *(int*)(g_settings + WindowMode));
    }

    if (g_applyAgain && g_settings != nullptr)
    {
        g_applyAgain = false;
        ApplyOthersFn applyOthers = *(ApplyOthersFn*)(*(BYTE**)g_settings + ApplyOthersSlot);
        applyOthers(g_settings);
    }

    const float screen = ScreenShape();
    // Let the game finish its camera work first. Skipping its letterbox branch
    // leaves Unreal's 4:3 fallback in the view, which changes the vertical FOV.
    g_updateCamera(manager, delta);
    const BYTE was = manager[LetterboxOn];
    const float shape = *(float*)(manager + LetterboxAspect);
    BYTE* view = manager + FinalView;
    float& aspect = *(float*)(view + ViewShape);
    const float original = aspect;
    const bool locked = (view[ViewLocked] & 1) != 0;
    if (screen > 0 && aspect > 0 && (locked || was) && fabsf(screen - aspect) > 0.001f)
    {
        view[ViewLocked] &= ~1;
        if (screen < aspect)
        {
            aspect = screen;
        }
    }
    static float lastScreen = -1;
    static bool lastLock;
    static float lastShape;
    if (lastScreen != screen || lastLock != locked || lastShape != original)
    {
        Log("Camera %ldx%ld: letterbox %u at %.4f, view %.4f to %.4f, lock %u to %u, horizontal FOV %.2f",
            g_windowWidth, g_windowHeight, was, shape, original, aspect, locked, view[ViewLocked] & 1, *(float*)(view + 0x30));
        lastShape = original;
        lastScreen = screen;
        lastLock = locked;
    }
}

static void MenuLayoutHook(void* manager, void* scale, void* viewport, void* players)
{
    g_inMenuLayout = true;
    g_menuLayout(manager, scale, viewport, players);
    g_inMenuLayout = false;
}

// Menus, the HUD and the story pictures are laid out in the middle of the screen at the UI Aspect
// shape, while the picture behind them fills the screen.
static bool ViewDataHook(void* player, void* viewport, BYTE* data, int stereo)
{
    bool ok = g_viewData(player, viewport, data, stereo);
    if (!ok || !g_inMenuLayout) return ok;

    float shape = g_uiAspect;
    int* rect = (int*)(data + MenuRect);
    int width = rect[2] - rect[0];
    int height = rect[3] - rect[1];
    if (height <= 0 || width <= 0) return ok;
    const float screen = (float)width / height;
    if (screen < 16.0f / 9 - 0.001f)
    {
        int inner = (int)(width * 9.0f / 16 + 0.5f);
        rect[1] += (height - inner) / 2;
        rect[3] = rect[1] + inner;
    }
    else if (shape > 0 && screen > shape + 0.001f)
    {
        int inner = (int)(height * shape + 0.5f);
        rect[0] += (width - inner) / 2;
        rect[2] = rect[0] + inner;
    }
    static int lastWidth, lastHeight;
    if (lastWidth != rect[2] - rect[0] || lastHeight != rect[3] - rect[1])
    {
        lastWidth = rect[2] - rect[0];
        lastHeight = rect[3] - rect[1];
        Log("Player interface: %dx%d to %dx%d at %d,%d", width, height, lastWidth, lastHeight, rect[0], rect[1]);
    }
    return ok;
}

enum WidgetKind { OtherWidget, FrameWidget, HandWidget, SkillWidget, HudWidget };

// Whether a canvas child is one of the game's own screens or widgets, not a plain picture or text.
static bool IsGameWidget(BYTE* widget)
{
    if (widget == nullptr) return false;
    UINT64 gameWidget = *g_widgetTypeName;
    if (gameWidget == 0) return false;
    WidgetTypeFn widgetType = *(WidgetTypeFn*)(*(BYTE**)widget + WidgetTypeSlot);
    return *(UINT64*)(widgetType(widget) + WidgetTypeName) == gameWidget;
}

// Which of the game's widgets a canvas child shows, if it is the picture frame or the player's hand
// animation. Answers are kept per widget class. owner gets the game widget itself.
static WidgetKind KindOf(BYTE* widget, BYTE** owner = nullptr)
{
    if (widget == nullptr || g_nameText == nullptr) return OtherWidget;
    UINT64 gameWidget = *g_widgetTypeName;
    if (gameWidget == 0) return OtherWidget;
    WidgetTypeFn widgetType = *(WidgetTypeFn*)(*(BYTE**)widget + WidgetTypeSlot);
    if (*(UINT64*)(widgetType(widget) + WidgetTypeName) != gameWidget) return OtherWidget;
    BYTE* shown = *(BYTE**)(widget + GameWidgetOwner);
    if (shown == nullptr) return OtherWidget;
    if (owner != nullptr) *owner = shown;
    BYTE* type = *(BYTE**)(shown + 0x10);

    static BYTE* seen[256];
    static WidgetKind kinds[256];
    static int seenCount;
    for (int i = 0; i < seenCount; i++)
    {
        if (seen[i] == type) return kinds[i];
    }
    if (seenCount == 256) return OtherWidget;

    // The engine's name text is left allocated; this runs once per widget class.
    FString name = {};
    g_nameText(type + 0x18, &name);
    WidgetKind kind = OtherWidget;
    if (name.letters != nullptr && wcscmp(name.letters, L"WB_Common_Frame_C") == 0) kind = FrameWidget;
    // The start-up screen stretches its company logo movie across the width, so it is boxed the same way.
    if (name.letters != nullptr && wcscmp(name.letters, L"WB_Boot_C") == 0) kind = FrameWidget;
    if (name.letters != nullptr && wcscmp(name.letters, L"WB_PlayerAnimation_C") == 0) kind = HandWidget;
    if (name.letters != nullptr && wcscmp(name.letters, L"WB_MainGame_RunSkill_C") == 0) kind = SkillWidget;
    if (name.letters != nullptr)
    {
        if (wcscmp(name.letters, L"WB_MainGame_C") == 0 || wcscmp(name.letters, L"WB_SearchMode_C") == 0)
        {
            kind = HudWidget;
        }
        Log("Widget %ls: %s", name.letters, kind == HudWidget ? "gameplay HUD" : kind == FrameWidget ? "framed screen" :
            kind == HandWidget ? "hand" : kind == SkillWidget ? "trick" : "normal layout");
    }
    seen[seenCount] = type;
    kinds[seenCount++] = kind;
    return kind;
}

// The screen that plays a trick's movie (the lighter and others) shows it as a 16:9 picture set to
// fill the screen's width. It is set to sit in the middle at its own 16:9 size instead.
static void CenterTrickMovie(BYTE* screen)
{
    // The engine's name text is left allocated, so each screen is only looked through once.
    static BYTE* done;
    if (screen == done) return;
    done = screen;

    BYTE* tree = *(BYTE**)(screen + WidgetTree);
    BYTE* root = tree != nullptr ? *(BYTE**)(tree + TreeRoot) : nullptr;
    if (root == nullptr) return;

    BYTE** slots = *(BYTE***)(root + PanelSlots);
    int count = *(int*)(root + PanelSlots + 8);
    for (int i = 0; i < count; i++)
    {
        BYTE* slot = slots[i];
        BYTE* content = slot != nullptr ? *(BYTE**)(slot + SlotContent) : nullptr;
        if (content == nullptr || slot[OverlayAlign] == AlignCenter) continue;

        FString name = {};
        g_nameText(content + 0x18, &name);
        if (name.letters == nullptr || wcscmp(name.letters, L"Image") != 0) continue;

        // The same steps the engine takes to change an overlay slot's alignment.
        slot[OverlayAlign] = AlignCenter;
        BYTE* shown = *(BYTE**)(slot + OverlayShownSlot);
        if (shown != nullptr && *(int*)(shown + ShownSlotAlign) != AlignCenter)
        {
            *(int*)(shown + ShownSlotAlign) = AlignCenter;
            g_relayout(shown, true);
        }

        static bool logged;
        if (!logged)
        {
            logged = true;
            Log("Trick movie kept to 16:9 in the middle");
        }
        return;
    }
}

// Finds the player's menu and HUD box a few steps above an interface canvas and stops it cutting off
// what is drawn outside it.
static void LetPlayerBoxOverflow(BYTE* canvas)
{
    if (g_setClipping == nullptr) return;
    BYTE* widget = canvas;
    for (int depth = 0; widget != nullptr && depth < 6; depth++)
    {
        if (depth > 0 && widget[WidgetClipping] == ClipAlways)
        {
            g_setClipping(widget, ClipInherit);
            static bool logged;
            if (!logged)
            {
                logged = true;
                Log("Menu box no longer cuts off the hands and dimmers");
            }
            return;
        }
        BYTE* counter = *(BYTE**)(widget + ParentCounter);
        widget = counter != nullptr && *(int*)(counter + 8) > 0 ? *(BYTE**)(widget + ParentWidget) : nullptr;
    }
}

// Whether a canvas is inside the hand animation. Its picture sits in its own 16:9 canvas, which
// looks like the whole interface area when UI Aspect is 16:9, and must not be stretched.
static WidgetKind CanvasOwner(BYTE* canvas)
{
    BYTE* widget = canvas;
    for (int depth = 0; widget != nullptr && depth < 4; depth++)
    {
        if (depth > 0 && IsGameWidget(widget)) return KindOf(widget);
        BYTE* counter = *(BYTE**)(widget + ParentCounter);
        widget = counter != nullptr && *(int*)(counter + 8) > 0 ? *(BYTE**)(widget + ParentWidget) : nullptr;
    }
    return OtherWidget;
}

// On a canvas that fills the whole interface area and is wider than 16:9, a piece set to stretch
// across part of the width keeps the size it has at 16:9 instead, and stays at the side it is
// nearest to (or in the middle). Pieces that span the whole 16:9 width, like backdrops, still fill.
// A screen with the picture frame is placed whole in a 16:9 box in the middle, its backdrops too,
// so the title movie isn't stretched.
static void ArrangeCanvasHook(BYTE* canvas, float* area, void* placed, void* layers)
{
    const int Most = 64;
    float width = area[0];
    float height = area[1];
    float screen = ScreenShape();
    float shape = g_uiAspect > 0 && g_uiAspect < screen ? g_uiAspect : screen;
    int count = *(int*)(canvas + CanvasChildCount);
    if (height <= 0 || screen <= 16.0f / 9 + 0.01f || width / height < 16.0f / 9 - 0.01f || fabsf(width - height * shape) > 2 || count <= 0)
    {
        g_arrangeCanvas(canvas, area, placed, layers);
        return;
    }

    const WidgetKind ownerKind = CanvasOwner(canvas);
    if (ownerKind == HandWidget)
    {
        g_arrangeCanvas(canvas, area, placed, layers);
        return;
    }
    const bool hud = ownerKind == HudWidget;

    struct Saved
    {
        BYTE* child;
        float offsets[4];
        double anchors[4];
        double alignment;
    };
    Saved saved[Most];
    int changed = 0;
    double design = height * 16.0 / 9;
    BYTE** children = *(BYTE***)(canvas + CanvasChildren);
    // The card table's hands screen holds the two hand pictures. It, and the drinking hand, go out
    // as far as the Hands Aspect setting allows, in the middle of the screen. That can be wider than
    // the interface area, so it is worked out from the whole screen.
    bool framed = false;
    bool handsScreen = false;
    for (int i = 0; i < count; i++)
    {
        BYTE* child = children[i];
        BYTE* owner = nullptr;
        WidgetKind kind = KindOf(*(BYTE**)(child + 16), &owner);
        if (kind == SkillWidget && g_relayout != nullptr) CenterTrickMovie(owner);
        double* anchors = (double*)(child + ChildAnchors);
        float* offsets = (float*)(child + ChildOffsets);
        bool fills = anchors[0] == 0 && anchors[2] == 1 && offsets[0] == 0 && offsets[2] == 0;
        framed = framed || kind == FrameWidget;
        handsScreen = handsScreen || (kind == HandWidget && !fills);
    }

    double screenWidth = height * screen;
    double handsWidth = g_handsAspect > 0 ? height * g_handsAspect : screenWidth;
    if (handsWidth > screenWidth) handsWidth = screenWidth;
    if (handsWidth < design) handsWidth = design;
    double handsLeft = (width - handsWidth) / 2;
    const double hudWidth = g_hudAspect > 0 && g_hudAspect < screen ? height * g_hudAspect : screenWidth;
    if (hud)
    {
        static double lastWidth;
        if (fabs(lastWidth - hudWidth) > 0.5)
        {
            Log("HUD canvas: %.1f to %.1f wide in a %.1f-wide viewport, %d children", width, hudWidth, screenWidth, count);
            lastWidth = hudWidth;
        }
    }

    // With UI Aspect narrower than the screen, the box the game puts its menus and HUD in is narrowed
    // too, and it cuts off whatever is outside it. Dimmers and the hands are allowed out past it.
    bool narrowed = width < screenWidth - 1;
    if (narrowed) LetPlayerBoxOverflow(canvas);
    double screenLeft = (width - screenWidth) / 2;

    // The Pick a Shot screen also cuts off what goes past its edges, which takes the side off the
    // player's hand when the screen is narrowed to UI Aspect.
    if (framed && narrowed && g_setClipping != nullptr && canvas[WidgetClipping] == ClipToBounds)
    {
        g_setClipping(canvas, ClipInherit);
        static bool loggedClip;
        if (!loggedClip)
        {
            loggedClip = true;
            Log("Framed screen no longer cuts off the player's hand");
        }
    }

    // The hands screen cuts off what goes past its edges, which at 16:9 is the screen edge. When it is
    // narrower than the screen that cut shows mid-screen, through the hands and their banners.
    if (handsScreen && g_setClipping != nullptr)
    {
        BYTE wanted = narrowed ? ClipInherit : ClipToBounds;
        if (canvas[WidgetClipping] != wanted) g_setClipping(canvas, wanted);
    }

    for (int i = 0; i < count && changed < Most; i++)
    {
        BYTE* child = children[i];
        float* offsets = (float*)(child + ChildOffsets);
        double* anchors = (double*)(child + ChildAnchors);
        double* alignment = (double*)(child + ChildAlignment);
        double left = anchors[0] * design + offsets[0];
        double right = anchors[2] * design - offsets[2];
        bool fills = anchors[0] != anchors[2] && left <= 1 && right >= design - 1;

        // The hand drinking a shot is a whole 16:9 picture covering the screen, with the hand at its
        // right side, or at its left when only the mirrored copy is shown. It is kept 16:9 at that
        // side of the hands area, or in the middle when both copies are shown.
        BYTE* hand = nullptr;
        bool isHand = !framed && fills && KindOf(*(BYTE**)(child + 16), &hand) == HandWidget;
        if (framed || isHand)
        {
            double pad = (width - design) / 2;
            if (isHand)
            {
                double side = hand[HandMirroredOnly] ? 0 : hand[HandMirrored] ? 0.5 : 1;
                pad = handsLeft + side * (handsWidth - design);
                static bool loggedHand;
                if (!loggedHand)
                {
                    loggedHand = true;
                    Log("Drinking hand kept to 16:9 at the %s", side == 0 ? "left" : side == 1 ? "right" : "middle");
                }
            }
            Saved& keep = saved[changed++];
            keep.child = child;
            memcpy(keep.offsets, offsets, sizeof(keep.offsets));
            memcpy(keep.anchors, anchors, sizeof(keep.anchors));
            keep.alignment = alignment[0];
            anchors[0] = (pad + anchors[0] * design) / width;
            anchors[2] = (pad + anchors[2] * design) / width;
            continue;
        }

        if (fills)
        {
            // Whole game screens sit in the menu box the same way; they stay at UI Aspect.
            if (!narrowed || framed || IsGameWidget(*(BYTE**)(child + 16))) continue;

            // Dimmers and other pieces covering the whole interface cover the whole screen instead.
            Saved& keep = saved[changed++];
            keep.child = child;
            memcpy(keep.offsets, offsets, sizeof(keep.offsets));
            memcpy(keep.anchors, anchors, sizeof(keep.anchors));
            keep.alignment = alignment[0];
            anchors[0] = screenLeft / width;
            anchors[2] = (screenLeft + screenWidth) / width;
            continue;
        }

        double areaWidth = handsScreen ? handsWidth : hud ? hudWidth : width;
        double areaLeft = (width - areaWidth) / 2;
        if (anchors[0] == anchors[2])
        {
            if (!handsScreen && !hud) continue;

            // Pieces pinned to a point, like the Change banner, move with the hands area.
            Saved& keep = saved[changed++];
            keep.child = child;
            memcpy(keep.offsets, offsets, sizeof(keep.offsets));
            memcpy(keep.anchors, anchors, sizeof(keep.anchors));
            keep.alignment = alignment[0];
            anchors[0] = (areaLeft + anchors[0] * areaWidth) / width;
            anchors[2] = anchors[0];
            continue;
        }

        Saved& keep = saved[changed++];
        keep.child = child;
        memcpy(keep.offsets, offsets, sizeof(keep.offsets));
        memcpy(keep.anchors, anchors, sizeof(keep.anchors));
        keep.alignment = alignment[0];

        double middle = (left + right) / 2;
        double side = middle < design / 3 ? 0 : middle > design * 2 / 3 ? 1 : 0.5;
        anchors[0] = (areaLeft + side * areaWidth) / width;
        anchors[2] = anchors[0];
        offsets[0] = (float)(left - side * design);
        offsets[2] = (float)(right - left);
        alignment[0] = 0;
    }

    g_arrangeCanvas(canvas, area, placed, layers);

    for (int i = 0; i < changed; i++)
    {
        Saved& keep = saved[i];
        memcpy(keep.child + ChildOffsets, keep.offsets, sizeof(keep.offsets));
        memcpy(keep.child + ChildAnchors, keep.anchors, sizeof(keep.anchors));
        *(double*)(keep.child + ChildAlignment) = keep.alignment;
    }

    static bool logged;
    static bool loggedFrame;
    if (framed && !loggedFrame)
    {
        loggedFrame = true;
        Log("Framed screen kept to 16:9 in the middle");
    }
    else if (!framed && changed > 0 && !logged)
    {
        logged = true;
        Log("Kept %d stretching interface pieces at their 16:9 size", changed);
    }
}

// Whether a picture is the ornate frame. Answers are kept per picture.
static bool IsFramePicture(BYTE* picture)
{
    static BYTE* frame;
    static BYTE* others[32];
    static int otherCount;
    if (picture == frame) return true;
    for (int i = 0; i < otherCount; i++)
    {
        if (others[i] == picture) return false;
    }
    if (g_nameText == nullptr || otherCount == 32) return false;

    // The engine's name text is left allocated; this runs once per picture.
    FString name = {};
    g_nameText(picture + 0x18, &name);
    if (name.letters != nullptr && wcscmp(name.letters, L"T_MainGame_RunSkillFrame") == 0)
    {
        frame = picture;
        return true;
    }
    others[otherCount++] = picture;
    return false;
}

static void* DrawBoxHook(void* list, int layer, BYTE* place, BYTE* brush, BYTE effects, void* tint)
{
    float* size = (float*)(place + PlaceSize);
    float* scale = (float*)(place + PlaceScale);
    float* offset = (float*)(place + PlaceOffset);
    float screenWidth = (float)g_windowWidth;
    float screenHeight = (float)g_windowHeight;
    float width = size[0] * scale[0];
    float height = size[1] * scale[3];

    // Only a picture covering a full height 16:9 box in the middle of a wider screen, not turned. The
    // frame zooms in from 106% when it appears and back out when it goes, so a slightly bigger or
    // smaller box counts too, and is widened by the same amount.
    bool tall = screenWidth > 0 && screenWidth < screenHeight * (16.0f / 9 - 0.001f);
    float zoom = tall ? width / screenWidth : screenHeight > 0 ? height / screenHeight : 0;
    bool box = brush != nullptr && scale[1] == 0 && scale[2] == 0 && scale[0] > 0 && zoom > 0.9f && zoom < 1.15f
        && fabsf(width / height - 16.0f / 9) < 0.01f && fabsf(offset[1] + height / 2 - screenHeight / 2) < 2
        && fabsf(offset[0] + width / 2 - screenWidth / 2) < 2 && (tall || screenWidth * zoom > width + 1);
    if (!box) return g_drawBox(list, layer, place, brush, effects, tint);
    float wide = screenWidth * zoom;
    float wideLeft = (screenWidth - wide) / 2;

    BYTE* picture = *(BYTE**)(brush + BrushPicture);
    float* imageSize = (float*)(brush + BrushImageSize);
    bool frame = picture != nullptr && imageSize[0] == 1920 && imageSize[1] == 1080 && IsFramePicture(picture);
    if (picture != nullptr && !frame) return g_drawBox(list, layer, place, brush, effects, tint);

    BYTE moved[PlaceBytes];
    memcpy(moved, place, PlaceBytes);
    float* movedSize = (float*)(moved + PlaceSize);
    float* movedOffset = (float*)(moved + PlaceOffset);
    float* movedPosition = (float*)(moved + PlacePosition);

    if (tall)
    {
        // A taller window keeps the frame's width. Extend the straight sides
        // between the top and bottom bands without scaling the emblems.
        float fullHeight = screenHeight * zoom;
        float top = (screenHeight - fullHeight) / 2;
        int* clips = (int*)((BYTE*)list + CutOffCount);
        int saved = *clips;
        *clips = 0;
        BYTE oldPart[BrushPartBytes];
        memcpy(oldPart, brush + BrushPart, BrushPartBytes);
        float* part = (float*)(brush + BrushPart);
        void* result = nullptr;
        const float cuts[] = { 0, 0.4f, 0.6f, 1 };
        for (int i = 0; i < (frame ? 3 : 1); ++i)
        {
            float piece = frame ? height * (cuts[i + 1] - cuts[i]) + (i == 1 ? fullHeight - height : 0) : fullHeight;
            movedSize[1] = piece / scale[3];
            movedOffset[1] = movedPosition[1] = top;
            if (frame)
            {
                part[0] = 0;
                part[1] = cuts[i];
                part[2] = 1;
                part[3] = cuts[i + 1];
                brush[BrushPart + 16] = 1;
            }
            result = g_drawBox(list, layer, moved, brush, effects, tint);
            top += piece;
        }
        memcpy(brush + BrushPart, oldPart, BrushPartBytes);
        *clips = saved;
        static bool logged[2];
        if (!logged[frame])
        {
            logged[frame] = true;
            Log("Tall window: %s height %.0f to %.0f", frame ? "picture frame" : "dimmer", height, fullHeight);
        }
        return result;
    }
    if (!frame)
    {
        // A plain dimmer or fade.
        movedSize[0] = wide / scale[0];
        movedOffset[0] = movedPosition[0] = wideLeft;
        static bool logged;
        if (!logged)
        {
            logged = true;
            Log("Dimmers on framed screens cover the whole screen");
        }
        return g_drawBox(list, layer, moved, brush, effects, tint);
    }

    // The frame in five pieces side by side, the two plain strips taking up the extra width.
    BYTE keptPart[BrushPartBytes];
    memcpy(keptPart, brush + BrushPart, BrushPartBytes);
    float* part = (float*)(brush + BrushPart);
    int* cutOffs = (int*)((BYTE*)list + CutOffCount);
    int keptCutOffs = *cutOffs;
    *cutOffs = 0;
    float perColumn = width / 1920;
    float extra = (wide - width) / 2;
    float left = wideLeft;
    void* result = nullptr;
    for (int i = 0; i < 5; i++)
    {
        float pieceWidth = (FrameColumns[i + 1] - FrameColumns[i]) * perColumn + (i == 1 || i == 3 ? extra : 0);
        movedSize[0] = pieceWidth / scale[0];
        movedOffset[0] = movedPosition[0] = left;
        part[0] = FrameColumns[i] / 1920;
        part[1] = 0;
        part[2] = FrameColumns[i + 1] / 1920;
        part[3] = 1;
        brush[BrushPart + 16] = 1;
        result = g_drawBox(list, layer, moved, brush, effects, tint);
        left += pieceWidth;
    }
    memcpy(brush + BrushPart, keptPart, BrushPartBytes);
    *cutOffs = keptCutOffs;

    static bool logged;
    if (!logged)
    {
        logged = true;
        Log("Picture frame drawn out to the screen edges");
    }
    return result;
}

// Adds the size of the monitor the game is on to the end of the window and full screen Resolution
// list, unless the list has it. The borderless list already ends with it.
static void ResolutionOptionsHook(BYTE* settingsScreen)
{
    g_resolutionOptions(settingsScreen);

    Size monitor = *(Size*)(settingsScreen + GameMonitorSize);
    if (monitor.width <= 0 || monitor.height <= 0)
    {
        Log("Resolution list unchanged: invalid monitor size %dx%d", monitor.width, monitor.height);
        return;
    }

    SizeList* list = (SizeList*)(settingsScreen + WindowSizes);
    if (list->count < 0 || list->count > list->room || list->room > 4096 || (list->room && !list->items))
    {
        Log("Invalid resolution list: count %d, capacity %d, left alone", list->count, list->room);
        return;
    }
    for (int i = 0; i < list->count; i++)
    {
        if (list->items[i].width == monitor.width && list->items[i].height == monitor.height)
        {
            Log("Resolution list already has %dx%d at position %d", monitor.width, monitor.height, i + 1);
            return;
        }
    }

    int at = list->count;
    if (at == list->room) at = g_makeRoom(SizeEntry, list, &list->room);
    if (at < 0 || at >= list->room || !list->items)
    {
        Log("Could not grow resolution list: position %d, capacity %d", at, list->room);
        return;
    }
    list->items[at] = monitor;
    list->count = at + 1;

    static bool logged;
    if (!logged)
    {
        logged = true;
        Log("Added %dx%d to the Resolution list", monitor.width, monitor.height);
    }
}

// On the very first start the game opens a 1920x1080 window. It runs borderless at the monitor's
// size instead, applied and saved once.
static void FirstStartSize(BYTE* settings)
{
    LONG width = 0;
    LONG height = 0;
    if (!MonitorSize(width, height)) return;

    *(UINT*)(settings + ResolutionSize) = *(UINT*)(settings + ConfirmedResolutionSize) = width;
    *(UINT*)(settings + ResolutionSize + 4) = *(UINT*)(settings + ConfirmedResolutionSize + 4) = height;
    *(int*)(settings + WindowMode) = *(int*)(settings + ConfirmedWindowMode) = g_firstStartMode;
    if (!g_applyAll) Log("First start: %ldx%ld, window mode %d", width, height, g_firstStartMode);
    g_applyAll = true;
}

static void ReadFrameRateHook(BYTE* settings)
{
    bool firstStart = settings[DefaultsApplied] == 0;
    g_readFrameRate(settings);
    g_settings = settings;
    if (g_applyAll || (firstStart && settings[DefaultsApplied] != 0)) FirstStartSize(settings);

    float limit = g_frameRateLimit > 0 ? (float)g_frameRateLimit : 0.0f;
    bool vsync = g_vsync;
    if (*(float*)(settings + FrameRateLimit) != limit || (settings[VSyncOn] != 0) != vsync)
    {
        Log("Frame rate: game wanted %.0f with VSync %s, using %s with VSync %s", *(float*)(settings + FrameRateLimit),
            settings[VSyncOn] != 0 ? "on" : "off", limit > 0 ? "a limit" : "no limit", vsync ? "on" : "off");
    }

    *(float*)(settings + FrameRateLimit) = limit;
    settings[VSyncOn] = vsync ? 1 : 0;
    Log("Game settings after applying: %ux%u, mode %d, frame limit %.0f, VSync %d, defaults saved flag %d",
        *(UINT*)(settings + ResolutionSize), *(UINT*)(settings + ResolutionSize + 4), *(int*)(settings + WindowMode),
        *(float*)(settings + FrameRateLimit), settings[VSyncOn], settings[DefaultsApplied]);
}

// The game's system save holds the chosen language. Without it the game asks for a language
// during the start-up it would otherwise skip, so the start-up plays as normal then.
static bool LanguageChosen()
{
    wchar_t* folder = nullptr;
    if (SHGetKnownFolderPath(FOLDERID_LocalAppDataLow, 0, nullptr, &folder) != S_OK) return true;

    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\AllianceArts\\PUKEY_GODDESS_SHOT_TRICK\\SystemData.sav", folder);
    CoTaskMemFree(folder);
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static bool PlayBootHook(void* flow, void* world)
{
    bool play = g_playBoot(flow, world);
    if (!play || !g_skipIntro)
    {
        Log("Start-up unchanged: game requested %d, SkipIntro %d", play, g_skipIntro);
        return play;
    }

    if (!LanguageChosen())
    {
        Log("Start-up kept: the game still needs a language choice");
        return play;
    }

    Log("Start-up skipped");
    return false;
}

static void ReadSettings()
{
    char text[32] = {};
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA("Display", "UIAspect", "16:9", text, sizeof(text), g_iniPath);
    g_uiAspect = sscanf_s(text, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;

    char hud[32] = {};
    GetPrivateProfileStringA("Display", "HUDAspect", "16:9", hud, sizeof(hud), g_iniPath);
    g_hudAspect = sscanf_s(hud, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;
    Log("HUD aspect: %s", g_hudAspect > 0 ? hud : "Auto");

    char hands[32] = {};
    GetPrivateProfileStringA("Display", "HandsAspect", "16:9", hands, sizeof(hands), g_iniPath);
    g_handsAspect = sscanf_s(hands, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;

    g_frameRateLimit = GetPrivateProfileIntA("Display", "FrameRateLimit", 0, g_iniPath);
    g_vsync = GetPrivateProfileIntA("Display", "VSync", 0, g_iniPath) != 0;
    Log("UI aspect: %s, hands: %s, frame rate limit: %d, VSync: %s", g_uiAspect > 0 ? text : "Auto", g_handsAspect > 0 ? hands : "Auto",
        g_frameRateLimit, g_vsync ? "on" : "off");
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

// Keeps the window size up to date, and reads the ini again whenever it is saved.
static DWORD WINAPI WatchWindow(LPVOID)
{
    NativeDisplay::WindowMonitor monitor;
    LogGameAndSystem();
    VS_FIXEDFILEINFO* info = nullptr;
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    UINT bytes = 0;
    BYTE version[4096];
    if (GetFileVersionInfoA(exe, 0, sizeof(version), version) && VerQueryValueA(version, "\\", (void**)&info, &bytes))
    {
        Log("Game version: Ver.%u.%u.%u", HIWORD(info->dwProductVersionMS), LOWORD(info->dwProductVersionMS), HIWORD(info->dwProductVersionLS));
    }
    bool first = true;
    FILETIME saved = {};
    for (;;)
    {
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info) && CompareFileTime(&info.ftLastWriteTime, &saved) != 0)
        {
            if (saved.dwLowDateTime != 0 || saved.dwHighDateTime != 0)
            {
                ReadSettings();
                g_applyAgain = true;
            }

            saved = info.ftLastWriteTime;
        }

        HWND window = g_window;
        if (window == nullptr || !IsWindow(window))
        {
            window = nullptr;
            EnumWindows(&FindGameWindow, (LPARAM)&window);
            g_window = window;
        }

        monitor.report(window, Log, L"UnrealWindow");
        RECT client = {};
        if (window != nullptr && GetClientRect(window, &client))
        {
            if (first)
            {
                LogWhatIsLoaded();
                first = false;
            }
            if (g_windowWidth != client.right || g_windowHeight != client.bottom)
            {
                Log("Game window: %ldx%ld to %ldx%ld", g_windowWidth, g_windowHeight, client.right, client.bottom);
            }
            g_windowWidth = client.right;
            g_windowHeight = client.bottom;
        }

        Sleep(250);
    }
}

// Unreal registers many Slate types with identical code. Only the registration
// referring to the exact SObjectWidget name describes a game widget.
static void FindWidgetRegistration()
{
    WidgetInit.matches = 0;
    if (!Found(WidgetName)) return;
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(headers);
    for (int i = 0; i < headers->FileHeader.NumberOfSections; ++i, ++section)
    {
        if (!(section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        BYTE* from = g_base + section->VirtualAddress;
        BYTE* end = from + section->Misc.VirtualSize;
        while (end > from)
        {
            Target candidate = WidgetInit;
            candidate.matches = 0;
            CountMatches(candidate, from, end);
            if (!candidate.matches) break;
            end = candidate.at;
            if (candidate.at + 7 + *(int*)(candidate.at + 3) == WidgetName.at)
            {
                WidgetInit.at = candidate.at;
                ++WidgetInit.matches;
            }
        }
    }
}

static bool Field(const Target& code, int offset, DWORD low, DWORD high, DWORD& field)
{
    if (!Found(code)) return false;
    field = *(DWORD*)(code.at + offset);
    bool valid = field >= low && field <= high;
    Log("%s field +0x%lX: %s (expected 0x%lX through 0x%lX)", code.name, field, valid ? "valid" : "out of range", low, high);
    return valid;
}

static bool Nearby(const Target& start, const Target& use, DWORD length)
{
    if (!Found(start) || !Found(use)) return false;
    if (use.at >= start.at && use.at - start.at < length) return true;
    Log("%s was outside %s, left alone", use.name, start.name);
    return false;
}

static void ChangeGlow()
{
    DWORD protections[_countof(GlowChanges)] = {};
    size_t ready = 0;
    for (const auto& change : GlowChanges)
    {
        if (!Found(*change.target) || !VirtualProtect(change.target->at, change.length, PAGE_EXECUTE_READWRITE, &protections[ready]))
        {
            Log("Screen glow unchanged: %s was missing or could not be written", change.target->name);
            break;
        }
        ++ready;
    }
    if (ready == _countof(GlowChanges))
    {
        for (const auto& change : GlowChanges)
        {
            memcpy(change.target->at, change.after, change.length);
            FlushInstructionCache(GetCurrentProcess(), change.target->at, change.length);
            Log("%s at +0x%llX: using the viewport instead of the 16:9 box", change.target->name, change.target->at - g_base);
        }
    }
    while (ready)
    {
        const auto& change = GlowChanges[--ready];
        DWORD ignored;
        VirtualProtect(change.target->at, change.length, protections[ready], &ignored);
    }
}

static void (*g_setMode)(BYTE*, int);
static void SetModeHook(BYTE* settings, int mode)
{
    int requested = mode == 0 ? Borderless : mode;
    g_setMode(settings, requested);
    Log("Window mode requested %d, applied %d, game reports %d", mode, requested, *(int*)(settings + WindowMode));
}

static bool FindGameCode()
{
    FindTargets(Targets, _countof(Targets));
    if (!Found(MenuLayout) && !Found(UpdateCamera) && !Found(ReadFrameRate) && !Found(PlayBoot)) return false;
    FindWidgetRegistration();
    LogTargets(Targets, _countof(Targets));
    Target* registration[] = { &WidgetInit };
    LogTargets(registration, 1);

    bool camera = Nearby(UpdateCamera, Letterbox, 0x1000)
        && Field(Letterbox, 3, 0x2900, 0x2A00, LetterboxOn)
        && Field(Letterbox, 13, 0x2904, 0x2A04, LetterboxAspect)
        && LetterboxAspect == LetterboxOn + 4
        && Hook(UpdateCamera, &UpdateCameraHook, &g_updateCamera);
    if (!camera) Log("Camera and live settings disabled: camera code or letterbox fields unavailable");

    if (Found(NameText)) g_nameText = (NameTextFn)NameText.at;
    if (Found(Relayout)) g_relayout = (RelayoutFn)Relayout.at;
    g_widgetTypeName = (const UINT64*)AddressIn(WidgetInit, 62);
    if (Found(SetClipping))
    {
        WidgetClipping = SetClipping.at[11];
        if (WidgetClipping >= 32 && WidgetClipping < 64) g_setClipping = (SetClippingFn)SetClipping.at;
        Log("Widget clipping flag +0x%lX: %s", WidgetClipping, g_setClipping ? "valid" : "out of range");
    }
    bool canvas = g_widgetTypeName && g_nameText && g_setClipping
        && Field(ArrangeCanvas, 33, 0x180, 0x280, CanvasChildCount) && CanvasChildCount % 8 == 0;
    if (canvas)
    {
        CanvasChildren = CanvasChildCount - 8;
        canvas = Hook(ArrangeCanvas, &ArrangeCanvasHook, &g_arrangeCanvas);
    }
    if (!canvas) Log("Hand and HUD positioning disabled: missing canvas or widget data");
    if (!canvas || !Nearby(ViewData, MenuBounds, 0x900) || !Field(MenuBounds, 3, 0x100, 0x180, MenuRect)
        || *(DWORD*)(MenuBounds.at + 17) != MenuRect + 8
        || !Hook(ViewData, &ViewDataHook, &g_viewData) || !Hook(MenuLayout, &MenuLayoutHook, &g_menuLayout))
    {
        Log("Menu aspect disabled: the player layout or rectangle could not be verified");
    }
    if (Found(MakeRoom) && Nearby(ResolutionOptions, WindowList, 0x600) && Nearby(ResolutionOptions, MonitorField, 0x600)
        && Field(WindowList, 3, 0x80, 0x200, WindowSizes) && Field(MonitorField, 3, 0xA0, 0x220, GameMonitorSize)
        && GameMonitorSize == WindowSizes + 32 && *(DWORD*)(MonitorField.at + 18) == GameMonitorSize + 4)
    {
        g_makeRoom = (MakeRoomFn)MakeRoom.at;
        Hook(ResolutionOptions, &ResolutionOptionsHook, &g_resolutionOptions);
    }
    else Log("Resolution list unchanged: could not verify the size array and monitor fields");

    bool mode = Field(SetMode, 11, 0xB0, 0xB0, WindowMode) && Hook(SetMode, &SetModeHook, &g_setMode);
    // UGameUserSettings::ApplySettings immediately precedes ApplyNonResolutionSettings
    // in the game's settings vtable. The generic Blueprint thunk has 54 lookalikes.
    bool apply = Field(OtherCall, 19, 0x258, 0x308, ApplyOthersSlot) && ApplyOthersSlot % sizeof(void*) == 0;
    if (apply)
    {
        ApplyAllSlot = ApplyOthersSlot - sizeof(void*);
        Log("Settings vtable: apply all +0x%lX, apply without resolution +0x%lX", ApplyAllSlot, ApplyOthersSlot);
    }
    if (mode && camera && apply && Nearby(ReadFrameRate, Defaults, 0x600) && Field(Defaults, 2, 0x1E0, 0x240, DefaultsApplied))
    {
        Hook(ReadFrameRate, &ReadFrameRateHook, &g_readFrameRate);
    }
    else Log("Frame rate and first launch unchanged: game settings could not be verified");
    Hook(PlayBoot, &PlayBootHook, &g_playBoot);
    if (g_nameText) Hook(DrawBox, &DrawBoxHook, &g_drawBox);
    ChangeGlow();
    return true;
}

static void Install(HMODULE self)
{
    if (!StartLog(self)) return;
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\DrunkenGoddessReflux.Ultrawide.ini", folder);
    Log("Drunken Goddess Reflux ultrawide fix " FIX_VERSION ", release build of " __DATE__);

    g_skipIntro = GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0;
    Log("Skip intro: %s", g_skipIntro ? "on" : "off");
    ReadSettings();

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("MinHook could not start (%s), nothing changed", MH_StatusToString(status));
        return;
    }

    CreateThread(nullptr, 0, &WatchWindow, nullptr, 0, nullptr);
    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        // The small PUKEY_GODDESS_SHOT_TRICK.exe in the game's top folder only starts this one.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(strrchr(exe, '\\') + 1, "PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
