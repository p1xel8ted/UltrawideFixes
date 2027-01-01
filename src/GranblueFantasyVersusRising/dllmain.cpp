#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>
#include "WalkArea.h"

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
// The settings save step tests the result before it finishes or opens an error prompt.
static Target SaveResult = { "settings save result", "8B 87 ? ? ? ? 85 C0 0F 84 ? ? ? ? 48 89 74 24 50 33 F6 C7 87 ? ? ? ? FF FF FF FF C7 87 ? ? ? ? 09 00 00 00" };
static BYTE* SaveCallback;
static DWORD SaveStatus;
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
// The game stores CustomDrawScale here and multiplies both panel dimensions by it.
static Target DrawScale = { "HUD panel draw scale", "F3 0F 11 83 ? ? ? ? F3 0F 10 83 ? ? ? ? 48 8B CB F3 0F 10 54 24 78 F3 0F 10 4C 24 7C F3 0F 59 D0 F3 0F 59 C8" };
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

// Fighters are stopped at two edges kept with the fight camera, and the camera follows them no
// further than two more. Both pairs are worked out for a 16:9 picture.
static Target KeepInView = { "fighter limits", "40 57 41 55 48 83 EC 68 48 8B 05 ? ? ? ? 4C 8B E9 48 85 C0 74 2F 48 8B B8 20 01 00 00" };
static Target FollowFighters = { "camera follow", "88 54 24 10 4C 8B DC 55 53 57 41 54 49 8D 6B A1 48 81 EC 88 00 00 00 45 33 E4 0F B6 DA" };
static Target FollowEdges = { "camera limits", "8B 87 ? ? ? ? 3B F0 0F 4C F0 8B 87 ? ? ? ? 44 3B F0 89 75 7F" };
static Target BattleNetwork = { "battle network flag", "E8 ? ? ? ? 80 A3 ? ? ? ? FE 08 83 ? ? ? ? F6 83 ? ? ? ? 01 74 ? E8 ? ? ? ? 84 C0" };
static Target NetworkMode = { "online battle check", "48 83 EC 28 E8 ? ? ? ? 48 8B C8 E8 ? ? ? ? 83 F8 12 0F 94 C0 48 83 C4 28 C3" };
static Target Assist = { "assist entry", "40 57 48 83 EC 20 80 79 20 00 48 8B F9 0F 84 ? ? ? ? 8B 89 B0 01 00 00 44 8B 87 C4 03 00 00" };
static Target AssistEdges = { "assist entry edges", "E8 ? ? ? ? 8B 8F 6C 42 00 00 8B 57 4C 69 B0 ? ? ? ? E8 03 00 00 69 A8 ? ? ? ? E8 03 00 00" };
static Target BattleObjects = { "active battle objects", "49 8B DC 45 3B BD ? ? ? ? 0F 8D ? ? ? ? 49 8B 9C DD ? ? ? ? 41 FF C7 49 FF C4 48 85 DB" };
static Target ShotTimer = { "action timer event 13", "8B 83 ? ? ? ? 3B 83 ? ? ? ? 75 0E 48 8B 03 BA 0D 00 00 00 48 8B CB FF 50 68 8B 83 ? ? ? ? 39 83 ? ? ? ?" };
static DWORD NetworkFlags;
static DWORD FollowLeft;
static DWORD FollowRight;
static DWORD StageLeft;
static DWORD StageRight;
static DWORD FightView;
static const DWORD BattleSimulation = 0xA60;
static DWORD WalkLeft;
static DWORD WalkRight;

// Tells which mode is being played. The start of it has a copy elsewhere, so it is found by its end.
static Target GameMode = { "game mode", "48 85 DB 74 0D 0F B6 83 ? ? ? ? 48 83 C4 20 5B C3 B8 1C 00 00 00" };
static const DWORD GameModeStart = 0x6B;
// Training on your own in a lobby plays as ordinary Training. Only this flag tells them apart.
static Target LobbyTraining = { "training from a lobby", "E8 ? ? ? ? 0F B6 80 D1 09 00 00 48 83 C4 28 C3" };
static DWORD TrainingFromLobby;
static const DWORD WorldGameInstance = 0x180;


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
static Target SetImageColour = { "picture tint", "48 83 EC 38 0F 10 02 0F 11 81 A0 01 00 00 48 8B 89 D8 01 00 00 48 85 C9" };
static Target SetWidgetScale = { "widget scale", "48 89 91 98 00 00 00 E9 ? ? ? ? CC CC CC CC 48 89 91 A0 00 00 00" };
static Target SetClipping = { "widget clipping", "48 89 5C 24 08 57 48 83 EC 30 0F B6 FA 88 91 C2 00 00 00" };
static const DWORD UserWidgetTree = 0x1E0;
static const DWORD TreeRoot = 0x28;
static const DWORD PanelSlots = 0x108;
static const DWORD SlotContent = 0x30;
static const DWORD SlotPanel = 0x28;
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
static Target WidgetTreeClass = { "widget tree class", ClassGetter, false, nullptr, 0, L"WidgetTree", 0x40 };
static Target PanelClass = { "panel class", ClassGetter, false, nullptr, 0, L"PanelWidget", 0x40 };
static Target MakeObject = { "make an object", "48 89 5C 24 10 57 48 83 EC 60 48 8B FA 48 8B D9 48 85 C9" };
static Target AddChild = { "add to a panel", "40 56 57 48 83 EC 68 48 8B F2 48 8B F9 48 85 D2 0F 84 ? ? ? ?" };
static const DWORD ObjectOwner = 0x20;
static const DWORD WidgetSlot = 0x28;
static const DWORD ScreenOnShow = 0x248;
static const DWORD ImageBrush = 0x108;
static const DWORD ImageColour = 0x1A0;
static const DWORD BlurStrength = 0x134;
static const DWORD SetVisibilitySlot = 0x280;
static const DWORD SetBrushSlot = 0x2D0;
static constexpr float BackdropBlur = 10;
static constexpr float BackdropDark = 0.35f;
static const int BackdropLayer = -10;

// The picture behind each menu, shown blurred beside it.
struct MenuArt
{
    const char* screen;
    const char* image;
};
static const MenuArt MenuArts[] = {
    { "Allset_Title_C", "BG" },
    { "Allset_MainMenu_C", "ModeImage_Big" },
    { "Allset_BG_Sky_C", "Image_61" },
    { "Allset_CS_CharaSelect_260_C", "Image_61" },
    { "Allset_VSinfo_C", "StageImage" },
    { "Allset_Story_Select_C", "Image_61" }
};

// The pictures that make up the flat pages. They are carried on past their edges by mirrored copies, or
// by plain ones to the sides for a pattern that repeats. The corner patterns only touch one side of the page. The
// lobby's own map has a window drawn into it, so only the plain part left of that is used. Both sides of
// the picture match.
static const BYTE ToLeft = 1;
static const BYTE ToRight = 2;
static const BYTE BothSides = ToLeft | ToRight;
static const BYTE Repeats = 4;
struct PagePicture
{
    const char* picture;
    BYTE sides;
    float plain;
};
static const PagePicture PagePictures[] = {
    { "Single_CharacterDescription_BG", BothSides },
    { "Single_CharacterDescription_BG_ObiPattern_MTR", BothSides },
    { "CmnUI_BG00", BothSides },
    { "CmnUI_BG01", BothSides },
    { "CmnUI_Header", BothSides },
    { "Community_BG_Base_01_MTR", BothSides },
    { "Community_Header_01", BothSides },
    { "Gallery_BG_Base_01_MTR", BothSides },
    { "Gallery_Header_01", BothSides },
    { "Gallery_BG_MTR", BothSides },
    { "Gallery_BG_02_MTR", BothSides },
    { "Gallery_BG_02_LightEff_MTR", BothSides },
    { "ContentsShop_BG_Gradation_01", BothSides },
    { "AB_CommonBG_01_MTR01", BothSides },
    { "Single_Gameover_BG_01_MTR", BothSides },
    { "Profile_Pattern_01", ToLeft },
    { "Profile_Pattern_00", ToRight },
    { "Profile_Illust_Grade", ToRight },
    { "Profile_Plate_Grade", ToRight },
    { "LobbySelect_BG_MTR", BothSides | Repeats },
    { "LobbyCmn_Map", BothSides, 1590 }
};

// The Journal's artwork. It is empty and as big as the page until its picture has loaded, like a plain colour.
static const char* const ArtworkPart = "View";

// The lobby map's land runs on past the right edge.
static const char* const PagePastEdge = "Map_BG";

// The character on the Arcade profile page, with the glow around it. The art stops at the page's bottom edge.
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

static char g_iniPath[MAX_PATH];
static volatile HWND g_window;
#include "EngineObjects.h"
#include "PostProcessing.h"
#include "BattleInterpolation.h"
#include "LobbyFrameRate.h"
#include "DrawingLists.h"

static Target* const Targets[] = {
    &Lobby::Start, &Lobby::Stop, &Lobby::Update, &Lobby::Limit, &Lobby::SelectRate,
    &Lobby::Move, &Lobby::Jump, &Lobby::Landing,
    &SaveResult, &DrawScale,
    &FollowEdges, &BattleNetwork, &NetworkMode, &Assist, &AssistEdges, &BattleObjects, &ShotTimer,
    &BattleStateClass, &WidgetPartClass, &SetDrawSize, &WorldUse, &SetWidgetOffset, &AddToScreen,
    &UserWidgetClass, &CanvasClass, &CanvasSlotClass, &BlurClass, &ImageClass, &SetWidgetScale, &SetImageColour,
    &SetClipping, &MenuEdge, &ObjectLookup, &AppendName, &WidgetTreeClass, &PanelClass, &MakeObject, &AddChild,
    &ViewPoint, &SideBars, &Projection, &MenuLayout, &ColourFill, &CutsceneBars, &ResolutionChange,
    &ResolutionList, &ReadModes, &GrowCall, &FreeMemory, &ApplyDisplay, &ApplyLoaded, &SavedFields,
    &SaveSettings, &SettingsUse, &BootStep, &NoticeCall, &TitleStart,
    &KeepInView, &FollowFighters, &GameMode, &LobbyTraining,
    &Battle::WorldTick, &Battle::SendChanges, &Battle::UpdateTransform, &Battle::AddPart, &Battle::RemovePart, &Battle::RenderMatrix,
    &Battle::SendPose, &Battle::BoneMatrices, &Battle::ViewFamily, &Battle::Present, &Battle::DrawnText,
    &PostProcessing::FinishView, &PostProcessing::PlayerCall,
    &DrawingLists::DrawPanel, &DrawingLists::Reuse, &DrawingLists::KeptSize,
    &Battle::SceneView, &Battle::StageClock, &Battle::StageClockUsed,
    &Battle::SendEffect, &Battle::CopyParticles, &Battle::CopyMeshes, &Battle::GpuPacket, &Battle::GpuTiming, &Battle::GpuElapsed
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
typedef __int64 (*KeepInViewFn)(BYTE* fight);
typedef __int64 (*FollowFightersFn)(BYTE* view, char restart);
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
static KeepInViewFn g_keepInView;
static FollowFightersFn g_followFighters;
static bool g_fillBehind;

static constexpr float MenuAspect = 16.0f / 9.0f;
static volatile LONG g_walkPercent;
static bool g_extendShots;
static void (*g_assist)(BYTE*, int);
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
static bool g_resizeHud;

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

static bool LocalFight(BYTE* world)
{
    BYTE* state = *(BYTE**)(world + WorldGameState);
    if (!IsA(state, BattleStateClass)) return false;

    BYTE* instance = *(BYTE**)(world + WorldGameInstance);
    int mode = ((int (*)())(GameMode.at - GameModeStart))();
    bool network = (state[NetworkFlags] & 1) != 0;
    bool lobby = !instance || instance[TrainingFromLobby] != 0;
    bool local = WalkArea::Offline(mode, network) && !(mode == 6 && lobby);

    static int logged = -1;
    int now = mode | network << 8 | lobby << 9;
    if (logged != now)
    {
        logged = now;
        Log("Fight mode %d, network %d, lobby training %d: %s.", mode, network, lobby,
            local ? "played offline, smooth motion allowed" : "kept at the game's own timing");
    }
    return local;
}

static void FitBattleHud()
{
    if (!g_fitHud || g_windowWidth <= 0 || g_windowHeight <= 0) return;

    BYTE* world = *(BYTE**)World;
    BYTE* state = world != nullptr ? *(BYTE**)(world + WorldGameState) : nullptr;
    if (!IsA(state, BattleStateClass)) return;

    BYTE* actor = *(BYTE**)(state + BattleTopHud);
    BYTE* root = actor != nullptr ? *(BYTE**)(actor + ActorRoot) : nullptr;
    if (root == nullptr) return;

    // The game's own size for each panel, and the size it was last given here.
    struct Panel
    {
        BYTE* part;
        int index;
        int game[2];
        int set[2];
        float scale;
        float setScale;
    };
    static Panel panels[8];
    float wider = Wider();
    BYTE** parts = *(BYTE***)(root + PartChildren);
    int count = min(*(int*)(root + PartChildren + 8), (int)_countof(panels));
    if (parts == nullptr || count <= 0) return;

    // Match by component when the game inserts another child ahead of it.
    for (int i = 0; i < count; i++)
    {
        if (parts[i] == nullptr || panels[i].part == parts[i]) continue;

        for (Panel& saved : panels)
        {
            if (saved.part != parts[i]) continue;

            Panel previous = panels[i];
            panels[i] = saved;
            saved = previous;
            break;
        }
    }

    for (int i = 0; i < count; i++)
    {
        BYTE* part = parts[i];
        if (!IsA(part, WidgetPartClass)) continue;

        int* now = (int*)(part + PartDrawSize);
        BYTE* hud = *(BYTE**)(part + PartWidget);
        float& scale = *(float*)(part + PartScale);
        if (now[0] <= 0 || now[1] <= 0 || now[0] > 16384 || now[1] > 16384 || hud == nullptr ||
            !std::isfinite(scale) || scale <= 0) continue;

        int index = *(int*)(part + ObjectIndex);
        if (index < 0) continue;
        Panel& panel = panels[i];
        if (panel.part != part || panel.index != index)
        {
            panel = { part, index, { now[0], now[1] }, { now[0], now[1] }, scale, scale };
        }
        for (int axis = 0; axis < 2; axis++)
        {
            if (now[axis] != panel.set[axis]) panel.game[axis] = panel.set[axis] = now[axis];
        }
        if (scale != panel.setScale) panel.scale = panel.setScale = scale;

        // The game sets its drawing resolution when the fight starts. Redraw at the
        // new pixel density when the 16:9 area grows, keeping the original layout.
        float fitted = min((float)g_windowWidth, g_windowHeight * MenuAspect);
        float across = (float)panel.game[0];
        float wanted = panel.scale;
        if (g_resizeHud && fitted > panel.game[0] + 1 && fabsf(panel.scale * LayoutWidth - panel.game[0]) <= 1)
        {
            across = fitted;
            wanted = fitted / LayoutWidth;
        }

        float wide = across * max(wider, 1.0f);
        float tall = panel.game[1] * (wanted / panel.scale) / min(wider, 1.0f);
        if (wide > 16384 || tall > 16384) continue;

        int width = (int)(wide + 0.5f);
        int height = (int)(tall + 0.5f);
        if (scale != wanted)
        {
            Log("Fight HUD panel %d draw scale %.5f to %.5f for a %ldx%ld window", i, scale, wanted, g_windowWidth, g_windowHeight);
            scale = panel.setScale = wanted;
        }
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
        float* offset = (float*)(hud + WidgetOffset);
        float moved[2] = { (width - across) / 2.0f / scale, offset[1] };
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
    bool page;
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

struct Area
{
    float x;
    float y;
    float width;
    float height;
};
static constexpr Area WholePage = { 0, 0, LayoutWidth, LayoutHeight };

// Where a part sits on its canvas, from its anchors, offsets and pivot.
static Area PlaceOf(const Area& canvas, BYTE* slot, BYTE* part, bool image)
{
    const float* layout = (float*)(slot + SlotLayout);
    const float whole[2] = { canvas.width, canvas.height };
    float at[2];
    float size[2];
    for (int i = 0; i < 2; i++)
    {
        float from = layout[4 + i] * whole[i];
        float to = layout[6 + i] * whole[i];
        bool pinned = layout[4 + i] == layout[6 + i];
        size[i] = pinned ? layout[2 + i] : to - from - layout[i] - layout[2 + i];
        if (pinned && image && (slot[SlotSizedByContent] & 1) != 0) size[i] = ((float*)(part + ImageSize))[i];
        at[i] = from + layout[i] - (pinned ? layout[8 + i] * size[i] : 0);
    }

    return { canvas.x + at[0], canvas.y + at[1], size[0], size[1] };
}

static bool CoversCanvas(BYTE* slot, BYTE* part, bool image)
{
    Area place = PlaceOf(WholePage, slot, part, image);
    return fabsf(place.x) <= 8 && fabsf(place.y) <= 8 && fabsf(place.width - LayoutWidth) <= 8 && fabsf(place.height - LayoutHeight) <= 8;
}

static bool Visible(BYTE* widget)
{
    return widget[WidgetVisibility] != Collapsed && widget[WidgetVisibility] != Hidden;
}

static void Show(BYTE* widget, bool show)
{
    BYTE wanted = show ? ShownNotClickable : Collapsed;
    if (widget[WidgetVisibility] == wanted) return;

    (*(void (**)(BYTE*, BYTE))(*(BYTE**)widget + SetVisibilitySlot))(widget, wanted);
}

static const PagePicture* PagePictureOf(BYTE* image)
{
    BYTE* picture = *(BYTE**)(image + ImagePicture);
    if (picture == nullptr) return nullptr;

    char name[96];
    NameOf(picture, name, sizeof(name));
    for (const PagePicture& entry : PagePictures)
    {
        if (strcmp(entry.picture, name) == 0) return &entry;
    }

    return nullptr;
}

static bool FillsPage(const Area& place)
{
    return place.x <= 8 && place.y <= 8 && place.x + place.width >= LayoutWidth - 8 && place.y + place.height >= LayoutHeight - 8;
}

// The game rounds its menu area down to whole pixels, so three of them end two pixels short of a 48:9 window.
static constexpr float EdgeReach = 1.002f;

static void StretchCover(BYTE* cover, bool underPage = false)
{
    float wider = Wider();
    const float stretched[2] = { wider > 1.0f ? wider * EdgeReach : 1.0f, wider < 1.0f ? EdgeReach / wider : 1.0f };
    const float unchanged[2] = { 1, 1 };
    const float* wanted = underPage ? unchanged : stretched;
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
// does a blur drawn over one, unless the picture is a page that is carried on.
static int StretchCovers(BYTE* widget, int depth, bool underPage = false)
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
        return StretchCovers(root, depth + 1, underPage);
    }

    BYTE** slots = *(BYTE***)(widget + PanelSlots);
    int count = *(int*)(widget + PanelSlots + 8);
    if (!IsA(widget, PanelClass)) return 0;

    // Borders and the boxes that size a screen hold one thing.
    if (!IsA(widget, CanvasClass)) return count == 1 && slots[0] != nullptr ? StretchCovers(*(BYTE**)(slots[0] + SlotContent), depth + 1, underPage) : 0;

    bool picture = false;
    int stretched = 0;
    int page = -1;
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

            // A page hides whatever is under it. Stretched, that would show beside the page.
            if (pass == 0 && image && Visible(part) && FillsPage(PlaceOf(WholePage, slot, part, image)) && PagePictureOf(part) != nullptr) page = i;
            bool under = underPage || i < page;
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
            bool blur = (!picture || page >= 0) && IsA(part, BlurClass);
            if (colour)
            {
                char name[96];
                NameOf(part, name, sizeof(name));
                if (strcmp(name, ArtworkPart) == 0) continue;
            }

            if (colour || blur)
            {
                // The pictures drawn after a blur can come out uncut, and a page is wider than the menus.
                if (blur && under) Show(part, false);
                StretchCover(part, under);
                stretched++;
            }
            else if (!image)
            {
                stretched += StretchCovers(part, depth + 1, under);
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

// The Journal opens its artwork and music pages as screens, then moves them inside itself. One of those is
// on show when everything around it is.
static bool InSight(BYTE* widget)
{
    for (int depth = 0; widget != nullptr && depth < 32; depth++)
    {
        if (!Visible(widget)) return false;

        BYTE* slot = *(BYTE**)(widget + WidgetSlot);
        if (slot != nullptr)
        {
            widget = *(BYTE**)(slot + SlotPanel);
            continue;
        }

        if (IsA(widget, UserWidgetClass)) return OnShow(widget);

        BYTE* tree = *(BYTE**)(widget + ObjectOwner);
        widget = tree != nullptr ? *(BYTE**)(tree + ObjectOwner) : nullptr;
    }

    return false;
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

static void CopyPicture(BYTE* to, BYTE* from)
{
    (*(void (**)(BYTE*, BYTE*))(*(BYTE**)to + SetBrushSlot))(to, from + ImageBrush);
}

// One picture of a page, where it sits, and the strip it is cut to if it has one.
struct PageLayer
{
    BYTE* part;
    Area place;
    Area strip;
    BYTE sides;
    float plain;
};

struct PageLayers
{
    PageLayer layers[8];
    int count;
};

static void FindPageLayers(BYTE* widget, const Area& place, const Area& strip, PageLayers& found, int depth)
{
    if (widget == nullptr || depth > 16) return;

    if (IsA(widget, UserWidgetClass))
    {
        BYTE* tree = *(BYTE**)(widget + UserWidgetTree);
        if (tree != nullptr) FindPageLayers(*(BYTE**)(tree + TreeRoot), place, strip, found, depth + 1);
        return;
    }

    if (IsA(widget, ImageClass))
    {
        BYTE* picture = *(BYTE**)(widget + ImagePicture);
        if (picture == nullptr || found.count == _countof(found.layers)) return;

        for (int i = 0; i < found.count; i++)
        {
            if (*(BYTE**)(found.layers[i].part + ImagePicture) == picture) return;
        }

        const PagePicture* entry = PagePictureOf(widget);
        if (entry != nullptr) found.layers[found.count++] = { widget, place, strip, entry->sides, entry->plain };
        return;
    }

    if (!IsA(widget, PanelClass)) return;

    BYTE** slots = *(BYTE***)(widget + PanelSlots);
    int count = *(int*)(widget + PanelSlots + 8);
    for (int i = 0; i < count; i++)
    {
        BYTE* part = slots[i] != nullptr ? *(BYTE**)(slots[i] + SlotContent) : nullptr;
        if (part == nullptr || !Visible(part)) continue;

        Area at = IsA(slots[i], CanvasSlotClass) ? PlaceOf(place, slots[i], part, IsA(part, ImageClass)) : place;
        bool cut = part[WidgetClipping] != ClipLikeParent && at.height < LayoutHeight;
        FindPageLayers(part, at, cut ? at : strip, found, depth + 1);
    }
}

// A page is only one when its first picture covers all of it.
static bool FindPage(BYTE* screen, PageLayers& found)
{
    found.count = 0;
    FindPageLayers(screen, WholePage, WholePage, found, 0);
    return found.count > 0 && FillsPage(found.layers[0].place);
}

// Mirrored copies of a page on all four sides of it. Kept for the next time the same page is opened.
struct PageCopies
{
    Screen screen;
    char name[96];
    BYTE* shown;
    PageLayers from;
    void* pictures[8];
    BYTE* copies[8][8];
    BYTE* figure[2];
};
static PageCopies g_pages[24];
static constexpr float Overlap = 16;

// The art stops right at the page's edge and its last pixels come out dark or bright. Drawn this much larger, on
// the page and in the copies, they are out of sight.
static float Growth(const PageLayer& layer)
{
    return layer.sides == BothSides ? 1 + 2 * Overlap / LayoutWidth : 1;
}

// A header is not as tall as the page, and its line has to stay where it is.
static float GrowthDown(const PageLayer& layer)
{
    return layer.place.height >= LayoutHeight && layer.strip.height >= LayoutHeight ? Growth(layer) : 1;
}

static bool MakePageCopies(PageCopies& page, BYTE* owner)
{
    // Room for one copy on every side. The page itself is drawn over the middle.
    BYTE* tree;
    BYTE* canvas;
    BYTE* widget = MakeScreen(owner, tree, canvas);
    BYTE* room = widget != nullptr ? AddLayer(CanvasClass, tree, canvas, -LayoutWidth, -LayoutHeight, 3 * LayoutWidth + Overlap, 3 * LayoutHeight) : nullptr;
    if (room == nullptr) return false;

    room[WidgetClipping] = ClipToOwnSize;
    for (int i = 0; i < page.from.count; i++)
    {
        const PageLayer& layer = page.from.layers[i];
        memset(page.copies[i], 0, sizeof(page.copies[i]));
        if ((layer.sides & Repeats) == 0) continue;

        const Area& at = layer.place;
        for (int copy = 0; copy < 3; copy++)
        {
            BYTE* repeat = AddLayer(ImageClass, tree, room, LayoutWidth + at.x + (copy - 1) * at.width, LayoutHeight + at.y, at.width, at.height);
            if (repeat == nullptr) return false;

            page.copies[i][4 + copy] = repeat;
        }
    }

    // The other pictures are a little bigger than the page and empty out there, so each copy is cut to one
    // page. It reaches a little way under the page, or a black line would show where they meet.
    // A see-through one doesn't, it would be drawn twice there.
    float overlap = page.from.layers[0].plain > 0 ? 0 : Overlap;
    BYTE* sides[4];
    const float corners[4][2] = { { 0, LayoutHeight }, { 2 * LayoutWidth - overlap, LayoutHeight }, { LayoutWidth, 0 }, { LayoutWidth, 2 * LayoutHeight - overlap } };
    for (int side = 0; side < 4; side++)
    {
        sides[side] = AddLayer(CanvasClass, tree, room, corners[side][0], corners[side][1],
            LayoutWidth + (side == 0 ? overlap : side == 1 ? overlap + Overlap : 0), LayoutHeight + (side < 2 ? 0 : overlap));
        if (sides[side] == nullptr) return false;

        sides[side][WidgetClipping] = ClipToBounds;
    }

    for (int i = 0; i < page.from.count; i++)
    {
        const PageLayer& layer = page.from.layers[i];
        const Area& at = layer.place;
        bool strip = layer.strip.height < LayoutHeight;
        bool folded = layer.plain > 0;
        bool turned = !folded && (layer.sides & Repeats) == 0;
        const bool wanted[4] = { turned && (layer.sides & ToLeft) != 0, turned && (layer.sides & ToRight) != 0, !strip, !strip };
        for (int fold = 0; folded && fold < 6; fold++)
        {
            // Turned over every other time, so each strip meets the last one.
            int step = fold / 2;
            bool left = fold % 2 == 0;
            bool turned = left == (step % 2 == 0);
            BYTE* on = AddLayer(CanvasClass, tree, room, left ? LayoutWidth - (step + 1) * layer.plain : 2 * LayoutWidth + step * layer.plain, LayoutHeight, layer.plain);
            if (on == nullptr) return false;

            on[WidgetClipping] = ClipToBounds;
            BYTE* copy = AddLayer(ImageClass, tree, on, turned ? layer.plain - at.x - at.width : at.x, at.y, at.width, at.height);
            if (copy == nullptr) return false;

            float* scale = (float*)(copy + WidgetScale);
            scale[0] = turned ? -Growth(layer) : Growth(layer);
            scale[1] = GrowthDown(layer);
            page.copies[i][2 + fold] = copy;
        }

        for (int side = 0; side < 4; side++)
        {
            if (!wanted[side]) continue;

            BYTE* on = strip ? AddLayer(CanvasClass, tree, sides[side], 0, layer.strip.y, LayoutWidth + 2 * Overlap, layer.strip.height) : sides[side];
            if (on == nullptr) return false;

            if (strip) on[WidgetClipping] = ClipToBounds;
            float x = side < 2 ? LayoutWidth + (side == 1 ? overlap : 0) - at.x - at.width : at.x;
            float y = strip ? at.y - layer.strip.y : side < 2 ? at.y : LayoutHeight + (side == 3 ? overlap : 0) - at.y - at.height;
            BYTE* copy = AddLayer(ImageClass, tree, on, x, y, at.width, at.height);
            if (copy == nullptr) return false;

            float* scale = (float*)(copy + WidgetScale);
            scale[0] = side < 2 ? -Growth(layer) : Growth(layer);
            scale[1] = side < 2 ? GrowthDown(layer) : -GrowthDown(layer);
            page.copies[i][folded ? side - 2 : side] = copy;
        }
    }

    page.screen = { widget, *(int*)(widget + ObjectIndex) };
    return true;
}

static void HidePages(const PageCopies* but)
{
    for (PageCopies& page : g_pages)
    {
        if (&page != but && IsAlive(page.screen)) Show(page.screen.widget, false);
    }
}

static bool ShowPageCopies(const Screen& menu)
{
    char name[96];
    NameOf(*(BYTE**)(menu.widget + ObjectClass), name, sizeof(name));
    PageCopies* page = nullptr;
    for (PageCopies& entry : g_pages)
    {
        bool alive = IsAlive(entry.screen);
        if (alive && strcmp(entry.name, name) == 0)
        {
            page = &entry;
            break;
        }

        if (page == nullptr && !alive) page = &entry;
    }

    if (page == nullptr) return false;

    bool made = IsAlive(page->screen);
    if (!made || page->shown != menu.widget)
    {
        PageLayers found;
        if (!FindPage(menu.widget, found)) return false;

        if (made && found.count != page->from.count)
        {
            Show(page->screen.widget, false);
            made = false;
        }

        if (!made) *page = {};
        page->from = found;
        if (!made && !MakePageCopies(*page, *(BYTE**)(menu.widget + ObjectOwner))) return false;

        strcpy_s(page->name, name);
        memset(page->pictures, 0, sizeof(page->pictures));
        for (int i = 0; i < _countof(PageFigure); i++)
        {
            page->figure[i] = FindPicture(menu.widget, PageFigure[i], 0);
        }

        for (int i = 0; i < found.count; i++)
        {
            const float grown[2] = { Growth(found.layers[i]), GrowthDown(found.layers[i]) };
            if (grown[0] != 1) ((void (*)(BYTE*, unsigned __int64))SetWidgetScale.at)(found.layers[i].part, *(unsigned __int64*)grown);
        }

        BYTE* past = FindPicture(menu.widget, PagePastEdge, 0);
        if (past != nullptr && past[WidgetClipping] == ClipLikeParent) ((void (*)(BYTE*, BYTE))SetClipping.at)(past, ClipToOwnSize);
        page->shown = menu.widget;
    }

    for (int i = 0; i < page->from.count; i++)
    {
        BYTE* part = page->from.layers[i].part;
        void* picture = *(void**)(part + ImagePicture);
        if (picture == nullptr) continue;

        // The music page gets its tint after it has opened.
        for (BYTE* copy : page->copies[i])
        {
            if (copy == nullptr || memcmp(copy + ImageColour, part + ImageColour, 4 * sizeof(float)) == 0) continue;

            ((void (*)(BYTE*, const float*))SetImageColour.at)(copy, (float*)(part + ImageColour));
        }

        if (picture == page->pictures[i]) continue;

        for (BYTE* copy : page->copies[i])
        {
            if (copy != nullptr) CopyPicture(copy, part);
        }

        page->pictures[i] = picture;
    }

    // On a taller window the character moves down with the bottom edge, or it would be cut off above it.
    float down = LayoutHeight * (1.0f / min(Wider(), 1.0f) - 1.0f) / 2;
    for (BYTE* part : page->figure)
    {
        if (part == nullptr) continue;

        const float moved[2] = { ((float*)(part + WidgetOffset))[0], down };
        if (((float*)(part + WidgetOffset))[1] == down) continue;

        ((void (*)(BYTE*, unsigned __int64))SetWidgetOffset.at)(part, *(unsigned __int64*)moved);
        if (part[WidgetClipping] == ClipLikeParent) ((void (*)(BYTE*, BYTE))SetClipping.at)(part, ClipToOwnSize);
    }

    HidePages(page);
    BYTE* widget = page->screen.widget;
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
        if ((screen.art == nullptr && !screen.page) || !IsAlive(screen) || !InSight(screen.widget)) continue;
        if (menu == nullptr || screen.opened > menu->opened) menu = &screen;
    }

    bool alive = IsAlive(g_backdrop.screen);
    if (menu != nullptr && menu->page)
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
                    "The page of %s carried on past its edges with copies of its pictures", name);
                loggedMenu = menu->widget;
                loggedWider = wider;
            }

            return;
        }

        Log("The page copies could not be made, the sides stay as they are");
        menu->page = false;
        return;
    }

    HidePages(nullptr);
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
    float width = LayoutWidth * max(wider, 1.0f) * EdgeReach;
    float height = LayoutHeight / min(wider, 1.0f) * EdgeReach;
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

// Grand Bruise's menu has its pattern on a panel in the scene, behind the character.
static const char* const SceneMenu = "Allset_AB_Home_V2_C";
static const char* const ScenePattern = "ABHome_BG_C";
static Screen g_sceneMenu;

static bool AddPatternCopies(BYTE* pattern)
{
    PageLayers found;
    if (!FindPage(pattern, found)) return false;

    // The canvas is on show already and would give each copy the wrong size, so they go in one of their
    // own first.
    BYTE* from = found.layers[0].part;
    BYTE* tree = *(BYTE**)(pattern + UserWidgetTree);
    BYTE* holder = Make(CanvasClass, tree);
    if (holder == nullptr) return false;

    holder[WidgetVisibility] = ShownNotClickable;
    const float corners[4][2] = { { -LayoutWidth, 0 }, { LayoutWidth, 0 }, { 0, -LayoutHeight }, { 0, LayoutHeight } };
    for (int side = 0; side < 4; side++)
    {
        BYTE* copy = AddLayer(ImageClass, tree, holder, corners[side][0], corners[side][1]);
        if (copy == nullptr) return false;

        ((float*)(copy + WidgetScale))[side < 2 ? 0 : 1] = -1;
        CopyPicture(copy, from);
    }

    return ((BYTE* (*)(BYTE*, BYTE*))AddChild.at)(*(BYTE**)(*(BYTE**)(from + WidgetSlot) + SlotPanel), holder) != nullptr;
}

static BYTE* FindScenePanel()
{
    int count = *(int*)(ObjectTable + ObjectCount);
    for (int i = 0; i < count; i++)
    {
        BYTE* block = (*(BYTE***)ObjectTable)[i >> 16];
        BYTE* entry = block != nullptr ? block + (i & 0xFFFF) * ObjectEntrySize : nullptr;
        BYTE* part = entry != nullptr ? *(BYTE**)entry : nullptr;
        if (part == nullptr || (*(DWORD*)(entry + ObjectEntryFlags) & BeingDestroyed) != 0 || !IsA(part, WidgetPartClass)) continue;

        BYTE* pattern = *(BYTE**)(part + PartWidget);
        if (pattern == nullptr) continue;

        char name[96];
        NameOf(*(BYTE**)(pattern + ObjectClass), name, sizeof(name));
        if (strcmp(name, ScenePattern) == 0) return part;
    }

    return nullptr;
}

static void WidenScenePanel()
{
    static Screen panel;
    static ULONGLONG nextLook;
    if (!g_fillBehind || !g_fitHud || !IsAlive(g_sceneMenu) || !OnShow(g_sceneMenu.widget)) return;

    if (!IsAlive(panel))
    {
        ULONGLONG now = GetTickCount64();
        if (now < nextLook) return;

        nextLook = now + 500;
        BYTE* part = FindScenePanel();
        if (part == nullptr) return;

        if (!AddPatternCopies(*(BYTE**)(part + PartWidget)))
        {
            Log("The pattern behind %s could not be carried on, the sides stay black", SceneMenu);
            g_sceneMenu = {};
            return;
        }

        panel = { part, *(int*)(part + ObjectIndex) };
    }

    float wider = min(Wider(), 3.0f);
    const float size[2] = { LayoutWidth * max(wider, 1.0f), LayoutHeight / min(wider, 1.0f) };
    int* now = (int*)(panel.widget + PartDrawSize);
    if (now[0] == (int)size[0] && now[1] == (int)size[1]) return;

    Log("Pattern behind %s drawn at %.0fx%.0f instead of %dx%d", SceneMenu, size[0], size[1], now[0], now[1]);
    ((void (*)(BYTE*, unsigned __int64))SetDrawSize.at)(panel.widget, *(unsigned __int64*)size);
    const float moved[2] = { (size[0] - LayoutWidth) / 2, (size[1] - LayoutHeight) / 2 };
    ((void (*)(BYTE*, unsigned __int64))SetWidgetOffset.at)(*(BYTE**)(panel.widget + PartWidget), *(unsigned __int64*)moved);
}

// The Survival results have a see-through panel down the right side that stopped at the 16:9 edge. Copies
// turned over at its edges carry it on to the right, above and below.
static const char* const PanelScreen = "Allset_Survival_Result_Bonus_01_C";
static const char* const PanelPicture = "Bg_Pat";

static void CarryPanelOn(BYTE* screen)
{
    BYTE* from = FindPicture(screen, PanelPicture, 0);
    BYTE* slot = from != nullptr ? *(BYTE**)(from + WidgetSlot) : nullptr;
    if (slot == nullptr || !IsA(slot, CanvasSlotClass)) return;

    static Screen done;
    if (done.widget == screen && IsAlive(done)) return;

    done = { screen, *(int*)(screen + ObjectIndex) };
    BYTE* tree = *(BYTE**)(screen + UserWidgetTree);
    Area at = PlaceOf(WholePage, slot, from, true);
    const float moves[3][2] = { { at.width, 0 }, { 0, -at.height }, { 0, at.height } };
    for (int side = 0; side < 3; side++)
    {
        BYTE* room = AddLayer(CanvasClass, tree, *(BYTE**)(slot + SlotPanel), at.x + moves[side][0], at.y + moves[side][1], at.width, at.height);
        BYTE* copy = room != nullptr ? AddLayer(ImageClass, tree, room, 0, 0, at.width, at.height) : nullptr;
        if (copy == nullptr)
        {
            Log("The panel of %s could not be carried on, it ends at the 16:9 edge", PanelScreen);
            return;
        }

        room[WidgetClipping] = ClipToOwnSize;
        ((float*)(copy + WidgetScale))[side == 0 ? 0 : 1] = -1;
        memcpy(copy + ImageColour, from + ImageColour, 4 * sizeof(float));
        CopyPicture(copy, from);
    }

    Log("The %.0fx%.0f panel of %s carried on past its edges", at.width, at.height, PanelScreen);
}

// The character on the total results is cut off at the 16:9 edge, sword and all. The box they are cut to
// reaches further left, and they stay where they are.
static const char* const FigureScreen = "Allset_Survival_TotalResult_C";
static const char* const FigurePicture = "CharImage";
static constexpr float FigureRoom = 480;

static void UncutFigure(BYTE* screen)
{
    BYTE* figure = FindPicture(screen, FigurePicture, 0);
    BYTE* slot = figure != nullptr ? *(BYTE**)(figure + WidgetSlot) : nullptr;
    if (slot == nullptr || !IsA(slot, CanvasSlotClass)) return;

    BYTE* box = *(BYTE**)(slot + SlotPanel);
    BYTE* boxSlot = *(BYTE**)(box + WidgetSlot);
    if (box[WidgetClipping] != ClipToBounds || boxSlot == nullptr || !IsA(boxSlot, CanvasSlotClass)) return;

    float* boxLayout = (float*)(boxSlot + SlotLayout);
    boxLayout[0] -= FigureRoom;
    boxLayout[2] += FigureRoom;
    ((float*)(slot + SlotLayout))[0] += FigureRoom;
    box[WidgetClipping] = ClipToOwnSize;
    Log("The character of %s is let past the 16:9 edge, cut %.0f further left", FigureScreen, FigureRoom);
}

static void AddToScreenHook(BYTE* widget, void* player, int order)
{
    int covers = StretchCovers(widget, 0);
    char name[96];
    NameOf(*(BYTE**)(widget + ObjectClass), name, sizeof(name));
    if (g_fillBehind && strcmp(name, PanelScreen) == 0) CarryPanelOn(widget);
    if (strcmp(name, FigureScreen) == 0) UncutFigure(widget);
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

    BYTE* art = nullptr;
    for (const MenuArt& entry : MenuArts)
    {
        if (!g_fillBehind || strcmp(entry.screen, name) != 0) continue;

        art = FindPicture(widget, entry.image, 0);
        if (art == nullptr) Log("Picture %s not found in %s, no blurred copy of it", entry.image, name);
    }

    PageLayers layers;
    bool page = g_fillBehind && art == nullptr && FindPage(widget, layers);
    if (strcmp(name, SceneMenu) == 0) g_sceneMenu = { widget, *(int*)(widget + ObjectIndex) };
    static DWORD opened;
    if (place != nullptr) *place = { widget, *(int*)(widget + ObjectIndex), art, page, player, ++opened };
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
#include "Console.h"

static __int64 ViewPointHook(void* player, BYTE* view, int stereo)
{
    __int64 result = g_viewPoint(player, view, stereo);
    Battle::BlendView(player, view);
    Console::Follow(player);
    ReadWindowSize();
    SaveNativeResolution();
    FitBattleHud();
    RefitCovers();
    FillBehindMenus();
    WidenScenePanel();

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
    Lobby::Draw();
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
    if (width <= 0 || height <= 0) return result;

    static NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    frame.client = { 0, 0, (double)g_windowWidth, (double)g_windowHeight };
    frame.viewport = { (double)rect[0], (double)rect[1], (double)width, (double)height };

    bool fit = Wider() != 1.0f;
    int menuWidth = fit ? min(width, (int)(height * MenuAspect + 0.5f)) : width;
    int menuHeight = fit ? min(height, (int)(width / MenuAspect + 0.5f)) : height;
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
    frame.menu = { { 0, 0, LayoutWidth, LayoutHeight }, { (double)rect[0], (double)rect[1], (double)menuWidth, (double)menuHeight } };
    display.report(frame, Log);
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

    static BYTE* pending;
    BYTE* settings = *(BYTE**)Settings;
    if (pending != nullptr)
    {
        if (settings == pending && *(BYTE**)(settings + SaveStep) == SaveCallback) return;

        g_saveNative = false;
        bool saved = settings == pending && *(BYTE**)(settings + SaveStep) == nullptr && *(int*)(settings + SaveStatus) == 0;
        pending = nullptr;
        if (!saved)
        {
            Log("The first-launch resolution save failed or changed steps. It will be tried again next launch.");
            return;
        }

        if (WritePrivateProfileStringA("Internal", "NativeResolutionSet", "1", g_iniPath))
        {
            Log("The game saved the first-launch resolution. NativeResolutionSet is now 1.");
        }
        else
        {
            Log("The game saved the first-launch resolution but writing NativeResolutionSet failed with error %lu.", GetLastError());
        }
        return;
    }

    if (settings == nullptr || *(void**)(settings + SaveStep) != nullptr || settings[SavingAllowed] == 0) return;

    if (!((BYTE (*)(BYTE*))SaveSettings.at)(settings) || *(BYTE**)(settings + SaveStep) != SaveCallback)
    {
        g_saveNative = false;
        Log("The game did not accept the first-launch resolution save. It will be tried again next launch.");
        return;
    }
    pending = settings;
    Log("Asked the game to save the first-launch resolution");
}

// Runs the notice's step without the notice, then goes where closing it would have gone.
static char BootStepHook(BYTE* state)
{
    if (state[NextBootStep] != StepNotice) return g_bootStep(state);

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
    if (*TitlePart == PartLogos)
    {
        *TitlePart = PartTitle;
        Log("Skipped the logos");
    }

    return g_titleStart(state);
}

static void ReadWalkSettings()
{
    char enabled[16], value[16];
    GetPrivateProfileStringA("General", "WideWalkArea", "0", enabled, sizeof(enabled), g_iniPath);
    GetPrivateProfileStringA("General", "WalkAreaPercent", "100", value, sizeof(value), g_iniPath);
    int percent = WalkArea::Percent(enabled, value);
    static bool first = true;
    if (!first && percent == g_walkPercent) return;

    first = false;
    InterlockedExchange(&g_walkPercent, percent);
    Log("WideWalkArea %s, using %d%% of the extra width in offline fights. Online and replay limits stay at 16:9.",
        percent ? "on" : "off or invalid", percent);
}

static int WalkRoom(BYTE*& view, BYTE* fight, DWORD left, DWORD right)
{
    int percent = g_walkPercent;
    if (!percent) return 0;
    BYTE* world = *(BYTE**)World;
    BYTE* state = world != nullptr ? *(BYTE**)(world + WorldGameState) : nullptr;
    if (!IsA(state, BattleStateClass)) return 0;

    BYTE* current = *(BYTE**)(state + FightView);
    if (!current || (view && current != view) || (fight && fight != *(BYTE**)(state + BattleSimulation))) return 0;
    view = current;

    int mode = ((int (*)())(GameMode.at - GameModeStart))();
    bool network = (state[NetworkFlags] & 1) != 0;
    bool allowed = WalkArea::Offline(mode, network);
    WalkArea::Bounds edges{ *(int*)(view + left), *(int*)(view + right) };
    WalkArea::Bounds stage{ *(int*)(view + StageLeft), *(int*)(view + StageRight) };
    int room = allowed ? WalkArea::Extra(edges, stage, Wider(), percent) : 0;
    static int lastMode = -1, lastPercent, lastWidth, lastHeight;
    static bool lastNetwork;
    if (fight && (mode != lastMode || network != lastNetwork || percent != lastPercent ||
        g_windowWidth != lastWidth || g_windowHeight != lastHeight))
    {
        lastMode = mode;
        lastNetwork = network;
        lastPercent = percent;
        lastWidth = g_windowWidth;
        lastHeight = g_windowHeight;
        if (room)
        {
            Log("Walk area in mode %d: %d to %d instead of %d to %d at %dx%d. Stage walls stay at %d and %d.",
                mode, edges.left - room, edges.right + room, edges.left, edges.right, lastWidth, lastHeight, stage.left, stage.right);
        }
        else
        {
            Log("Walk area in mode %d left at %d to %d: %s.", mode, edges.left, edges.right,
                network ? "network battle" : !allowed ? "protected mode" : "no extra space");
        }
    }
    return room;
}

// KeepInView iterates this same live list. An action's event 13 can do anything,
// so require the straight shot's own removal command before changing its deadline.
static void ExtendShots(BYTE* fight, int room)
{
    constexpr DWORD countOffset = 0x1018, objectList = 0x14C0;
    constexpr DWORD fighter = 0x20, age = 0x1C8, speedX = 0x548, speedY = 0x54C;
    constexpr DWORD event13 = 0x1530, deadline = 0x1558, actionName = 0x4050, removed = 0x4210;
    int count = *(int*)(fight + countOffset);
    if (count <= 0 || count > 256) return;
    BYTE** objects = (BYTE**)(fight + objectList);
    for (int i = 0; i < count; i++)
    {
        BYTE* object = objects[i];
        if (!object) break;
        if (object[fighter]) continue;

        int& timer = *(int*)(object + deadline);
        int speed = *(int*)(object + speedX);
        int ticks = WalkArea::Expiry(*(int*)(object + age), timer, speed, *(int*)(object + speedY), room);
        if (timer == ticks || memcmp(object + actionName, "SpecialShot", sizeof("SpecialShot")) != 0) continue;

        // Event 13: remove self, end handler. Don't extend a different script
        // with the same action name, or a shot already hit or dispelled.
        constexpr int removeSelf[] = { 21, 13, 2203, 23, 22 };
        const int* handler = *(const int**)(object + event13);
        int commands[_countof(removeSelf)];
        if (object[removed] || !handler ||
            !ReadProcessMemory(GetCurrentProcess(), handler, commands, sizeof(commands), nullptr) ||
            memcmp(commands, removeSelf, sizeof(commands)) != 0) continue;

        Log("SpecialShot expiry %d to %d ticks for %d extra units. Speed stays at %d.", timer, ticks, room * 2, speed);
        timer = ticks;
    }
}

static __int64 KeepInViewHook(BYTE* fight)
{
    BYTE* view = nullptr;
    int room = fight ? WalkRoom(view, fight, WalkLeft, WalkRight) : 0;
    if (!room) return g_keepInView(fight);

    if (g_extendShots)
    {
        int visible = *(int*)(view + WalkRight) - *(int*)(view + WalkLeft);
        int stage = *(int*)(view + StageRight) - *(int*)(view + StageLeft);
        ExtendShots(fight, WalkArea::ShotRoom(room, visible, stage));
    }
    WalkArea::Expanded edges{ (int*)(view + WalkLeft), (int*)(view + WalkRight), room };
    return g_keepInView(fight);
}

static __int64 FollowFightersHook(BYTE* view, char restart)
{
    int room = view && !restart ? WalkRoom(view, nullptr, FollowLeft, FollowRight) : 0;
    if (!room) return g_followFighters(view, restart);

    WalkArea::Expanded edges{ (int*)(view + FollowLeft), (int*)(view + FollowRight), room };
    return g_followFighters(view, restart);
}

static void AssistHook(BYTE* actor, int kind)
{
    BYTE* view = nullptr;
    int room = actor && kind == 2 && actor[0x20] && !memcmp(actor + 0x4050, "AssistAttack", sizeof("AssistAttack"))
        ? WalkRoom(view, nullptr, WalkLeft, WalkRight) : 0;
    if (!room)
    {
        g_assist(actor, kind);
        return;
    }

    WalkArea::Expanded edges{ (int*)(view + WalkLeft), (int*)(view + WalkRight), room };
    g_assist(actor, kind);
    Log("AssistAttack entered at %d with %d extra units per side.", *(int*)(actor + 0x3D8), room);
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
        ReadWalkSettings();
        Lobby::ReadSetting();
        Battle::ReadSettings();
        PostProcessing::ReadSettings();
        Console::ReadSetting();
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
    if (Settings == nullptr || !Found(SaveSettings) || !Found(SaveResult)) return false;

    // The callback starts with the write request. Its second pass checks the result.
    constexpr int check = 0xB4;
    SaveCallback = AddressIn(SaveSettings, 33, check + 40);
    if (SaveCallback == nullptr || SaveCallback + check != SaveResult.at) return false;

    SaveStatus = *(DWORD*)(SaveResult.at + 2);
    SavingAllowed = *(DWORD*)(SaveSettings.at + 13);
    SaveStep = *(DWORD*)(SaveSettings.at + 40);
    Log("Saving allowed at %X, save step at %X, result at %X", SavingAllowed, SaveStep, SaveStatus);
    return SaveStep % 8 == 0 && SavingAllowed > SaveStep && SavingAllowed - SaveStep < 0x1000 &&
        SaveStatus % 4 == 0 && SaveStatus > SavedVSync && SaveStatus < SaveStep && SaveStep - SaveStatus < 0x40000 &&
        *(DWORD*)(SaveResult.at + 23) == SaveStep + 0x808;
}

// What tells an offline fight from an online one.
static bool ResolveFightMode()
{
    if (!Found(GameMode) || !Found(BattleStateClass) || !Found(LobbyTraining) || !CallsTarget(BattleNetwork, 1, NetworkMode) ||
        GameMode.at < g_base + GameModeStart || !ReadableImageRange(GameMode.at - g_base - GameModeStart, GameModeStart) ||
        memcmp(GameMode.at - GameModeStart, "\x40\x53\x48\x83\xEC\x20", 6)) return false;

    NetworkFlags = *(DWORD*)(BattleNetwork.at + 7);
    TrainingFromLobby = *(DWORD*)(LobbyTraining.at + 8);
    Log("Battle network flag at %X, lobby training flag at %X.", NetworkFlags, TrainingFromLobby);
    return NetworkFlags == *(DWORD*)(BattleNetwork.at + 14) && NetworkFlags == *(DWORD*)(BattleNetwork.at + 20) &&
        NetworkFlags >= 0x800 && NetworkFlags < 0x2580 && TrainingFromLobby >= 0x200 && TrainingFromLobby < 0x1000;
}

static bool ResolveWalkArea()
{
    if (!Found(KeepInView) || !Found(FollowFighters) || !Found(FollowEdges) || !Found(GameMode) ||
        !CallsTarget(BattleNetwork, 1, NetworkMode)) return false;

    BYTE* code = KeepInView.at;
    if (!ReadableImageRange(code - g_base, 0xC3) || FollowEdges.at != FollowFighters.at + 0xEE ||
        GameMode.at < g_base + GameModeStart || !ReadableImageRange(GameMode.at - g_base - GameModeStart, GameModeStart) ||
        memcmp(GameMode.at - GameModeStart, "\x40\x53\x48\x83\xEC\x20", 6) ||
        memcmp(code + 0x4F, "\x48\x8B\xBF", 3) || memcmp(code + 0x9B, "\x8B\xB7", 2) ||
        memcmp(code + 0xA5, "\x8B\x8F", 2) || memcmp(code + 0x61, "\x69\x87", 2) ||
        memcmp(code + 0x83, "\x69\x87", 2)) return false;

    NetworkFlags = *(DWORD*)(BattleNetwork.at + 7);
    FightView = *(DWORD*)(code + 0x52);
    WalkLeft = *(DWORD*)(code + 0x9D);
    WalkRight = *(DWORD*)(code + 0xA7);
    FollowLeft = *(DWORD*)(FollowEdges.at + 2);
    FollowRight = *(DWORD*)(FollowEdges.at + 13);
    StageLeft = *(DWORD*)(code + 0x63);
    StageRight = *(DWORD*)(code + 0x85);
    Log("Battle network flag at %X, fight view at %X, follow %X/%X, walk %X/%X and stage %X/%X.",
        NetworkFlags, FightView, FollowLeft, FollowRight, WalkLeft, WalkRight, StageLeft, StageRight);

    return NetworkFlags == *(DWORD*)(BattleNetwork.at + 14) && NetworkFlags == *(DWORD*)(BattleNetwork.at + 20) &&
        NetworkFlags > FightView && NetworkFlags < 0x2580 && FightView == 0xA68 &&
        FollowLeft == 0x90 && FollowRight == FollowLeft + 4 && WalkLeft == 0x114 && WalkRight == WalkLeft + 4 &&
        StageLeft == 0x130 && StageRight == StageLeft + 4;
}

static bool ResolveShotTimer()
{
    return Found(BattleObjects) && BattleObjects.at == KeepInView.at + 0x120 &&
        *(DWORD*)(BattleObjects.at + 6) == 0x1018 && *(DWORD*)(BattleObjects.at + 20) == 0x14C0 &&
        Found(ShotTimer) && *(DWORD*)(ShotTimer.at + 2) == 0x1C8 && *(DWORD*)(ShotTimer.at + 8) == 0x1558 &&
        *(DWORD*)(ShotTimer.at + 36) == 0x54C;
}

static bool ResolveAssist()
{
    if (!Found(Assist) || !Found(AssistEdges) || AssistEdges.at != Assist.at + 0xD3 ||
        !ReadableImageRange(Assist.at - g_base, 0xF5)) return false;

    BYTE* name = NativeReference(Assist.at, 0x9D, sizeof("AssistAttack"));
    return !memcmp(Assist.at + 0x9A, "\x48\x8D\x15", 3) &&
        name && !memcmp(name, "AssistAttack", sizeof("AssistAttack")) &&
        *(DWORD*)(AssistEdges.at + 16) == WalkLeft && *(DWORD*)(AssistEdges.at + 26) == WalkRight;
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

    bool wide = InstallFeature("Wide picture with centred menus", { Detour(Projection, &ProjectionHook, &g_projection),
        Detour(MenuLayout, &MenuLayoutHook, &g_menuLayout), Detour(SideBars, &SideBarsHook, &g_sideBars),
        Detour(ViewPoint, &ViewPointHook, &g_viewPoint) });
    InstallFeature("Full-screen fades", { Require(ViewPoint), Detour(ColourFill, &FillRectHook, &g_fillRect) });
    InstallFeature("Cutscene bars off", { Require(ViewPoint), Detour(CutsceneBars, &CutsceneBarsHook, &g_cutsceneBars) });
    InstallFeature("Borderless instead of exclusive fullscreen", { Detour(ResolutionChange, &ResolutionChangeHook, &g_resolutionChange) });

    World = AddressIn(WorldUse, 3, sizeof(void*));
    bool modeKnown = World != nullptr && ResolveFightMode();
    Battle::Install(Found(Lobby::Update) ? Lobby::Update.at : nullptr, modeKnown);
    PostProcessing::Install();
    Lobby::Install();
    DrawingLists::Install();
    g_fitHud = InstallFeature("Fight HUD in the window's shape", { Require(ViewPoint), Require(BattleStateClass), Require(WidgetPartClass),
        Require(SetDrawSize), Require(SetWidgetOffset), Require("world address", World != nullptr) });
    g_resizeHud = InstallFeature("Fight HUD detail on resize", { Require("fight HUD fitted", g_fitHud), Require(DrawScale),
        Require("draw scale field", Found(DrawScale) && *(DWORD*)(DrawScale.at + 4) == PartScale && *(DWORD*)(DrawScale.at + 12) == PartScale) });
    bool walk = InstallFeature("Wider walk area", { Require("wide picture installed", wide), Require(BattleStateClass),
        Require("world address", World != nullptr), Require(GameMode), Require("walk and network fields", ResolveWalkArea()),
        Detour(KeepInView, &KeepInViewHook, &g_keepInView), Detour(FollowFighters, &FollowFightersHook, &g_followFighters) });
    g_extendShots = InstallFeature("Extra travel for timed shots", { Require("walk area installed", walk),
        Require("battle object list and timer", walk && ResolveShotTimer()) });
    InstallFeature("Wider assist entry", { Require("walk area installed", walk),
        Require("AssistAttack edges", walk && ResolveAssist()), Detour(Assist, &AssistHook, &g_assist) });

    ObjectTable = AddressIn(ObjectLookup, 3, ObjectCount + sizeof(int));
    Console::Install(modeKnown);
    bool covers = InstallFeature("Full-screen blur and dimming behind panels", { Require(ViewPoint), Require("object table", ObjectTable != nullptr),
        Require(UserWidgetClass), Require(CanvasClass), Require(CanvasSlotClass), Require(BlurClass), Require(ImageClass),
        Require(PanelClass),
        Require(SetWidgetScale), Require(SetClipping), Require(AppendName), Require(FreeMemory),
        NativeChange{ MenuEdge.name, Found(MenuEdge), Found(MenuEdge) ? MenuEdge.at + MenuEdgeMode : nullptr, &OpenMenuEdge, &CloseMenuEdge },
        Detour(AddToScreen, &AddToScreenHook, &g_addToScreen) });
    g_fillBehind = InstallFeature("Menu picture beside the menus", { Require("screens followed", covers), Require(WidgetTreeClass),
        Require(PanelClass), Require(MakeObject), Require(AddChild), Require(SetWidgetOffset), Require(SetImageColour) });

    Graphics = AddressIn(ReadModes, 3, sizeof(void*));
    DisplayModes = AddressIn(ReadModes, 10, sizeof(GameList));
    GrowModeList = AddressIn(GrowCall, 1);
    bool list = InstallFeature("Monitor size in the resolution list", { Require("display modes list", Graphics && DisplayModes),
        Require("display modes growth", GrowModeList != nullptr), Detour(ResolutionList, &ResolutionListHook, &g_resolutionList) });
    InstallFeature("Monitor size on first launch", { Require("resolution list", list), Require(ViewPoint), Require(FreeMemory),
        Require("saved display settings", ResolveSavedFields()), Require("saving", ResolveSaving()),
        Detour(ApplyDisplay, &ApplyDisplayHook, &g_applyDisplay), Detour(ApplyLoaded, &ApplyLoadedHook, &g_applyLoaded) });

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
    Log("Granblue Fantasy Versus: Rising ultrawide fix " FIX_VERSION ", release x64 build of " __DATE__);

    ReadWalkSettings();
    Lobby::ReadSetting();
    Battle::ReadSettings();
    PostProcessing::ReadSettings();
    Console::ReadSetting();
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

// Ultimate ASI Loader calls this after LoadLibrary returns, before the game
// reaches the initial resolution request and the auto save notice.
static HMODULE g_self;
extern "C" __declspec(dllexport) void InitializeASI()
{
    static LONG started;
    if (g_self && !InterlockedExchange(&started, 1)) Install(g_self);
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
        g_self = module;
    }

    return TRUE;
}
