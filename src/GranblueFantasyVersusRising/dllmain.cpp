#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>

#define FIX_VERSION "0.1.0"

// Hands the engine the camera's view to build the picture from.
static Target ViewPoint = { "camera view", "4C 8B DC 53 55 56 57 48 81 EC 98 06 00 00 48 8B 05 ? ? ? ?" };
// Where that view keeps its angle, its width when it has no perspective, the switch
// that holds it to 16:9 with bars at the sides, and whether it has perspective.
static const DWORD ViewAngle = 0x18;
static const DWORD ViewFlatWidth = 0x20;
static const DWORD ViewHeldToShape = 0x30;
static const DWORD ViewIsFlat = 0x34;

// Puts black bars over whatever lies outside the game's 1280x720 shape, every frame.
static Target SideBars = { "side bars", "48 89 5C 24 20 55 48 8B EC 48 83 EC 60 48 8B D9 48 8B 89 E8 00 00 00" };

// Works out where on the window the picture goes. The menus and HUD are placed in its second
// rectangle, the one held to the camera's shape, each frame by the layout code below.
static Target Projection = { "picture area", "40 55 56 41 55 41 56 41 57 48 8D AC 24 60 F8 FF FF 48 81 EC A0 08 00 00" };
static Target MenuLayout = { "menu layout", "48 8B C4 48 89 50 10 56 41 55 41 57 48 81 EC D0 01 00 00" };
static const DWORD MenuRect = 0xA0;

// Fills a rectangle of the game's 1280x720 screen with a colour.
static Target ColourFill = { "colour fill", "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B D9 0F 29 74 24 20 48 8D 0D ? ? ? ? 41 8B F1" };

// Shows or hides the black bars above and below the picture in cutscenes.
static Target CutsceneBars = { "cutscene bars", "48 8B 89 98 02 00 00 48 85 C9 74 ? 48 8B 01 02 D2 FE C2" };

// Every change of resolution or window mode goes through here. Window mode 0 is exclusive
// fullscreen, 1 borderless, 2 windowed.
static Target ResolutionChange = { "resolution change", "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 4C 89 74 24 20 55 48 8B EC 48 83 EC 50 33 FF" };

// The resolution list is the display's modes up to the desktop size, read once into a list the
// game keeps.
static Target ResolutionList = { "resolution list", "48 8B C4 4C 89 40 18 48 89 50 10 48 89 48 08 55 41 54" };
static Target ReadModes = { "display modes", "48 8B 0D ? ? ? ? 48 8D 15 ? ? ? ? 45 33 C0 48 8B 01 FF 90 28 04 00 00" };
static const DWORD ReadModesSlot = 0x428;
static Target GrowCall = { "display modes growth", "E8 ? ? ? ? 48 C1 E3 04 48 03 1D ? ? ? ? 4C 89 33 89 7B 08" };
static Target FreeMemory = { "free memory", "48 85 C9 74 ? 53 48 83 EC 20 48 8B D9 48 8B 0D ? ? ? ?" };
static BYTE* Graphics;
static BYTE* DisplayModes;
static BYTE* GrowModeList;

// Applies the saved resolution, window mode and vsync, once more after the save files load. The
// save keeps a check number made from the list. When it differs the game picks the last entry.
static Target ApplyDisplay = { "apply display settings", "48 8B C4 41 56 48 83 EC 60 48 89 58 10 4C 8D 40 C8 33 DB" };
static Target ApplyLoaded = { "apply loaded settings", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B D9 0F 29 74 24 20 48 8D 91 80 CE 00 00" };
static Target SavedFields = { "saved display settings", "39 9F ? ? ? ? 74 ? 41 8D 40 FF 89 9F ? ? ? ? 88 87 ? ? ? ? 66 C7 87 ? ? ? ? 00 00 40 84 F6" };
static DWORD SavedListCheck;
static DWORD SavedResolution;
static DWORD SavedMode;
static DWORD SavedVSync;

// Asks for the settings to be written to the save. It takes over the save files' current step, so
// it is only asked for while they have nothing to do. Other kinds of save share this code, so the
// low byte of the settings' own switch stays in the pattern.
static Target SaveSettings = { "save settings", "48 89 5C 24 10 57 48 83 EC 20 0F B6 B9 C9 ? ? ? 48 8B D9 40 84 FF 74 ? 48 89 74 24 30 48 8D 35 ? ? ? ? 48 39 B1 ? ? ? ?" };
static Target SettingsUse = { "settings", "48 8B 0D ? ? ? ? E8 ? ? ? ? B9 48 00 00 00 E8 ? ? ? ?" };
static BYTE* Settings;
static DWORD SaveStep;
static DWORD SavingAllowed;

// Start-up runs as numbered steps. Step 9 opens the auto save notice and moves to step 10, which
// waits for the notice to be closed. Closing it moves to step 11, which loads the save files.
static Target BootStep = { "start-up steps", "40 55 53 57 41 54 48 8D AC 24 B8 FE FF FF 48 81 EC 48 02 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 30 01 00 00" };
static Target NoticeCall = { "auto save notice", "48 89 44 24 28 48 8D 44 24 40 48 89 44 24 20 E8 ? ? ? ? 48 8B 4C 24 50 48 85 C9 74 ? E8 ? ? ? ? 48 8B 4C 24 40 48 85 C9 74 ? E8 ? ? ? ? 48 8B 4C 24 60 48 85 C9 74 ? E8 ? ? ? ? C6 87 29 06 00 00 0A" };
// The notice's own code has an identical copy, so it is followed from the call above.
static Target Popup = { "pop-up", "48 89 5C 24 18 55 56 57 41 54 41 55 41 56 41 57" };
static const DWORD NextBootStep = 0x629;
static const BYTE StepNotice = 9;
static const BYTE StepNoticeWait = 10;
static const BYTE StepLoadSaves = 11;

// The title screen picks its first part from one byte: 1 is the logos, 7 the title itself. The
// game uses 7 whenever it comes back to the title.
static Target TitleStart = { "title start", "83 B9 34 06 00 00 1E 7C ? 0F B6 05 ? ? ? ? 88 81 11 06 00 00" };
static const BYTE PartLogos = 1;
static const BYTE PartTitle = 7;
static BYTE* TitlePart;

// The top of the fight HUD is drawn on a flat panel that is stretched over the whole window. The
// panel is given a wider or taller drawing to stretch, with the 16:9 HUD in the middle of it.
// Unreal has one of these for every class. The class name it loads tells them apart.
static const char ClassGetter[] =
    "4C 8B DC 48 81 EC 88 00 00 00 48 8B 05 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? 33 C9 "
    "48 8D 05 ? ? ? ? 49 89 4B F0 4C 8D 0D ? ? ? ? 88 4C 24 70 4C 8D 05 ? ? ? ? 49 89 43 E0 48 8D 15 ? ? ? ?";
static Target BattleStateClass = { "fight class", ClassGetter, false, nullptr, 0, L"REDGameState_Battle", 0x40 };
static Target WidgetPartClass = { "HUD panel class", ClassGetter, false, nullptr, 0, L"WidgetComponent", 0x40 };
static Target SetDrawSize = { "HUD panel size", "48 89 54 24 08 F3 0F 2C 54 24 08 F3 0F 2C 44 24 0C 3B 91 98 04 00 00" };
static Target WorldUse = { "world", "48 8B 1D ? ? ? ? 48 85 DB 74 ? 41 B0 01 33 D2 48 8B CB" };
static BYTE* World;
static const DWORD WorldGameState = 0x120;
static const DWORD BattleTopHud = 0x740;
static const DWORD ActorRoot = 0x130;
static const DWORD PartChildren = 0xE0;
static const DWORD PartDrawSize = 0x498;
static const DWORD PartWidget = 0x580;
static const DWORD PartScale = 0x544;
static const DWORD ObjectClass = 0x10;
static const DWORD ClassParent = 0x40;

static Target SetWidgetOffset = { "widget offset", "48 89 91 90 00 00 00 E9 ? ? ? ? CC CC CC CC 89 91 24 01 00 00" };
static const DWORD WidgetOffset = 0x90;

// Every screen and panel the game opens goes through here. They are all laid out on 3840x2160, and
// the blur, dimming or fade behind one is a layer of exactly that size, so it ends with the menus.
static Target AddToScreen = { "open a screen", "40 55 53 57 41 57 48 8D AC 24 F8 FB FF FF 48 81 EC 08 05 00 00" };
static Target UserWidgetClass = { "screen class", ClassGetter, false, nullptr, 0, L"UserWidget", 0x40 };
static Target CanvasClass = { "canvas class", ClassGetter, false, nullptr, 0, L"CanvasPanel", 0x40 };
static Target CanvasSlotClass = { "canvas slot class", ClassGetter, false, nullptr, 0, L"CanvasPanelSlot", 0x40 };
static Target BlurClass = { "blur class", ClassGetter, false, nullptr, 0, L"BackgroundBlur", 0x40 };
static Target ImageClass = { "image class", ClassGetter, false, nullptr, 0, L"Image", 0x40 };
static Target SetWidgetScale = { "widget scale", "48 89 91 98 00 00 00 E9 ? ? ? ? CC CC CC CC 48 89 91 A0 00 00 00" };
static Target SetClipping = { "widget clipping", "48 89 5C 24 08 57 48 83 EC 30 0F B6 FA 88 91 C2 00 00 00" };
static const DWORD UserWidgetTree = 0x1E0;
static const DWORD TreeRoot = 0x28;
static const DWORD PanelSlots = 0x108;
static const DWORD SlotContent = 0x30;
static const DWORD SlotLayout = 0x38;
static const DWORD SlotSizedByContent = 0x60;
static const DWORD WidgetScale = 0x98;
static const DWORD WidgetClipping = 0xC2;
static const DWORD ImageSize = 0x110;
static const DWORD ImagePicture = 0x150;
static const DWORD WidgetVisibility = 0xC3;
static const BYTE Collapsed = 1;
static const BYTE Hidden = 2;
static const BYTE ShownNotClickable = 3;
static const BYTE ClipLikeParent = 0;
static const BYTE ClipToBounds = 1;
static const BYTE ClipToOwnSize = 2;
static constexpr float LayoutWidth = 3840;
static constexpr float LayoutHeight = 2160;

// The line of light behind the round call. It runs just past the edges of the 3840 wide canvas.
static constexpr float LightLineWidth = 4096;
static constexpr float LightLineHeight = 32;

// A blurred copy of the open menu's picture fills the window behind the menu. It is a screen of its
// own under all the game's, made with the engine's own calls: a picture, a blur and a dark layer.
static Target BorderClass = { "border class", ClassGetter, false, nullptr, 0, L"Border", 0x40 };
static Target WidgetTreeClass = { "widget tree class", ClassGetter, false, nullptr, 0, L"WidgetTree", 0x40 };
static Target PanelClass = { "panel class", ClassGetter, false, nullptr, 0, L"PanelWidget", 0x40 };
static Target MakeObject = { "make an object", "48 89 5C 24 10 57 48 83 EC 60 48 8B FA 48 8B D9 48 85 C9" };
static Target AddChild = { "add to a panel", "40 56 57 48 83 EC 68 48 8B F2 48 8B F9 48 85 D2 0F 84 ? ? ? ?" };
static const DWORD ObjectOwner = 0x20;
static const DWORD WidgetSlot = 0x28;
static const DWORD SlotPanel = 0x28;
static const DWORD ScreenOnShow = 0x248;
static const DWORD ImageBrush = 0x108;
static const DWORD ImageColour = 0x1A0;
static const DWORD BlurStrength = 0x134;
static const DWORD SetVisibilitySlot = 0x280;
static const DWORD SetBrushSlot = 0x2D0;
static constexpr float BackdropBlur = 40;
static constexpr float BackdropDark = 0.35f;
static const int BackdropLayer = -10;

// The picture behind each menu. One with a band is a plain page with a patterned band across it. It is
// carried on past its edges by mirrored copies instead of being blurred.
struct MenuArt
{
    const char* screen;
    const char* image;
    const char* band;
};
static const MenuArt MenuArts[] = {
    { "Allset_Title_C", "BG" },
    { "Allset_MainMenu_C", "ModeImage_Big" },
    { "Allset_BG_Sky_C", "Image_61" },
    { "Allset_Single_CharacterDescription_C", "BG", "Image_68" },
    { "Allset_VSinfo_C", "StageImage" },
    { "Allset_Story_Select_C", "Image_61" },
    { "Allset_Replay_Mode_01_C", "BG_1" },
    { "Allset_Gallery_C", "BG" },
    { "Allset_DigitalFigure_Menu_DioramaList_C", "BG1" }
};

// The character on a page like that, with the glow around it. The art stops at the page's bottom edge.
static const char* const PageFigure[] = { "Character_Image_Glow", "Character_Image" };

// The engine cuts everything off at the edges of the menus' 16:9 area, whatever a part asks for. With
// its ordinary cut-off instead, a cover can be let past the edge while all the rest still ends there.
static Target MenuEdge = { "menu edge", "41 C6 86 AD 00 00 00 03 E8 ? ? ? ? 48 8D 4C 24 70" };
static const DWORD MenuEdgeMode = 7;
static const BYTE CutAlways = 3;
static const BYTE CutNormally = 1;

// The engine's table of live objects, 65536 to a block. It tells whether a screen seen earlier still exists.
static Target ObjectLookup = { "object table", "48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 1C D1 8B 43 08 0F BA E0 1D 72 1E" };
static BYTE* ObjectTable;
static const DWORD ObjectIndex = 0x0C;
static const DWORD ObjectName = 0x18;
static const DWORD ObjectCount = 0x14;
static const DWORD ObjectEntrySize = 24;
static const DWORD ObjectEntryFlags = 8;
static const DWORD BeingDestroyed = 0x30000000;
static Target AppendName = { "name text", "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 20 8B 01 48 8B DA" };

static Target* const Targets[] = {
    &BattleStateClass, &WidgetPartClass, &SetDrawSize, &WorldUse, &SetWidgetOffset, &AddToScreen,
    &UserWidgetClass, &CanvasClass, &CanvasSlotClass, &BlurClass, &ImageClass, &SetWidgetScale,
    &SetClipping, &MenuEdge, &ObjectLookup, &AppendName, &BorderClass, &WidgetTreeClass, &PanelClass, &MakeObject, &AddChild,
    &ViewPoint, &SideBars, &Projection, &MenuLayout, &ColourFill, &CutsceneBars, &ResolutionChange,
    &ResolutionList, &ReadModes, &GrowCall, &FreeMemory, &ApplyDisplay, &ApplyLoaded, &SavedFields,
    &SaveSettings, &SettingsUse, &BootStep, &NoticeCall, &TitleStart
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
typedef BYTE (*FillRectFn)(float* at, float* size, float depth, int colour, int a5, int a6, unsigned int layer, char a8, int a9, __int64 a10);
typedef __int64 (*CutsceneBarsFn)(BYTE* widget, __int64 show);
typedef __int64 (*ResolutionChangeFn)(unsigned int width, unsigned int height, __int64 mode, __int64 spare);
typedef void* (*ResolutionListFn)(BYTE* settings, GameList* sizes, GameList* names);
typedef __int64 (*ApplyDisplayFn)(BYTE* settings, char onlyCheck);
typedef __int64 (*ApplyLoadedFn)(BYTE* settings);
typedef char (*BootStepFn)(BYTE* state);
typedef __int64 (*PopupFn)(void* owner, int a2, int a3, void* title, void* text, void* closed, char a7, void* a8);
typedef __int64 (*TitleStartFn)(BYTE* state);
typedef void (*AddToScreenFn)(BYTE* widget, void* player, int order);

static ViewPointFn g_viewPoint;
static SideBarsFn g_sideBars;
static ProjectionFn g_projection;
static MenuLayoutFn g_menuLayout;
static FillRectFn g_fillRect;
static CutsceneBarsFn g_cutsceneBars;
static ResolutionChangeFn g_resolutionChange;
static ResolutionListFn g_resolutionList;
static ApplyDisplayFn g_applyDisplay;
static ApplyLoadedFn g_applyLoaded;
static BootStepFn g_bootStep;
static PopupFn g_popup;
static TitleStartFn g_titleStart;
static AddToScreenFn g_addToScreen;
static bool g_fillBehind;

static constexpr float MenuAspect = 16.0f / 9.0f;
static char g_iniPath[MAX_PATH];
static bool g_skipIntro;
static volatile HWND g_window;
static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;
static volatile DWORD g_layoutThread;
static bool g_atNotice;
static bool g_loading;
static volatile bool g_saveNative;

static void ReadWindowSize()
{
    RECT client = {};
    HWND window = g_window;
    if (window == nullptr || !GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0) return;
    if (g_windowWidth == client.right && g_windowHeight == client.bottom) return;

    g_windowWidth = client.right;
    g_windowHeight = client.bottom;
    float aspect = (float)client.right / client.bottom;
    Log("Game window %ldx%ld, %.3f wide for each 1 high. %s", client.right, client.bottom, aspect,
        aspect > MenuAspect * 1.005f ? "Wider than 16:9: more shown at the sides" :
        aspect < MenuAspect * 0.995f ? "Narrower than 16:9: more shown above and below" : "16:9: picture left alone");
}

// How much wider than 16:9 the window is: 1 at 16:9, less than 1 when narrower.
static float Wider()
{
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    if (width <= 0 || height <= 0) return 1.0f;

    float wider = ((float)width / height) / MenuAspect;
    return fabsf(wider - 1.0f) <= 0.005f ? 1.0f : wider;
}

static void SaveNativeResolution();

static bool g_fitHud;

static bool IsA(BYTE* object, const Target& getClass)
{
    if (object == nullptr) return false;

    BYTE* wanted = ((BYTE* (*)())getClass.at)();
    for (BYTE* kind = *(BYTE**)(object + ObjectClass); kind != nullptr; kind = *(BYTE**)(kind + ClassParent))
    {
        if (kind == wanted) return true;
    }

    return false;
}

static void FitBattleHud()
{
    if (!g_fitHud || g_windowWidth <= 0) return;

    BYTE* world = *(BYTE**)World;
    BYTE* state = world != nullptr ? *(BYTE**)(world + WorldGameState) : nullptr;
    if (!IsA(state, BattleStateClass)) return;

    BYTE* actor = *(BYTE**)(state + BattleTopHud);
    BYTE* root = actor != nullptr ? *(BYTE**)(actor + ActorRoot) : nullptr;
    if (root == nullptr) return;

    // The game's own size for each panel, and the size it was last given here.
    struct Panel { BYTE* part; int game[2]; int set[2]; };
    static Panel panels[8];
    float wider = Wider();
    BYTE** parts = *(BYTE***)(root + PartChildren);
    int count = min(*(int*)(root + PartChildren + 8), (int)_countof(panels));
    for (int i = 0; i < count; i++)
    {
        BYTE* part = parts[i];
        if (!IsA(part, WidgetPartClass)) continue;

        int* now = (int*)(part + PartDrawSize);
        BYTE* hud = *(BYTE**)(part + PartWidget);
        if (now[0] <= 0 || now[1] <= 0 || hud == nullptr) continue;

        Panel& panel = panels[i];
        if (panel.part != part || now[0] != panel.set[0] || now[1] != panel.set[1])
        {
            panel = { part, { now[0], now[1] }, { now[0], now[1] } };
        }

        int width = (int)(panel.game[0] * max(wider, 1.0f) + 0.5f);
        int height = (int)(panel.game[1] / min(wider, 1.0f) + 0.5f);
        if (now[0] != width || now[1] != height)
        {
            Log("Fight HUD panel %d drawn at %dx%d instead of the game's %dx%d for a %ldx%ld window", i, width, height,
                panel.game[0], panel.game[1], g_windowWidth, g_windowHeight);
            float size[2] = { (float)width, (float)height };
            ((void (*)(BYTE*, unsigned __int64))SetDrawSize.at)(part, *(unsigned __int64*)size);
            panel.set[0] = now[0];
            panel.set[1] = now[1];
        }

        // The HUD hangs from the left of its panel and is drawn there at the panel's own scale.
        float scale = *(float*)(part + PartScale);
        if (scale <= 0) continue;

        float* offset = (float*)(hud + WidgetOffset);
        float moved[2] = { (width - panel.game[0]) / 2.0f / scale, offset[1] };
        if (fabsf(offset[0] - moved[0]) < 0.5f) continue;

        Log("Fight HUD panel %d moved across by %.0f instead of %.0f", i, moved[0], offset[0]);
        ((void (*)(BYTE*, unsigned __int64))SetWidgetOffset.at)(hud, *(unsigned __int64*)moved);
    }
}

static void NameOf(BYTE* object, char* text, int size)
{
    GameList name = {};
    ((void (*)(BYTE*, GameList*))AppendName.at)(object + ObjectName, &name);
    text[0] = 0;
    if (name.data == nullptr) return;

    WideCharToMultiByte(CP_UTF8, 0, (wchar_t*)name.data, -1, text, size, nullptr, nullptr);
    text[size - 1] = 0;
    ((void (*)(void*))FreeMemory.at)(name.data);
}

// A screen the game has opened, kept so its covers can follow the window's shape. Art is the picture
// behind it, for the menus that have one.
struct Screen
{
    BYTE* widget;
    int index;
    BYTE* art;
    BYTE* band;
    void* player;
    DWORD opened;
};
static Screen g_screens[256];

static bool IsAlive(const Screen& screen)
{
    if (screen.widget == nullptr || screen.index < 0 || screen.index >= *(int*)(ObjectTable + ObjectCount)) return false;

    BYTE* block = (*(BYTE***)ObjectTable)[screen.index >> 16];
    if (block == nullptr) return false;

    BYTE* entry = block + (screen.index & 0xFFFF) * ObjectEntrySize;
    return *(BYTE**)entry == screen.widget && (*(DWORD*)(entry + ObjectEntryFlags) & BeingDestroyed) == 0;
}

// Whether a part covers its whole 3840x2160 canvas, from its anchors, offsets and pivot.
static bool CoversCanvas(BYTE* slot, BYTE* part, bool image)
{
    const float* layout = (float*)(slot + SlotLayout);
    const float whole[2] = { LayoutWidth, LayoutHeight };
    for (int i = 0; i < 2; i++)
    {
        float from = layout[4 + i] * whole[i];
        float to = layout[6 + i] * whole[i];
        bool pinned = layout[4 + i] == layout[6 + i];
        float size = pinned ? layout[2 + i] : to - from - layout[i] - layout[2 + i];
        if (pinned && image && (slot[SlotSizedByContent] & 1) != 0) size = ((float*)(part + ImageSize))[i];
        float at = from + layout[i] - (pinned ? layout[8 + i] * size : 0);
        if (fabsf(at) > 8 || fabsf(size - whole[i]) > 8) return false;
    }

    return true;
}

static void StretchCover(BYTE* cover)
{
    float wider = Wider();
    const float wanted[2] = { max(wider, 1.0f), 1.0f / min(wider, 1.0f) };
    float* scale = (float*)(cover + WidgetScale);
    if (scale[0] != wanted[0] || scale[1] != wanted[1])
    {
        ((void (*)(BYTE*, unsigned __int64))SetWidgetScale.at)(cover, *(unsigned __int64*)wanted);
    }

    // Clipped to its own size, a cover is no longer cut off where the menus end.
    BYTE clipping = cover[WidgetClipping];
    BYTE clip = wider == 1.0f ? ClipLikeParent : ClipToOwnSize;
    if (clipping != clip && (clipping == ClipLikeParent || clipping == ClipToOwnSize)) ((void (*)(BYTE*, BYTE))SetClipping.at)(cover, clip);
}

// Round calls and knock-outs burst out past the 16:9 edges. Held to its own size, a picture is let past them.
static void LetPastEdge(BYTE* widget, int depth)
{
    if (widget == nullptr || depth > 16) return;

    if (IsA(widget, ImageClass))
    {
        if (widget[WidgetClipping] == ClipLikeParent) ((void (*)(BYTE*, BYTE))SetClipping.at)(widget, ClipToOwnSize);
        return;
    }

    if (!IsA(widget, PanelClass)) return;

    BYTE** slots = *(BYTE***)(widget + PanelSlots);
    int count = *(int*)(widget + PanelSlots + 8);
    for (int i = 0; i < count; i++)
    {
        if (slots[i] != nullptr) LetPastEdge(*(BYTE**)(slots[i] + SlotContent), depth + 1);
    }
}

// Stretches the blurs and plain colours that cover a whole screen. Pictures keep their shape, and so
// does a blur drawn over one.
static int StretchCovers(BYTE* widget, int depth)
{
    if (widget == nullptr || depth > 16) return 0;

    if (IsA(widget, UserWidgetClass))
    {
        BYTE* tree = *(BYTE**)(widget + UserWidgetTree);
        BYTE* root = tree != nullptr ? *(BYTE**)(tree + TreeRoot) : nullptr;
        char name[96] = "";
        if (depth == 0) NameOf(*(BYTE**)(widget + ObjectClass), name, sizeof(name));
        if (root != nullptr && strncmp(name, "BP_Wipe", 7) == 0)
        {
            // The black wipe between rounds slides across, so all of it is stretched, travel included.
            StretchCover(root);
            return 1;
        }

        if (strncmp(name, "BP_BattleUI", 11) == 0) LetPastEdge(root, 0);
        return StretchCovers(root, depth + 1);
    }

    BYTE** slots = *(BYTE***)(widget + PanelSlots);
    int count = *(int*)(widget + PanelSlots + 8);
    if (IsA(widget, BorderClass)) return count == 1 && slots[0] != nullptr ? StretchCovers(*(BYTE**)(slots[0] + SlotContent), depth + 1) : 0;
    if (!IsA(widget, CanvasClass)) return 0;

    bool picture = false;
    int stretched = 0;
    for (int pass = 0; pass < 2; pass++)
    {
        for (int i = 0; i < count; i++)
        {
            BYTE* slot = slots[i];
            BYTE* part = slot != nullptr ? *(BYTE**)(slot + SlotContent) : nullptr;
            if (part == nullptr || !IsA(slot, CanvasSlotClass)) continue;

            bool image = IsA(part, ImageClass);
            float* layout = (float*)(slot + SlotLayout);
            if (pass == 1 && image && layout[3] == LightLineHeight && layout[2] >= LightLineWidth)
            {
                // Read by the engine as the screen opens.
                layout[2] = LightLineWidth * max(Wider(), 1.0f);
                stretched++;
                continue;
            }

            if (!CoversCanvas(slot, part, image)) continue;

            if (pass == 0)
            {
                picture |= image && *(void**)(part + ImagePicture) != nullptr;
                continue;
            }

            // A plain colour has no picture and is 32x32, the size images start with, or the whole canvas.
            // Any other size is waiting for a picture.
            float* size = (float*)(part + ImageSize);
            bool colour = image && *(void**)(part + ImagePicture) == nullptr &&
                ((size[0] == 32 && size[1] == 32) || (size[0] == LayoutWidth && size[1] == LayoutHeight));
            bool blur = !picture && IsA(part, BlurClass);
            if (colour || blur)
            {
                StretchCover(part);
                stretched++;
            }
            else if (!image)
            {
                stretched += StretchCovers(part, depth + 1);
            }
        }
    }

    return stretched;
}

static BYTE* FindPicture(BYTE* widget, const char* wanted, int depth)
{
    if (widget == nullptr || depth > 16) return nullptr;

    if (IsA(widget, UserWidgetClass))
    {
        BYTE* tree = *(BYTE**)(widget + UserWidgetTree);
        return tree != nullptr ? FindPicture(*(BYTE**)(tree + TreeRoot), wanted, depth + 1) : nullptr;
    }

    if (IsA(widget, ImageClass))
    {
        char name[96];
        NameOf(widget, name, sizeof(name));
        return strcmp(name, wanted) == 0 ? widget : nullptr;
    }

    if (!IsA(widget, PanelClass)) return nullptr;

    BYTE** slots = *(BYTE***)(widget + PanelSlots);
    int count = *(int*)(widget + PanelSlots + 8);
    for (int i = 0; i < count; i++)
    {
        BYTE* found = slots[i] != nullptr ? FindPicture(*(BYTE**)(slots[i] + SlotContent), wanted, depth + 1) : nullptr;
        if (found != nullptr) return found;
    }

    return nullptr;
}

static bool OnShow(BYTE* screen)
{
    int* holders = *(int**)(screen + ScreenOnShow);
    return holders != nullptr && holders[2] > 0;
}

static bool Visible(BYTE* widget)
{
    return widget[WidgetVisibility] != Collapsed && widget[WidgetVisibility] != Hidden;
}

static BYTE* Make(const Target& getClass, BYTE* owner)
{
    return ((BYTE* (*)(BYTE*, BYTE*))MakeObject.at)(((BYTE* (*)())getClass.at)(), owner);
}

static BYTE* AddLayer(const Target& getClass, BYTE* tree, BYTE* canvas, float x = 0, float y = 0, float width = LayoutWidth, float height = LayoutHeight)
{
    BYTE* part = Make(getClass, tree);
    BYTE* slot = part != nullptr ? ((BYTE* (*)(BYTE*, BYTE*))AddChild.at)(canvas, part) : nullptr;
    if (slot == nullptr) return nullptr;

    const float layout[] = { x, y, width, height, 0, 0, 0, 0, 0, 0 };
    memcpy(slot + SlotLayout, layout, sizeof(layout));
    part[WidgetVisibility] = ShownNotClickable;
    return part;
}

struct Backdrop
{
    Screen screen;
    BYTE* picture;
    BYTE* blur;
    BYTE* dark;
    void* shown;
};
static Backdrop g_backdrop;

// Makes an empty screen of its own, and the canvas in it.
static BYTE* MakeScreen(BYTE* owner, BYTE*& tree, BYTE*& canvas)
{
    BYTE* widget = Make(UserWidgetClass, owner);
    tree = widget != nullptr ? Make(WidgetTreeClass, widget) : nullptr;
    canvas = tree != nullptr ? Make(CanvasClass, tree) : nullptr;
    if (canvas == nullptr) return nullptr;

    *(BYTE**)(widget + UserWidgetTree) = tree;
    *(BYTE**)(tree + TreeRoot) = canvas;
    widget[WidgetVisibility] = ShownNotClickable;
    canvas[WidgetVisibility] = ShownNotClickable;
    return widget;
}

static bool MakeBackdrop(BYTE* owner)
{
    g_backdrop = {};
    BYTE* tree;
    BYTE* canvas;
    BYTE* widget = MakeScreen(owner, tree, canvas);
    if (widget == nullptr) return false;

    BYTE* picture = AddLayer(ImageClass, tree, canvas);
    BYTE* blur = AddLayer(BlurClass, tree, canvas);
    BYTE* dark = AddLayer(ImageClass, tree, canvas);
    if (picture == nullptr || blur == nullptr || dark == nullptr) return false;

    *(float*)(blur + BlurStrength) = BackdropBlur;
    const float colour[] = { 0, 0, 0, BackdropDark };
    memcpy(dark + ImageColour, colour, sizeof(colour));
    g_backdrop = { { widget, *(int*)(widget + ObjectIndex) }, picture, blur, dark };
    return true;
}

static void Show(BYTE* widget, bool show)
{
    BYTE wanted = show ? ShownNotClickable : Collapsed;
    if (widget[WidgetVisibility] == wanted) return;

    (*(void (**)(BYTE*, BYTE))(*(BYTE**)widget + SetVisibilitySlot))(widget, wanted);
}

static void CopyPicture(BYTE* to, BYTE* from)
{
    (*(void (**)(BYTE*, BYTE*))(*(BYTE**)to + SetBrushSlot))(to, from + ImageBrush);
}

// Mirrored copies of a page on all four sides of it, and of its band on the left and right.
struct PageCopies
{
    Screen screen;
    BYTE* pages[4];
    BYTE* bands[2];
    BYTE* figure[2];
    BYTE* shown;
};
static PageCopies g_page;

static BYTE* AddCopy(BYTE* tree, BYTE* canvas, float x, float y, float height, bool across)
{
    BYTE* copy = AddLayer(ImageClass, tree, canvas, x, y, LayoutWidth, height);
    if (copy != nullptr) ((float*)(copy + WidgetScale))[across ? 0 : 1] = -1;
    return copy;
}

static bool MakePageCopies(BYTE* owner, BYTE* band)
{
    // Room for one copy on every side. The page itself is drawn over the middle.
    g_page = {};
    BYTE* tree;
    BYTE* canvas;
    BYTE* widget = MakeScreen(owner, tree, canvas);
    BYTE* room = widget != nullptr ? AddLayer(CanvasClass, tree, canvas, -LayoutWidth, -LayoutHeight, 3 * LayoutWidth, 3 * LayoutHeight) : nullptr;
    if (room == nullptr) return false;

    room[WidgetClipping] = ClipToOwnSize;
    PageCopies made = { { widget, *(int*)(widget + ObjectIndex) } };
    made.pages[0] = AddCopy(tree, room, 0, LayoutHeight, LayoutHeight, true);
    made.pages[1] = AddCopy(tree, room, 2 * LayoutWidth, LayoutHeight, LayoutHeight, true);
    made.pages[2] = AddCopy(tree, room, LayoutWidth, 0, LayoutHeight, false);
    made.pages[3] = AddCopy(tree, room, LayoutWidth, 2 * LayoutHeight, LayoutHeight, false);

    // Level with the game's own band, which is a strip with a taller pattern in it.
    BYTE* slot = *(BYTE**)(band + WidgetSlot);
    BYTE* strip = *(BYTE**)(*(BYTE**)(slot + SlotPanel) + WidgetSlot);
    const float* pattern = (float*)(slot + SlotLayout);
    const float* place = (float*)(strip + SlotLayout);
    BYTE* across = AddLayer(CanvasClass, tree, room, 0, LayoutHeight + place[1], 3 * LayoutWidth, place[3]);
    if (across == nullptr) return false;

    across[WidgetClipping] = ClipToBounds;
    made.bands[0] = AddCopy(tree, across, 0, pattern[1], pattern[3], true);
    made.bands[1] = AddCopy(tree, across, 2 * LayoutWidth, pattern[1], pattern[3], true);
    for (BYTE* copy : made.pages)
    {
        if (copy == nullptr) return false;
    }

    for (BYTE* copy : made.bands)
    {
        if (copy == nullptr) return false;
    }

    g_page = made;
    return true;
}

static bool ShowPageCopies(const Screen& menu)
{
    if (!IsAlive(g_page.screen) && !MakePageCopies(*(BYTE**)(menu.widget + ObjectOwner), menu.band)) return false;

    if (g_page.shown != menu.widget)
    {
        for (BYTE* copy : g_page.pages)
        {
            CopyPicture(copy, menu.art);
        }

        for (BYTE* copy : g_page.bands)
        {
            CopyPicture(copy, menu.band);
        }

        for (int i = 0; i < _countof(PageFigure); i++)
        {
            g_page.figure[i] = FindPicture(menu.widget, PageFigure[i], 0);
        }

        g_page.shown = menu.widget;
    }

    // On a taller window the character moves down with the bottom edge, or it would be cut off above it.
    float down = LayoutHeight * (1.0f / min(Wider(), 1.0f) - 1.0f) / 2;
    for (BYTE* part : g_page.figure)
    {
        if (part == nullptr) continue;

        const float moved[2] = { ((float*)(part + WidgetOffset))[0], down };
        if (((float*)(part + WidgetOffset))[1] == down) continue;

        ((void (*)(BYTE*, unsigned __int64))SetWidgetOffset.at)(part, *(unsigned __int64*)moved);
        if (part[WidgetClipping] == ClipLikeParent) ((void (*)(BYTE*, BYTE))SetClipping.at)(part, ClipToOwnSize);
    }

    BYTE* widget = g_page.screen.widget;
    if (!OnShow(widget)) g_addToScreen(widget, menu.player, BackdropLayer);
    Show(widget, true);
    return true;
}

// Fills the window behind the menu opened last, with a blurred copy of its picture or by carrying it on.
static void FillBehindMenus()
{
    if (!g_fillBehind) return;

    static BYTE* loggedMenu;
    static float loggedWider;
    float wider = Wider();
    Screen* menu = nullptr;
    for (Screen& screen : g_screens)
    {
        if (screen.art == nullptr || !IsAlive(screen) || !OnShow(screen.widget)) continue;
        if (!Visible(screen.widget)) continue;
        if (menu == nullptr || screen.opened > menu->opened) menu = &screen;
    }

    bool alive = IsAlive(g_backdrop.screen);
    if (menu != nullptr && menu->band != nullptr)
    {
        // Behind the page at 16:9 as well, where none of it shows, so the character is put back in place.
        if (ShowPageCopies(*menu))
        {
            if (alive) Show(g_backdrop.screen.widget, false);
            if (loggedMenu != menu->widget || loggedWider != wider)
            {
                char name[96];
                NameOf(*(BYTE**)(menu->widget + ObjectClass), name, sizeof(name));
                Log(wider == 1.0f ? "The page of %s fills the 16:9 window, its copies are out of sight" :
                    "The page of %s carried on past its edges with mirrored copies", name);
                loggedMenu = menu->widget;
                loggedWider = wider;
            }

            return;
        }

        Log("The mirrored copies could not be made, the page gets a blurred copy instead");
        menu->band = nullptr;
    }

    if (IsAlive(g_page.screen)) Show(g_page.screen.widget, false);
    if (menu == nullptr || wider == 1.0f)
    {
        if (alive) Show(g_backdrop.screen.widget, false);
        if (loggedMenu != nullptr) Log("Picture beside the menus put away, %s", menu == nullptr ? "no menu is open" : "the window is 16:9");
        loggedMenu = nullptr;
        return;
    }

    if (!alive && !MakeBackdrop(*(BYTE**)(menu->widget + ObjectOwner)))
    {
        Log("The blurred menu picture could not be made, the sides stay black");
        g_fillBehind = false;
        return;
    }

    if (!OnShow(g_backdrop.screen.widget)) g_addToScreen(g_backdrop.screen.widget, menu->player, BackdropLayer);

    // While the game changes from one picture to the next, the last one stays.
    void* picture = *(void**)(menu->art + ImagePicture);
    bool ready = picture != nullptr && Visible(menu->art);
    if (!ready && g_backdrop.shown == nullptr) return;

    if (ready && g_backdrop.shown != picture)
    {
        CopyPicture(g_backdrop.picture, menu->art);
        g_backdrop.shown = picture;
    }

    // Sized to cover the whole window in the picture's own shape. One that is bigger than the menu area
    // both ways has empty edges, and only the part the menu shows counts.
    const float* size = (float*)(g_backdrop.picture + ImageSize);
    bool emptyEdges = size[0] > LayoutWidth && size[1] > LayoutHeight;
    float artWidth = emptyEdges ? LayoutWidth : size[0];
    float artHeight = emptyEdges ? LayoutHeight : size[1];
    float width = LayoutWidth * max(wider, 1.0f);
    float height = LayoutHeight / min(wider, 1.0f);
    float larger = size[0] > 0 && size[1] > 0 ? max(width / artWidth, height / artHeight) : 0;
    const float wanted[2] = { size[0] * larger / LayoutWidth, size[1] * larger / LayoutHeight };
    float* scale = (float*)(g_backdrop.picture + WidgetScale);
    if (scale[0] != wanted[0] || scale[1] != wanted[1])
    {
        ((void (*)(BYTE*, unsigned __int64))SetWidgetScale.at)(g_backdrop.picture, *(unsigned __int64*)wanted);
    }

    if (g_backdrop.picture[WidgetClipping] != ClipToOwnSize) ((void (*)(BYTE*, BYTE))SetClipping.at)(g_backdrop.picture, ClipToOwnSize);
    StretchCover(g_backdrop.blur);
    StretchCover(g_backdrop.dark);
    Show(g_backdrop.screen.widget, true);
    if (loggedMenu != menu->widget || loggedWider != wider)
    {
        char name[96];
        NameOf(*(BYTE**)(menu->widget + ObjectClass), name, sizeof(name));
        Log("Blurred copy of the %.0fx%.0f picture of %s put behind it, %.2f times its size", size[0], size[1], name, larger);
        loggedMenu = menu->widget;
        loggedWider = wider;
    }
}

static void AddToScreenHook(BYTE* widget, void* player, int order)
{
    int covers = StretchCovers(widget, 0);
    g_addToScreen(widget, player, order);

    Screen* place = nullptr;
    for (Screen& screen : g_screens)
    {
        if (screen.widget == widget)
        {
            place = &screen;
            break;
        }

        if (place == nullptr && !IsAlive(screen)) place = &screen;
    }

    char name[96];
    NameOf(*(BYTE**)(widget + ObjectClass), name, sizeof(name));
    BYTE* art = nullptr;
    BYTE* band = nullptr;
    for (const MenuArt& entry : MenuArts)
    {
        if (!g_fillBehind || strcmp(entry.screen, name) != 0) continue;

        art = FindPicture(widget, entry.image, 0);
        if (art == nullptr) Log("Picture %s not found in %s, no blurred copy of it", entry.image, name);
        if (entry.band == nullptr) continue;

        band = FindPicture(widget, entry.band, 0);
        if (band == nullptr) Log("Band %s not found in %s, blurred instead of carried on", entry.band, name);
    }

    static DWORD opened;
    if (place != nullptr) *place = { widget, *(int*)(widget + ObjectIndex), art, band, player, ++opened };
    static char logged[256][96];
    static int count;
    for (int i = 0; i < count; i++)
    {
        if (strcmp(logged[i], name) == 0) return;
    }

    if (count < _countof(logged)) strcpy_s(logged[count++], name);
    Log("Screen %s opened on layer %d with %d full-screen covers, %s", name, order, covers,
        covers == 0 ? "left alone" : Wider() == 1.0f ? "left at 16:9" : "stretched to the window");
}

// Fits the covers of every open screen again when the window changes shape.
static void RefitCovers()
{
    static float fitted = 1.0f;
    float wider = Wider();
    if (g_addToScreen == nullptr || fitted == wider) return;

    fitted = wider;
    int screens = 0;
    int covers = 0;
    for (Screen& screen : g_screens)
    {
        if (!IsAlive(screen)) continue;

        screens++;
        covers += StretchCovers(screen.widget, 0);
    }

    Log("Window shape changed: %d full-screen covers on %d screens fitted to %ldx%ld", covers, screens, g_windowWidth, g_windowHeight);
}

// The game holds every camera to 16:9 and adds bars. On a wider window the hold is let go and the
// angle opened up so the height stays as it was. On a narrower one letting go is enough: the engine
// keeps the width and shows more above and below.
static __int64 ViewPointHook(void* player, BYTE* view, int stereo)
{
    __int64 result = g_viewPoint(player, view, stereo);
    ReadWindowSize();
    SaveNativeResolution();
    FitBattleHud();
    RefitCovers();
    FillBehindMenus();

    float wider = Wider();
    if (wider == 1.0f) return result;

    view[ViewHeldToShape] &= ~1;
    if (wider < 1.0f) return result;

    if (view[ViewIsFlat] != 0)
    {
        *(float*)(view + ViewFlatWidth) *= wider;
        return result;
    }

    const float radians = 3.14159265f / 180.0f;
    float* angle = (float*)(view + ViewAngle);
    float original = *angle;
    *angle = 2.0f * atanf(tanf(original * radians / 2.0f) * wider) / radians;

    // The angle moves all the time in a fight, so small steps are left out of the log.
    static float loggedAngle, loggedWider;
    static ULONGLONG loggedAt;
    ULONGLONG now = GetTickCount64();
    if (loggedWider != wider || (fabsf(loggedAngle - original) > 1.0f && now - loggedAt > 2000))
    {
        Log("Camera angle %.2f to %.2f at %ldx%ld", original, *angle, g_windowWidth, g_windowHeight);
        loggedAngle = original;
        loggedWider = wider;
        loggedAt = now;
    }

    return result;
}

// The picture fills the window now, so the game's own bars stay off.
static void SideBarsHook(void* viewport)
{
    if (Wider() != 1.0f) return;

    g_sideBars(viewport);
}

static void MenuLayoutHook(void* layers, float* size, void* viewport, void* players)
{
    g_layoutThread = GetCurrentThreadId();
    g_menuLayout(layers, size, viewport, players);
    g_layoutThread = 0;
}

// Menus and HUD keep the 16:9 shape in the middle of the window.
static char ProjectionHook(BYTE* player, void* viewport, int stereo, BYTE* out)
{
    char result = g_projection(player, viewport, stereo, out);
    if (!result || g_layoutThread != GetCurrentThreadId()) return result;

    int* rect = (int*)(out + MenuRect);
    int width = rect[2] - rect[0];
    int height = rect[3] - rect[1];
    if (width <= 0 || height <= 0 || Wider() == 1.0f) return result;

    int menuWidth = min(width, (int)(height * MenuAspect + 0.5f));
    int menuHeight = min(height, (int)(width / MenuAspect + 0.5f));
    static int loggedWidth, loggedHeight;
    if (loggedWidth != width || loggedHeight != height)
    {
        Log("Menus and HUD placed in the middle %dx%d of %dx%d", menuWidth, menuHeight, width, height);
        loggedWidth = width;
        loggedHeight = height;
    }

    rect[0] += (width - menuWidth) / 2;
    rect[1] += (height - menuHeight) / 2;
    rect[2] = rect[0] + menuWidth;
    rect[3] = rect[1] + menuHeight;
    return result;
}

// A fill over the whole 1280x720 screen is stretched out to the edges of the window.
static BYTE FillRectHook(float* at, float* size, float depth, int colour, int a5, int a6, unsigned int layer, char a8, int a9, __int64 a10)
{
    float wider = Wider();
    if (wider == 1.0f || at[0] != 0 || at[1] != 0 || size[0] != 1280 || size[1] != 720)
    {
        return g_fillRect(at, size, depth, colour, a5, a6, layer, a8, a9, a10);
    }

    float across = wider > 1.0f ? wider : 1.0f;
    float down = wider < 1.0f ? 1.0f / wider : 1.0f;
    float newAt[2] = { -640.0f * (across - 1.0f), -360.0f * (down - 1.0f) };
    float newSize[2] = { 1280.0f * across, 720.0f * down };
    static unsigned int loggedLayers[16];
    static int logged;
    bool seen = logged == _countof(loggedLayers);
    for (int i = 0; i < logged; i++)
    {
        seen |= loggedLayers[i] == layer;
    }

    if (!seen)
    {
        loggedLayers[logged++] = layer;
        Log("Full-screen fill on layer %u stretched from 1280x720 to %.0fx%.0f", layer, newSize[0], newSize[1]);
    }

    return g_fillRect(newAt, newSize, depth, colour, a5, a6, layer, a8, a9, a10);
}

// The cutscene picture fills the window, so the bars stay off.
static __int64 CutsceneBarsHook(BYTE* widget, __int64 show)
{
    if ((BYTE)show != 0 && Wider() != 1.0f)
    {
        Log("Cutscene bars asked for, kept off");
        show = 0;
    }

    return g_cutsceneBars(widget, show);
}

// Fullscreen is always borderless, never exclusive fullscreen.
static __int64 ResolutionChangeHook(unsigned int width, unsigned int height, __int64 mode, __int64 spare)
{
    static const char* const names[] = { "exclusive fullscreen", "borderless", "windowed" };
    int asked = (int)mode;
    Log("Game asked for %ux%u %s%s", width, height, asked >= 0 && asked < 3 ? names[asked] : "in an unknown mode",
        asked == 0 ? ", given borderless" : "");
    if (asked == 0) mode = 1;

    return g_resolutionChange(width, height, mode, spare);
}

// The main monitor's size.
static void MonitorSize(int* width, int* height)
{
    MONITORINFO info = { sizeof(info) };
    GetMonitorInfoA(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &info);
    *width = info.rcMonitor.right - info.rcMonitor.left;
    *height = info.rcMonitor.bottom - info.rcMonitor.top;
#ifdef PROBE
    // Pretends the monitor has a size its modes leave out.
    *width = GetPrivateProfileIntA("Test", "MonitorWidth", *width, g_iniPath);
    *height = GetPrivateProfileIntA("Test", "MonitorHeight", *height, g_iniPath);
#endif
}

// One display mode as the engine keeps it.
struct DisplayMode
{
    int width;
    int height;
    int spare;
    float refresh;
};

// Reads the display's modes the way the game is about to, then puts the monitor's size on the end
// when they leave it out. The game only reads them itself while its list is empty.
static void* ResolutionListHook(BYTE* settings, GameList* sizes, GameList* names)
{
    GameList* modes = (GameList*)DisplayModes;
    BYTE* graphics = *(BYTE**)Graphics;
    if (modes->count <= 0 && graphics != nullptr)
    {
        (*(void (**)(BYTE*, GameList*, int))(*(BYTE**)graphics + ReadModesSlot))(graphics, modes, 0);
        int width = 0;
        int height = 0;
        MonitorSize(&width, &height);
        DisplayMode* mode = (DisplayMode*)modes->data;
        bool listed = false;
        for (int i = 0; i < modes->count; i++)
        {
            listed |= mode[i].width == width && mode[i].height == height;
        }

        Log("The display has %d modes and the monitor is %dx%d, which is %s", modes->count, width, height, listed ? "among them" : "not among them");
        if (modes->count > 0 && !listed && width > 0 && height > 0)
        {
            DisplayMode added = mode[modes->count - 1];
            int last = modes->count++;
            if (modes->count > modes->capacity) ((void (*)(GameList*, int))GrowModeList)(modes, last);
            added.width = width;
            added.height = height;
            ((DisplayMode*)modes->data)[last] = added;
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
static __int64 ApplyDisplayHook(BYTE* settings, char onlyCheck)
{
    if (!g_loading || onlyCheck) return g_applyDisplay(settings, onlyCheck);

    GameList sizes = {};
    GameList names = {};
    ResolutionListHook(settings, &sizes, &names);
    int check = 0;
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
        Log("Saved display settings: %dx%d, window mode %d, VSync %d", size[0], size[1], settings[SavedMode], settings[SavedVSync]);
    }
    else
    {
        Log("No saved resolution for this list of %d sizes, the game starts from its own defaults", sizes.count);
    }

    if (GetPrivateProfileIntA("Internal", "NativeResolutionSet", 0, g_iniPath) == 0)
    {
        int width = 0;
        int height = 0;
        MonitorSize(&width, &height);
        // The game reads its saved resolution number as a signed byte.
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
            Log("First launch with the fix: resolution set to the monitor's %dx%d", width, height);
            break;
        }

        if (!g_saveNative) Log("First launch with the fix: %dx%d is not in the list, resolution left alone", width, height);
    }

    auto free = (void (*)(void*))FreeMemory.at;
    for (int i = 0; i < names.count; i++)
    {
        free(*(void**)(names.data + i * 16));
    }

    free(names.data);
    free(sizes.data);
    return g_applyDisplay(settings, onlyCheck);
}

// Saves the first-launch resolution once the save files are free.
static void SaveNativeResolution()
{
    if (!g_saveNative) return;

    BYTE* settings = *(BYTE**)Settings;
    if (settings == nullptr || *(void**)(settings + SaveStep) != nullptr || settings[SavingAllowed] == 0) return;

    g_saveNative = false;
    ((BYTE (*)(BYTE*))SaveSettings.at)(settings);
    WritePrivateProfileStringA("Internal", "NativeResolutionSet", "1", g_iniPath);
    Log("Asked the game to save the first-launch resolution");
}

// Runs the notice's step without the notice, then goes where closing it would have gone.
static char BootStepHook(BYTE* state)
{
    if (!g_skipIntro || state[NextBootStep] != StepNotice) return g_bootStep(state);

    g_atNotice = true;
    char result = g_bootStep(state);
    g_atNotice = false;
    if (state[NextBootStep] == StepNoticeWait)
    {
        state[NextBootStep] = StepLoadSaves;
        Log("Skipped the auto save notice");
    }
    else
    {
        Log("Auto save notice: expected step %d next, found %d, left alone", StepNoticeWait, state[NextBootStep]);
    }

    return result;
}

static __int64 PopupHook(void* owner, int a2, int a3, void* title, void* text, void* closed, char a7, void* a8)
{
    if (g_atNotice) return 0;

    return g_popup(owner, a2, a3, title, text, closed, a7, a8);
}

static __int64 TitleStartHook(BYTE* state)
{
    if (g_skipIntro && *TitlePart == PartLogos)
    {
        *TitlePart = PartTitle;
        Log("Skipped the logos");
    }

    return g_titleStart(state);
}

// Finds the game window and logs which monitor it is on.
static DWORD WINAPI WatchWindow(LPVOID)
{
    LogGameAndSystem();
    LogWhatIsLoaded();
    NativeDisplay::WindowMonitor monitor;
    for (;;)
    {
        HWND window = g_window;
        if (window == nullptr || !IsWindow(window))
        {
            g_window = window = NativeDisplay::findGameWindow(L"UnrealWindow");
        }

        monitor.report(window, Log, L"UnrealWindow");
        Sleep(250);
    }
}

// Reads the places the matched instructions use, and refuses a layout that no longer adds up.
static bool ResolveSavedFields()
{
    if (!Found(SavedFields)) return false;

    SavedListCheck = *(DWORD*)(SavedFields.at + 2);
    SavedResolution = *(DWORD*)(SavedFields.at + 20);
    SavedMode = *(DWORD*)(SavedFields.at + 27);
    SavedVSync = SavedMode + 1;
    Log("Saved display settings at %X, %X, %X", SavedListCheck, SavedResolution, SavedMode);
    return SavedListCheck == *(DWORD*)(SavedFields.at + 14) && SavedResolution == SavedListCheck + 4 && SavedMode == SavedResolution + 1;
}

static bool ResolveSaving()
{
    Settings = AddressIn(SettingsUse, 3, sizeof(void*));
    if (Settings == nullptr || !Found(SaveSettings)) return false;

    SavingAllowed = *(DWORD*)(SaveSettings.at + 13);
    SaveStep = *(DWORD*)(SaveSettings.at + 40);
    Log("Saving allowed at %X, save step at %X", SavingAllowed, SaveStep);
    return SaveStep % 8 == 0 && SavingAllowed > SaveStep && SavingAllowed - SaveStep < 0x1000;
}

static bool SetMenuEdge(void* at, BYTE from, BYTE to)
{
    BYTE* mode = (BYTE*)at;
    DWORD protection = 0;
    if (*mode != from || !VirtualProtect(mode, 1, PAGE_EXECUTE_READWRITE, &protection)) return false;

    *mode = to;
    VirtualProtect(mode, 1, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), mode, 1);
    return true;
}

static bool OpenMenuEdge(void* at)
{
    return SetMenuEdge(at, CutAlways, CutNormally);
}

static bool CloseMenuEdge(void* at)
{
    return SetMenuEdge(at, CutNormally, CutAlways);
}

static bool FindGameCode()
{
    FindTargets(Targets, _countof(Targets));
    if (!ViewPoint.matches && !ResolutionChange.matches && !BootStep.matches) return false;

    LogTargets(Targets, _countof(Targets));

    InstallFeature("Wide picture with centred menus", { Detour(Projection, &ProjectionHook, &g_projection),
        Detour(MenuLayout, &MenuLayoutHook, &g_menuLayout), Detour(SideBars, &SideBarsHook, &g_sideBars),
        Detour(ViewPoint, &ViewPointHook, &g_viewPoint) });
    InstallFeature("Full-screen fades", { Require(ViewPoint), Detour(ColourFill, &FillRectHook, &g_fillRect) });
    InstallFeature("Cutscene bars off", { Require(ViewPoint), Detour(CutsceneBars, &CutsceneBarsHook, &g_cutsceneBars) });
    InstallFeature("Borderless instead of exclusive fullscreen", { Detour(ResolutionChange, &ResolutionChangeHook, &g_resolutionChange) });

    World = AddressIn(WorldUse, 3, sizeof(void*));
    g_fitHud = InstallFeature("Fight HUD in the window's shape", { Require(ViewPoint), Require(BattleStateClass), Require(WidgetPartClass),
        Require(SetDrawSize), Require(SetWidgetOffset), Require("world address", World != nullptr) });
    ObjectTable = AddressIn(ObjectLookup, 3, ObjectCount + sizeof(int));
    bool covers = InstallFeature("Full-screen blur and dimming behind panels", { Require(ViewPoint), Require("object table", ObjectTable != nullptr),
        Require(UserWidgetClass), Require(CanvasClass), Require(CanvasSlotClass), Require(BlurClass), Require(ImageClass),
        Require(BorderClass), Require(PanelClass),
        Require(SetWidgetScale), Require(SetClipping), Require(AppendName), Require(FreeMemory),
        NativeChange{ MenuEdge.name, Found(MenuEdge), Found(MenuEdge) ? MenuEdge.at + MenuEdgeMode : nullptr, &OpenMenuEdge, &CloseMenuEdge },
        Detour(AddToScreen, &AddToScreenHook, &g_addToScreen) });
    g_fillBehind = InstallFeature("Menu picture beside the menus", { Require("screens followed", covers), Require(WidgetTreeClass),
        Require(PanelClass), Require(MakeObject), Require(AddChild), Require(SetWidgetOffset) });

    Graphics = AddressIn(ReadModes, 3, sizeof(void*));
    DisplayModes = AddressIn(ReadModes, 10, sizeof(GameList));
    GrowModeList = AddressIn(GrowCall, 1);
    bool list = InstallFeature("Monitor size in the resolution list", { Require("display modes list", Graphics && DisplayModes),
        Require("display modes growth", GrowModeList != nullptr), Detour(ResolutionList, &ResolutionListHook, &g_resolutionList) });
    InstallFeature("Monitor size on first launch", { Require("resolution list", list), Require(ViewPoint), Require(FreeMemory),
        Require("saved display settings", ResolveSavedFields()), Require("saving", ResolveSaving()),
        Detour(ApplyDisplay, &ApplyDisplayHook, &g_applyDisplay), Detour(ApplyLoaded, &ApplyLoadedHook, &g_applyLoaded) });

    if (!g_skipIntro)
    {
        Log("Intro skip is off in the settings, start-up left alone");
        return true;
    }

    Popup.at = AddressIn(NoticeCall, 16, 16);
    Popup.matches = Popup.at != nullptr ? 1 : 0;
    InstallFeature("Auto save notice skip", { Require(NoticeCall), Detour(Popup, &PopupHook, &g_popup), Detour(BootStep, &BootStepHook, &g_bootStep) });
    TitlePart = AddressIn(TitleStart, 12);
    InstallFeature("Logo skip", { Require("title part", TitlePart != nullptr), Detour(TitleStart, &TitleStartHook, &g_titleStart) });
    return true;
}

static void Install(HMODULE self)
{
    if (!StartLog(self)) return;

    GetModuleFileNameA(self, g_iniPath, MAX_PATH);
    strcpy_s(strrchr(g_iniPath, '.'), 5, ".ini");
#ifdef PROBE
    Log("Granblue Fantasy Versus: Rising ultrawide fix " FIX_VERSION ", test x64 build of " __DATE__);
#else
    Log("Granblue Fantasy Versus: Rising ultrawide fix " FIX_VERSION ", release x64 build of " __DATE__);
#endif

    g_skipIntro = GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0;
    Log("Setting SkipIntro: %d", g_skipIntro);
    Log("Setting NativeResolutionSet: %d", GetPrivateProfileIntA("Internal", "NativeResolutionSet", 0, g_iniPath));

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("The fix is off: %s. Nothing in the game was changed", MH_StatusToString(status));
        return;
    }

    HANDLE watcher = CreateThread(nullptr, 0, &WatchWindow, nullptr, 0, nullptr);
    if (watcher == nullptr)
    {
        Log("The fix is off: could not watch the game window. Nothing in the game was changed");
        return;
    }

    CloseHandle(watcher);
    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        // The small GBVSR.exe in the game's top folder only starts this one.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(FileName(exe), "GBVSR-Win64-Shipping.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
