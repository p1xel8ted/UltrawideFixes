#include <windows.h>
#include <d3d11.h>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "minhook/include/MinHook.h"

// Warriors: Abyss ultrawide fix.
// The game has twelve fixed resolutions. The last three are its ultrawide ones, and it only offers
// them on a monitor between 2.3 and 2.4 times as wide as it is tall. Every size it works from
// comes from two small functions that give a resolution's width and height by number, so the
// monitor's own size is handed out in place of the last one.

// Where things are in the game's exe, and the bytes each starts with. A game update that moves
// them fails the check and nothing is changed.
struct Target
{
    DWORD rva;
    BYTE start[8];
};
static const Target SlotWidth = { 0x73DDC0, { 0x48, 0x8B, 0xC4, 0x48, 0x83, 0xEC, 0x38, 0xC7 } };
static const Target SlotHeight = { 0x73DE40, { 0x48, 0x8B, 0xC4, 0x48, 0x83, 0xEC, 0x38, 0xC7 } };
static const Target Settings = { 0x73DCC0, { 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x05, 0x6D } };
static const Target IsUltrawide = { 0x73CD40, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0xD8, 0x00 } };
static const Target Place = { 0x71CF00, { 0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x20, 0x57 } };
static const Target EdgeOffset = { 0x71B4F0, { 0x48, 0x89, 0x7C, 0x24, 0x18, 0x55, 0x48, 0x8B } };
static const Target TextRoom = { 0x715880, { 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83 } };
static const Target TopAnchor = { 0x712BC0, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83 } };

// The other ways the game places a piece, and which of their values says the edge it hangs from
// (none means whichever edge is current).
struct PlaceTarget
{
    Target target;
    int anchorValue;
};
static const PlaceTarget OtherPlaces[] =
{
    { { 0x71B880, { 0x40, 0x53, 0x57, 0x48, 0x81, 0xEC, 0x88, 0x00 } }, 2 },
    { { 0x71C270, { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48 } }, 5 },
    { { 0x71C5B0, { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48 } }, -1 },
    { { 0x71C8E0, { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48 } }, 5 },
    { { 0x71CE10, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C } }, 5 },
};
static const int OtherPlaceCount = 5;
static const Target PictureFade = { 0x5A07A0, { 0x85, 0xD2, 0x0F, 0x84, 0x4F, 0x01, 0x00, 0x00 } };
static const Target StartFade = { 0x5A0970, { 0x40, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x50 } };
static const Target OptionText = { 0x6A86C0, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x45, 0x8B } };
static const Target ListEntry = { 0x6A77D0, { 0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x10, 0x55 } };
static const Target WriteText = { 0x3A33B0, { 0x48, 0x89, 0x54, 0x24, 0x10, 0x4C, 0x89, 0x44 } };
static const Target Logos = { 0x697E50, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74 } };
static const Target ShowLogo = { 0x6977C0, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74 } };

// In the start-up logo screen: which picture it is on (2 to 4, then 5 for finished) and the
// thing that draws them.
static const int LogoStepOffset = 1356;
static const int LogoPictureOffset = 1304;
static const BYTE FirstLogoStep = 2;
static const BYTE LogosDone = 5;

// The resolution that is given the monitor's size: 3840x1600 as the game has it.
static const unsigned int NativeSlot = 11;
static const unsigned int SlotCount = 12;
static const unsigned int FirstWideSlot = 9;

// The order the options menu lists the resolutions in.
static const DWORD ListOrderRva = 0xBB4830;
static const int ResolutionOption = 1;

// The game draws its interface on a sheet 1080 high: 1920 wide, or 2560 wide when one of its
// ultrawide resolutions is chosen. These hold the 2560 sheet's size and half of it.
static const DWORD WideSheetRva = 0x113AC50;
static const DWORD NarrowSheetRva = 0x113AC40;
static const float NarrowSheet = 1920.0f;
static const unsigned int LeftAnchor = 1;
static const unsigned int MiddleAnchor = 2;
static const unsigned int RightAnchor = 3;

// Where the game keeps the edge that is current, and where a piece keeps its four corners.
static const DWORD InterfaceRva = 0x11667F0;
static const int AnchorStackOffset = 208;
static const int CornersOffset = 32;

// A piece with this set keeps its corners in screen pixels, not in sheet units.
static const int PieceFlagsOffset = 24;
static const DWORD InPixels = 0x10000000;

// A piece of text points at its letters from here. Each letter is 48 bytes with its left and
// right at the third and fifth numbers. The text's start is the third number of what it is drawn with.
static const int TextRoomSlot = 4;
static const int LettersOffset = 8;
static const int LetterCountOffset = 16;
static const int LetterSize = 12;
static const int LetterLeft = 2;
static const int LetterRight = 4;
static const int PenStart = 2;
static const float SheetHeight = 1080.0f;
static const int ResolutionOffset = 12;

// In the game's window data: how many monitors it found, and each one's device name.
static const int DisplayCountOffset = 2200;
static const int DisplayNamesOffset = 904;
static const int DisplayNameSize = 162;

typedef unsigned int (*SlotSizeFn)(unsigned int slot);
typedef bool (*IsUltrawideFn)(void* windows, int display);
typedef void* (*SettingsFn)();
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
typedef void (WINAPI* GetTimeFn)(LPFILETIME time);

static BYTE* g_base;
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
static GetTimeFn g_getTime;
static bool g_installed;
static char g_iniPath[MAX_PATH];
static char g_logPath[MAX_PATH];

// The monitor's size, and whether it takes the place of a resolution.
static unsigned int g_nativeWidth;
static unsigned int g_nativeHeight;
static bool g_nativeOn;

// Every place in the game's code that holds the 2560, and the width now written there.
static DWORD* g_sheetSites[512];
static int g_sheetSiteCount;
static unsigned int g_sheetWidth = 2560;

// Each piece of interface code keeps its own table of how far left, middle and right things sit
// on the wide sheet. This is where those tables are.
static int* g_anchorTables[16];
static int g_anchorTableCount;
static bool g_wideChosen;
static float g_uiAspect;
static float g_tableSheet;
static float g_tableInset;
static float g_pixelsPerUnit = 1;

// Pieces hung from the left or right edge, as they were last placed. Many are placed once and
// never again, so they have to be moved by hand when the edges move.
struct Kept
{
    void* piece;
    void* kind;
    unsigned int anchor;
    float scale;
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

static void Log(const char* format, ...)
{
    FILE* file = nullptr;
    if (fopen_s(&file, g_logPath, "a") != 0)
    {
        return;
    }

    // Seconds since the game started.
    static const ULONGLONG started = GetTickCount64();
    fprintf(file, "[%5.1f] ", (GetTickCount64() - started) / 1000.0);

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}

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

// A placement table is filled in by code that sits just before one of the 2560s, and that code
// starts by naming the table.
static void NoteAnchorTable(BYTE* site)
{
    for (int back = 8; back < 0x70; back++)
    {
        BYTE* p = site - back;
        if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x0D || p[7] != 0xE8) continue;

        int* table = (int*)(p + 7 + *(int*)(p + 3));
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
                NoteAnchorTable((BYTE*)site);
            }
        }
    }

    Log("Interface width is set in %d places, with %d placement tables", g_sheetSiteCount, g_anchorTableCount);
}

static FILETIME g_iniTime;

static void ReadUIAspect()
{
    char text[32];
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA("Display", "UIAspect", "Auto", text, sizeof(text), g_iniPath);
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
    ReadUIAspect();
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

    ReadUIAspect();
}

static void Keep(void* piece, unsigned int anchor, float scale, const float* corners)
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
    kept->scale = scale;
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
static void MoveKept(float left, float right)
{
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

            for (int j = 0; j < 4; j++)
            {
                corners[j * 2] += (kept->anchor == LeftAnchor ? left : right) * kept->scale;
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

// Left, middle and right for a sheet this wide. With a UI aspect chosen, left and right are
// pulled in to that shape. The game only works these out once, so they are written for it.
static void FitAnchors(float sheet)
{
    float uiWidth = SheetHeight * g_uiAspect;
    float inset = g_uiAspect > 0 && uiWidth >= NarrowSheet && uiWidth < sheet ? (sheet - uiWidth) / 2 : 0;
    if (sheet == g_tableSheet && inset == g_tableInset) return;

    float leftMove = inset - g_tableInset;
    float rightMove = (sheet - inset) - (g_tableSheet - g_tableInset);
    bool hadTables = g_tableSheet > 0;

    for (int i = 0; i < g_anchorTableCount; i++)
    {
        int* done = g_anchorTables[i];
        if (*done == -1) return;

        float* offsets = (float*)(done + 2);
        memset(offsets, 0, 8 * sizeof(float));
        offsets[0] = (sheet - NarrowSheet) / 2;
        offsets[2] = inset;
        offsets[4] = (sheet - NarrowSheet) / 2;
        offsets[6] = sheet - NarrowSheet - inset;
        *done = INT_MIN;
    }

    g_tableSheet = sheet;
    g_tableInset = inset;
    Log("Interface edges are %.0f in from each side", inset);
    if (hadTables)
    {
        MoveKept(leftMove, rightMove);
    }
}

// Makes the interface sheet as wide as the chosen resolution needs, so nothing on it is stretched.
static void FitSheet()
{
    if (g_sheetSiteCount == 0) return;

    char* settings = (char*)((SettingsFn)(g_base + Settings.rva))();
    if (settings == nullptr) return;
    unsigned int slot = *(unsigned int*)(settings + ResolutionOffset);
    if (slot >= SlotCount) return;
    unsigned int width = g_nativeOn && slot == NativeSlot ? g_nativeWidth : g_slotWidth(slot);
    unsigned int height = g_nativeOn && slot == NativeSlot ? g_nativeHeight : g_slotHeight(slot);
    unsigned int sheet = (unsigned int)(SheetHeight * width / height + 0.5f);
    g_wideChosen = slot >= FirstWideSlot && sheet > 1920;
    if (!g_wideChosen) return;

    g_pixelsPerUnit = (float)width / sheet;
    CheckIni();
    CheckAspectKey((float)width / height);
    FitAnchors((float)sheet);
    if (sheet == g_sheetWidth) return;

    BYTE* first = (BYTE*)g_sheetSites[0];
    SIZE_T length = (BYTE*)g_sheetSites[g_sheetSiteCount - 1] + 4 - first;
    DWORD old = 0;
    if (!VirtualProtect(first, length, PAGE_EXECUTE_READWRITE, &old)) return;
    for (int i = 0; i < g_sheetSiteCount; i++)
    {
        *g_sheetSites[i] = sheet;
    }

    VirtualProtect(first, length, old, &old);

    float* wideSheet = (float*)(g_base + WideSheetRva);
    wideSheet[0] = (float)sheet;
    wideSheet[2] = sheet / 2.0f;
    g_sheetWidth = sheet;
    Log("Interface is %u wide for %ux%u", sheet, width, height);
}

static unsigned int SlotWidthHook(unsigned int slot)
{
    FitSheet();
    if (g_nativeOn && slot == NativeSlot) return g_nativeWidth;
    return g_slotWidth(slot);
}

static unsigned int SlotHeightHook(unsigned int slot)
{
    if (g_nativeOn && slot == NativeSlot) return g_nativeHeight;
    return g_slotHeight(slot);
}

// Runs after the game has placed a piece. Anything hung from the left edge that is wider than
// 16:9 is a backdrop or a fade for the whole screen, so it stays put when a UI aspect pulls the
// edge in. The rest are remembered in case the edges move later.

static void AfterPlace(void* piece, unsigned int anchor)
{
    if (!g_wideChosen) return;

    if (anchor == 0)
    {
        anchor = ((TopAnchorFn)(g_base + TopAnchor.rva))(*(BYTE**)(g_base + InterfaceRva) + AnchorStackOffset);
    }

    if (anchor != LeftAnchor && anchor != RightAnchor) return;

    g_lastAnchor = 0;
    float* corners = (float*)((BYTE*)piece + CornersOffset);
    float low = corners[0];
    float high = corners[0];
    for (int i = 1; i < 4; i++)
    {
        low = corners[i * 2] < low ? corners[i * 2] : low;
        high = corners[i * 2] > high ? corners[i * 2] : high;
    }

    float scale = (*(DWORD*)((BYTE*)piece + PieceFlagsOffset) & InPixels) != 0 ? g_pixelsPerUnit : 1;
    if (anchor == LeftAnchor && high - low > NarrowSheet * scale)
    {
        for (int i = 0; i < 4; i++)
        {
            corners[i * 2] -= g_tableInset * scale;
        }

        return;
    }

    Keep(piece, anchor, scale, corners);
}

// Text asks for its edge just before it is written, so the last edge asked for is the one the
// text that follows hangs from.
static float* EdgeOffsetHook(unsigned int anchor)
{
    g_lastAnchor = anchor;
    return g_edgeOffset(anchor);
}

static __int64 TextRoomHook(__int64 count, void** text, float* pen, float* a, float* b, int letters)
{
    __int64 result = g_textRoom(count, text, pen, a, b, letters);
    unsigned int anchor = g_lastAnchor;
    g_lastAnchor = 0;
    if (!g_wideChosen || (anchor != LeftAnchor && anchor != RightAnchor) || text[TextRoomSlot] == nullptr) return result;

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
    if (g_wideChosen && g_fadeDepth > 0 && size == (float*)(g_base + NarrowSheetRva) && anchor == MiddleAnchor)
    {
        size = (float*)(g_base + WideSheetRva);
        anchor = LeftAnchor;
    }

    float* result = g_place(corners, position, size, flag, anchor);
    AfterPlace(corners, anchor);
    return result;
}

static void PictureFadeHook(void* fade, unsigned int frames)
{
    g_fadeDepth++;
    g_pictureFade(fade, frames);
    g_fadeDepth--;
}

static __int64 StartFadeHook(void* fader, float seconds, char a, char b, int kind)
{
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
    ((ListEntryFn)(g_base + ListEntry.rva))(&entry, position, display);
    if (entry >= SlotCount || ((unsigned int*)(g_base + ListOrderRva))[entry] != NativeSlot) return;
    ((WriteTextFn)(g_base + WriteText.rva))(text, "%dx%d", g_nativeWidth, g_nativeHeight);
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
        ((ShowLogoFn)(g_base + ShowLogo.rva))(*(void**)(screen + LogoPictureOffset), screen);
        Log("Skipped the start-up logos");
    }

    return result;
}

// Picks the monitor's resolution the first time the game starts with the fix. The game has not
// read its saved settings yet at this point, so the choice goes where it keeps them.
static void ChooseNativeOnce()
{
    if (GetPrivateProfileIntA("Internal", "MonitorResolutionSet", 0, g_iniPath) != 0) return;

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
    unsigned int width = 0;
    unsigned int height = 0;
    DEVMODEA mode = {};
    mode.dmSize = sizeof(mode);
    char* names = (char*)windows + DisplayNamesOffset;
    if (display >= 0 && display < *(int*)((char*)windows + DisplayCountOffset) && EnumDisplaySettingsA(names + DisplayNameSize * display, ENUM_REGISTRY_SETTINGS, &mode))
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

static bool StartsAsExpected(const Target& target)
{
    return memcmp(g_base + target.rva, target.start, sizeof(target.start)) == 0;
}

static bool CodeIsReadable()
{
    return StartsAsExpected(SlotWidth) && StartsAsExpected(SlotHeight) && StartsAsExpected(IsUltrawide) && StartsAsExpected(Settings);
}

template <typename T>
static bool Hook(const Target& target, T replacement, T* original)
{
    void* address = g_base + target.rva;
    return MH_CreateHook(address, (void*)replacement, (void**)original) == MH_OK && MH_EnableHook(address) == MH_OK;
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

static void STDMETHODCALLTYPE DrawListedHook(ID3D11DeviceContext* context, UINT count, UINT start, INT base)
{
    if ((count == GlowEdgeCorners || count == GlowMiddleCorners) && IsGlow(context))
    {
        D3D11_VIEWPORT area;
        UINT areas = 1;
        context->RSGetViewports(&areas, &area);
        float widen = areas == 1 && area.Height > 0 ? area.Width / area.Height / GlowReach : 0;
        if (widen > 1.0f)
        {
            static bool logged;
            if (!logged)
            {
                logged = true;
                Log("Low health glow widened %.2f times to reach the screen edges", widen);
            }

            D3D11_VIEWPORT wide = area;
            wide.Width = area.Width * widen;
            wide.TopLeftX = area.TopLeftX - (wide.Width - area.Width) / 2;
            context->RSSetViewports(1, &wide);
            g_drawListed(context, count, start, base);
            context->RSSetViewports(1, &area);
            return;
        }
    }

    g_drawListed(context, count, start, base);
}

// The game draws its scene through extra contexts it asks for at start-up. They share one list of
// functions, which is read-only memory, so it is opened up for the one change.
static HRESULT STDMETHODCALLTYPE SceneContextHook(ID3D11Device* device, UINT flags, ID3D11DeviceContext** context)
{
    HRESULT result = g_sceneContext(device, flags, context);
    if (FAILED(result) || context == nullptr || *context == nullptr) return result;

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
    if (SUCCEEDED(result)) WatchDevice(device);
    return result;
}

static HRESULT WINAPI CreateBothHook(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software, UINT flags, const D3D_FEATURE_LEVEL* levels, UINT levelCount, UINT sdk, const DXGI_SWAP_CHAIN_DESC* screen, IDXGISwapChain** chain, ID3D11Device** device, D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
{
    HRESULT result = g_createBoth(adapter, type, software, flags, levels, levelCount, sdk, screen, chain, device, level, context);
    if (SUCCEEDED(result)) WatchDevice(device);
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

static void InstallGameHooks()
{
    g_installed = true;
    if (!Hook(SlotWidth, &SlotWidthHook, &g_slotWidth) || !Hook(SlotHeight, &SlotHeightHook, &g_slotHeight) || !Hook(IsUltrawide, &IsUltrawideHook, &g_isUltrawide))
    {
        Log("Could not change the game's resolution code, nothing changed");
        return;
    }

    SetNativeSize(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    float* wideSheet = (float*)(g_base + WideSheetRva);
    if (wideSheet[0] == 2560.0f && wideSheet[1] == SheetHeight && wideSheet[2] == 1280.0f)
    {
        FindSheetSites();
    }
    else
    {
        Log("Interface size is not where it was, the interface is left as the game has it");
    }

    bool placesFound = StartsAsExpected(TopAnchor) && StartsAsExpected(EdgeOffset) && StartsAsExpected(TextRoom);
    for (int i = 0; i < OtherPlaceCount; i++)
    {
        placesFound = placesFound && StartsAsExpected(OtherPlaces[i].target);
    }

    if (g_sheetSiteCount > 0 && placesFound && StartsAsExpected(Place) && StartsAsExpected(PictureFade) && StartsAsExpected(StartFade))
    {
        bool hooked = Hook(Place, &PlaceHook, &g_place) && Hook(PictureFade, &PictureFadeHook, &g_pictureFade) && Hook(StartFade, &StartFadeHook, &g_startFade)
            && Hook(OtherPlaces[0].target, &PlaceAnyHook<0>, &g_placeAny[0]) && Hook(OtherPlaces[1].target, &PlaceAnyHook<1>, &g_placeAny[1])
            && Hook(OtherPlaces[2].target, &PlaceAnyHook<2>, &g_placeAny[2]) && Hook(OtherPlaces[3].target, &PlaceAnyHook<3>, &g_placeAny[3])
            && Hook(OtherPlaces[4].target, &PlaceAnyHook<4>, &g_placeAny[4])
            && Hook(EdgeOffset, &EdgeOffsetHook, &g_edgeOffset) && Hook(TextRoom, &TextRoomHook, &g_textRoom);
        Log("Full-width fades: %s", hooked ? "on" : "could not be set up");
    }
    else
    {
        Log("Fade code is not where it was, fades are left as the game has them");
    }

    if (StartsAsExpected(OptionText) && StartsAsExpected(ListEntry) && StartsAsExpected(WriteText) && Hook(OptionText, &OptionTextHook, &g_optionText))
    {
        Log("Resolution name in the options menu: on");
    }
    else
    {
        Log("Options menu code is not where it was, the monitor's resolution keeps the name 3840x1600");
    }

    if (GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0)
    {
        bool hooked = StartsAsExpected(Logos) && StartsAsExpected(ShowLogo) && Hook(Logos, &LogosHook, &g_logos);
        Log("Intro skip: %s", hooked ? "on" : "code not as expected, left alone");
    }

    WatchForGlow();
    ChooseNativeOnce();
    Log("Resolution code changed");
}

// Steam's wrapper unpacks the game's code as it starts, and the first thing that code does is ask
// for the time. So the first such call with the code readable is the moment to change it.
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
    sprintf_s(g_iniPath, "%s\\WarriorsAbyss.Ultrawide.ini", folder);
    sprintf_s(g_logPath, "%s\\WarriorsAbyss.Ultrawide.log", folder);
    DeleteFileA(g_logPath);

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    if (MH_Initialize() != MH_OK)
    {
        Log("Could not start, nothing changed");
        return;
    }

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
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(strrchr(exe, '\\') + 1, "WARRIORSAbyss.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
