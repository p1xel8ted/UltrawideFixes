#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "minhook/include/MinHook.h"

// UI Aspect is left out for this game: in a fight the HUD belongs in the middle 16:9, not out at
// the edges. Uncomment to bring back the setting and its Ctrl+F10 key.
// #define UI_ASPECT_SETTING

// Places in the game's code, with the bytes each one starts with. The bytes are checked before
// anything is changed, so a game update leaves the game alone instead of crashing it.
struct Target
{
    DWORD rva;
    BYTE start[8];
};

// Hands the engine the camera's view to build the picture from.
static const Target ViewPoint = { 0x2A448F0, { 0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x20, 0x55 } };
// Where that view keeps its angle, its width when it has no perspective, its shape, the switch
// that holds it to that shape with bars at the sides, and whether it has perspective.
static const DWORD ViewAngle = 0x18;
static const DWORD ViewFlatWidth = 0x20;
static const DWORD ViewShape = 0x2C;
static const DWORD ViewHeldToShape = 0x30;
static const DWORD ViewIsFlat = 0x34;

// Puts black bars over whatever lies outside the game's 1280x720 shape, every frame.
static const Target SideBars = { 0x114D570, { 0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x48, 0x8B } };

// Works out where on the window the picture goes. The menus and HUD are placed in its second
// rectangle, the one held to the camera's shape, each frame by the layout code below.
static const Target Projection = { 0x2A437D0, { 0x40, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56 } };
static const Target MenuLayout = { 0x2C9E8B0, { 0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x48 } };
static const DWORD MenuRect = 0xA0;

// The top of the battle HUD is a 16:9 widget that the game stretches over the whole picture.
// Given the window's shape instead, it keeps its proportions: in the middle 16:9 on a wider
// window, and at the top on a narrower one.
static const DWORD World = 0x52B53A0;
static const DWORD WorldGameState = 0x130;
static const DWORD BattleTopHud = 0xB58;
static const DWORD ActorRoot = 0x130;
static const DWORD PartChildren = 0xE0;
static const DWORD WidgetDrawSize = 0x440;
static const DWORD ObjectClass = 0x10;
static const DWORD ClassParent = 0x40;
static const Target BattleStateClass = { 0x12FAD70, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00 } };
static const Target WidgetPartClass = { 0x2559AD0, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00 } };
static const Target SetDrawSize = { 0x2519A90, { 0x48, 0x89, 0x54, 0x24, 0x08, 0xF3, 0x0F, 0x2C } };

// The game's fade to and from black sits with the menus, so UI Aspect would leave the sides of the
// window uncovered. It is stretched sideways to cover the whole window.
static const Target SetWidgetScale = { 0x251E270, { 0x48, 0x89, 0x91, 0x98, 0x00, 0x00, 0x00, 0xE9 } };
static const DWORD InstanceFade = 0x768;
static const DWORD WidgetScale = 0x98;

// The gauges along the bottom of a fight are laid out from the top of a 16:9 screen. On a
// window narrower than 16:9 they are moved down so they sit at the bottom edge.
static const Target SetWidgetOffset = { 0x251E380, { 0x48, 0x89, 0x91, 0x90, 0x00, 0x00, 0x00, 0xE9 } };
static const DWORD BattleBottomHud = 0xB48;
static const DWORD BattleTopWidget = 0xB40;
static const DWORD WidgetOffset = 0x90;
static const DWORD UserWidgetTree = 0x1A8;
static const DWORD TreeRoot = 0x28;
static const DWORD PanelSlots = 0x108;
static const DWORD SlotContent = 0x30;
static const DWORD SlotLayout = 0x38;

// Fills a rectangle of the game's 1280x720 screen with a colour. Fights use it for the flashes and
// darkening of supers, over the whole 1280x720, which on a wider screen leaves the sides out.
// The screen that shows both players' names before a match. Its two black bands are one 16:9
// screen wide.
static const Target AddToScreen = { 0x24C96E0, { 0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x56, 0x41 } };
static const Target VersusClass = { 0x137BE00, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00 } };
static const Target SetSlotOffsets = { 0x251D630, { 0x48, 0x83, 0xEC, 0x58, 0x0F, 0x10, 0x02, 0x0F } };

// Every change of resolution or window mode goes through here. Window mode 0 is exclusive
// fullscreen, 1 borderless, 2 windowed.
static const Target ResolutionChange = { 0x2D3AAE0, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74 } };

static const Target ColourFill = { 0xD34390, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74 } };

// Shows or hides the black bars above and below the picture in cutscenes.
static const Target CutsceneBars = { 0x123A410, { 0x48, 0x8B, 0x89, 0x60, 0x02, 0x00, 0x00, 0x48 } };

// The title screen's step that shows its notice picture, then hands over to the logos. Both are
// passed over when the game instance has its "already shown" switch set, as on a return to the title.
static const Target TitleIntro = { 0x11BADF0, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B } };
static const DWORD GameInstance = 0x5022308;
static const DWORD IntroShown = 0x730;

// At start-up, the step that loads the save files opens the "do not shut down" warning and then
// waits 5 seconds before loading anything. The plain start of a step is what runs instead.
static const Target SaveWarning = { 0xDC6760, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B } };
static const Target StepStart = { 0x11D6630, { 0x33, 0xC0, 0xC7, 0x41, 0x30, 0xFF, 0xFF, 0xFF } };
static const DWORD SaveWarningWaited = 0x68;

// The resolution list is the display's modes up to the desktop size, read once into a list the game
// keeps. The monitor's own size is added there when the display leaves it out.
static const Target ResolutionList = { 0xD3BA80, { 0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x48 } };
static const Target GrowModeList = { 0x6C3A50, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83 } };
static const Target FreeMemory = { 0x13DB9F0, { 0x48, 0x85, 0xC9, 0x74, 0x2E, 0x53, 0x48, 0x83 } };
static const DWORD ListMade = 0x1746A08;
static const DWORD DisplayModes = 0x5000AF8;
static const DWORD Graphics = 0x5265A30;
static const DWORD GraphicsReadModes = 1064;

// Applies the saved resolution, window mode and vsync. After the save files load it runs once more
// with the player's settings. The save keeps a check number made from the list, and when the list
// has changed the game goes back to 1920x1080 full screen.
static const Target ApplyDisplay = { 0xD46E30, { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48 } };
static const Target ApplyLoaded = { 0xD42230, { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48 } };
static const DWORD SavedListCheck = 0x66B9DC;
static const DWORD SavedResolution = 0x66B9E0;
static const DWORD SavedMode = 0x66B9E1;
static const DWORD SavedVSync = 0x66B9E9;

// Asks for the settings to be written to the save. It takes over the save files' current step, so
// it is only asked for while they have nothing to do.
static const Target SaveSettings = { 0xD47500, { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83 } };
static const DWORD Settings = 0x50008A0;
static const DWORD SaveStep = 0x2822190;
static const DWORD SavingAllowed = 0x28229A9;

struct GameList
{
    BYTE* data;
    int count;
    int capacity;
};

typedef __int64 (*ViewPointFn)(void* player, BYTE* view, int stereo);
typedef void (*SideBarsFn)(void* viewport);
typedef char (*ProjectionFn)(BYTE* player, void* viewport, int stereo, BYTE* out);
typedef void (*MenuLayoutFn)(void* layers, float* size, void* viewport, void* players);
typedef void* (*TitleIntroFn)(BYTE* title, char starting);
typedef __int64 (*StepStartFn)(BYTE* step);
typedef BYTE (*FillRectFn)(float* at, float* size, float depth, int colour, int a5, int a6, unsigned int layer, char a8, int a9, __int64 a10);
typedef __int64 (*ResolutionChangeFn)(unsigned int width, unsigned int height, __int64 mode, __int64 spare);
typedef void (*AddToScreenFn)(BYTE* widget, void* player, int order);
typedef __int64 (*CutsceneBarsFn)(BYTE* widget, __int64 show);
typedef void* (*ResolutionListFn)(BYTE* settings, GameList* sizes, GameList* names);
typedef __int64 (*ApplyFn)(BYTE* settings);

static BYTE* g_base;
static ViewPointFn g_viewPoint;
static SideBarsFn g_sideBars;
static ProjectionFn g_projection;
static MenuLayoutFn g_menuLayout;
static volatile DWORD g_layoutThread;
static volatile float g_uiAspect;
static TitleIntroFn g_titleIntro;
static StepStartFn g_saveWarning;
static bool g_skipIntro;
static CutsceneBarsFn g_cutsceneBars;
static AddToScreenFn g_addToScreen;
static ResolutionChangeFn g_resolutionChange;
static FillRectFn g_fillRect;
static ResolutionListFn g_resolutionList;
static ApplyFn g_applyDisplay;
static ApplyFn g_applyLoaded;
static bool g_loading;
static volatile bool g_saveNative;
static bool g_installed;
static char g_iniPath[MAX_PATH];
static char g_logPath[MAX_PATH];

static volatile HWND g_window;
static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;

static void Log(const char* format, ...)
{
    FILE* file = nullptr;
    if (fopen_s(&file, g_logPath, "a") != 0)
    {
        return;
    }

    // Seconds since the game started.
    static const ULONGLONG started = GetTickCount64();
    fprintf(file, "[%6.1f] ", (GetTickCount64() - started) / 1000.0);

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}


static void SaveNativeResolution();
static void CheckAspectKey();
static bool Narrower();

static bool IsA(BYTE* object, const Target& getClass)
{
    if (object == nullptr) return false;
    BYTE* wanted = ((BYTE* (*)())(g_base + getClass.rva))();
    for (BYTE* kind = *(BYTE**)(object + ObjectClass); kind != nullptr; kind = *(BYTE**)(kind + ClassParent))
    {
        if (kind == wanted) return true;
    }

    return false;
}

static void FitBattleHud()
{
    BYTE* world = *(BYTE**)(g_base + World);
    BYTE* state = world != nullptr ? *(BYTE**)(world + WorldGameState) : nullptr;
    if (!IsA(state, BattleStateClass)) return;

    BYTE* actor = *(BYTE**)(state + BattleTopHud);
    BYTE* root = actor != nullptr ? *(BYTE**)(actor + ActorRoot) : nullptr;
    if (root == nullptr) return;

    LONG windowWidth = g_windowWidth;
    LONG windowHeight = g_windowHeight;
    if (windowHeight <= 0) return;

    BYTE** parts = *(BYTE***)(root + PartChildren);
    int count = *(int*)(root + PartChildren + 8);
    for (int i = 0; i < count; i++)
    {
        BYTE* part = parts[i];
        if (!IsA(part, WidgetPartClass)) continue;

        int* drawSize = (int*)(part + WidgetDrawSize);
        if (drawSize[0] <= 0 || drawSize[1] <= 0) continue;

        // The game makes it 16:9. Whichever side has not been stretched yet gives that size back.
        float baseWidth = (float)drawSize[0];
        if (drawSize[1] * 16.0f / 9.0f < baseWidth) baseWidth = drawSize[1] * 16.0f / 9.0f;
        float screen = (float)windowWidth / (float)windowHeight;
        int width = (int)(baseWidth + 0.5f);
        int height = (int)(baseWidth / screen + 0.5f);
        if (screen > 16.0f / 9.0f)
        {
            height = (int)(baseWidth * 9.0f / 16.0f + 0.5f);
            width = (int)(height * screen + 0.5f);
        }

        if (drawSize[0] == width && drawSize[1] == height) continue;

        float size[2] = { (float)width, (float)height };
        ((void (*)(BYTE*, unsigned __int64))(g_base + SetDrawSize.rva))(part, *(unsigned __int64*)size);
    }
}

static void FitFade()
{
    BYTE* instance = *(BYTE**)(g_base + GameInstance);
    BYTE* fade = instance != nullptr ? *(BYTE**)(instance + InstanceFade) : nullptr;
    LONG windowWidth = g_windowWidth;
    LONG windowHeight = g_windowHeight;
    if (fade == nullptr || windowHeight <= 0) return;

    float shape = g_uiAspect;
    float stretch = shape > 0 ? ((float)windowWidth / (float)windowHeight) / shape : 1.0f;
    if (stretch < 1.0f) stretch = 1.0f;

    float* scale = (float*)(fade + WidgetScale);
    if (fabsf(scale[0] - stretch) < 0.001f && scale[1] == 1.0f) return;

    float wanted[2] = { stretch, 1.0f };
    ((void (*)(BYTE*, unsigned __int64))(g_base + SetWidgetScale.rva))(fade, *(unsigned __int64*)wanted);
}

// Moves one part of the fight HUD, on top of whatever the game itself has it moved by.
static void MoveBy(BYTE* widget, float right, float down)
{
    struct Moved { BYTE* widget; float game[2]; float set[2]; };
    static Moved moved[64];
    static int count;
    Moved* entry = nullptr;
    for (int i = 0; i < count; i++)
    {
        if (moved[i].widget == widget) entry = &moved[i];
    }

    float* offset = (float*)(widget + WidgetOffset);
    if (entry == nullptr)
    {
        if (right == 0 && down == 0) return;
        if (count == 64) count = 0;
        entry = &moved[count++];
        *entry = { widget, { offset[0], offset[1] }, { offset[0], offset[1] } };
    }

    float by[2] = { right, down };
    bool changed = false;
    for (int axis = 0; axis < 2; axis++)
    {
        if (fabsf(offset[axis] - entry->set[axis]) > 0.01f) entry->game[axis] = offset[axis];
        entry->set[axis] = entry->game[axis] + by[axis];
        if (fabsf(offset[axis] - entry->set[axis]) >= 0.01f) changed = true;
    }

    if (!changed) return;
    ((void (*)(BYTE*, unsigned __int64))(g_base + SetWidgetOffset.rva))(widget, *(unsigned __int64*)entry->set);
}

// The top of the fight HUD sits in boxes hung from the middle of the screen, so on a taller
// window they drop. They go back up to the top; what in them is meant for the middle of the
// screen, such as the big call-outs and the combo counter, stays where it was. On a wider UI
// Aspect each player's health bar and call-outs go out to their own side.
static void FitTopHud(BYTE* top, float down, float spare, BYTE* canvasSlot)
{
    BYTE* tree = top != nullptr ? *(BYTE**)(top + UserWidgetTree) : nullptr;
    BYTE* root = tree != nullptr ? *(BYTE**)(tree + TreeRoot) : nullptr;
    if (root == nullptr) return;

    float up = down / 2;
    BYTE** slots = *(BYTE***)(root + PanelSlots);
    int count = *(int*)(root + PanelSlots + 8);
    for (int i = 0; i < count; i++)
    {
        float* layout = (float*)(slots[i] + SlotLayout);
        BYTE* box = *(BYTE**)(slots[i] + SlotContent);
        if (box == nullptr || *(BYTE**)(slots[i] + ObjectClass) != canvasSlot) continue;
        if (layout[5] != 0.5f || layout[7] != 0.5f || layout[1] > -540) continue;

        MoveBy(box, 0, -up);
        float boxTop = 1080 + layout[1] - layout[9] * layout[3];
        BYTE** parts = *(BYTE***)(box + PanelSlots);
        int partCount = *(int*)(box + PanelSlots + 8);
        for (int j = 0; j < partCount; j++)
        {
            float* part = (float*)(parts[j] + SlotLayout);
            BYTE* widget = *(BYTE**)(parts[j] + SlotContent);
            if (widget == nullptr || *(BYTE**)(parts[j] + ObjectClass) != canvasSlot) continue;

            float partTop = boxTop + part[5] * layout[3] + part[1] - part[9] * part[3];
            float side = (part[4] - 0.5f) * layout[2] + part[0] - part[8] * part[2] + part[2] / 2;
            float right = 0;
            if (part[4] == part[6] && fabsf(side) > layout[2] / 10) right = side > 0 ? spare / 2 : -spare / 2;
            MoveBy(widget, right, partTop >= 540 ? up : 0);
        }
    }
}

static void FitBottomHud()
{
    BYTE* world = *(BYTE**)(g_base + World);
    BYTE* state = world != nullptr ? *(BYTE**)(world + WorldGameState) : nullptr;
    if (!IsA(state, BattleStateClass)) return;

    BYTE* bottom = *(BYTE**)(state + BattleBottomHud);
    LONG windowWidth = g_windowWidth;
    LONG windowHeight = g_windowHeight;
    if (bottom == nullptr || windowWidth <= 0 || windowHeight <= 0) return;

    // The HUD is laid out 3840 wide on a narrower window, so the extra height is what is left
    // below 2160. On a UI Aspect wider than 16:9 it is laid out 2160 high, so the extra width is
    // what is left past 3840. Only touched when one of those is so, or to put things back after.
    static bool wasMoved;
    bool narrower = Narrower();
    float screen = (float)windowWidth / (float)windowHeight;
    float shape = g_uiAspect > 0 && g_uiAspect < screen ? g_uiAspect : screen;
    float spare = shape > (16.0f / 9.0f) * 1.005f ? 2160.0f * shape - 3840.0f : 0;
    if (!narrower && spare == 0 && !wasMoved) return;
    wasMoved = narrower || spare > 0;
    float down = narrower ? 3840.0f * (float)windowHeight / (float)windowWidth - 2160.0f : 0;

    BYTE* tree = *(BYTE**)(bottom + UserWidgetTree);
    BYTE* root = tree != nullptr ? *(BYTE**)(tree + TreeRoot) : nullptr;
    if (root == nullptr) return;

    // The gauges and the bottom texts are in 16:9 boxes hung from the top left of the screen. What
    // they keep at the bottom half of their box goes down to the bottom of the window, and out to
    // its side: the right-hand parts go to the right edge, the middle ones to the middle.
    BYTE** slots = *(BYTE***)(root + PanelSlots);
    int count = *(int*)(root + PanelSlots + 8);
    BYTE* canvasSlot = count > 0 ? *(BYTE**)(slots[0] + ObjectClass) : nullptr;
    for (int i = 0; i < count; i++)
    {
        float* layout = (float*)(slots[i] + SlotLayout);
        if (*(BYTE**)(slots[i] + ObjectClass) != canvasSlot) continue;
        if (layout[4] != 0 || layout[5] != 0 || layout[6] != 0 || layout[7] != 0 || layout[3] < 1000) continue;

        float boxWidth = layout[2];
        float boxHeight = layout[3];
        BYTE* box = *(BYTE**)(slots[i] + SlotContent);
        if (box == nullptr || *(int*)(box + PanelSlots + 8) <= 0) continue;

        // A box with a single part that is not on a canvas holds its canvas one level down.
        BYTE* firstSlot = **(BYTE***)(box + PanelSlots);
        if (*(int*)(box + PanelSlots + 8) == 1 && *(BYTE**)(firstSlot + ObjectClass) != canvasSlot)
        {
            box = *(BYTE**)(firstSlot + SlotContent);
            if (box == nullptr) continue;
        }

        BYTE** parts = *(BYTE***)(box + PanelSlots);
        int partCount = *(int*)(box + PanelSlots + 8);
        for (int j = 0; j < partCount; j++)
        {
            float* part = (float*)(parts[j] + SlotLayout);
            BYTE* widget = *(BYTE**)(parts[j] + SlotContent);
            if (widget == nullptr || *(BYTE**)(parts[j] + ObjectClass) != canvasSlot) continue;
            if (part[5] < 0.5f || part[5] * boxHeight + part[1] < boxHeight / 2) continue;

            float middle = part[4] * boxWidth + part[0] - part[8] * part[2] + part[2] / 2;
            float right = 0;
            if (part[4] != part[6] || fabsf(middle - boxWidth / 2) <= boxWidth / 10) right = spare / 2;
            else if (middle > boxWidth / 2) right = spare;
            MoveBy(widget, right, down);
        }
    }

    FitTopHud(*(BYTE**)(state + BattleTopWidget), down, spare, canvasSlot);
}

// How much wider than 16:9 the window is, 1 for 16:9 or narrower.
static float Wider()
{
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    if (height <= 0) return 1.0f;

    float wider = ((float)width / (float)height) / (16.0f / 9.0f);
    return wider > 1.0f ? wider : 1.0f;
}

// True when the window is narrower than 16:9, such as 16:10.
static bool Narrower()
{
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    return height > 0 && (float)width / (float)height < (16.0f / 9.0f) * 0.995f;
}

// The game holds every camera to 16:9 and the engine adds bars at the sides. On a wider screen the
// hold is let go and the picture gets the angle that keeps the 16:9 height, showing more at the sides.
// On a narrower screen the hold is let go too, so it keeps the 16:9 width and shows more above and below.
static __int64 ViewPointHook(void* player, BYTE* view, int stereo)
{
    __int64 result = g_viewPoint(player, view, stereo);
    SaveNativeResolution();
    CheckAspectKey();
    FitBattleHud();
    FitBottomHud();
    FitFade();

    float wider = Wider();
    if (wider <= 1.005f)
    {
        if (Narrower()) view[ViewHeldToShape] &= ~1;
        return result;
    }

    view[ViewHeldToShape] &= ~1;
    if (view[ViewIsFlat] != 0)
    {
        *(float*)(view + ViewFlatWidth) *= wider;
        return result;
    }

    const float radians = 3.14159265f / 180.0f;
    float* fov = (float*)(view + ViewAngle);
    *fov = 2.0f * atanf(tanf(*fov * radians / 2.0f) * wider) / radians;
    return result;
}

// On a wider or narrower screen the picture now fills the window, so the game's own bars stay off.
static void SideBarsHook(void* viewport)
{
    if (Wider() > 1.005f || Narrower()) return;

    g_sideBars(viewport);
}

// Menus and HUD are kept to the UI Aspect shape in the middle of the window.
static void MenuLayoutHook(void* layers, float* size, void* viewport, void* players)
{
    g_layoutThread = GetCurrentThreadId();
    g_menuLayout(layers, size, viewport, players);
    g_layoutThread = 0;
}

static char ProjectionHook(BYTE* player, void* viewport, int stereo, BYTE* out)
{
    char result = g_projection(player, viewport, stereo, out);
    float shape = g_uiAspect;
    if (!result || shape <= 0 || g_layoutThread != GetCurrentThreadId()) return result;

    int* rect = (int*)(out + MenuRect);
    int width = rect[2] - rect[0];
    int height = rect[3] - rect[1];
    int narrower = (int)(height * shape + 0.5f);
    if (height <= 0 || narrower >= width) return result;

    rect[0] += (width - narrower) / 2;
    rect[2] = rect[0] + narrower;
    return result;
}

// A fill over the whole 1280x720 screen is stretched out to the window's sides.
static BYTE FillRectHook(float* at, float* size, float depth, int colour, int a5, int a6, unsigned int layer, char a8, int a9, __int64 a10)
{
    float wider = Wider();
    if (wider > 1.005f && at[0] == 0 && at[1] == 0 && size[0] == 1280 && size[1] == 720)
    {
        float wideAt[2] = { -640.0f * (wider - 1.0f), 0 };
        float wideSize[2] = { 1280.0f * wider, 720 };
        return g_fillRect(wideAt, wideSize, depth, colour, a5, a6, layer, a8, a9, a10);
    }

    return g_fillRect(at, size, depth, colour, a5, a6, layer, a8, a9, a10);
}

// On a wider or narrower screen the cutscene picture fills the window, so the bars stay off.
static __int64 CutsceneBarsHook(BYTE* widget, __int64 show)
{
    if ((BYTE)show != 0 && (Wider() > 1.005f || Narrower()))
    {
        Log("Hid the cutscene bars");
        show = 0;
    }

    return g_cutsceneBars(widget, show);
}

// Stretches the black bands of the names screen to the sides of a wider window. Everything
// else on it stays in the middle 16:9.
static void AddToScreenHook(BYTE* widget, void* player, int order)
{
    g_addToScreen(widget, player, order);
    float wider = Wider();
    if (wider <= 1.005f || !IsA(widget, VersusClass)) return;

    BYTE* tree = *(BYTE**)(widget + UserWidgetTree);
    BYTE* panel = tree != nullptr ? *(BYTE**)(tree + TreeRoot) : nullptr;
    for (int depth = 0; depth < 4 && panel != nullptr && *(int*)(panel + PanelSlots + 8) == 1; depth++)
    {
        panel = *(BYTE**)(**(BYTE***)(panel + PanelSlots) + SlotContent);
    }

    if (panel == nullptr) return;

    int stretched = 0;
    BYTE** slots = *(BYTE***)(panel + PanelSlots);
    int count = *(int*)(panel + PanelSlots + 8);
    for (int i = 0; i < count; i++)
    {
        float* layout = (float*)(slots[i] + SlotLayout);
        if (layout[2] != 3840 || layout[3] >= 1000 || layout[4] != 0.5f || layout[6] != 0.5f) continue;

        float offsets[4] = { layout[0], layout[1], 3840 * wider, layout[3] };
        ((void (*)(BYTE*, float*))(g_base + SetSlotOffsets.rva))(slots[i], offsets);
        stretched++;
    }

    if (stretched > 0) Log("Stretched the black bands on the names screen");
}

// Fullscreen is always borderless, never exclusive fullscreen.
static __int64 ResolutionChangeHook(unsigned int width, unsigned int height, __int64 mode, __int64 spare)
{
    if ((int)mode == 0)
    {
        Log("Game asked for %ux%u fullscreen, using borderless", width, height);
        mode = 1;
    }

    return g_resolutionChange(width, height, mode, spare);
}

static void ReadUiAspect()
{
#ifndef UI_ASPECT_SETTING
    g_uiAspect = 16.0f / 9.0f;
    return;
#endif
    char text[32] = {};
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA("Display", "UIAspect", "16:9", text, sizeof(text), g_iniPath);
    g_uiAspect = sscanf_s(text, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;
    Log("UI aspect: %s", g_uiAspect > 0 ? text : "Auto");
}

// Steps UI Aspect to the next shape the screen can show, back round to Auto, and saves it.
static void StepUiAspect()
{
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    if (height <= 0) return;

    const char* const names[] = { "16:9", "21:9", "32:9" };
    const float shapes[] = { 16.0f / 9, 21.0f / 9, 32.0f / 9 };
    float screen = (float)width / height;
    float current = g_uiAspect;
    const char* next = "Auto";
    for (int i = 0; i < 3; i++)
    {
        if (shapes[i] > current + 0.01f && shapes[i] < screen - 0.01f)
        {
            next = names[i];
            break;
        }
    }

    WritePrivateProfileStringA("Display", "UIAspect", next, g_iniPath);
    ReadUiAspect();
}

// Ctrl+F10 steps UI Aspect. U, used by the other fixes, is this game's confirm and Punch key.
static void CheckAspectKey()
{
#ifndef UI_ASPECT_SETTING
    return;
#endif
    static bool wasDown;
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 && (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
    bool pressed = down && !wasDown;
    wasDown = down;
    if (pressed) StepUiAspect();
}

static void* TitleIntroHook(BYTE* title, char starting)
{
    BYTE* instance = *(BYTE**)(g_base + GameInstance);
    if (starting && g_skipIntro && instance != nullptr && instance[IntroShown] == 0)
    {
        instance[IntroShown] = 1;
        Log("Skipped the notice and logos");
    }

    return g_titleIntro(title, starting);
}

static __int64 SaveWarningHook(BYTE* step)
{
    if (!g_skipIntro) return g_saveWarning(step);

    __int64 result = ((StepStartFn)(g_base + StepStart.rva))(step);
    *(float*)(step + SaveWarningWaited) = 6.0f;
    Log("Skipped the save warning");
    return result;
}

// The main monitor's size.
static void MonitorSize(int* width, int* height)
{
    MONITORINFO info = { sizeof(info) };
    GetMonitorInfoA(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &info);
    *width = info.rcMonitor.right - info.rcMonitor.left;
    *height = info.rcMonitor.bottom - info.rcMonitor.top;
}

static void* ResolutionListHook(BYTE* settings, GameList* sizes, GameList* names)
{
    GameList* modes = (GameList*)(g_base + DisplayModes);
    BYTE* graphics = *(BYTE**)(g_base + Graphics);
    if (sizes->count <= 0 && ((GameList*)(settings + ListMade))->count <= 0 && modes->count <= 0 && graphics != nullptr)
    {
        // Reads the display's modes the same way the game is about to, so the monitor's size can go on the end.
        (*(void (**)(BYTE*, GameList*, int))(*(BYTE**)graphics + GraphicsReadModes))(graphics, modes, 0);
        int width = 0;
        int height = 0;
        MonitorSize(&width, &height);
        bool listed = false;
        for (int i = 0; i < modes->count; i++)
        {
            int* mode = (int*)(modes->data + i * 12);
            listed |= mode[0] == width && mode[1] == height;
        }

        if (modes->count > 0 && !listed && width > 0 && height > 0)
        {
            int last = modes->count++;
            if (modes->count > modes->capacity) ((void (*)(GameList*))(g_base + GrowModeList.rva))(modes);
            int* mode = (int*)(modes->data + last * 12);
            mode[0] = width;
            mode[1] = height;
            mode[2] = 60;
            Log("Added %dx%d to the resolution list", width, height);
        }
    }

    return g_resolutionList(settings, sizes, names);
}

static __int64 ApplyLoadedHook(BYTE* settings)
{
    g_loading = true;
    __int64 result = g_applyLoaded(settings);
    g_loading = false;
    return result;
}

// The first time the player's settings load, the resolution is set to the monitor's size.
static __int64 ApplyDisplayHook(BYTE* settings)
{
    if (!g_loading || settings == nullptr) return g_applyDisplay(settings);

    GameList sizes = {};
    GameList names = {};
    ResolutionListHook(settings, &sizes, &names);
    int check = sizes.count;
    for (int i = 0; i < sizes.count; i++)
    {
        int* size = (int*)(sizes.data + i * 12);
        check += size[0] + size[1];
    }

    int saved = (signed char)settings[SavedResolution];
    bool sameList = *(int*)(settings + SavedListCheck) == check;
    if (sameList && saved >= 0 && saved < sizes.count)
    {
        int* size = (int*)(sizes.data + saved * 12);
        Log("Saved resolution %dx%d, mode %d", size[0], size[1], settings[SavedMode]);
    }

    int width = 0;
    int height = 0;
    MonitorSize(&width, &height);
    if (GetPrivateProfileIntA("Internal", "NativeResolutionSet", 0, g_iniPath) == 0)
    {
        for (int i = 0; i < sizes.count; i++)
        {
            int* size = (int*)(sizes.data + i * 12);
            if (size[0] != width || size[1] != height) continue;

            *(int*)(settings + SavedListCheck) = check;
            settings[SavedResolution] = (BYTE)i;
            if (!sameList)
            {
                settings[SavedMode] = 0;
                settings[SavedVSync] = 0;
            }

            g_saveNative = true;
            Log("First launch, resolution set to %dx%d", width, height);
            break;
        }
    }

    auto free = (void (*)(void*))(g_base + FreeMemory.rva);
    for (int i = 0; i < names.count; i++)
    {
        free(*(void**)(names.data + i * 16));
    }

    free(names.data);
    free(sizes.data);
    return g_applyDisplay(settings);
}

// Saves the first-launch resolution once the save files are free.
static void SaveNativeResolution()
{
    if (!g_saveNative) return;

    BYTE* settings = *(BYTE**)(g_base + Settings);
    if (settings == nullptr || *(void**)(settings + SaveStep) != nullptr || settings[SavingAllowed] == 0) return;

    g_saveNative = false;
    ((BYTE (*)(BYTE*))(g_base + SaveSettings.rva))(settings);
    WritePrivateProfileStringA("Internal", "NativeResolutionSet", "1", g_iniPath);
    Log("Saved the first-launch resolution");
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

// Keeps the window size for the camera.
static DWORD WINAPI WatchWindow(LPVOID)
{
    FILETIME saved = {};
    for (;;)
    {
        // UI Aspect applies as soon as the ini is saved.
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info) && CompareFileTime(&info.ftLastWriteTime, &saved) != 0)
        {
            if (saved.dwLowDateTime != 0 || saved.dwHighDateTime != 0) ReadUiAspect();
            saved = info.ftLastWriteTime;
        }

        HWND window = g_window;
        if (window == nullptr || !IsWindow(window))
        {
            window = nullptr;
            EnumWindows(&FindGameWindow, (LPARAM)&window);
            g_window = window;
        }

        RECT client = {};
        if (window != nullptr && GetClientRect(window, &client))
        {
            g_windowWidth = client.right;
            g_windowHeight = client.bottom;
        }

        Sleep(250);
    }
}

static bool StartsAsExpected(const Target& target)
{
    return memcmp(g_base + target.rva, target.start, sizeof(target.start)) == 0;
}

static bool CodeIsReadable()
{
    return StartsAsExpected(ViewPoint) && StartsAsExpected(SideBars)
        && StartsAsExpected(Projection) && StartsAsExpected(MenuLayout) && StartsAsExpected(TitleIntro) && StartsAsExpected(SaveWarning) && StartsAsExpected(StepStart)
        && StartsAsExpected(BattleStateClass) && StartsAsExpected(WidgetPartClass) && StartsAsExpected(SetDrawSize)
        && StartsAsExpected(ResolutionList) && StartsAsExpected(GrowModeList) && StartsAsExpected(FreeMemory)
        && StartsAsExpected(ApplyDisplay) && StartsAsExpected(ApplyLoaded) && StartsAsExpected(SaveSettings) && StartsAsExpected(CutsceneBars) && StartsAsExpected(SetWidgetScale) && StartsAsExpected(SetWidgetOffset) && StartsAsExpected(ColourFill)
        && StartsAsExpected(AddToScreen) && StartsAsExpected(ResolutionChange) && StartsAsExpected(VersusClass) && StartsAsExpected(SetSlotOffsets);
}

template <typename T>
static bool Hook(const Target& target, T replacement, T* original)
{
    void* address = g_base + target.rva;
    return MH_CreateHook(address, (void*)replacement, (void**)original) == MH_OK && MH_EnableHook(address) == MH_OK;
}

static void InstallGameHooks()
{
    g_installed = true;
    bool hooked = Hook(ViewPoint, &ViewPointHook, &g_viewPoint) && Hook(SideBars, &SideBarsHook, &g_sideBars)
        && Hook(Projection, &ProjectionHook, &g_projection) && Hook(MenuLayout, &MenuLayoutHook, &g_menuLayout)
        && Hook(TitleIntro, &TitleIntroHook, &g_titleIntro) && Hook(SaveWarning, &SaveWarningHook, &g_saveWarning)
        && Hook(ResolutionList, &ResolutionListHook, &g_resolutionList) && Hook(ApplyDisplay, &ApplyDisplayHook, &g_applyDisplay)
        && Hook(ApplyLoaded, &ApplyLoadedHook, &g_applyLoaded) && Hook(CutsceneBars, &CutsceneBarsHook, &g_cutsceneBars)
        && Hook(ColourFill, &FillRectHook, &g_fillRect) && Hook(AddToScreen, &AddToScreenHook, &g_addToScreen)
        && Hook(ResolutionChange, &ResolutionChangeHook, &g_resolutionChange);
    Log("Game code hooks: %s", hooked ? "on" : "could not be set up");
    if (!hooked) return;

    CreateThread(nullptr, 0, &WatchWindow, nullptr, 0, nullptr);
}

// Steam's wrapper unpacks the game's code as it starts. The first call for the time with the code
// readable is the moment to change it.
typedef void (WINAPI* GetTimeFn)(LPFILETIME time);
static GetTimeFn g_getTime;

static void WINAPI GetTimeHook(LPFILETIME time)
{
    if (!g_installed && CodeIsReadable())
    {
        InstallGameHooks();
    }

    g_getTime(time);
}

static void Install(HMODULE self)
{
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\GuiltyGearStrive.Ultrawide.ini", folder);
    sprintf_s(g_logPath, "%s\\GuiltyGearStrive.Ultrawide.log", folder);
    DeleteFileA(g_logPath);

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    if (MH_Initialize() != MH_OK)
    {
        Log("Could not start, nothing changed");
        return;
    }

    ReadUiAspect();
    g_skipIntro = GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0;
    Log("Skip intro: %s", g_skipIntro ? "on" : "off");


    // Already readable when the exe has no Steam wrapper.
    if (CodeIsReadable())
    {
        InstallGameHooks();
        return;
    }

    void* getTime = (void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetSystemTimeAsFileTime");
    if (getTime == nullptr || MH_CreateHook(getTime, (void*)&GetTimeHook, (void**)&g_getTime) != MH_OK || MH_EnableHook(getTime) != MH_OK)
    {
        Log("Could not wait for the game's code, nothing changed");
        return;
    }

    Log("Waiting for the game's code");
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        // The small GGST.exe in the game's top folder only starts this one.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(strrchr(exe, '\\') + 1, "GGST-Win64-Shipping.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
