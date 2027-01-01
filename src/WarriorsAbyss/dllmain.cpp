#include <windows.h>
#include <d3d11.h>
#include <climits>
#include <atomic>
#include "minhook/include/MinHook.h"
#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"
#include "../Native/NativeGraphics.h"

// Warriors: Abyss ultrawide fix.
// The game has twelve fixed resolutions. The last three are its ultrawide ones, and it only offers
// them on a monitor between 2.3 and 2.4 times as wide as it is tall. Every size it works from
// comes from two small functions that give a resolution's width and height by number, so the
// monitor's own size is handed out in place of the last one.

// Match executable instructions, ignoring relative branches and data addresses.
static Target SlotWidth = { "slot width", "48 8B C4 48 83 EC 38 C7 04 24 00 05 00 00 C7 40 CC 56 05 00 00 C7 40 D0 40 06 00 00" };
static Target SlotHeight = { "slot height", "48 8B C4 48 83 EC 38 C7 04 24 D0 02 00 00 C7 40 CC 00 03 00 00 C7 40 D0 84 03 00 00" };
static Target IsUltrawide = { "is ultrawide", "4C 8B DC 48 81 EC D8 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 C0 00 00 00 49 89 5B 18 48 8B D9 49 89 7B F8 48 63 FA 3B B9 ? ? ? ?" };
static Target Place = { "place", "4C 8B DC 49 89 5B 20 57 48 83 EC 70 48 8B 02 41 0F B6 D9 0F 29 74 24 60" };
static Target TextRoom = { "text room", "48 89 74 24 10 57 48 83 EC 40 41 8B 40 38 48 8B F2 C1 E0 14 33 42 18" };
static Target TopAnchor = { "top anchor", "48 89 5C 24 08 57 48 83 EC 20 48 8D 99 78 0E 00 00 48 8B 03 48 8B CB" };
static Target PictureFade = { "picture fade", "85 D2 0F 84 ? ? ? ? 48 89 74 24 18 57 48 83 EC 30 44 8B 49 48" };
static Target StartFade = { "start fade", "40 55 56 57 48 83 EC 50 48 8B 71 18 BD 01 00 00 00 0F 28 C1 0F 29 74 24 40" };
static Target OptionText = { "option text", "40 53 48 83 EC 30 45 8B D0 49 8B D9 44 8B C2 8B 11 83 FA 0F 0F 84 ? ? ? ?" };
static Target ListEntry = { "list entry", "4C 8B DC 49 89 5B 10 55 56 57 41 56 41 57 48 81 EC 80 00 00 00 48 8B 05 ? ? ? ?" };
static Target WriteText = { "write text", "48 89 54 24 10 4C 89 44 24 18 4C 89 4C 24 20 53 48 83 EC 20 4C 8D 44 24 40" };
static Target Logos = { "logos", "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 40 0F 29 74 24 30 48 8D B1 50 05 00 00" };
static Target ShowLogo = { "show logo", "48 89 5C 24 08 48 89 74 24 20 57 48 83 EC 50 44 0F B6 82 4C 05 00 00" };
static Target OrderLookup = { "order lookup", "48 8D 05 ? ? ? ? 8B 1C 88 48 8B 0D ? ? ? ? E8 ? ? ? ?" };
static Target SheetChoice = { "sheet choice", "48 8B 05 ? ? ? ? 84 C9 48 0F 45 05 ? ? ? ? 48 89 44 24 20" };
static Target LogoAdvance = { "logo advance", "88 8B ? ? ? ? 48 8B D3 48 8B 8B ? ? ? ? E8 ? ? ? ?" };
static Target TextStorage = { "text storage", "4C 8D 04 7F 48 89 4B ? 49 C1 E0 04 33 D2 89 7B ? 89 7B 14 88 43 18 E8 ? ? ? ? 48 8B C3 48 8B 5C 24 50 48 89 46 ?" };
static Target PenPosition = { "pen position", "49 8B 40 ? 48 8B CE F3 41 0F 10 40 20 F3 41 0F 58 40 ? 49 89 00" };
static Target PieceLayout = { "piece layout", "8B 47 ? C1 E8 1C 0F 28 C3 0F 28 CA F3 0F 58 06 F3 0F 58 4E 04 48 8B B4 24 80 00 00 00 F3 0F 11 5F ?" };
static Target DisplayNames = { "display names", "48 69 CF ? ? ? ? 4C 8D 44 24 20 66 89 74 24 44 48 81 C1 ? ? ? ? BA FE FF FF FF" };
static Target CopyEffects = { "copy effect parameters",
    "48 89 5C 24 18 55 56 57 41 56 41 57 48 83 EC 50 48 63 EA 48 8B F1 48 63 9C A9 84 00 00 00 "
    "48 8D 04 2B 8B BC 81 98 00 00 00 E8 ? ? ? ? 45 33 F6 4C 8D 3D ? ? ? ?" };
static Target CopyLoop = { "effect buffer writes", "4D 8D 4F 2C 45 8B C6 "
    "4C 03 CF 48 8B 48 10 44 0F B6 99 80 48 0A 00 4D 8D 14 2B 49 8D 04 1A 89 BC 86 88 00 00 00 "
    "41 8D 5E 06 45 38 71 E0 74 ? 48 6B C5 35 49 6B CA 35 49 03 C0 8B 84 86 14 05 00 00 49 03 C8 89 84 8E C4 01 00 00" };
static Target Renderer = { "renderer", "48 83 EC 28 48 8B 05 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? 65 48 8B 04 25 58 00 00 00 BA 08 00 00 00 48 8B 08" };
static Target ReadSettings = { "read settings", "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 56 41 57 48 8D 6C 24 A0 48 81 EC 60 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 50 48 8B F9 E8" };
static Target ChangeMode = { "change screen mode", "48 89 5C 24 20 56 57 41 54 41 55 41 57 48 83 EC 60 48 8B 05 ? ? ? ? 48 33 C4 48 89 44 24 58 48 8B 05 ? ? ? ? 33 FF 83 B9 ? ? ? ? 02 8B F2" };
static Target ModeFallback = { "screen mode fallback", "41 C7 87 ? ? ? ? 01 00 00 00 E8 ? ? ? ? C7 40 ? 01 00 00 00" };

// The anchor argument varies by placement routine. -1 means the current anchor.
struct PlaceTarget
{
    Target target;
    int anchorValue;
};
static PlaceTarget OtherPlaces[] =
{
    { { "piece 0", "40 53 57 48 81 EC 88 00 00 00 48 89 B4 24 80 00 00 00 49 8B F0 48 8B DA 48 8B F9 45 85 C9 75 ? 48 8B 0D ? ? ? ? 48 81 C1 ? ? ? ? E8 ? ? ? ? 44 8B C8 48 8B 03 41 8B C9 48 89 84 24 A0 00 00 00 E8 ? ? ? ?" }, 2 },
    { { "piece 1", "48 8B C4 48 89 58 10 48 89 78 18 55 48 8D 68 B9 48 81 EC A0 00 00 00 0F 29 70 E8 0F 29 78 D8 44 0F 29 40 C8 44 0F 29 48 B8 44 0F 29 50 A8 44 0F 29 58 98 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 CF 4D 8B D9 4C 8B D2 48 8B D9" }, 5 },
    { { "piece 2", "48 8B C4 48 89 58 10 48 89 78 18 55 48 8D 68 B9 48 81 EC A0 00 00 00 0F 29 70 E8 0F 29 78 D8 44 0F 29 40 C8 44 0F 29 48 B8 44 0F 29 50 A8 44 0F 29 58 98 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 CF 4D 8B D9 4C 8B D2 48 8B F9" }, -1 },
    { { "piece 3", "48 8B C4 48 89 58 10 48 89 78 18 55 48 8D 68 B9 48 81 EC C0 00 00 00" }, 5 },
    { { "piece 4", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 40 8B 84 24 80 00 00 00" }, 5 },
};
static const int OtherPlaceCount = _countof(OtherPlaces);
static Target* const Targets[] = {
    &SlotWidth, &SlotHeight, &IsUltrawide, &DisplayNames, &OptionText, &ListEntry, &OrderLookup, &WriteText,
    &Place, &TopAnchor, &TextRoom, &TextStorage, &PenPosition, &PieceLayout, &SheetChoice, &PictureFade, &StartFade,
    &OtherPlaces[0].target, &OtherPlaces[1].target, &OtherPlaces[2].target, &OtherPlaces[3].target, &OtherPlaces[4].target,
    &Logos, &ShowLogo, &LogoAdvance, &ReadSettings, &ChangeMode, &ModeFallback, &CopyEffects, &CopyLoop
};

// Several routines start with the same resolution test. Follow the unique placement caller.
static Target EdgeOffset = { "edge offset", "48 89 7C 24 18 55 48 8B EC 48 83 EC 30 48 63 F9 E8 ? ? ? ? 48 C7 45 F0 00 00 00 00 C7 45 F8 00 01 01 01 48 63 50 ? 83 FA 0C" };
static Target Settings = { "settings", "48 83 EC 28 48 8B 05 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? 65 48 8B 04 25 58 00 00 00" };
// Layout discovery can fail after the screen mode hooks are active.
static Target ModeSettings = Settings;
static unsigned int* g_order;
static float* g_wideSheet;
static float* g_narrowSheet;
static BYTE** g_interface;

// In the start-up logo screen: which picture it is on (2 to 4, then 5 for finished) and the
// thing that draws them.
static int LogoStepOffset;
static int LogoPictureOffset;
static const BYTE FirstLogoStep = 2;
static const BYTE LogosDone = 5;

// The resolution that is given the monitor's size: 3840x1600 as the game has it.
static const unsigned int NativeSlot = 11;
static const unsigned int SlotCount = 12;
static const unsigned int FirstWideSlot = 9;

static const int ResolutionOption = 1;

// The game draws its interface on a sheet 1080 high: 1920 wide, or 2560 wide when one of its
// ultrawide resolutions is chosen. These hold the 2560 sheet's size and half of it.
static const float NarrowSheet = 1920.0f;
static const unsigned int LeftAnchor = 1;
static const unsigned int MiddleAnchor = 2;
static const unsigned int RightAnchor = 3;

// Where the game keeps the edge that is current, and where a piece keeps its four corners.
static int AnchorStackOffset;
static int CornersOffset;

// A piece with this set keeps its corners in screen pixels, not in sheet units.
static int PieceFlagsOffset;
static const DWORD InPixels = 0x10000000;

// A piece of text points at its letters from here. Each letter is 48 bytes with its left and
// right at the third and fifth numbers. The text's start is the third number of what it is drawn with.
static int TextRoomSlot;
static int LettersOffset;
static int LetterCountOffset;
static const int LetterSize = 12;
static const int LetterLeft = 2;
static const int LetterRight = 4;
static int PenStart;
static const float SheetHeight = 1080.0f;
static int ResolutionOffset;

// The game's Screen Mode choices, and where its settings keep the one in use.
static const int Borderless = 0;
static const int Windowed = 1;
static const int Exclusive = 2;
static int ScreenModeOffset;

// In the game's window data: how many monitors it found, and each one's device name.
static int DisplayCountOffset;
static int DisplayNamesOffset;
static int DisplayNameSize;

typedef unsigned int (*SlotSizeFn)(unsigned int slot);
typedef bool (*IsUltrawideFn)(void* windows, int display);
typedef void* (*SettingsFn)();
typedef __int64 (*ReadSettingsFn)(BYTE* settings);
typedef __int64 (*ChangeModeFn)(void* window, int mode);
typedef float* (*PlaceFn)(float* corners, float* position, float* size, char flag, unsigned int anchor);
typedef __int64 (*PlaceAnyFn)(void* piece, void* a, void* b, void* c, void* d, void* e, void* f);
typedef unsigned int (*TopAnchorFn)(void* stack);
typedef float* (*EdgeOffsetFn)(unsigned int anchor);
typedef __int64 (*TextRoomFn)(__int64 count, void** text, float* pen, float* a, float* b, int letters);
typedef void (*PictureFadeFn)(void* fade, unsigned int frames);
typedef __int64 (*StartFadeFn)(void* fader, float seconds, char a, char b, int kind);
typedef void (*OptionTextFn)(int* option, unsigned int display, unsigned int position, void* text);
typedef unsigned int* (*ListEntryFn)(unsigned int* entry, unsigned int position, unsigned int display);
typedef __int64 (*WriteTextFn)(void* text, const char* format, ...);
typedef __int64 (*LogosFn)(BYTE* screen);
typedef __int64 (*ShowLogoFn)(void* picture, BYTE* screen);
static SlotSizeFn g_slotWidth;
static SlotSizeFn g_slotHeight;
static IsUltrawideFn g_isUltrawide;
static PlaceFn g_place;
static PlaceAnyFn g_placeAny[OtherPlaceCount];
static EdgeOffsetFn g_edgeOffset;
static TextRoomFn g_textRoom;
static unsigned int g_lastAnchor;
static PictureFadeFn g_pictureFade;
static StartFadeFn g_startFade;
static OptionTextFn g_optionText;
static LogosFn g_logos;
static ReadSettingsFn g_readSettings;
static ChangeModeFn g_changeMode;
static char g_iniPath[MAX_PATH];

// The monitor's size, and whether it takes the place of a resolution.
static unsigned int g_nativeWidth;
static unsigned int g_nativeHeight;
static bool g_nativeOn;

// MinHook enables entries one at a time. Until the entire group succeeds,
// including when rollback leaves a hook behind, forward to the game.
static std::atomic<bool> g_resolutionReady{false};
static std::atomic<bool> g_layoutReady{false};

// Every place in the game's code that holds the 2560, and the width now written there.
static DWORD* g_sheetSites[512];
static int g_sheetSiteCount;
static unsigned int g_sheetWidth = 2560;

// Each piece of interface code keeps its own table of how far left, middle and right things sit
// on the wide sheet. This is where those tables are.
static int* g_anchorTables[16];
static int g_anchorTableCount;
static bool g_wideChosen;
static bool g_suspended;
static float g_uiAspect;

static bool AdjustInterface()
{
    return g_wideChosen && !g_suspended;
}

// The game scales the whole sheet to the selected resolution. The HUD edges
// can move inward, while centred menu art keeps its original 1920 units.
struct InterfaceLayout
{
    NativeDisplay::Mapping sheet;
    NativeDisplay::Rect hud, menu;

    NativeDisplay::Rect pixels(NativeDisplay::Rect region) const
    {
        const auto start = sheet.toPixels({region.x, region.y});
        const auto end = sheet.toPixels({region.x + region.width, region.y + region.height});
        return {start.x, start.y, end.x - start.x, end.y - start.y};
    }
};
static InterfaceLayout g_layout;

static InterfaceLayout MakeLayout(NativeDisplay::Rect resolution, unsigned int sheetWidth, float uiAspect)
{
    const NativeDisplay::Rect canvas{0, 0, double(sheetWidth), SheetHeight};
    const float wanted = SheetHeight * uiAspect;
    // The anchor tables only support a horizontal inset, never a shorter HUD.
    const auto hud = wanted >= NarrowSheet && wanted < sheetWidth ? canvas.fit(double(wanted) / SheetHeight) : canvas;
    return { {canvas, resolution}, hud, {(canvas.width - NarrowSheet) / 2, 0, NarrowSheet, SheetHeight} };
}

// Pieces hung from the left or right edge, as they were last placed. Many are placed once and
// never again, so they have to be moved by hand when the edges move.
struct Kept
{
    void* piece;
    void* kind;
    unsigned int anchor;
    bool inPixels;
    float x[4];
};
static const int KeptCount = 16384;
static Kept g_kept[KeptCount];

struct KeptText
{
    void** text;
    void* kind;
    void* room;
    unsigned int anchor;
    float start;
};
static KeptText g_keptText[KeptCount];
static int g_fadeDepth;

// Works out whether the monitor's size needs a place in the list. It does not when the game
// already has that size.
static void SetNativeSize(unsigned int width, unsigned int height)
{
    if (width == g_nativeWidth && height == g_nativeHeight) return;

    bool listed = false;
    for (unsigned int slot = 0; slot < SlotCount; slot++)
    {
        if (g_slotWidth(slot) == width && g_slotHeight(slot) == height)
        {
            listed = true;
        }
    }

    g_nativeWidth = width;
    g_nativeHeight = height;
    g_nativeOn = !listed && width != 0 && height != 0;
    Log("Monitor is %ux%u, %s", width, height, g_nativeOn ? "added to the resolutions" : "already one of the game's resolutions");
}

static bool InSection(const void* address, size_t length, DWORD flags)
{
    if (!address) return false;
    auto* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    auto* section = IMAGE_FIRST_SECTION(headers);
    for (int i = 0; i < headers->FileHeader.NumberOfSections; i++, section++)
    {
        BYTE* first = g_base + section->VirtualAddress;
        if ((section->Characteristics & flags) == flags && address >= first &&
            (const BYTE*)address + length <= first + section->Misc.VirtualSize) return true;
    }
    return false;
}

// A placement table is filled in by code that sits just before one of the 2560s, and that code
// starts by naming the table.
static void NoteAnchorTable(BYTE* site, BYTE* code)
{
    for (int back = 8; back < 0x70 && back <= site - code; back++)
    {
        BYTE* p = site - back;
        if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x0D || p[7] != 0xE8) continue;

        int* table = (int*)(p + 7 + *(int*)(p + 3));
        if (!InSection(table, 10 * sizeof(int), IMAGE_SCN_MEM_WRITE)) continue;
        for (int i = 0; i < g_anchorTableCount; i++)
        {
            if (g_anchorTables[i] == table) return;
        }

        if (g_anchorTableCount < 16)
        {
            g_anchorTables[g_anchorTableCount++] = table;
        }

        return;
    }
}

// The compiler copied the test for an ultrawide resolution into every piece of interface code,
// each followed by a 2560 of its own. They are found by what the test looks like.
static void FindSheetSites()
{
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(headers);
    // Keep all patched immediates in the same executable section as the layout code.
    int remaining = headers->FileHeader.NumberOfSections;
    while (remaining && (Place.at < g_base + section->VirtualAddress || Place.at >= g_base + section->VirtualAddress + section->Misc.VirtualSize))
    {
        section++;
        remaining--;
    }
    if (!remaining) return;
    BYTE* code = g_base + section->VirtualAddress;
    DWORD size = section->Misc.VirtualSize;
    static const BYTE test[4] = { 0x00, 0x01, 0x01, 0x01 };
    static const BYTE wide[4] = { 0x00, 0x0A, 0x00, 0x00 };

    for (DWORD at = 8; at + 204 < size; at++)
    {
        if (memcmp(code + at, test, 4) != 0) continue;
        BYTE* p = code + at;
        bool stored = (p[-4] == 0xC7 && p[-3] == 0x44 && p[-2] == 0x24) || (p[-3] == 0xC7 && p[-2] == 0x45)
            || (p[-7] == 0xC7 && p[-6] == 0x84 && p[-5] == 0x24) || (p[-6] == 0xC7 && p[-5] == 0x85);
        if (!stored) continue;

        for (int next = 4; next < 200; next++)
        {
            if (memcmp(p + next, wide, 4) != 0 || p[next - 1] < 0xB8 || p[next - 1] > 0xBF) continue;
            DWORD* site = (DWORD*)(p + next);
            bool known = false;
            for (int i = 0; i < g_sheetSiteCount; i++)
            {
                known = known || g_sheetSites[i] == site;
            }

            if (!known && g_sheetSiteCount < 512)
            {
                g_sheetSites[g_sheetSiteCount++] = site;
                NoteAnchorTable((BYTE*)site, code);
            }
        }
    }

    Log("Interface width is set in %d places, with %d placement tables", g_sheetSiteCount, g_anchorTableCount);
}

// The game copies 53 effect parameters into a rotating frame buffer. Slot 37
// is the strength of the dark corners. It is normally zero during combat.
static constexpr int EffectCount = 53;
static constexpr int Darkening = 37;
static constexpr size_t ParameterStride = 32;
static const BYTE* g_darkening;
static BYTE** g_renderer;
static std::atomic<bool> g_removeVignette{ true };
using CopyEffectsFn = __int64 (*)(BYTE*, int);
static CopyEffectsFn g_copyEffects;

static bool RemoveDarkening(float* frame, unsigned index, float original)
{
    if (index >= 4 || !(original > 0 && original <= 1)) return false;
    float& value = frame[index * EffectCount + Darkening];
    if (value != original) return false;
    value = 0;
    return true;
}

static __int64 CopyEffectsHook(BYTE* effects, int group)
{
    const auto result = g_copyEffects(effects, group);
    if (group != 0 || !effects || !effects[0x80]) return result;

    // Verify the shader's parameter name and float width after its table is initialised.
    const char* name = *(const char* const*)g_darkening;
    constexpr char expected[] = "fDarkeningCorrection";
    if (!InSection(name, sizeof(expected), IMAGE_SCN_MEM_READ) || memcmp(name, expected, sizeof(expected))
        || *(const unsigned*)(g_darkening + 8) != sizeof(float)) return result;

    BYTE* renderer = *g_renderer;
    BYTE* frames = renderer ? *(BYTE**)(renderer + 0x10) : nullptr;
    if (!frames) return result;
    unsigned index = frames[0xA4880];
    const float value = ((float*)(effects + 0x514))[Darkening];
    static std::atomic<bool> seen{ false };
    if (!seen && !seen.exchange(true))
    {
        Log("Vignette: verified %s, original %.3f, frame slot %u", name, value, index);
    }
    // Change only the copy. The next frame always starts from the game's current value.
    if (g_removeVignette && RemoveDarkening((float*)(effects + 0x1C4), index, value))
    {
        static std::atomic<bool> reported{ false };
        if (!reported && !reported.exchange(true))
        {
            Log("Vignette: removed dark corners, original %.3f", value);
        }
    }
    return result;
}

static FILETIME g_iniTime;

static void ReadFixSettings()
{
    g_removeVignette = GetPrivateProfileIntA("Post-Processing", "DisableVignette", 1, g_iniPath) != 0;
    Log("Remove dark corners: %s", g_removeVignette ? "on" : "off");
    char text[32];
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA("Display", "UIAspect", "16:9", text, sizeof(text), g_iniPath);
    g_uiAspect = sscanf_s(text, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;
    Log("UI aspect: %s", g_uiAspect > 0 ? text : "Auto");
}

// Picks up a change to the ini while the game is running, looking once a second.
static void CheckIni()
{
    static ULONGLONG lastLook;
    ULONGLONG now = GetTickCount64();
    if (now - lastLook < 1000) return;
    lastLook = now;

    WIN32_FILE_ATTRIBUTE_DATA info = {};
    if (!GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info)) return;
    if (CompareFileTime(&info.ftLastWriteTime, &g_iniTime) == 0) return;
    g_iniTime = info.ftLastWriteTime;
    ReadFixSettings();
}

// Ctrl+U steps to the next shape the screen can show, back round to Auto, and saves it.
static void CheckAspectKey(float screen)
{
    static bool wasDown;
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 && (GetAsyncKeyState('U') & 0x8000) != 0;
    bool pressed = down && !wasDown;
    wasDown = down;
    if (!pressed) return;

    const char* const names[] = { "16:9", "21:9", "32:9" };
    const float shapes[] = { 16.0f / 9, 21.0f / 9, 32.0f / 9 };
    const char* next = "Auto";
    for (int i = 0; i < 3; i++)
    {
        if (shapes[i] > g_uiAspect + 0.01f && shapes[i] < screen - 0.01f)
        {
            next = names[i];
            break;
        }
    }

    WritePrivateProfileStringA("Display", "UIAspect", next, g_iniPath);
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info))
    {
        g_iniTime = info.ftLastWriteTime;
    }

    ReadFixSettings();
}

static void Keep(void* piece, unsigned int anchor, bool inPixels, const float* corners)
{
    int start = (int)(((size_t)piece >> 4) % KeptCount);
    Kept* kept = &g_kept[start];
    for (int i = 0; i < 16; i++)
    {
        Kept* slot = &g_kept[(start + i) % KeptCount];
        if (slot->piece == piece || slot->piece == nullptr)
        {
            kept = slot;
            break;
        }
    }

    kept->piece = piece;
    kept->kind = *(void**)piece;
    kept->anchor = anchor;
    kept->inPixels = inPixels;
    for (int i = 0; i < 4; i++)
    {
        kept->x[i] = corners[i * 2];
    }
}

// Text that is still as it was written gets its letters moved. Returns 1 if it was.
static int MoveText(KeptText* kept, float by)
{
    __try
    {
        BYTE* room = (BYTE*)kept->text[TextRoomSlot];
        float* letters = room != nullptr ? *(float**)(room + LettersOffset) : nullptr;
        int count = room != nullptr ? *(int*)(room + LetterCountOffset) : 0;
        if (kept->text[0] != kept->kind || room != kept->room || letters == nullptr || count <= 0 || letters[LetterLeft] != kept->start)
        {
            kept->text = nullptr;
            return 0;
        }

        for (int i = 0; i < count; i++)
        {
            letters[i * LetterSize + LetterLeft] += by;
            letters[i * LetterSize + LetterRight] += by;
        }

        kept->start += by;
        return 1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        kept->text = nullptr;
        return 0;
    }
}

// Moves every kept piece that is still where it was put. One that has gone, or that the game has
// moved since, is forgotten.
static void MoveKept(const InterfaceLayout& next)
{
    const float left = float(next.hud.x - g_layout.hud.x);
    const float right = float(next.hud.x + next.hud.width - (g_layout.hud.x + g_layout.hud.width));
    const auto before = g_layout.pixels(g_layout.hud);
    const auto after = next.pixels(next.hud);
    const float leftPixels = float(after.x - before.x);
    const float rightPixels = float(after.x + after.width - (before.x + before.width));
    int moved = 0;
    for (int i = 0; i < KeptCount; i++)
    {
        Kept* kept = &g_kept[i];
        if (kept->piece == nullptr) continue;

        __try
        {
            float* corners = (float*)((BYTE*)kept->piece + CornersOffset);
            bool same = *(void**)kept->piece == kept->kind;
            for (int j = 0; j < 4 && same; j++)
            {
                same = corners[j * 2] == kept->x[j];
            }

            if (!same)
            {
                kept->piece = nullptr;
                continue;
            }

            const bool onLeft = kept->anchor == LeftAnchor;
            const float move = kept->inPixels ? (onLeft ? leftPixels : rightPixels) : (onLeft ? left : right);
            for (int j = 0; j < 4; j++)
            {
                corners[j * 2] += move;
                kept->x[j] = corners[j * 2];
            }

            moved++;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            kept->piece = nullptr;
        }
    }

    for (int i = 0; i < KeptCount; i++)
    {
        KeptText* kept = &g_keptText[i];
        if (kept->text != nullptr)
        {
            moved += MoveText(kept, kept->anchor == LeftAnchor ? left : right);
        }
    }

    Log("Moved %d pieces already on screen", moved);
}

// All the placement routines have their own copy of the width. Apply it
// before publishing the matching anchors and moving pieces already placed.
static bool WriteSheet(unsigned int sheet)
{
    if (sheet == g_sheetWidth) return true;
    BYTE* first = (BYTE*)g_sheetSites[0];
    SIZE_T length = (BYTE*)g_sheetSites[g_sheetSiteCount - 1] + 4 - first;
    DWORD old = 0;
    if (!VirtualProtect(first, length, PAGE_EXECUTE_READWRITE, &old)) return false;
    for (int i = 0; i < g_sheetSiteCount; i++)
    {
        *g_sheetSites[i] = sheet;
    }
    VirtualProtect(first, length, old, &old);

    g_wideSheet[0] = (float)sheet;
    g_wideSheet[2] = sheet / 2.0f;
    g_sheetWidth = sheet;
    Log("Interface sheet is %u units wide", sheet);
    return true;
}

static bool FitAnchors(const InterfaceLayout& next)
{
    if (g_wideChosen && next.hud.x == g_layout.hud.x && next.hud.width == g_layout.hud.width
        && next.sheet.pixels.width == g_layout.sheet.pixels.width) return true;

    // A table marked -1 is still being initialised by the game.
    for (int i = 0; i < g_anchorTableCount; i++)
    {
        if (*g_anchorTables[i] == -1) return false;
    }
    if (!WriteSheet((unsigned int)next.sheet.reference.width)) return false;
    for (int i = 0; i < g_anchorTableCount; i++)
    {
        int* done = g_anchorTables[i];
        float* offsets = (float*)(done + 2);
        memset(offsets, 0, 8 * sizeof(float));
        offsets[0] = float(next.menu.x);
        offsets[2] = float(next.hud.x);
        offsets[4] = float(next.menu.x);
        offsets[6] = float(next.hud.x + next.hud.width - NarrowSheet);
        *done = INT_MIN;
    }

    Log("Interface edges are %.0f units in from each side", next.hud.x);
    if (g_wideChosen) MoveKept(next);
    return true;
}

// CreateWindowExA uses the same class as the game's own FindWindowA call.
// The selected resolution can change before Windows resizes the client.
static NativeDisplay::Rect ReadClient()
{
    static NativeDisplay::WindowMonitor monitor;
    static HWND window;
    DWORD process = 0;
    if (!window || !GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId())
    {
        window = FindWindowA("WARRIORS: Abyss", nullptr);
        if (!window || !GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId())
        {
            window = nullptr;
            monitor.report(nullptr, Log);
            return {};
        }
    }
    monitor.report(window, Log);
    RECT bounds{};
    if (IsIconic(window) || !GetClientRect(window, &bounds)) return {0, 0, 0, 0};
    return {0, 0, double(bounds.right), double(bounds.bottom)};
}

static void ReportLayout(NativeDisplay::Rect client, unsigned int generation)
{
    static NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    frame.client = client;
    frame.rebuild = generation;
    if (!g_suspended && client.valid() && g_layout.sheet.valid())
    {
        frame.hud.reference = g_layout.hud;
        frame.menu.reference = g_layout.menu;
        // During a mode change we only know the new sheet, not where it
        // will land in the old client. Wait for the two sizes to agree.
        if (client.width == g_layout.sheet.pixels.width && client.height == g_layout.sheet.pixels.height)
        {
            frame.hud.pixels = g_layout.pixels(g_layout.hud);
            frame.menu.pixels = g_layout.pixels(g_layout.menu);
        }
    }
    display.report(frame, Log);
}

static void ForgetPieces()
{
    g_wideChosen = false;
    g_lastAnchor = 0;
    memset(g_kept, 0, sizeof(g_kept));
    memset(g_keptText, 0, sizeof(g_keptText));
}

static void UpdateLayout(unsigned int slot, unsigned int width, unsigned int height,
    NativeDisplay::Rect client, BYTE* current)
{
    static unsigned int generation;
    static BYTE* owner;
    if (owner != current)
    {
        if (owner)
        {
            ++generation;
            ForgetPieces();
        }
        owner = current;
    }

    const NativeDisplay::Rect resolution{0, 0, double(width), double(height)};
    if (!resolution.valid() || !client.valid())
    {
        g_suspended = true;
        g_lastAnchor = 0;
        ReportLayout(client, generation);
        return;
    }

    const double units = std::round(SheetHeight * resolution.aspect());
    if (units > UINT_MAX)
    {
        g_suspended = true;
        return;
    }
    const unsigned int sheet = (unsigned int)units;
    // Even a 16:10 monitor can occupy the game's last ultrawide slot.
    const bool wide = slot >= FirstWideSlot && sheet >= SheetHeight * 16 / 10;
    const auto next = MakeLayout(resolution, wide ? sheet : (unsigned int)NarrowSheet, wide ? g_uiAspect : 0);
    static bool waiting;
    if (wide && !FitAnchors(next))
    {
        if (!waiting) Log("Waiting to update the sheet and placement tables for %ux%u", width, height);
        waiting = true;
        g_suspended = true;
        g_lastAnchor = 0;
        return;
    }
    waiting = false;
    if (!wide && g_wideChosen) ForgetPieces();
    static unsigned int lastSlot = SlotCount;
    if (lastSlot != slot || width != g_layout.sheet.pixels.width || height != g_layout.sheet.pixels.height)
    {
        Log("Resolution slot %u is %ux%u. %s", slot, width, height,
            wide ? "Fitting the interface to the selected resolution." : "Keeping the original interface.");
        lastSlot = slot;
    }
    g_suspended = false;
    g_wideChosen = wide;
    g_layout = next;
    ReportLayout(client, generation);
}

static void FitSheet()
{
    if (g_sheetSiteCount == 0) return;
    char* settings = (char*)((SettingsFn)Settings.at)();
    if (settings == nullptr) return;
    unsigned int slot = *(unsigned int*)(settings + ResolutionOffset);
    if (slot >= SlotCount) return;
    unsigned int width = g_nativeOn && slot == NativeSlot ? g_nativeWidth : g_slotWidth(slot);
    unsigned int height = g_nativeOn && slot == NativeSlot ? g_nativeHeight : g_slotHeight(slot);

    // The game can ask for the same width once per piece. Sample Windows
    // once per clock tick, but always handle a new selection or interface.
    static ULONGLONG sampled;
    static unsigned int lastSlot = SlotCount;
    static BYTE* previous;
    const ULONGLONG now = GetTickCount64();
    BYTE* current = *g_interface;
    if (now == sampled && current == previous && slot == lastSlot
        && width == g_layout.sheet.pixels.width && height == g_layout.sheet.pixels.height) return;
    sampled = now;
    previous = current;
    lastSlot = slot;
    const auto client = ReadClient();
    CheckIni();
    if (client.valid() && slot >= FirstWideSlot && height != 0)
    {
        const float aspect = float(width) / height;
        if (aspect > NarrowSheet / SheetHeight) CheckAspectKey(aspect);
    }
    UpdateLayout(slot, width, height, client, current);
}

// The game's list builder reuses ECX for the height lookup and EDX for the
// monitor height after both calls. SlotSize.asm preserves the original leaf
// functions' register contract while FitSheet calls into C++ and Windows.
extern "C" unsigned int SlotWidthHook(unsigned int slot);
extern "C" unsigned int SlotHeightHook(unsigned int slot);

extern "C" unsigned int ReadSlotWidth(unsigned int slot)
{
    if (!g_resolutionReady) return g_slotWidth(slot);
    if (g_layoutReady) FitSheet();
    if (g_nativeOn && slot == NativeSlot) return g_nativeWidth;
    return g_slotWidth(slot);
}

extern "C" unsigned int ReadSlotHeight(unsigned int slot)
{
    if (g_resolutionReady && g_nativeOn && slot == NativeSlot) return g_nativeHeight;
    return g_slotHeight(slot);
}

// Runs after the game has placed a piece. Anything hung from the left edge that is wider than
// 16:9 is a backdrop or a fade for the whole screen, so it stays put when a UI aspect pulls the
// edge in. The rest are remembered in case the edges move later.

static void AfterPlace(void* piece, unsigned int anchor)
{
    if (!AdjustInterface()) return;

    if (anchor == 0)
    {
        if (!*g_interface) return;
        anchor = ((TopAnchorFn)TopAnchor.at)(*g_interface + AnchorStackOffset);
    }

    // The Options heading and button strip use the centred 16:9 canvas.
    // On 16:10 its corners extend past the screen. Move the small corner
    // panels back to their respective edges, leaving full-size art centred.
    const bool centred = anchor == 0 || anchor == MiddleAnchor;
    if (anchor != LeftAnchor && anchor != RightAnchor && !(centred && g_sheetWidth < NarrowSheet)) return;

    g_lastAnchor = 0;
    float* corners = (float*)((BYTE*)piece + CornersOffset);
    float low = corners[0];
    float high = corners[0];
    for (int i = 1; i < 4; i++)
    {
        low = corners[i * 2] < low ? corners[i * 2] : low;
        high = corners[i * 2] > high ? corners[i * 2] : high;
    }

    const bool inPixels = (*(DWORD*)((BYTE*)piece + PieceFlagsOffset) & InPixels) != 0;
    const auto bounds = inPixels ? g_layout.sheet.pixels : g_layout.sheet.reference;
    const auto menu = inPixels ? g_layout.pixels(g_layout.menu) : g_layout.menu;
    if (centred)
    {
        if (high - low > bounds.width / 2) return;

        float shift = 0;
        if (low < 0 && high > 0 && corners[1] < bounds.height / 8) shift = float(-menu.x);
        if (high > bounds.width && low < bounds.width && corners[1] > bounds.height * 7 / 8) shift = float(menu.x);
        if (shift != 0)
        {
            for (int i = 0; i < 4; i++) corners[i * 2] += shift;
        }
        return;
    }

    if (anchor == LeftAnchor && high - low > menu.width)
    {
        const auto hud = inPixels ? g_layout.pixels(g_layout.hud) : g_layout.hud;
        for (int i = 0; i < 4; i++)
        {
            corners[i * 2] -= float(hud.x);
        }

        return;
    }

    Keep(piece, anchor, inPixels, corners);
}

// Text asks for its edge just before it is written, so the last edge asked for is the one the
// text that follows hangs from.
static float* EdgeOffsetHook(unsigned int anchor)
{
    if (g_layoutReady && AdjustInterface()) g_lastAnchor = anchor;
    return g_edgeOffset(anchor);
}

static __int64 TextRoomHook(__int64 count, void** text, float* pen, float* a, float* b, int letters)
{
    if (!g_layoutReady || !AdjustInterface()) return g_textRoom(count, text, pen, a, b, letters);
    // The right-aligned button glyphs and their labels share one pen.
    // Adjust its origin before the game calculates the first letter.
    if (g_sheetWidth < NarrowSheet && g_lastAnchor == MiddleAnchor &&
        pen[PenStart] > g_sheetWidth && pen[PenStart + 1] > SheetHeight * 7 / 8)
    {
        pen[PenStart] += float(g_layout.menu.x);
    }
    __int64 result = g_textRoom(count, text, pen, a, b, letters);
    unsigned int anchor = g_lastAnchor;
    g_lastAnchor = 0;
    if (!AdjustInterface() || (anchor != LeftAnchor && anchor != RightAnchor) || text[TextRoomSlot] == nullptr) return result;

    int start = (int)(((size_t)text >> 4) % KeptCount);
    KeptText* kept = &g_keptText[start];
    for (int i = 0; i < 16; i++)
    {
        KeptText* slot = &g_keptText[(start + i) % KeptCount];
        if (slot->text == text || slot->text == nullptr)
        {
            kept = slot;
            break;
        }
    }

    kept->text = text;
    kept->kind = text[0];
    kept->room = text[TextRoomSlot];
    kept->anchor = anchor;
    kept->start = pen[PenStart];
    return result;
}

template <int N>
static __int64 PlaceAnyHook(void* piece, void* a, void* b, void* c, void* d, void* e, void* f)
{
    if (!g_layoutReady) return g_placeAny[N](piece, a, b, c, d, e, f);
    __int64 result = g_placeAny[N](piece, a, b, c, d, e, f);
    void* values[] = { a, b, c, d, e, f };
    int which = OtherPlaces[N].anchorValue;
    AfterPlace(piece, which < 0 ? 0 : (unsigned int)(size_t)values[which]);
    return result;
}

// The fades that use a picture are made for a 1920 box in the middle, which leaves the sides of a
// wide screen uncovered, so they get the whole sheet.

static float* PlaceHook(float* corners, float* position, float* size, char flag, unsigned int anchor)
{
    if (!g_layoutReady) return g_place(corners, position, size, flag, anchor);
    if (AdjustInterface() && g_fadeDepth > 0 && size == g_narrowSheet && anchor == MiddleAnchor)
    {
        static float lastWidth;
        if (lastWidth != g_wideSheet[0])
        {
            lastWidth = g_wideSheet[0];
            Log("Resized the centred fade from %.0f to %.0f interface units", g_narrowSheet[0], lastWidth);
        }
        size = g_wideSheet;
        anchor = LeftAnchor;
    }

    float* result = g_place(corners, position, size, flag, anchor);
    AfterPlace(corners, anchor);
    return result;
}

static void PictureFadeHook(void* fade, unsigned int frames)
{
    if (!g_layoutReady) return g_pictureFade(fade, frames);
    g_fadeDepth++;
    g_pictureFade(fade, frames);
    g_fadeDepth--;
}

static __int64 StartFadeHook(void* fader, float seconds, char a, char b, int kind)
{
    if (!g_layoutReady) return g_startFade(fader, seconds, a, b, kind);
    g_fadeDepth++;
    __int64 result = g_startFade(fader, seconds, a, b, kind);
    g_fadeDepth--;
    return result;
}

// The options menu takes each resolution's name from the game's text, so the one that now
// stands for the monitor's size would still be called 3840x1600.
static void OptionTextHook(int* option, unsigned int display, unsigned int position, void* text)
{
    g_optionText(option, display, position, text);
    if (!g_nativeOn || *option != ResolutionOption) return;

    unsigned int entry = SlotCount;
    ((ListEntryFn)ListEntry.at)(&entry, position, display);
    if (entry >= SlotCount || g_order[entry] != NativeSlot) return;
    static unsigned int lastWidth, lastHeight;
    if (lastWidth != g_nativeWidth || lastHeight != g_nativeHeight)
    {
        lastWidth = g_nativeWidth;
        lastHeight = g_nativeHeight;
        Log("Options: changed the 3840x1600 label to %ux%u", lastWidth, lastHeight);
    }
    ((WriteTextFn)WriteText.at)(text, "%dx%d", g_nativeWidth, g_nativeHeight);
}

// The start-up screen shows three pictures in turn once its loading is done. Moving it to its
// last step as soon as the first one comes up is how it ends anyway, so the title follows at once.
static __int64 LogosHook(BYTE* screen)
{
    __int64 result = g_logos(screen);
    BYTE step = screen[LogoStepOffset];
    if (step >= FirstLogoStep && step < LogosDone)
    {
        screen[LogoStepOffset] = LogosDone;
        ((ShowLogoFn)ShowLogo.at)(*(void**)(screen + LogoPictureOffset), screen);
        Log("Skipped the start-up logos");
    }

    return result;
}

// Picks the monitor's resolution the first time the game starts with the fix. The game has not
// read its saved settings yet at this point, so the choice goes where it keeps them.
static void ChooseNativeOnce()
{
    if (GetPrivateProfileIntA("Internal", "MonitorResolutionSet", 0, g_iniPath) != 0)
    {
        Log("Monitor resolution was already set on first use. Keeping the saved resolution.");
        return;
    }

    DWORD slot = g_nativeOn ? NativeSlot : SlotCount;
    for (unsigned int i = 0; i < SlotCount && !g_nativeOn; i++)
    {
        if (g_slotWidth(i) == g_nativeWidth && g_slotHeight(i) == g_nativeHeight)
        {
            slot = i;
        }
    }

    // No saved settings yet means the game has never run. It is left to make them first.
    HKEY key = nullptr;
    if (slot == SlotCount || RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\KoeiTecmo\\WARRIORSAbyss\\Graphic Setting", 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;

    bool saved = RegSetValueExA(key, "Resolution", 0, REG_DWORD, (const BYTE*)&slot, sizeof(slot)) == ERROR_SUCCESS;
    RegCloseKey(key);
    if (!saved) return;

    WritePrivateProfileStringA("Internal", "MonitorResolutionSet", "1", g_iniPath);
    Log("First start: resolution set to %ux%u", g_nativeWidth, g_nativeHeight);
}

// The game asks this about the monitor it is on before it builds its resolution list. The size is
// read the way the game reads it.
static bool IsUltrawideHook(void* windows, int display)
{
    if (!g_resolutionReady) return g_isUltrawide(windows, display);
    unsigned int width = 0;
    unsigned int height = 0;
    DEVMODEA mode = {};
    mode.dmSize = sizeof(mode);
    char* names = (char*)windows + DisplayNamesOffset;
    int capacity = (DisplayCountOffset - DisplayNamesOffset) / DisplayNameSize;
    if (display >= 0 && display < capacity && display < *(int*)((char*)windows + DisplayCountOffset)
        && EnumDisplaySettingsA(names + DisplayNameSize * display, ENUM_REGISTRY_SETTINGS, &mode))
    {
        width = mode.dmPelsWidth;
        height = mode.dmPelsHeight;
    }
    else
    {
        width = GetSystemMetrics(SM_CXSCREEN);
        height = GetSystemMetrics(SM_CYSCREEN);
    }

    SetNativeSize(width, height);
    // The monitor's size sits among the ultrawide resolutions, so those have to be on offer for
    // it to be. They are also wanted on any monitor wider than the game allows for.
    return g_nativeOn || (float)width / (float)height >= 2.3f || g_isUltrawide(windows, display);
}

// The red glow at low health is a flat shape the game draws in front of the camera, made to cover
// a screen up to about 2.57 times as wide as it is tall. On anything wider it shows as a red box
// in the middle, so the area it is drawn into is widened for its draws. It is told apart by what
// it is made of: two parts of 56 and 8 listed corners, a 704-byte shape and a 32x64 picture.
static const UINT GlowEdgeCorners = 56;
static const UINT GlowMiddleCorners = 8;
static const UINT GlowShapeBytes = 704;
static const UINT GlowShapeStep = 16;
static const UINT GlowPictureWidth = 32;
static const UINT GlowPictureHeight = 64;

// A little under the 2.57 measured, so the widened glow overlaps the screen edge.
static const float GlowReach = 2.5f;

// Where these sit in Direct3D's own lists of functions.
static const int MakeContextEntry = 27;
static const int DrawListedEntry = 12;

typedef HRESULT (WINAPI* CreateDeviceFn)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
typedef HRESULT (WINAPI* CreateBothFn)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
typedef HRESULT (STDMETHODCALLTYPE* SceneContextFn)(ID3D11Device* device, UINT flags, ID3D11DeviceContext** context);
typedef void (STDMETHODCALLTYPE* DrawListedFn)(ID3D11DeviceContext* context, UINT count, UINT start, INT base);
static CreateDeviceFn g_createDevice;
static CreateBothFn g_createBoth;
static SceneContextFn g_sceneContext;
static DrawListedFn g_drawListed;
static NativeGraphics::Stage g_deviceStage("D3D11CreateDevice");
static NativeGraphics::Stage g_chainStage("D3D11CreateDeviceAndSwapChain");
static NativeGraphics::Stage g_contextStage("D3D11 CreateDeferredContext");

static bool IsGlow(ID3D11DeviceContext* context)
{
    ID3D11Buffer* shape = nullptr;
    UINT step = 0;
    UINT offset = 0;
    context->IAGetVertexBuffers(0, 1, &shape, &step, &offset);
    if (shape == nullptr) return false;

    D3D11_BUFFER_DESC shapeSize;
    shape->GetDesc(&shapeSize);
    shape->Release();
    if (step != GlowShapeStep || shapeSize.ByteWidth != GlowShapeBytes) return false;

    ID3D11ShaderResourceView* view = nullptr;
    context->PSGetShaderResources(0, 1, &view);
    if (view == nullptr) return false;

    ID3D11Resource* resource = nullptr;
    view->GetResource(&resource);
    view->Release();
    ID3D11Texture2D* picture = nullptr;
    if (resource != nullptr)
    {
        resource->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&picture);
        resource->Release();
    }

    if (picture == nullptr) return false;

    D3D11_TEXTURE2D_DESC pictureSize;
    picture->GetDesc(&pictureSize);
    picture->Release();
    return pictureSize.Width == GlowPictureWidth && pictureSize.Height == GlowPictureHeight;
}

static bool WidenGlow(D3D11_VIEWPORT& area)
{
    float widen = area.Height > 0 ? area.Width / area.Height / GlowReach : 0;
    if (!(widen > 1.0f)) return false;

    static bool logged;
    if (!logged)
    {
        logged = true;
        Log("Low health glow widened %.2f times to reach the screen edges", widen);
    }

    float width = area.Width * widen;
    area.TopLeftX -= (width - area.Width) / 2;
    area.Width = width;
    return true;
}

template<class Context, class Match, class Draw>
static inline void DrawListed(Context* context, UINT count, UINT start, INT base, Match match, Draw& draw)
{
    auto forwardDraw = [&] { draw(context, count, start, base); };
    if ((count == GlowEdgeCorners || count == GlowMiddleCorners) && match(context))
        NativeGraphics::DrawWithViewport<D3D11_VIEWPORT>(context, WidenGlow, forwardDraw);
    else
        forwardDraw();
}

static void STDMETHODCALLTYPE DrawListedHook(ID3D11DeviceContext* context, UINT count, UINT start, INT base)
{
    DrawListed(context, count, start, base, IsGlow, g_drawListed);
}

// The game draws its scene through extra contexts it asks for at start-up. They share one list of
// functions, which is read-only memory, so it is opened up for the one change.
static HRESULT STDMETHODCALLTYPE SceneContextHook(ID3D11Device* device, UINT flags, ID3D11DeviceContext** context)
{
    HRESULT result = g_sceneContext(device, flags, context);
    NativeGraphics::Attempt attempt(g_contextStage, result, context);
    if (!attempt.usable) return result;

    void** list = *(void***)*context;
    if (g_drawListed == nullptr || list[DrawListedEntry] == (void*)g_drawListed)
    {
        bool first = g_drawListed == nullptr;
        DWORD old = 0;
        if (VirtualProtect(&list[DrawListedEntry], sizeof(void*), PAGE_READWRITE, &old))
        {
            g_drawListed = (DrawListedFn)list[DrawListedEntry];
            list[DrawListedEntry] = (void*)&DrawListedHook;
            VirtualProtect(&list[DrawListedEntry], sizeof(void*), old, &old);
            if (first) Log("Low health glow: on");
        }
    }

    return result;
}

static void WatchDevice(ID3D11Device** device)
{
    if (device == nullptr || *device == nullptr || g_sceneContext != nullptr) return;

    void* makeContext = (*(void***)*device)[MakeContextEntry];
    if (MH_CreateHook(makeContext, (void*)&SceneContextHook, (void**)&g_sceneContext) != MH_OK || MH_EnableHook(makeContext) != MH_OK)
    {
        g_sceneContext = nullptr;
        Log("Low health glow: could not be set up, left as the game has it");
    }

}

static HRESULT WINAPI CreateDeviceHook(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software, UINT flags, const D3D_FEATURE_LEVEL* levels, UINT levelCount, UINT sdk, ID3D11Device** device, D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
{
    HRESULT result = g_createDevice(adapter, type, software, flags, levels, levelCount, sdk, device, level, context);
#ifdef NATIVE_CONFIG_MANAGER
    if (NativeConfig::IsMenuThread()) return result;
#endif
    NativeGraphics::Attempt attempt(g_deviceStage, result, device);
    if (attempt.usable) WatchDevice(device);
    return result;
}

static HRESULT WINAPI CreateBothHook(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software, UINT flags, const D3D_FEATURE_LEVEL* levels, UINT levelCount, UINT sdk, const DXGI_SWAP_CHAIN_DESC* screen, IDXGISwapChain** chain, ID3D11Device** device, D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
{
    HRESULT result = g_createBoth(adapter, type, software, flags, levels, levelCount, sdk, screen, chain, device, level, context);
#ifdef NATIVE_CONFIG_MANAGER
    if (NativeConfig::IsMenuThread()) return result;
#endif
    NativeGraphics::Attempt attempt(g_chainStage, result, device);
    if (attempt.usable) WatchDevice(device);
    return result;
}

static void WatchForGlow()
{
    LoadLibraryA("d3d11.dll");
    bool hooked = MH_CreateHookApi(L"d3d11.dll", "D3D11CreateDevice", (void*)&CreateDeviceHook, (void**)&g_createDevice) == MH_OK
        && MH_CreateHookApi(L"d3d11.dll", "D3D11CreateDeviceAndSwapChain", (void*)&CreateBothHook, (void**)&g_createBoth) == MH_OK
        && MH_EnableHook(MH_ALL_HOOKS) == MH_OK;
    if (!hooked) Log("Low health glow: could not be set up, left as the game has it");
}

// Validate the callee at the destination of a single, verified call. The same
// prologue elsewhere in the executable does not identify the right function.
static bool FollowCall(const Target& caller, int displacement, Target& callee)
{
    BYTE* at = AddressIn(caller, displacement);
    callee.matches = 0;
    int length = 1;
    for (const char* p = callee.bytes; *p; p++) length += *p == ' ';
    if (InSection(at, length, IMAGE_SCN_MEM_EXECUTE)) CountMatches(callee, at, at + length);
    Target* targets[] = { &callee };
    LogTargets(targets, 1);
    return Found(callee);
}

static const char* ModeName(int mode)
{
    return mode == Borderless ? "borderless" : mode == Windowed ? "window" : mode == Exclusive ? "exclusive fullscreen" : "unknown";
}

// The game minimises in exclusive fullscreen as soon as another window has the keyboard,
// and the F5 settings are another window. Borderless covers the same screen without that.
static int AllowedMode(int mode, const char* when)
{
    int allowed = mode == Exclusive ? Borderless : mode;
    if (allowed != mode) Log("%s: screen mode %s changed to %s", when, ModeName(mode), ModeName(allowed));
    else Log("%s: screen mode %d (%s) left alone", when, mode, ModeName(mode));
    return allowed;
}

// Runs before the game makes its window.
static __int64 ReadSettingsHook(BYTE* settings)
{
    __int64 result = g_readSettings(settings);
    if (!settings) return result;
    int* mode = (int*)(settings + ScreenModeOffset);
    *mode = AllowedMode(*mode, "Saved settings");
    return result;
}

// The Options menu has already stored its choice, so correct that as well.
static __int64 ChangeModeHook(void* window, int mode)
{
    int allowed = AllowedMode(mode, "Mode change");
    if (allowed != mode)
    {
        BYTE* settings = (BYTE*)((SettingsFn)ModeSettings.at)();
        if (settings) *(int*)(settings + ScreenModeOffset) = allowed;
    }
    return g_changeMode(window, allowed);
}

static bool EffectFields()
{
    if (!Found(CopyEffects) || !Found(CopyLoop) || CopyLoop.at != CopyEffects.at + 56
        || !FollowCall(CopyEffects, 42, Renderer)) return false;
    auto* table = AddressIn(CopyEffects, 52, EffectCount * ParameterStride);
    auto* renderer = AddressIn(Renderer, 7, sizeof(BYTE*));
    if (!InSection(table, EffectCount * ParameterStride, IMAGE_SCN_MEM_WRITE)
        || !InSection(renderer, sizeof(BYTE*), IMAGE_SCN_MEM_WRITE)
        || (uintptr_t(table) | uintptr_t(renderer)) % alignof(void*) != 0) return false;
    g_renderer = (BYTE**)renderer;
    g_darkening = table + Darkening * ParameterStride;
    return true;
}

static bool ScreenModeFields()
{
    // The fallback is part of the mode change and writes the same window field.
    if (!Found(ChangeMode) || !Found(ModeFallback) || ModeFallback.at < ChangeMode.at || ModeFallback.at > ChangeMode.at + 4096
        || *(int*)(ChangeMode.at + 43) != *(int*)(ModeFallback.at + 3) || !FollowCall(ModeFallback, 12, ModeSettings)) return false;
    ScreenModeOffset = ModeFallback.at[18];
    Log("Screen mode in the settings: +%d", ScreenModeOffset);
    return ScreenModeOffset >= 4 && ScreenModeOffset <= 64 && ScreenModeOffset % 4 == 0;
}

static bool InstallBorderless(bool modeFields)
{
    return InstallFeature("Borderless in place of exclusive fullscreen", {
        Require("screen mode fields", modeFields),
        Detour(ReadSettings, &ReadSettingsHook, &g_readSettings),
        Detour(ChangeMode, &ChangeModeHook, &g_changeMode)
    });
}

static bool DisplayFields()
{
    if (!Found(IsUltrawide) || !Found(DisplayNames) || DisplayNames.at < IsUltrawide.at + 48 || DisplayNames.at > IsUltrawide.at + 128) return false;
    DisplayCountOffset = *(int*)(IsUltrawide.at + 44);
    DisplayNameSize = *(int*)(DisplayNames.at + 3);
    DisplayNamesOffset = *(int*)(DisplayNames.at + 20);
    Log("Display list at +%d, stride %d, count at +%d", DisplayNamesOffset, DisplayNameSize, DisplayCountOffset);
    return DisplayNamesOffset >= 256 && DisplayNamesOffset <= 2048 && DisplayNameSize >= 32 && DisplayNameSize <= 512
        && DisplayCountOffset > DisplayNamesOffset && DisplayCountOffset <= 8192
        && (DisplayCountOffset - DisplayNamesOffset) % DisplayNameSize == 0;
}

static bool LogoFields()
{
    if (!Found(Logos) || !CallsTarget(LogoAdvance, 17, ShowLogo)) return false;
    LogoStepOffset = *(int*)(LogoAdvance.at + 2);
    LogoPictureOffset = *(int*)(LogoAdvance.at + 12);
    Log("Logo picture at +%d, step at +%d", LogoPictureOffset, LogoStepOffset);
    return LogoPictureOffset >= 0x400 && LogoPictureOffset <= 0x600 && LogoPictureOffset % 8 == 0
        && LogoStepOffset > LogoPictureOffset + 7 && LogoStepOffset < LogoPictureOffset + 128;
}

static bool ResolutionOrder()
{
    g_order = (unsigned int*)AddressIn(OrderLookup, 3);
    if (!InSection(g_order, SlotCount * sizeof(*g_order), IMAGE_SCN_MEM_READ)) return false;
    bool seen[SlotCount] = {};
    for (unsigned int i = 0; i < SlotCount; i++)
    {
        if (g_order[i] >= SlotCount || seen[g_order[i]]) return false;
        seen[g_order[i]] = true;
    }
    return true;
}

static bool LayoutFields()
{
    for (auto& place : OtherPlaces) if (!Found(place.target)) return false;
    const Target& piece = OtherPlaces[0].target;
    if (!Found(Place) || !Found(TextRoom) || !Found(PieceLayout)
        || !Found(TextStorage) || !Found(PenPosition) || !Found(PictureFade) || !Found(StartFade)
        || !CallsTarget(piece, 47, TopAnchor) || !FollowCall(piece, 69, EdgeOffset)
        || !FollowCall(EdgeOffset, 17, Settings)) return false;

    g_interface = (BYTE**)AddressIn(piece, 35);
    g_narrowSheet = (float*)AddressIn(SheetChoice, 3);
    g_wideSheet = (float*)AddressIn(SheetChoice, 13);
    if (!InSection(g_interface, sizeof(*g_interface), IMAGE_SCN_MEM_WRITE)
        || !InSection(g_wideSheet, 4 * sizeof(float), IMAGE_SCN_MEM_WRITE)
        || !InSection(g_narrowSheet, 4 * sizeof(float), IMAGE_SCN_MEM_READ)
        || g_wideSheet[0] != 2560 || g_wideSheet[1] != SheetHeight || g_wideSheet[2] != 1280
        || g_narrowSheet[0] != NarrowSheet || g_narrowSheet[1] != SheetHeight) return false;

    AnchorStackOffset = *(int*)(piece.at + 42);
    ResolutionOffset = EdgeOffset.at[39];
    PieceFlagsOffset = PieceLayout.at[2];
    CornersOffset = PieceLayout.at[33];
    LettersOffset = TextStorage.at[7];
    LetterCountOffset = TextStorage.at[16];
    int room = TextStorage.at[39];
    int pen = PenPosition.at[3];
    TextRoomSlot = room / sizeof(void*);
    PenStart = pen / sizeof(float);
    Log("Interface fields: anchor stack +%d, resolution +%d, flags +%d, corners +%d",
        AnchorStackOffset, ResolutionOffset, PieceFlagsOffset, CornersOffset);
    Log("Text fields: room +%d, letter data +%d, count +%d, pen +%d", room, LettersOffset, LetterCountOffset, pen);
    return AnchorStackOffset >= 64 && AnchorStackOffset <= 512 && AnchorStackOffset % 8 == 0
        && ResolutionOffset >= 4 && ResolutionOffset <= 64 && ResolutionOffset % 4 == 0
        && PieceFlagsOffset >= 8 && PieceFlagsOffset % 4 == 0 && CornersOffset >= PieceFlagsOffset + 4
        && CornersOffset <= 96 && CornersOffset % 4 == 0 && LettersOffset >= 8 && LettersOffset % 8 == 0
        && LetterCountOffset >= LettersOffset + 8 && LetterCountOffset <= 64 && LetterCountOffset % 4 == 0
        && room >= 8 && room <= 64 && room % 8 == 0 && pen >= 4 && pen <= 32 && pen % 4 == 0
        && pen == PenPosition.at[18];
}

static bool InstallResolution(bool displayFields, unsigned int width, unsigned int height)
{
    if (!InstallFeature("Resolution", {
        Require("display fields", displayFields),
        Detour(SlotWidth, &SlotWidthHook, &g_slotWidth),
        Detour(SlotHeight, &SlotHeightHook, &g_slotHeight),
        Detour(IsUltrawide, &IsUltrawideHook, &g_isUltrawide)
    })) return false;

    SetNativeSize(width, height);
    g_resolutionReady = true;
    return true;
}

static void InstallLayout(bool layoutFields)
{
    g_layoutReady = InstallFeature("HUD and fades", {
        Require("resolution", g_resolutionReady),
        Require("layout fields", layoutFields),
        Require("sheet sites", g_sheetSiteCount > 0),
        Require("anchor tables", g_anchorTableCount > 0),
        Detour(Place, &PlaceHook, &g_place),
        Detour(PictureFade, &PictureFadeHook, &g_pictureFade),
        Detour(StartFade, &StartFadeHook, &g_startFade),
        Detour(OtherPlaces[0].target, &PlaceAnyHook<0>, &g_placeAny[0]),
        Detour(OtherPlaces[1].target, &PlaceAnyHook<1>, &g_placeAny[1]),
        Detour(OtherPlaces[2].target, &PlaceAnyHook<2>, &g_placeAny[2]),
        Detour(OtherPlaces[3].target, &PlaceAnyHook<3>, &g_placeAny[3]),
        Detour(OtherPlaces[4].target, &PlaceAnyHook<4>, &g_placeAny[4]),
        Detour(EdgeOffset, &EdgeOffsetHook, &g_edgeOffset),
        Detour(TextRoom, &TextRoomHook, &g_textRoom)
    });
    if (!g_layoutReady) g_sheetSiteCount = 0;
}

static bool FindGameCode()
{
    FindTargets(Targets, _countof(Targets));
    bool readable = false;
    for (auto* target : Targets) readable |= Found(*target);
    if (!readable) return false;
    LogTargets(Targets, _countof(Targets));

    bool skip = LogoFields() && Hook(Logos, &LogosHook, &g_logos);
    Log("Intro skip: %s", skip ? "on" : "off, logo code or fields could not be verified");
    InstallBorderless(ScreenModeFields());
    InstallFeature("Vignette", {
        Require("effect parameter table", EffectFields()),
        Detour(CopyEffects, &CopyEffectsHook, &g_copyEffects)
    });
    WatchForGlow();
    if (!InstallResolution(DisplayFields(), GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)))
    {
        Log("Skipping interface and resolution options because resolution setup failed");
        return true;
    }

    bool layoutFields = LayoutFields();
    if (layoutFields) FindSheetSites();
    InstallLayout(layoutFields);

    if (Found(OptionText) && Found(ListEntry) && Found(WriteText) && ResolutionOrder() && Hook(OptionText, &OptionTextHook, &g_optionText))
    {
        Log("Resolution name in the options menu: on");
    }
    else
    {
        Log("Options menu code is not where it was, the monitor's resolution keeps the name 3840x1600");
    }

    ChooseNativeOnce();
    if (g_nativeOn) Log("Slot %u replaces 3840x1600 with %ux%u before the game filters the list.", NativeSlot, g_nativeWidth, g_nativeHeight);
    return true;
}

static DWORD WINAPI LogSystem(void*)
{
    LogGameAndSystem();
    LogWhatIsLoaded();
    return 0;
}

static void Install(HMODULE self)
{
    if (!StartLog(self)) return;
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\WarriorsAbyss.Ultrawide.ini", folder);

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    if (MH_Initialize() != MH_OK)
    {
        Log("Could not start, nothing changed");
        return;
    }

    Log("Warriors: Abyss ultrawide fix 0.1.3, release build of " __DATE__);
    ReadFixSettings();
    HANDLE thread = CreateThread(nullptr, 0, LogSystem, nullptr, 0, nullptr);
    if (thread) CloseHandle(thread);
    WaitForGameCode(FindGameCode, Targets, _countof(Targets));
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(strrchr(exe, '\\') + 1, "WARRIORSAbyss.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
