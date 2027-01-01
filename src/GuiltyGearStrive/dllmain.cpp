#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "minhook/include/MinHook.h"

#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"
#include "../Native/NativeMidHook.h"
#include "WalkArea.h"

#define FIX_VERSION "0.1.2"

// Unreal emits the same getter for thousands of classes. Match the class name
// loaded into RDX as well as the instructions leading to it.
static const char ClassGetter[] =
    "4C 8B DC 48 81 EC 88 00 00 00 48 8B 05 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? 33 C9 "
    "48 8D 05 ? ? ? ? 49 89 4B F0 4C 8D 0D ? ? ? ? 88 4C 24 70 4C 8D 05 ? ? ? ? 49 89 43 E0 48 8D 15 ? ? ? ?";

// Hands the engine the camera's view to build the picture from.
static Target ViewPoint = { "ViewPoint", "4C 8B DC 49 89 5B 20 55 56 57 48 81 EC 70 06 00 00" };
// Where that view keeps its angle, its width when it has no perspective, the switch
// that holds it to that shape with bars at the sides, and whether it has perspective.
static const DWORD ViewAngle = 0x18;
static const DWORD ViewFlatWidth = 0x20;
static const DWORD ViewHeldToShape = 0x30;
static const DWORD ViewIsFlat = 0x34;

// Puts black bars over whatever lies outside the game's 1280x720 shape, every frame.
static Target SideBars = { "SideBars", "48 89 5C 24 20 55 48 8B EC 48 83 EC 60 48 8B D9" };

// Works out where on the window the picture goes. The menus and HUD are placed in its second
// rectangle, the one held to the camera's shape, each frame by the layout code below.
static Target Projection = { "Projection", "40 55 56 57 41 54 41 56 41 57 48 8D AC 24 78 F8 FF FF" };
static Target MenuLayout = { "MenuLayout", "48 8B C4 4C 89 48 20 48 89 50 10 55 56 41 54 41 57" };
static const DWORD MenuRect = 0xA0;

// The top of the battle HUD is a 16:9 widget that the game stretches over the whole picture.
// Given the window's shape instead, it keeps its proportions: in the middle 16:9 on a wider
// window, and at the top on a narrower one.
static BYTE* World;
static const DWORD WorldGameState = 0x130;
static const DWORD BattleTopHud = 0xB58;
static const DWORD ActorRoot = 0x130;
static const DWORD PartChildren = 0xE0;
static DWORD WidgetDrawSize;
static const DWORD ObjectClass = 0x10;
static const DWORD ClassParent = 0x40;
static Target BattleStateClass = { "BattleStateClass", ClassGetter, false, nullptr, 0, L"REDGameState_Battle", 0x40 };
static Target WidgetPartClass = { "WidgetPartClass", ClassGetter, false, nullptr, 0, L"WidgetComponent", 0x40 };
static Target SetDrawSize = { "SetDrawSize", "48 89 54 24 08 F3 0F 2C 54 24 08 F3 0F 2C 44 24 0C 3B 91 ? ? ? ? 75 ? 3B 81 ? ? ? ?" };

// The game's fade to and from black sits with the menus, so 16:9 would leave the sides of the
// window uncovered. It is stretched sideways to cover the whole window.
static Target SetWidgetScale = { "SetWidgetScale", "48 89 91 98 00 00 00 E9 ? ? ? ? CC CC CC CC" };
static const DWORD InstanceFade = 0x768;
static const DWORD WidgetScale = 0x98;

// The gauges along the bottom of a fight are laid out from the top of a 16:9 screen. On a
// window narrower than 16:9 they are moved down so they sit at the bottom edge.
static Target SetWidgetOffset = { "SetWidgetOffset", "48 89 91 90 00 00 00 E9 ? ? ? ? CC CC CC CC" };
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
static Target AddToScreen = { "AddToScreen", "40 55 53 56 57 41 56 41 57 48 8D AC 24 E8 FB FF FF" };
static Target VersusClass = { "VersusClass", ClassGetter, false, nullptr, 0, L"REDWidgetVSInfo", 0x40 };
static Target MainMenuClass = { "main menu", ClassGetter, false, nullptr, 0, L"REDWidgetMainMenu_LayoutBase", 0x40 };
static Target MenuArtClass = { "main menu artwork", ClassGetter, false, nullptr, 0, L"REDWidgetMainMenuS3_BG", 0x40 };
static Target CanvasClass = { "canvas panel", ClassGetter, false, nullptr, 0, L"CanvasPanel", 0x40 };
static Target SetClipping = { "widget clipping", "48 89 5C 24 08 57 48 83 EC 30 0F B6 FA 88 91 C2 00 00 00 48 8D 54 24 20 E8 ? ? ? ?" };
static Target SetSlotOffsets = { "SetSlotOffsets", "48 83 EC 58 0F 10 02 0F 11 41 38 48 8B 49 68 48 85 C9 74 ? 33 C0 C6 44 24 30 01" };

// Every change of resolution or window mode goes through here. Window mode 0 is exclusive
// fullscreen, 1 borderless, 2 windowed.
static Target ResolutionChange = { "ResolutionChange", "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 4C 89 74 24 20 55 48 8B EC 48 83 EC 50 33 FF 48 8D 35 ? ? ? ?" };

static Target ColourFill = { "ColourFill", "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B D9 0F 29 74 24 20 48 8D 0D ? ? ? ?" };

// Shows or hides the black bars above and below the picture in cutscenes.
static Target CutsceneBars = { "CutsceneBars", "48 8B 89 60 02 00 00 48 85 C9 74 ? 48 8B 01 02 D2" };

// The title screen's step that shows its notice picture, then hands over to the logos. Both are
// passed over when the game instance has its "already shown" switch set, as on a return to the title.
static Target TitleIntro = { "TitleIntro", "40 53 48 83 EC 30 48 8B D9 84 D2 74 ? C7 81 80 12 00 00 00 00 00 00 48 8B 05 ? ? ? ? 80 B8 ? ? ? ? 00" };
static BYTE* GameInstance;
static DWORD IntroShown;

// At start-up, the step that loads the save files opens the "do not shut down" warning and then
// waits 5 seconds before loading anything. The plain start of a step is what runs instead.
static Target SaveWarning = { "SaveWarning", "40 53 48 83 EC 40 48 8B D9 E8 ? ? ? ? 48 8D 4C 24 20 E8 ? ? ? ? 80 4C 24 2D 01 48 8D 15 ? ? ? ? 33 C0", false, nullptr, 0, L"SAVEDATA_DO_NOT_SHUT_DOWN_STEAM", 0x20 };
static Target StepStart = { "StepStart", "33 C0 C7 41 30 FF FF FF FF 48 89 41 38 48 89 41 28 C3" };
static const DWORD SaveWarningWaited = 0x68;

// The resolution list is the display's modes up to the desktop size, read once into a list the game
// keeps. The monitor's own size is added there when the display leaves it out.
static Target ResolutionList = { "ResolutionList", "48 8B C4 4C 89 40 18 48 89 50 10 55 53 41 55 41 56 48 8D 68 ? 48 81 EC ? ? ? ? 83 7A 08 00 4D 8B F0 4C 8B EA 48 8B D9 0F 8F ? ? ? ? 83 B9 ? ? ? ? 00" };
// The array grower has identical copies. Follow the call that appends a 12-byte mode.
static Target GrowCall = { "grow display modes", "E8 ? ? ? ? 48 8B 05 ? ? ? ? 48 8D 0C 5B F2 0F 10 44 24 20 F2 0F 11 04 88 89 7C 88 08" };
static BYTE* GrowModeList;
static Target FreeMemory = { "FreeMemory", "48 85 C9 74 ? 53 48 83 EC 20 48 8B D9 48 8B 0D ? ? ? ?" };
static DWORD ListMade;
static BYTE* DisplayModes;
static BYTE* Graphics;
static DWORD GraphicsReadModes;

// Applies the saved resolution, window mode and vsync. After the save files load it runs once more
// with the player's settings. The save keeps a check number made from the list, and when the list
// has changed the game goes back to 1920x1080 full screen.
static Target ApplyDisplay = { "ApplyDisplay", "48 8B C4 48 89 58 10 48 89 68 18 48 89 70 20 57 41 56 41 57 48 83 EC 40" };
static Target ApplyLoaded = { "ApplyLoaded", "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D 68 A1 48 81 EC A0 00 00 00 0F 29 70 C8 48 8B 05 ? ? ? ?" };
static DWORD SavedListCheck;
static DWORD SavedResolution;
static DWORD SavedMode;
static DWORD SavedVSync;

// Asks for the settings to be written to the save. It takes over the save files' current step, so
// it is only asked for while they have nothing to do.
// Adjacent save categories share this body. Keep the settings flag low byte to distinguish them.
static Target SaveSettings = { "SaveSettings", "48 89 5C 24 10 57 48 83 EC 20 0F B6 B9 A9 ? ? ? 48 8B D9 40 84 FF 74 ? 48 89 74 24 30 48 8D 35 ? ? ? ? 48 39 B1 ? ? ? ?" };
static BYTE* Settings;
static DWORD SaveStep;
static DWORD SavingAllowed;

static Target WorldUse = { "world", "48 8B 1D ? ? ? ? 48 85 DB 74 ? 41 B0 01 33 D2" };
static Target SettingsUse = { "settings", "48 8B 0D ? ? ? ? E8 ? ? ? ? B9 48 00 00 00" };
static Target ReadModes = { "display modes and graphics device", "48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8B 0D ? ? ? ? 48 8D 15 ? ? ? ? 45 33 C0 48 8B 01 FF 90 ? ? ? ?" };
static Target SavedFields = { "saved display settings", "44 89 87 ? ? ? ? 32 C0 88 97 ? ? ? ? C6 87 ? ? ? ? 00 C6 87 ? ? ? ? 00 EB ? 0F B6 87 ? ? ? ?" };

// Unreal's object lookup splits the index at bit 16 and uses 24 bytes per entry.
static Target ObjectLookup = { "object table", "48 8B 05 ? ? ? ? C1 F9 10 48 63 C9 48 8B 14 C8 4B 8D 0C 40 4C 8D 04 CA EB ? 4C 8B C6" };
static BYTE* ObjectTable;
static const DWORD ObjectIndex = 0x0C;
static const DWORD ObjectCount = 0x14;
static const DWORD ChunkCount = 0x1C;
static const DWORD ObjectEntrySize = 24;
static const DWORD ObjectEntryFlags = 8;

// The simulation copies the physical walls and camera edges to four stack
// locals in thousandths. Intercept only after all four stores, before the loop.
static Target WalkLimits = { "Movement limits",
    "41 69 86 34 01 00 00 E8 03 00 00 4D 8B E0 45 8B AF 30 03 00 00 89 84 24 80 00 00 00 "
    "41 69 86 38 01 00 00 E8 03 00 00 89 44 24 78 41 69 86 20 01 00 00 E8 03 00 00 89 44 24 58 "
    "41 69 86 24 01 00 00 E8 03 00 00 45 8B F0 89 44 24 50 41 8B C5 C1 E8 02 24 01 41 C1 ED 06 89 44 24 70" };
static Target Training = { "Training entry",
    "48 8B 05 ? ? ? ? 48 8B F2 0F B6 88 F0 02 00 00 80 F9 08 74 06 88 88 F2 02 00 00 C6 80 F0 02 00 00 08" };
static Target Route = { "Training routes",
    "88 83 F1 02 00 00 B9 20 00 00 00 84 C0 74 1C 3C 01 74 11 76 1B 3C 03 76 0B 3C 04 75 13 "
    "B9 0C 00 00 00 EB 0C B9 08 00 00 00 EB 05 B9 03 00 00 00 0F B6 83 F0 02 00 00 3B C1 74 06 88 83 F2 02 00 00" };
static Target NetworkBattle = { "Network battle",
    "48 83 EC 28 48 8B 0D ? ? ? ? E8 ? ? ? ? 83 F8 16 0F 94 C0 48 83 C4 28 C3" };
static Target BattleFlags = { "Battle network flags",
    "E8 ? ? ? ? 88 87 24 0F 00 00 84 C0 74 16 E8 ? ? ? ? 84 C0 74 0D E8 ? ? ? ? 84 C0 75 04 B0 01 EB 02 32 C0 88 87 25 0F 00 00" };
static Target Standby = { "Lobby and ranked standby",
    "48 8B 05 ? ? ? ? 48 8B 88 28 0B 00 00 48 8B 89 98 01 00 00 E8 ? ? ? ? 48 8B 0D ? ? ? ? 84 C0 75 10 "
    "48 8B 81 38 0C 00 00 80 B8 FC 06 00 00 00 74 05" };
static Target RoomWaiting = { "Matching room standby", "0F B6 81 B6 00 00 00 C3" };
static Target LobbyTraining = { "Lobby training entry",
    "48 8B 05 ? ? ? ? 48 8D 4C 24 20 48 8B 90 28 0B 00 00 C6 82 1A 02 00 00 01 E8 ? ? ? ? "
    "48 8D 4C 24 20 C7 44 24 28 04 00 00 00 C7 84 24 D8 00 00 00 08 00 00 00" };
static Target ReplayGuide = { "Replay guide",
    "49 89 9D 20 12 00 00 48 85 DB 74 19 48 8B CB E8 ? ? ? ? 49 8B 8D 20 12 00 00 BA C8 00 00 00" };
static Target TeamMode = { "Team tutorial",
    "48 8B 05 ? ? ? ? 48 85 C0 74 15 80 B8 F0 02 00 00 1D 75 0C F6 80 AF 06 00 00 04 74 03 B0 01 C3" };

static char g_iniPath[MAX_PATH];
static volatile HWND g_window;
static BYTE* modeOwner;

static bool IsA(BYTE* object, const Target& getClass);
static bool WaitingForMatch(BYTE* game);
static WalkArea::Session ReadSession(BYTE* game, BYTE* state);

#include "Interpolation.h"
#include "Console.h"

namespace Panels
{
    extern Target Names, ShowLoading;
    static void Opened(BYTE* widget);
}

static Target* const Targets[] = {
    &ViewPoint, &SideBars, &Projection, &MenuLayout, &BattleStateClass,
    &WidgetPartClass, &SetDrawSize, &SetWidgetScale, &SetWidgetOffset, &AddToScreen,
    &VersusClass, &SetSlotOffsets, &ResolutionChange, &ColourFill, &CutsceneBars,
    &TitleIntro, &SaveWarning, &StepStart, &ResolutionList, &GrowCall,
    &FreeMemory, &ApplyDisplay, &ApplyLoaded, &SaveSettings, &WorldUse,
    &SettingsUse, &ReadModes, &SavedFields, &MainMenuClass, &MenuArtClass, &CanvasClass, &SetClipping, &ObjectLookup,
    &WalkLimits, &Training, &Route, &NetworkBattle, &BattleFlags, &Standby, &RoomWaiting,
    &LobbyTraining, &ReplayGuide, &TeamMode,
    &Interpolation::Pace, &Interpolation::Limit, &Interpolation::FrameTime, &Interpolation::FrameNumber, &Interpolation::Update,
    &Interpolation::Drawing, &Interpolation::Redraw, &Interpolation::WorldClock, &Interpolation::SendAll,
    &Interpolation::SendPart, &Interpolation::DrawMatrix, &Interpolation::MovePart, &Interpolation::Bones,
    &Interpolation::DrawQueue, &Interpolation::Menus, &Interpolation::Present, &Interpolation::PrimitiveClass, &Interpolation::SkinnedClass,
    &Interpolation::Particles::SpritePacket, &Interpolation::Particles::MeshPacket, &Interpolation::Particles::CardPacket,
    &Interpolation::Particles::Copied, &Interpolation::Particles::Steps, &Interpolation::Particles::Cleared,
    &Interpolation::Particles::Extended, &Interpolation::Particles::Orbited,
    &Interpolation::Particles::RibbonPacket, &Interpolation::Particles::Linked,
    &Interpolation::Particles::EffectClass,
    &Console::Create, &Console::ConsoleClass, &Console::WindowClass,
    &Panels::Names, &Panels::ShowLoading
};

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

static ViewPointFn g_viewPoint;
static SideBarsFn g_sideBars;
static ProjectionFn g_projection;
static MenuLayoutFn g_menuLayout;
static volatile DWORD g_layoutThread;
static constexpr float MenuAspect = 16.0f / 9.0f;
static TitleIntroFn g_titleIntro;
static StepStartFn g_saveWarning;
static CutsceneBarsFn g_cutsceneBars;
static AddToScreenFn g_addToScreen;
static ResolutionChangeFn g_resolutionChange;
static FillRectFn g_fillRect;
static ResolutionListFn g_resolutionList;
static ApplyFn g_applyDisplay;
static ApplyFn g_applyLoaded;
static bool g_loading;
static volatile bool g_saveNative;

static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;

static void SaveNativeResolution();

static bool Narrower();

static bool IsA(BYTE* object, const Target& getClass)
{
    if (object == nullptr) return false;
    BYTE* wanted = ((BYTE* (*)())(getClass.at))();
    for (BYTE* kind = *(BYTE**)(object + ObjectClass); kind != nullptr; kind = *(BYTE**)(kind + ClassParent))
    {
        if (kind == wanted) return true;
    }

    return false;
}

static void FitBattleHud()
{
    BYTE* world = *(BYTE**)(World);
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
        ((void (*)(BYTE*, unsigned __int64))(SetDrawSize.at))(part, *(unsigned __int64*)size);
    }
}

static void FitFade()
{
    BYTE* instance = *(BYTE**)(GameInstance);
    BYTE* fade = instance != nullptr ? *(BYTE**)(instance + InstanceFade) : nullptr;
    LONG windowWidth = g_windowWidth;
    LONG windowHeight = g_windowHeight;
    if (fade == nullptr || windowHeight <= 0) return;

    float wider = ((float)windowWidth / (float)windowHeight) / MenuAspect;
    // Slightly past the edge, since the 16:9 area is rounded to whole pixels.
    const float spare = 1.005f;
    float wanted[2] = { wider > spare ? wider * spare : 1.0f, wider < 1.0f / spare ? spare / wider : 1.0f };

    float* scale = (float*)(fade + WidgetScale);
    if (fabsf(scale[0] - wanted[0]) < 0.001f && fabsf(scale[1] - wanted[1]) < 0.001f) return;

    ((void (*)(BYTE*, unsigned __int64))(SetWidgetScale.at))(fade, *(unsigned __int64*)wanted);
}

// The top of the fight HUD is not added to the screen like a menu, so it is picked up here.
static void FitCornerBands()
{
    BYTE* world = *(BYTE**)(World);
    BYTE* state = world != nullptr ? *(BYTE**)(world + WorldGameState) : nullptr;
    if (!IsA(state, BattleStateClass)) return;

    static BYTE* fitted;
    static int fittedIndex;
    BYTE* top = *(BYTE**)(state + BattleTopWidget);
    if (top == nullptr || g_windowHeight <= 0) return;
    if (top == fitted && *(int*)(top + ObjectIndex) == fittedIndex) return;

    fitted = top;
    fittedIndex = *(int*)(top + ObjectIndex);
    Panels::Opened(top);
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
    ((void (*)(BYTE*, unsigned __int64))(SetWidgetOffset.at))(widget, *(unsigned __int64*)entry->set);
}

// The top of the fight HUD sits in boxes hung from the middle of the screen, so on a taller
// window they drop. They go back up to the top; what in them is meant for the middle of the
// screen, such as the big call-outs and the combo counter, stays where it was.
static void FitTopHud(BYTE* top, float down, BYTE* canvasSlot)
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
            MoveBy(widget, 0, partTop >= 540 ? up : 0);
        }
    }
}

static void FitBottomHud()
{
    BYTE* world = *(BYTE**)(World);
    BYTE* state = world != nullptr ? *(BYTE**)(world + WorldGameState) : nullptr;
    if (!IsA(state, BattleStateClass)) return;

    BYTE* bottom = *(BYTE**)(state + BattleBottomHud);
    LONG windowWidth = g_windowWidth;
    LONG windowHeight = g_windowHeight;
    if (bottom == nullptr || windowWidth <= 0 || windowHeight <= 0) return;

    // On taller windows the HUD is 3840 units wide. Move the gauges by the extra height.
    static bool wasMoved;
    bool narrower = Narrower();
    if (!narrower && !wasMoved) return;
    wasMoved = narrower;
    float down = narrower ? 3840.0f * (float)windowHeight / (float)windowWidth - 2160.0f : 0;

    BYTE* tree = *(BYTE**)(bottom + UserWidgetTree);
    BYTE* root = tree != nullptr ? *(BYTE**)(tree + TreeRoot) : nullptr;
    if (root == nullptr) return;

    // The gauges and the bottom texts are in 16:9 boxes hung from the top left of the screen. What
    // they keep at the bottom half of their box goes down to the bottom of the window.
    BYTE** slots = *(BYTE***)(root + PanelSlots);
    int count = *(int*)(root + PanelSlots + 8);
    BYTE* canvasSlot = count > 0 ? *(BYTE**)(slots[0] + ObjectClass) : nullptr;
    for (int i = 0; i < count; i++)
    {
        float* layout = (float*)(slots[i] + SlotLayout);
        if (*(BYTE**)(slots[i] + ObjectClass) != canvasSlot) continue;
        if (layout[4] != 0 || layout[5] != 0 || layout[6] != 0 || layout[7] != 0 || layout[3] < 1000) continue;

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

            MoveBy(widget, 0, down);
        }
    }

    FitTopHud(*(BYTE**)(state + BattleTopWidget), down, canvasSlot);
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
    Interpolation::BlendView(view);
    Console::Update((BYTE*)player);

    FitBattleHud();
    FitCornerBands();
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
    static float lastAngle, lastWidth;
    float original = *fov;
    *fov = 2.0f * atanf(tanf(*fov * radians / 2.0f) * wider) / radians;
    if (lastAngle != original || lastWidth != wider)
    {
        Log("Camera %.3f to %.3f at %ldx%ld", original, *fov, g_windowWidth, g_windowHeight);
        lastAngle = original;
        lastWidth = wider;
    }
    return result;
}

// On a wider or narrower screen the picture now fills the window, so the game's own bars stay off.
static void SideBarsHook(void* viewport)
{
    if (Wider() > 1.005f || Narrower()) return;

    g_sideBars(viewport);
}

struct MenuHandle
{
    BYTE* widget;
    int index;
};
static MenuHandle g_menuArt, g_movie, g_backdrop;
static constexpr BYTE ClipToBoundsWithoutIntersecting = 2;
static constexpr BYTE ClipToBoundsAlways = 3;

// Only the illustration can lose its outer edges. Keep all menu items at
// their original size, and leave the art alone outside 16:10 to 16:9.
static void FitMenuArt(BYTE* art)
{
    LONG width = g_windowWidth, height = g_windowHeight;
    if (width <= 0 || height <= 0) return;
    float aspect = (float)width / height;
    float scale = aspect >= 1.599f && aspect < MenuAspect ? MenuAspect / aspect : 1.0f;
    float factors[] = { scale, scale };
    ((void (*)(BYTE*, unsigned __int64))(SetWidgetScale.at))(art, *(unsigned __int64*)factors);
    ((void (*)(BYTE*, BYTE))(SetClipping.at))(art, ClipToBoundsWithoutIntersecting);

    // The pictures drift and are wider than 16:9, so a wider window would show their ends. The panel
    // that holds them only cuts them off there when told to do it always.
    BYTE* tree = *(BYTE**)(art + UserWidgetTree);
    BYTE* root = tree ? *(BYTE**)(tree + TreeRoot) : nullptr;
    BYTE** slots = IsA(root, CanvasClass) ? *(BYTE***)(root + PanelSlots) : nullptr;
    BYTE* pictures = slots && *(int*)(root + PanelSlots + 8) > 0 && slots[0] ? *(BYTE**)(slots[0] + SlotContent) : nullptr;
    if (IsA(pictures, CanvasClass))
    {
        ((void (*)(BYTE*, BYTE))(SetClipping.at))(pictures, aspect > MenuAspect * 1.005f ? ClipToBoundsAlways : 1);
    }
    else Log("Main menu pictures not found");
    Log("Main menu artwork scale %.3f at %ldx%ld", scale, width, height);
}

// Character select plays a movie behind a blur. It is enlarged to cover a wider window, which the
// blur hides. Other movies keep their own size.
static void FitBackdrop(BYTE* movie)
{
    float wider = Wider();
    float scale[] = { wider, wider };
    ((void (*)(BYTE*, unsigned __int64))(SetWidgetScale.at))(movie, *(unsigned __int64*)scale);
    Log("Character select movie scale %.3f at %ldx%ld", wider, g_windowWidth, g_windowHeight);
}

static BYTE* FindMenuArt(BYTE* panel, int depth)
{
    if (!IsA(panel, CanvasClass)) return nullptr;
    BYTE** slots = *(BYTE***)(panel + PanelSlots);
    int count = *(int*)(panel + PanelSlots + 8);
    if (!slots || count > 128) return nullptr;
    for (int i = 0; i < count; ++i)
    {
        BYTE* child = slots[i] ? *(BYTE**)(slots[i] + SlotContent) : nullptr;
        if (IsA(child, MenuArtClass)) return child;
        if (depth > 0)
        {
            if (BYTE* art = FindMenuArt(child, depth - 1)) return art;
        }
    }
    return nullptr;
}

// Resizing an open menu does not add it to the screen again. Look it up on
// the game thread before using it, since a change of scene can destroy it.
static bool StillThere(const MenuHandle& menu)
{
    BYTE** chunks = *(BYTE***)ObjectTable;
    int index = menu.index;
    int chunk = index >> 16;
    if (chunks && index >= 0 && index < *(int*)(ObjectTable + ObjectCount) &&
        chunk < *(int*)(ObjectTable + ChunkCount) && chunks[chunk])
    {
        BYTE* item = chunks[chunk] + (index & 0xFFFF) * ObjectEntrySize;
        BYTE* object = *(BYTE**)item;
        const DWORD unreachableOrPendingKill = 0x60000000;
        return object == menu.widget && !(*(DWORD*)(item + ObjectEntryFlags) & unreachableOrPendingKill);
    }
    return false;
}

static void ResizeBackdrop()
{
    if (!g_backdrop.widget) return;
    if (StillThere(g_backdrop)) FitBackdrop(g_backdrop.widget);
    else g_backdrop = {};
}

static void ResizeMenu(MenuHandle& menu, const Target& type, void (*fit)(BYTE*))
{
    if (!menu.widget) return;
    if (StillThere(menu) && IsA(menu.widget, type))
    {
        fit(menu.widget);
        return;
    }
    menu = {};
}

#include "Panels.h"

// Menus and HUD are kept to the 16:9 shape in the middle of the window.
static void MenuLayoutHook(void* layers, float* size, void* viewport, void* players)
{
    static LONG width, height;
    if (width != g_windowWidth || height != g_windowHeight)
    {
        width = g_windowWidth;
        height = g_windowHeight;
        ResizeMenu(g_menuArt, MenuArtClass, FitMenuArt);
        Panels::Resized();
        ResizeBackdrop();
    }
    g_layoutThread = GetCurrentThreadId();
    g_menuLayout(layers, size, viewport, players);
    g_layoutThread = 0;
}

static char ProjectionHook(BYTE* player, void* viewport, int stereo, BYTE* out)
{
    char result = g_projection(player, viewport, stereo, out);
    if (!result || g_layoutThread != GetCurrentThreadId()) return result;

    int* rect = (int*)(out + MenuRect);
    int width = rect[2] - rect[0];
    int height = rect[3] - rect[1];
    int narrower = (int)(height * MenuAspect + 0.5f);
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

// Also stretches the black bands of any names screen Panels.h does not list to the sides of a wider
// window. Everything else on it stays in the middle 16:9.
static void AddToScreenHook(BYTE* widget, void* player, int order)
{
    g_addToScreen(widget, player, order);
    Panels::Opened(widget);
    if (Panels::NameBlocks && Panels::Is(widget, "BP_MovieWidget_C"))
    {
        g_movie = { widget, *(int*)(widget + ObjectIndex) };
        return;
    }
    if (Panels::NameBlocks && Panels::Is(widget, "3D_CSelect_Layout_C"))
    {
        g_backdrop = g_movie;
        if (!g_movie.widget || !StillThere(g_movie)) Log("Character select movie not found");
        ResizeBackdrop();
        return;
    }
    if (IsA(widget, MainMenuClass))
    {
        BYTE* tree = *(BYTE**)(widget + UserWidgetTree);
        BYTE* art = tree ? FindMenuArt(*(BYTE**)(tree + TreeRoot), 1) : nullptr;
        if (art)
        {
            g_menuArt = { art, *(int*)(art + ObjectIndex) };
            FitMenuArt(art);
        }
        else Log("Main menu artwork not found");
        return;
    }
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
        ((void (*)(BYTE*, float*))(SetSlotOffsets.at))(slots[i], offsets);
        stretched++;
    }

    if (stretched > 0) Log("Stretched the black bands on the names screen");
}

// Fullscreen is always borderless, never exclusive fullscreen.
static __int64 ResolutionChangeHook(unsigned int width, unsigned int height, __int64 mode, __int64 spare)
{
    Log("Display request %ux%u, mode %d", width, height, (int)mode);
    if ((int)mode == 0)
    {
        Log("Game asked for %ux%u fullscreen, using borderless", width, height);
        mode = 1;
    }

    return g_resolutionChange(width, height, mode, spare);
}

static void* TitleIntroHook(BYTE* title, char starting)
{
    BYTE* instance = *(BYTE**)(GameInstance);
    if (starting && instance != nullptr && instance[IntroShown] == 0)
    {
        instance[IntroShown] = 1;
        Log("Skipped the notice and logos");
    }

    return g_titleIntro(title, starting);
}

static __int64 SaveWarningHook(BYTE* step)
{
    __int64 result = ((StepStartFn)(StepStart.at))(step);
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
    GameList* modes = (GameList*)(DisplayModes);
    BYTE* graphics = *(BYTE**)(Graphics);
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

        Log("Monitor %dx%d, %d display modes, monitor size %s", width, height, modes->count, listed ? "listed" : "missing");
        if (modes->count > 0 && !listed && width > 0 && height > 0)
        {
            int last = modes->count++;
            if (modes->count > modes->capacity) ((void (*)(GameList*))(GrowModeList))(modes);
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
        // The game reads its saved resolution index as a signed byte.
        for (int i = 0; i < sizes.count && i <= 127; i++)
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

    auto free = (void (*)(void*))(FreeMemory.at);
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

    BYTE* settings = *(BYTE**)(Settings);
    if (settings == nullptr || *(void**)(settings + SaveStep) != nullptr || settings[SavingAllowed] == 0) return;

    g_saveNative = false;
    ((BYTE (*)(BYTE*))(SaveSettings.at))(settings);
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
static NativeMidHook walkHook;
static volatile LONG walkPercent;

static void ReadWalkSettings()
{
    char enabled[16], value[16];
    GetPrivateProfileStringA("General", "WideWalkArea", "0", enabled, sizeof(enabled), g_iniPath);
    GetPrivateProfileStringA("General", "WalkAreaPercent", "100", value, sizeof(value), g_iniPath);
    int percent = WalkArea::Percent(enabled, value);
    static int last = -1, lastEnabled = -1;
    int on = strcmp(enabled, "1") == 0;
    int requested = WalkArea::Percent("1", value);
    if (last == requested && lastEnabled == on) return;
    last = requested;
    lastEnabled = on;
    InterlockedExchange(&walkPercent, percent);
    Log("Experimental WideWalkArea=%d WalkAreaPercent=%d (offline battles only)", on, requested);
}

static bool WaitingForMatch(BYTE* game)
{
    // Check the same room and ranked flags as battle setup. A lobby can
    // request Training before the room reports that it is waiting.
    BYTE* lobby = *(BYTE**)(game + 0xb28);
    BYTE* room = lobby ? *(BYTE**)(lobby + 0x198) : nullptr;
    BYTE* ranked = *(BYTE**)(game + 0xc38);
    return !room || !ranked || lobby[0x21a] || room[0xb6] || ranked[0x6fc];
}

static WalkArea::Session ReadSession(BYTE* game, BYTE* state)
{
    return { game[0x2f0], game[0x2f2], game[0x2f1], (game[0x6af] & 4) != 0,
        *(DWORD*)(state + 0xf24) != 0, *(void**)(state + 0x1220) != nullptr, WaitingForMatch(game) };
}

static void AdjustWalk(safetyhook::Context& ctx)
{
    int percent = walkPercent;
    if (!percent) return;
    BYTE* world = *(BYTE**)World;
    BYTE* state = world ? *(BYTE**)(world + WorldGameState) : nullptr;
    BYTE* game = *(BYTE**)modeOwner;
    if (!game || !IsA(state, BattleStateClass) || *(uintptr_t*)(state + 0xc38) != ctx.r15) return;
    WalkArea::Session s = ReadSession(game, state);
    bool allowed = WalkArea::Offline(s);
    static int last = -1;
    int key = s.mode | (s.previous << 8) | (s.route << 16) | (s.team << 24)
        | (s.networkBattle << 25) | (s.replay << 26) | (s.standby << 27);
    if (key != last)
    {
        Log("WideWalkArea %s (mode %d from %d, route %d, team %d, network %d, replay %d, standby %d)",
            allowed ? "allowed" : "stock", s.mode, s.previous, s.route, s.team, s.networkBattle, s.replay, s.standby);
        last = key;
    }
    if (!allowed) return;
    auto stack = (BYTE*)ctx.rsp;
    int& left = *(int*)(stack + 0x58);
    int& right = *(int*)(stack + 0x50);
    WalkArea::Bounds walls{ *(int*)(stack + 0x80), *(int*)(stack + 0x78) };
    auto expanded = WalkArea::Expand({left, right}, walls, g_windowWidth, g_windowHeight, percent);
    left = expanded.left;
    right = expanded.right;
}

static void InstallWalk()
{
    modeOwner = AddressIn(Training, 3, sizeof(void*));
    if (!modeOwner || AddressIn(NetworkBattle, 7, sizeof(void*)) != modeOwner ||
        AddressIn(Standby, 3, sizeof(void*)) != modeOwner || AddressIn(Standby, 29, sizeof(void*)) != modeOwner ||
        AddressIn(LobbyTraining, 3, sizeof(void*)) != modeOwner || AddressIn(TeamMode, 3, sizeof(void*)) != modeOwner ||
        !CallsTarget(BattleFlags, 1, NetworkBattle) || !CallsTarget(Standby, 22, RoomWaiting))
    {
        modeOwner = nullptr;
        Log("WideWalkArea unavailable, keeping stock movement");
        return;
    }
    NativeMidChange limits{walkHook, WalkLimits, 76, AdjustWalk};
    InstallFeature("Experimental WideWalkArea", {Require(Training), Require(Route), Require(NetworkBattle),
        Require(BattleFlags), Require(Standby), Require(RoomWaiting), Require(LobbyTraining),
        Require(ReplayGuide), Require(TeamMode), limits.Change()});
}

static DWORD WINAPI WatchWindow(LPVOID)
{
    NativeDisplay::WindowMonitor monitor;
    LogGameAndSystem();
    LogWhatIsLoaded();
    for (;;)
    {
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
            if (g_windowWidth != client.right || g_windowHeight != client.bottom)
            {
                Log("Game window %ldx%ld", client.right, client.bottom);
            }
            g_windowWidth = client.right;
            g_windowHeight = client.bottom;
        }

        ReadWalkSettings();
        Interpolation::ReadSettings();
        Sleep(250);
    }
}

// Read the fields used by the matched instructions. Refuse a different layout
// when the paired reads and writes no longer agree.
static bool ResolveLayout()
{
    ObjectTable = AddressIn(ObjectLookup, 3);
    if (!ObjectTable) return false;
    World = AddressIn(WorldUse, 3);
    Settings = AddressIn(SettingsUse, 3);
    GameInstance = AddressIn(TitleIntro, 26);
    DisplayModes = AddressIn(ReadModes, 3);
    Graphics = AddressIn(ReadModes, 15);
    GrowModeList = AddressIn(GrowCall, 1);
    if (!World || !Settings || !GameInstance || !DisplayModes || !Graphics || !GrowModeList ||
        AddressIn(ReadModes, 22) != DisplayModes || !CallsTarget(SaveWarning, 10, StepStart)) return false;

    GraphicsReadModes = *(DWORD*)(ReadModes.at + 34);
    WidgetDrawSize = *(DWORD*)(SetDrawSize.at + 19);
    IntroShown = *(DWORD*)(TitleIntro.at + 32);
    ListMade = *(DWORD*)(ResolutionList.at + 49) - 8;
    SavingAllowed = *(DWORD*)(SaveSettings.at + 13);
    SaveStep = *(DWORD*)(SaveSettings.at + 40);
    SavedListCheck = *(DWORD*)(SavedFields.at + 3);
    SavedResolution = *(DWORD*)(SavedFields.at + 11);
    SavedMode = *(DWORD*)(SavedFields.at + 17);
    SavedVSync = *(DWORD*)(SavedFields.at + 24);
    Log("Display fields: list %X, check %X, resolution %X, mode %X, VSync %X, save step %X, allowed %X, graphics slot %X",
        ListMade, SavedListCheck, SavedResolution, SavedMode, SavedVSync, SaveStep, SavingAllowed, GraphicsReadModes);
    Log("Widget draw size at %X, intro flag at %X", WidgetDrawSize, IntroShown);
    return GraphicsReadModes >= 8 && GraphicsReadModes < 0x2000 && GraphicsReadModes % 8 == 0 &&
        WidgetDrawSize >= 0x100 && WidgetDrawSize < 0x1000 && WidgetDrawSize + 4 == *(DWORD*)(SetDrawSize.at + 27) &&
        IntroShown >= 0x100 && IntroShown < 0x2000 &&
        SavedListCheck >= 0x100 && SavedListCheck < 0x1000000 && SavedResolution == SavedListCheck + 4 &&
        SavedMode == SavedResolution + 1 && SavedMode == *(DWORD*)(SavedFields.at + 34) &&
        SavedVSync > SavedMode && SavedVSync - SavedMode < 32 &&
        ListMade > SavedVSync && ListMade < 0x2000000 && ListMade % 8 == 0 &&
        SaveStep > ListMade && SaveStep < 0x4000000 && SaveStep % 8 == 0 &&
        SavingAllowed > SaveStep && SavingAllowed - SaveStep < 0x1000;
}

static bool FindGameCode()
{
    FindTargets(Targets, _countof(Targets));
    if (!ViewPoint.matches && !ResolutionChange.matches && !SaveWarning.matches) return false;
    LogTargets(Targets, _countof(Targets));
    for (Target* target : Targets)
    {
        if (target == &WalkLimits) break;
        if (!Found(*target))
        {
            Log("Fix off: all targets must match exactly once");
            return true;
        }
    }

    if (!ResolveLayout())
    {
        Log("Fix off: unexpected game addresses or field layout");
        return true;
    }

    bool hooked = Hook(ViewPoint, &ViewPointHook, &g_viewPoint) && Hook(SideBars, &SideBarsHook, &g_sideBars)
        && Hook(Projection, &ProjectionHook, &g_projection) && Hook(MenuLayout, &MenuLayoutHook, &g_menuLayout)
        && Hook(TitleIntro, &TitleIntroHook, &g_titleIntro) && Hook(SaveWarning, &SaveWarningHook, &g_saveWarning)
        && Hook(ResolutionList, &ResolutionListHook, &g_resolutionList) && Hook(ApplyDisplay, &ApplyDisplayHook, &g_applyDisplay)
        && Hook(ApplyLoaded, &ApplyLoadedHook, &g_applyLoaded) && Hook(CutsceneBars, &CutsceneBarsHook, &g_cutsceneBars)
        && Hook(ColourFill, &FillRectHook, &g_fillRect) && Hook(AddToScreen, &AddToScreenHook, &g_addToScreen)
        && Hook(ResolutionChange, &ResolutionChangeHook, &g_resolutionChange);
    Log("Game code hooks: %s", hooked ? "on" : "could not be set up");
    if (hooked)
    {
        InstallWalk();
        Interpolation::Install();
        Console::Install();
        Panels::Install();
    }
    if (!hooked)
    {
        for (Target* target : Targets)
        {
            if (target == &WalkLimits) break;
            MH_STATUS status = MH_DisableHook(target->at);
            if (status != MH_ERROR_NOT_CREATED && status != MH_ERROR_DISABLED)
            {
                Log("Rollback of %s: %s", target->name, MH_StatusToString(status));
            }
        }
    }
    return true;
}

static void Install(HMODULE self)
{
    if (!StartLog(self)) return;
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\GuiltyGearStrive.Ultrawide.ini", folder);
    Log("GUILTY GEAR -STRIVE- ultrawide fix " FIX_VERSION ", release x64 build of " __DATE__);

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    if (MH_Initialize() != MH_OK)
    {
        Log("Could not start, nothing changed");
        return;
    }

    HANDLE watcher = CreateThread(nullptr, 0, &WatchWindow, nullptr, 0, nullptr);
    if (!watcher)
    {
        Log("Fix off: could not monitor the game window");
        return;
    }
    CloseHandle(watcher);
    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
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
