#pragma once

// Mega Man Zero/ZX Legacy Collection.
// The six games run on a pretend DS with a 256x192 screen. The Zero games are cut down to 240x160,
// the ZX games show all of it. Menus are laid out for 1920x1080 and stretched to the window.

static Target PictureSize = { "picture size", "0F B6 91 ? ? ? ? 85 D2 0F 84 ? ? ? ? 83 EA 01 74" };
static Target PictureTable = { "picture table", "8B 81 30 05 00 00 FF C8 83 F8 03 76 19 8B 05 ? ? ? ? 89 81 08 05 00 00 8B 05 ? ? ? ? 89 81 0C 05 00 00 C3 8B 05 ? ? ? ? 89 81 08 05 00 00 8B 05 ? ? ? ? 89 81 0C 05 00 00 C3" };
static Target PictureCrop = { "picture crop", "8B 81 30 05 00 00 FF C8 83 F8 03 48 8B C2 76 0D F2 0F 10 05 ? ? ? ? F2 0F 11 02 C3 F2 0F 10 05 ? ? ? ? F2 0F 11 02 C3" };
static Target SpriteDraw = { "sprite draw", "40 53 41 57 48 81 EC 98 00 00 00 4C 8B FA 48 8B D9 E8 ? ? ? ? 48 8B C8 E8 ? ? ? ? 84 C0 75 11 E8 ? ? ? ? 48 8B C8 E8 ? ? ? ? 84 C0 74 12" };
static Target LayerBoxes = { "layer boxes", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 40 48 8B 41 58 48 8B F9 0F 29 74 24 30 BE 01 00 00 00 0F 29 7C 24 20 8B 18 0F B6 C3 24 07" };
static Target SpriteBoxes = { "sprite boxes", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 48 83 EC 40 0F 29 74 24 30 0F B7 DA 0F 29 7C 24 20 48 8B F9 E8 ? ? ? ? 44 0F B6 8F" };
static Target ChipLookup = { "DS memory", "48 8B 0D ? ? ? ? 85 D2 0F 85 ? ? ? ? 45 84 C0 74 09 48 8B 81 ? ? ? ? EB 04 48 8B 41 40 0F B6 80 44 02 00 00 24 87 3C 84" };
static Target ScreenLines = { "screen lines", "48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 EC 20 0F B6 F2 48 8B F9 E8 ? ? ? ? 48 8B C8 40 0F B6 D6 E8 ? ? ? ? 48 8B D8 B9 ? ? ? ? 33 C0 41 BD ? ? ? ? 40 84 F6 44 0F 45 E9" };
static Target LayerDraw = { "layer draw", "48 8B C4 57 41 57 48 83 EC 68 48 89 68 10 4C 8B FA 48 89 70 18 48 8B F9 4C 89 60 E8 33 D2 4C 89 68 E0 49 8B CF 4C 89 70 D8 0F 29 70 C8 E8 ? ? ? ? 41 8B 87 3C 01 00 00 41 2B 87 34 01 00 00" };
static Target LayerStep = { "layer step", "48 89 5C 24 ? 48 89 54 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 30 33 DB" };
static Target LayerFill = { "layer fill", "48 89 5C 24 ? 48 89 54 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 30 8B 02" };
static Target ScreenLayout = { "screen layout", "48 8B C4 48 89 58 18 48 89 68 20 57 48 81 EC 80 00 00 00 48 8B 15 ? ? ? ? 33 FF 0F 29 70 E8 48 8B E9" };
static Target MenuDraw = { "menu draw", "48 89 5C 24 08 57 48 81 EC 30 03 00 00 8B 82 34 01 00 00 48 8B DA 89 44 24 20 48 8B F9 8B 82 38 01 00 00" };
static Target RectangleDraw = { "rectangle draw", "48 89 5C 24 20 57 48 83 EC 30 8B 81 EC 00 00 00 48 8B FA C1 E8 17 48 8B D9 A8 01 75 32 48 8D 91 E8 00 00 00 41 B8 60 00 00 00" };
static Target PictureDraw = { "picture draw", "48 89 5C 24 10 57 48 83 EC 20 48 8B 81 38 01 00 00 48 8B DA 48 8B F9 48 85 C0 0F 84 ? ? ? ? 48 83 78 28 00 0F 84 ? ? ? ? 8B 41 54 48 8D 51 10" };
static Target PieceDraw = { "piece draw", "48 89 74 24 20 57 48 83 EC 20 48 8B 81 38 01 00 00 48 8B F2 48 8B F9 48 85 C0 0F 84 ? ? ? ? 48 83 78 28 00 0F 84 ? ? ? ? 48 83 B9 88 01 00 00 00" };
static Target SideArt = { "side art", "48 89 5C 24 10 57 48 83 EC 20 48 83 79 40 00 48 8B DA 48 8B F9 0F 84 ? ? ? ? E8 ? ? ? ? 48 8B C8 E8 ? ? ? ? 83 F8 01 0F 84" };
static Target SideArtSetup = { "side art setup", "BA 10 00 00 00 48 89 43 68 8D 4A 28 E8 ? ? ? ? 48 85 C0 74 19 4C 8D 0D ? ? ? ? 45 33 C0 BA 80 00 00 00 48 8B C8 E8 ? ? ? ? EB 03 ? ? ? 48 89 43 70" };
static Target MovieDraw = { "movie draw", "48 8B C4 53 57 48 83 EC 68 48 83 79 40 00 48 8B DA 48 8B F9 0F 84 ? ? ? ? 48 89 68 08 33 D2" };
static Target ResolutionList = { "resolution list", "40 53 48 83 EC 20 48 8B D9 E8 ? ? ? ? 48 8B CB E8 ? ? ? ? 83 BB ? ? ? ? 00 75 1E" };
static Target ResolutionLookup = { "resolution lookup", "44 8B 99 ? ? ? ? 45 33 D2 45 85 DB 74 45 89 54 24 08 48 8D 91 ? ? ? ?" };
static Target ApplyResolution = { "apply resolution", "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 48 83 EC 20 8B FA 48 8B D9 48 8B 91 B8 00 00 00 41 0F B6 F1" };
static Target BootSettings = { "boot settings", "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC 58 02 00 00 4C 8B E1" };
static Target SavedSettings = { "saved settings", "48 8B 0D ? ? ? ? 44 8B C3 8B D7 E8 ? ? ? ? 48 8B 0D ? ? ? ? 48 8D 15 ? ? ? ? 41 B8 08 00 00 00" };
static Target Renderer = { "renderer", "48 8B 0D ? ? ? ? 4C 8D 85 ? ? ? ? 80 79 3A 01 0F 94 C2" };
static Target SaveSize = { "save size", "89 91 ? ? ? ? 44 89 81 ? ? ? ? C3" };
static Target SaveMode = { "save mode", "89 91 ? ? ? ? C3 CC CC CC CC CC CC CC CC CC 89 91 ? ? ? ? 44 89 81 ? ? ? ? C3" };
static Target BootLogos = { "boot logos", "40 53 48 83 EC 30 0F B6 41 08 48 8B D9 85 C0 74 3F 83 E8 01 74 11 83 F8 63 75 63 48 8B 01 48 83 C4 30 5B 48 FF 60 68 48 8B 51 68 48 8B 0D ? ? ? ? E8 ? ? ? ? 84 C0 75 43 48 8B 05 ? ? ? ? 48 89 43 68 C6 43 08 64" };

static Target* const Targets[] = {
    &PictureSize, &PictureTable, &PictureCrop, &SpriteDraw, &LayerBoxes, &SpriteBoxes, &ChipLookup, &ScreenLines, &LayerDraw, &LayerStep, &LayerFill, &ScreenLayout, &MenuDraw, &RectangleDraw, &PictureDraw, &PieceDraw, &SideArt, &SideArtSetup, &MovieDraw, &ResolutionList, &ResolutionLookup,
    &ApplyResolution, &BootSettings, &SavedSettings, &Renderer, &SaveSize, &SaveMode, &BootLogos
};

template<class T>
static T& At(void* object, int offset)
{
    return *(T*)((BYTE*)object + offset);
}

// ---- Settings ----

static wchar_t g_iniPath[MAX_PATH];
enum ZeroView { OriginalView, WideView, FullView, ViewCount };
static const wchar_t* const ViewNames[ViewCount] = { L"Original", L"Wide", L"Full" };
static const int ViewSizes[ViewCount][2] = { { 240, 160 }, { 256, 160 }, { 256, 192 } };
static int g_zeroView = WideView;
static bool g_nativeDone;

static void ReadSettings()
{
    wchar_t view[32];
    GetPrivateProfileStringW(L"Display", L"ZeroView", L"Wide", view, _countof(view), g_iniPath);
    g_zeroView = WideView;
    for (int i = 0; i < ViewCount; i++)
    {
        if (_wcsicmp(view, ViewNames[i]) == 0) g_zeroView = i;
    }
    g_nativeDone = GetPrivateProfileIntW(L"Internal", L"NativeResolutionSet", 0, g_iniPath) != 0;
    Log("Settings: Zero view %ls (%dx%d), native resolution %s", ViewNames[g_zeroView], ViewSizes[g_zeroView][0], ViewSizes[g_zeroView][1],
        g_nativeDone ? "already set on an earlier start" : "not set yet");
}

static SIZE MonitorSize()
{
#ifdef PROBE
    // Lets a test pretend the monitor has another size.
    char text[32];
    SIZE test = {};
    if (GetEnvironmentVariableA("UW_MODE", text, sizeof(text)) && sscanf_s(text, "%ldx%ld", &test.cx, &test.cy) == 2) return test;
#endif
    DEVMODEA mode = {};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode)) return {};
    return { (LONG)mode.dmPelsWidth, (LONG)mode.dmPelsHeight };
}

// ---- The Zero games' picture ----

typedef void (*PictureSizeFn)(void* manager);
static PictureSizeFn g_pictureSize;
static void* g_manager;
static bool g_framed;
static int* g_zeroSize;
// How far the 256x192 picture is drawn past its box, across and down, which is what cuts it to size.
static float* g_zeroCrop;
static const float ViewCrops[ViewCount][2] = { { 1.07f, 1.2f }, { 1, 1.2f }, { 1, 1 } };
static const int DisplayMode = 0xF3;
static const int PictureWidth = 0x508;
static const int PictureHeight = 0x50C;
static const int GameNumber = 0x530;

static bool g_roomsReady;
static bool g_fullReady;
// True until a screen turns out to be something else.
static bool g_level = true;
static void SetLowChecks(bool full);

// Z Chaser's two displays sit in frames drawn for the original size. Title screens, story pictures and status
// screens are only drawn for it too.
static void SetZeroSize()
{
    int chosen = g_framed ? OriginalView : g_zeroView == FullView && !g_fullReady ? WideView : g_zeroView;
    int view = g_level ? chosen : OriginalView;
    memcpy(g_zeroSize, ViewSizes[view], sizeof(ViewSizes[view]));
    memcpy(g_zeroCrop, ViewCrops[view], sizeof(ViewCrops[view]));
    SetLowChecks(chosen == FullView);
}

static void PictureSizeHook(void* manager)
{
    g_manager = manager;
    SetZeroSize();
    g_pictureSize(manager);

    static int lastGame = -1, lastMode = -1, lastWidth, lastHeight;
    int game = At<int>(manager, GameNumber);
    int mode = At<BYTE>(manager, DisplayMode);
    int width = At<int>(manager, PictureWidth);
    int height = At<int>(manager, PictureHeight);
    if (game == lastGame && mode == lastMode && width == lastWidth && height == lastHeight) return;
    lastGame = game;
    lastMode = mode;
    lastWidth = width;
    lastHeight = height;
    static const char* const names[] = { "no game", "Mega Man Zero", "Mega Man Zero 2", "Mega Man Zero 3", "Mega Man Zero 4", "Mega Man ZX", "Mega Man ZX Advent", "launcher" };
    Log("Game %d (%s), display mode %d: picture is %dx%d%s", game, game >= 0 && game < _countof(names) ? names[game] : "unknown",
        mode, width, height, game < 1 || game > 4 ? "" : width == ViewSizes[WideView][0] ? ", the game's own is 240x160" : g_framed ? ", to fit Z Chaser's frames" : !g_level ? ", because this screen is not a level" : "");
}

static bool FullWidthZero()
{
    if (g_manager == nullptr) return false;
    int game = At<int>(g_manager, GameNumber);
    return game >= 1 && game <= 4 && At<int>(g_manager, PictureWidth) == ViewSizes[WideView][0];
}

static bool FullHeightZero()
{
    return FullWidthZero() && At<int>(g_manager, PictureHeight) == ViewSizes[FullView][1];
}

// Each level is a grid of 240x160 blocks, and each block has the number of the room it is part of. The
// lookup is in the game twice, for the game itself and for Z Chaser's second player further on.
typedef BYTE (*RoomAtFn)(int x, int y);
struct RoomLookup
{
    Target code;
    int games[2];
    int operand;
    int stages;           // where it has the list of stages
    int extra;            // Zero 1's map of all stages, or the byte that picks the version of a Zero 4 stage
};
struct Rooms
{
    int game;
    RoomAtFn at;
    const int* camera;    // the middle of the picture, in 1/256 pixels
    int open;             // numbers from here to 14 are open space around a room
    const BYTE* const* stages;
    const BYTE* extra;
};
static RoomLookup RoomLookups[] = {
    { { "Zero 1 rooms", "85 C9 0F 88 ? ? ? ? 85 D2 0F 88 ? ? ? ? 81 F9 00 10 77 00 0F 8D ? ? ? ? 81 FA 00 60 4F 00 0F 8D ? ? ? ? 4C 8D 1D ? ? ? ? 48 63 C1 48 C1 F8 0C 46 0F B6 94 18 ? ? ? ? 48 63 C2 48 C1 F8 0C 46 0F B6 8C 18 ? ? ? ? 41 8B C1 48 C1 E0 07 49 03 C2 42 0F B6 8C 18 ? ? ? ? 0F B6 C1 24 F0 3C F0 74 ? 8B 15" }, { 1 }, 109, 132, 94 },
    { { "Zero 2 and 3 rooms", "4C 63 C9 85 C9 78 ? 85 D2 78 ? 41 81 F9 00 10 77 00 7D ? 81 FA 00 60 4F 00 7D ? 48 8B 05 ? ? ? ? 4C 8D 15 ? ? ? ? 83 E0 7F 49 8B 84 C2" }, { 2, 3 }, 31, 49 },
    { { "Zero 4 rooms", "4C 63 D1 0F B7 0D ? ? ? ? 0F B6 C1 4C 63 CA 24 7F 3C 04 0F 85" }, { 4 }, 6, 243, 214 }
};
static Rooms g_rooms[4] = { { 1, nullptr, nullptr, 15 }, { 2, nullptr, nullptr, 14 }, { 3, nullptr, nullptr, 14 }, { 4, nullptr, nullptr, 13 } };
static const int OutsideMap = 15;    // unused blocks are 240

static bool FindRooms()
{
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    BYTE* lowest = nullptr;
    BYTE* highest = nullptr;
    for (RoomLookup& lookup : RoomLookups)
    {
        int games = lookup.games[1] != 0 ? 2 : 1;
        BYTE* found[4] = {};
        int count = 0;
        IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(headers) + headers->FileHeader.NumberOfSections;
        for (int i = 0; i < headers->FileHeader.NumberOfSections; i++)
        {
            section--;
            DWORD size = section->Misc.VirtualSize;
            if (!(section->Characteristics & IMAGE_SCN_MEM_EXECUTE) || !ReadableImageRange(section->VirtualAddress, size)) continue;
            BYTE* start = g_base + section->VirtualAddress;
            BYTE* end = start + size;
            for (;;)
            {
                // This gives the last match, so the list comes out from the highest address down.
                lookup.code.matches = 0;
                CountMatches(lookup.code, start, end);
                if (lookup.code.at == nullptr) break;
                if (count < _countof(found)) found[count] = lookup.code.at;
                count++;
                end = lookup.code.at;
            }
        }
        Log("\"%s\": %d found, %d expected", lookup.code.name, count, games * 2);
        if (count != games * 2) return false;
        for (int i = 0; i < games; i++)
        {
            BYTE* at = found[count - 1 - i];
            // The camera sits right before the stage number the lookup reads.
            BYTE* stage = NativeReference(at, lookup.operand, sizeof(int));
            if (stage == nullptr) return false;
            Rooms& rooms = g_rooms[lookup.games[i] - 1];
            rooms.at = (RoomAtFn)at;
            rooms.camera = (const int*)stage - 2;
            rooms.stages = (const BYTE* const*)(g_base + At<int>(at, lookup.stages));
            if (lookup.games[i] == 1) rooms.extra = g_base + At<int>(at, lookup.extra);
            if (lookup.games[i] == 4) rooms.extra = NativeReference(at, lookup.extra, sizeof(BYTE));
            Log("Game %d: room lookup at +0x%llX, camera at +0x%llX, stages at +0x%llX", lookup.games[i], (unsigned long long)(at - g_base), (unsigned long long)((BYTE*)rooms.camera - g_base), (unsigned long long)((BYTE*)rooms.stages - g_base));
            if (lowest == nullptr || at < lowest) lowest = at;
            if (highest == nullptr || at > highest) highest = at;
        }
    }
    // The four games' own copies sit close together, well away from the second player's.
    bool together = highest - lowest < 0x10000;
    if (!together) Log("The four room lookups are 0x%llX bytes apart, too far to be the games' own", (unsigned long long)(highest - lowest));
    return together;
}

// A level has up to two more layers behind or in front of it, loaded in rows of 16 lines as they move. The
// game keeps one row ready above the DS screen, where it is never seen, and can be one short at the bottom.
// Loading them one row further down covers all 192 lines.
typedef __int64 (*LoadLayerFn)(int* layer, const int* place, BYTE* cells);
static LoadLayerFn g_layerStep;
static LoadLayerFn g_layerFill;
static const int RowHeight = 16;
static const int BlockWidth = 240;
static const int BlockHeight = 160;
static const int LayerPlaceDown = 10;
static const int LayerBlocks = 32;    // starts with how many blocks wide the layer is
struct LoadedLayer { const int* layer; const BYTE* cells; int width; bool moves; };
static LoadedLayer g_loaded[16];

// Remembers where each layer's tiles are, its width, and whether it has moved up or down in this room.
static void NoteLayer(int* layer, const BYTE* cells, int moved)
{
    int width = *At<const BYTE*>(layer, LayerBlocks) * BlockWidth;
    int free = -1;
    for (int i = _countof(g_loaded) - 1; i >= 0; i--)
    {
        auto& loaded = g_loaded[i];
        if (loaded.layer == layer && loaded.cells == cells)
        {
            if (moved != 0) loaded.moves = abs(moved) < RowHeight;
            loaded.width = width;
            return;
        }
        if (loaded.layer == layer || loaded.cells == cells) loaded = {};
        if (loaded.layer == nullptr) free = i;
    }
    if (free >= 0) g_loaded[free] = { layer, cells, width, false };
}

static __int64 LoadLower(LoadLayerFn load, int* layer, const int* place, BYTE* cells)
{
    int down = place[1];
    int moved = (int)max(min((__int64)down - layer[1], RowHeight), -RowHeight);
    int lower[2] = { place[0], down + RowHeight };
    layer[1] += RowHeight;
    load(layer, lower, cells);
    layer[1] = down;
    At<WORD>(layer, LayerPlaceDown) = down & 511;
    NoteLayer(layer, cells, moved);
    return down;
}

static __int64 LayerStepHook(int* layer, const int* place, BYTE* cells)
{
    return LoadLower(g_layerStep, layer, place, cells);
}

static __int64 LayerFillHook(int* layer, const int* place, BYTE* cells)
{
    return LoadLower(g_layerFill, layer, place, cells);
}

// Once a frame the game notes the DS screen's settings for each of its 192 lines, then draws from those. The
// Zero games black out the 16 lines above and below their picture through the brightness in there.
typedef __int64 (*ScreenLinesFn)(void* chip, BYTE secondPlayer);
static ScreenLinesFn g_screenLines;
static int LinesStart;
static int LineSize;
static const int LineMain = 8;
static const int ScreenWidth = 256;
static const int ScreenHeight = 192;
static const int MiddleLine = 96;
static const int BarLines = 16;
static const int LongestShake = 4;
static const int ShortestCut = 32;
// Words in a line's settings. Each layer has its own control, then its own scroll across and down.
static const int LayersOn = 0;
static const int CellBank = 1;
static const int LayerControl = 4;
static const int LayerScrollAcross = 8;
static const int LayerScrollDown = 9;
static const int InsideBoxes = 36;
static const int OutsideBoxes = 37;
static const int LayerMixing = 40;
static const int Brightness = 54;
static const WORD FirstLayerOn = 0x100;
static const int LongestBlank = 10;
static const int LongestFlash = 60;
static const WORD BackgroundsOn = 0xE00;
static const WORD FullyBlack = 0x8010;
static const int TextAtRest = 256 - BarLines;
static const WORD UnfilledCell = 0x1111;
static const WORD FlipAcross = 0x400;
static const WORD FlipDown = 0x800;
static const int VideoSize = 0x80000;
// The DS memory belongs to a different object than the lines.
static void** g_chip;
static const int ChipRegisters = 64;
static const int ChipPalette = 72;
static const int ChipVideo = 80;

static WORD* ScreenLine(void* chip, int line)
{
    return &At<WORD>(chip, LinesStart + LineSize * line + LineMain);
}

static BYTE* ChipMemory(int kind)
{
    BYTE* chip = g_chip != nullptr ? (BYTE*)*g_chip : nullptr;
    return chip != nullptr ? At<BYTE*>(chip, kind) : nullptr;
}

static int LayerDown(const WORD* line, int layer)
{
    return line[LayerScrollDown + layer * 2] & 255;
}

// A layer is a map of 8x8 tiles, one or two screens across and down. This finds the map's cell at a place on the screen.
static WORD* MapCell(BYTE* video, const WORD* line, int layer, int across, int down)
{
    WORD control = line[LayerControl + layer];
    int wide = control >> 14 & 1;
    int x = (line[LayerScrollAcross + layer * 2] + across) & (wide ? 511 : 255);
    int y = (line[LayerScrollDown + layer * 2] + down) & (control >> 15 ? 511 : 255);
    int map = (control >> 8 & 31) + x / 256 + (y / 256 << wide);
    return (WORD*)(video + (((line[CellBank] >> 11 & 7) << 16) + map * 0x800 + (y % 256 / 8 * 32 + x % 256 / 8) * 2) % VideoSize);
}

static const int TileSize = 32;

static const BYTE* TileOf(const BYTE* video, const WORD* line, int layer, WORD cell)
{
    int tile = ((line[CellBank] >> 8 & 7) << 16) + (line[LayerControl + layer] >> 2 & 15) * 0x4000 + (cell & 1023) * TileSize;
    return video + tile % VideoSize;
}

static bool EmptyCell(const BYTE* video, const WORD* line, int layer, WORD cell)
{
    static const BYTE nothing[TileSize] = {};
    return memcmp(TileOf(video, line, layer, cell), nothing, TileSize) == 0;
}

// True when the tile is drawn all the way down its left or right side. Each byte is two pixels, the left one in
// the lower half.
static bool SolidSide(const BYTE* video, const WORD* line, int layer, WORD cell, bool right)
{
    const BYTE* tile = TileOf(video, line, layer, cell);
    if (cell & FlipAcross) right = !right;
    for (int row = 0; row < TileSize; row += 4)
    {
        if ((right ? tile[row + 3] & 0xF0 : tile[row] & 0x0F) == 0) return false;
    }
    return true;
}

static bool LayerOn(const WORD* line, int layer)
{
    return (line[LayersOn] & FirstLayerOn << layer) != 0;
}

// Each block of a stage says which two sets of tiles it is drawn with, or -1 when there is no such block. The
// game has two sets ready at a time.
static const int StageMap = 240;
static const int LastStage = 17;
static int TileSets(const Rooms& rooms, int across, int down)
{
    int game = rooms.game;
    if (across < 0 || down < 0 || across > 127 || down > 127) return -1;
    int number = rooms.camera[2] & 127;
    const BYTE* stage;
    int map = StageMap;
    if (game == 1)
    {
        // The stages of Zero 1 are all on one big map, and some have a few versions.
        number = rooms.extra[down * 128 + across];
        if (number >= OutsideMap << 4) return -1;
        number &= 15;
        const BYTE* const* versions = (const BYTE* const*)rooms.stages[number];
        stage = versions != nullptr ? versions[(DWORD)rooms.camera[2] >> number * 2 & 3] : nullptr;
        map += 8;
    }
    else
    {
        if (number > LastStage) return -1;
        // One stage of Zero 4 goes round and round.
        if (game == 4 && number == 4 && across > 0) across = (across - 1) % 4 + 1;
        stage = game == 4 ? rooms.stages[number * 2 + (*rooms.extra >> 4)] : rooms.stages[number];
    }
    if (stage == nullptr) return -1;
    if (game == 1)
    {
        across -= At<int>((void*)stage, 236);
        down -= At<int>((void*)stage, 240);
    }
    const WORD* blocks = At<const WORD*>((void*)stage, map);
    if (blocks == nullptr || across < 0 || down < 0 || across >= blocks[2] || down >= blocks[3]) return -1;
    int sets = blocks[(down << (blocks[0] & 255)) + across + 4] >> 8;
    // From 14 up Zero 1 uses the sets of another block.
    return game == 1 && ((sets & 15) >= 14 || sets >> 4 >= 14) ? -1 : sets;
}

// Where the middle of the picture is in the level, in pixels, and the room it's in.
struct Place
{
    const Rooms& rooms;
    int x;
    int y;
    int room;

    int RoomAt(int across, int down) const
    {
        return rooms.at((x - ScreenWidth / 2 + across) << 8, (y - MiddleLine + down) << 8);
    }

    // Beside open space only the unused parts of the map are past the end.
    bool PastSide(int from, int to) const
    {
        return from < rooms.open ? !Joined(from, to) : to >= OutsideMap;
    }

    // The game picks the tiles by the block in the top left corner of the original view. False when it picks
    // others once the camera has moved this far.
    bool SameTiles(int across, int down) const
    {
        int now = CornerTiles(0, 0);
        int then = CornerTiles(across, down);
        return now < 0 || then < 0 || now == then;
    }

    int CornerTiles(int across, int down) const
    {
        int left = x + across - ScreenWidth / 2 + 8;
        int top = y + down - MiddleLine + BarLines;
        return left < 0 || top < 0 ? -1 : TileSets(rooms, left / BlockWidth, top / BlockHeight);
    }

    // The game joins rooms whose numbers are next to each other.
    bool Joined(int from, int to) const
    {
        return (BYTE)(to - from + 1) <= 2 || (to >= rooms.open && to < OutsideMap);
    }
};

// The camera can be a frame ahead of the picture. Go by where the level is really drawn. Some levels are drawn
// whole blocks away from where the camera counts, and any number of blocks is a multiple of 16 columns and 32 lines.
static Place FindPlace(const WORD* middle, const Rooms& rooms)
{
    int x = rooms.camera[0] >> 8;
    int y = rooms.camera[1] >> 8;
    x += ((middle[LayerScrollAcross + 2] + ScreenWidth / 2 - x + 8) & 15) - 8;
    y += ((LayerDown(middle, 1) + MiddleLine - y + 16) & 31) - 16;
    return { rooms, x, y, rooms.at(x << 8, y << 8) };
}

// Levels are always on layer 1, set up the same way in all four games. Title screens, story pictures and
// status screens use other settings. They have leftovers around the original view.
// Some room changes blank the layer for two frames, and the picture shouldn't change size for those. After a boss,
// Zero 3 fades from white to black for half a second with only a plain colour on the screen.
static bool LevelOnScreen(const WORD* line, int game)
{
    WORD control = line[LayerControl + 1];
    bool on = (line[LayersOn] & FirstLayerOn << 1) != 0;
    static int blankFrames;
    blankFrames = on ? 0 : blankFrames + 1;
    if (!on && line[Brightness] == 0 && blankFrames <= LongestBlank) return g_level;
    bool flash = (line[LayersOn] & BackgroundsOn) == 0 && line[Brightness] != 0 && line[Brightness] < FullyBlack;
    if (flash && blankFrames <= LongestFlash) return g_level;
    bool level = on && (control & 0xFFFC) == 0x4240;
    static DWORD seen[64];
    static int count;
    DWORD key = 1u << 31 | game << 20 | (on ? 1 << 16 | control : 0);
    for (int i = 0; i < count; i++)
    {
        if (seen[i] == key) return level;
    }
    if (count == _countof(seen)) return level;
    seen[count++] = key;
    if (!on) Log("Game %d: layer 1 is off, so this is not a level and gets the original view", game);
    else Log("Game %d: layer 1 is set to 0x%04X, %s", game, control, level ? "a level" : "not a level, so it gets the original view");
    return level;
}

// Clouds can use the memory of a layer from an earlier room. That one no longer moves with the picture.
static const LoadedLayer* FindLoaded(const BYTE* video, const WORD* line, int layer)
{
    const BYTE* cells = video + ((line[CellBank] >> 11 & 7) << 16) + (line[LayerControl + layer] >> 8 & 31) * 0x800;
    for (const LoadedLayer& loaded : g_loaded)
    {
        if (loaded.layer == nullptr || loaded.cells != cells) continue;
        int across = (signed char)(line[LayerScrollAcross + layer * 2] - loaded.layer[0]);
        int down = (signed char)(line[LayerScrollDown + layer * 2] - loaded.layer[1]);
        return abs(across) <= RowHeight && abs(down) <= RowHeight ? &loaded : nullptr;
    }
    return nullptr;
}

// True for a place on the screen that is past the last of a layer's blocks. A layer that moves slower than the
// level can end before the room does.
static bool PastLayer(const LoadedLayer* loaded, const WORD* line, int layer, int across, int down)
{
    if (loaded == nullptr) return false;
    // The screen can be a little away from where the layer counts when it shakes.
    int x = loaded->layer[0];
    int y = loaded->layer[1];
    x += (signed char)(line[LayerScrollAcross + layer * 2] - x) + across;
    y += (signed char)(line[LayerScrollDown + layer * 2] - y) + down;
    return x < 0 || y < 0 || x >= loaded->width;
}

// Many backgrounds are pictures exactly as tall as the original view. Above and below one there is some other
// picture, or tiles that were never filled in.
static bool PictureEnds(const LoadedLayer* loaded)
{
    return loaded != nullptr && !loaded->moves && (loaded->layer[1] + BarLines) % BlockHeight == 0;
}

static bool UnfilledLine(BYTE* video, const WORD* line, int layer, int number)
{
    const WORD* row = &At<WORD>(video, ((BYTE*)MapCell(video, line, layer, 0, number) - video) & ~63);
    return row[0] == UnfilledCell && row[31] == UnfilledCell;
}

// Clouds are a picture shorter than their map, and the rest of the map can hold leftovers of some other picture.
// Those use none of the colour sets of the picture's own row at the edge of the original view.
static bool OtherPicture(BYTE* video, const WORD* line, int layer, int edge, int number)
{
    int colours[2] = {};
    for (int i = 0; i < 2; i++)
    {
        const WORD* row = &At<WORD>(video, ((BYTE*)MapCell(video, line, layer, 0, i == 0 ? edge : number) - video) & ~63);
        for (int cell = 0; cell < 32; cell++) colours[i] |= 1 << (row[cell] >> 12);
    }
    return (colours[0] & colours[1]) == 0;
}

// Skies scroll differently on each line and don't follow the level's blocks. The top and bottom of one don't
// match, so it ends where its map does.
static bool SkyLayer(void* chip, const LoadedLayer* loaded, int layer)
{
    if (loaded != nullptr) return false;
    const WORD* first = ScreenLine(chip, BarLines) + LayerScrollAcross + layer * 2;
    for (int number = BarLines + 1; number < ScreenHeight - BarLines; number++)
    {
        if (memcmp(ScreenLine(chip, number) + LayerScrollAcross + layer * 2, first, 2 * sizeof(WORD)) != 0) return true;
    }
    return false;
}

static bool SkyEnds(const WORD* line, int layer, int edge, int number)
{
    int bits = line[LayerControl + layer] >> 15 ? 9 : 8;
    int down = (short)line[LayerScrollDown + layer * 2];
    return (down + edge) >> bits != (down + number) >> bits;
}

// The cells changed to fill the sides, as places in the video memory. They are only in there while a layer is
// drawn. The game fills in its maps as the camera moves, so it must never find them or write over them.
static struct { int at; WORD was, now; bool shown; } g_filled[1024];
static int g_filledCount;

static void ShowCells(BYTE* video)
{
    for (int i = 0; i < g_filledCount; i++)
    {
        auto& filled = g_filled[i];
        filled.shown = At<WORD>(video, filled.at) == filled.was;
        if (filled.shown) At<WORD>(video, filled.at) = filled.now;
    }
}

static void PutCellsBack(BYTE* video)
{
    for (int i = g_filledCount - 1; i >= 0; i--)
    {
        auto& filled = g_filled[i];
        if (filled.shown && At<WORD>(video, filled.at) == filled.now) At<WORD>(video, filled.at) = filled.was;
        filled.shown = false;
    }
}

typedef __int64 (*LayerDrawFn)(void* layer, void* draw);
static LayerDrawFn g_layerDraw;

static __int64 LayerDrawHook(void* layer, void* draw)
{
    // Layers can be drawn at the same time. The first one puts the cells in and the last one takes them out.
    static SRWLOCK lock = SRWLOCK_INIT;
    static int drawing;
    BYTE* video = ChipMemory(ChipVideo);
    if (video == nullptr) return g_layerDraw(layer, draw);
    AcquireSRWLockExclusive(&lock);
    if (drawing++ == 0) ShowCells(video);
    ReleaseSRWLockExclusive(&lock);
    __int64 result = g_layerDraw(layer, draw);
    AcquireSRWLockExclusive(&lock);
    if (--drawing == 0) PutCellsBack(video);
    ReleaseSRWLockExclusive(&lock);
    return result;
}

static void MirrorCell(BYTE* video, WORD* to, const WORD* from, WORD flip)
{
    WORD now = *from ^ flip;
    if (*to == now || g_filledCount == _countof(g_filled)) return;
    g_filled[g_filledCount++] = { (int)((BYTE*)to - video), *to, now, true };
    *to = now;
}

// True when a picture that stands still has nothing in its outer column, all the way down, and is complete in
// the one beside it. One in front of or behind the level can also start part of the way down, like the rocks at
// the start of Zero 2. Its side is then cut off straight down to the bottom.
static bool PictureStops(void* chip, BYTE* video, int layer, int edge, int inward)
{
    bool complete = true;
    int cut = 0;
    for (int number = BarLines; number < ScreenHeight - BarLines; number += 8)
    {
        const WORD* line = ScreenLine(chip, number);
        if (!LayerOn(line, layer) || !EmptyCell(video, line, layer, *MapCell(video, line, layer, edge, number))) return false;
        WORD beside = *MapCell(video, line, layer, edge + inward, number);
        if (EmptyCell(video, line, layer, beside)) complete = false;
        cut = SolidSide(video, line, layer, beside, inward < 0) ? cut + 8 : 0;
    }
    return complete || (layer != 1 && cut >= ShortestCut);
}

// A background slower than this hardly moves with the level, so its next tiles are never close.
static const float SlowestLayer = 0.1f;

// The original view stops 8 columns short of each side of the DS screen. Past the end of a room those columns
// are empty or have pieces of some other room, so they mirror the room's own. Backgrounds can stop there too.
static void FillSides(void* chip, BYTE* video, int game, const Place& place)
{
    static int lastGame, lastRoom = -1, logged;
    static struct { int across; bool moves; int travel; float speed; } layers[4];
    static int levelTravel;
    const WORD* middle = ScreenLine(chip, MiddleLine);
    if (game != lastGame || place.room != lastRoom) logged = 0;
    lastGame = game;
    lastRoom = place.room;
    int filled = 0;
    int levelMoved = ((middle[LayerScrollAcross + 2] - layers[1].across + 256) & 511) - 256;
    if (abs(levelMoved) < RowHeight) levelTravel += levelMoved;
    bool measured = abs(levelTravel) >= RowHeight;
    for (int layer = 1; layer < 4; layer++)
    {
        int scroll = middle[LayerScrollAcross + layer * 2];
        int moved = ((scroll - layers[layer].across + 256) & 511) - 256;
        // A longer jump is a different picture.
        if (moved != 0) layers[layer].moves = abs(moved) < RowHeight;
        if (abs(moved) < RowHeight) layers[layer].travel += moved;
        layers[layer].across = scroll;
        // How fast it moves next to the level. Backgrounds are slower.
        if (measured) layers[layer].speed = fabsf((float)layers[layer].travel / levelTravel);
        if (measured) layers[layer].travel = 0;
        const LoadedLayer* loaded = FindLoaded(video, middle, layer);
        for (int right = 0; right < 2; right++)
        {
            int edge = right ? ScreenWidth - 1 : 0;
            int inward = right ? -8 : 8;
            // How far the camera goes before the original view gets to the outer tiles. When it has other tiles
            // by then, these ones aren't there yet or are already gone.
            int beyond = right ? 8 - (scroll + 7 & 7) : 1 + (scroll & 7);
            float speed = scroll == middle[LayerScrollAcross + 2] ? 1 : layers[layer].speed;
            bool ready = speed < SlowestLayer || place.SameTiles((right ? 1 : -1) * (int)ceilf(beyond / speed), 0);
            bool stops = !layers[layer].moves && scroll % 8 == 0 && PictureStops(chip, video, layer, edge, inward);
            int next;
            for (int number = 0; number < ScreenHeight; number = next)
            {
                const WORD* line = ScreenLine(chip, number);
                next = number + 8 - (line[LayerScrollDown + layer * 2] + number) % 8;
                if (!LayerOn(line, layer)) continue;
                int width = line[LayerControl + layer] >> 14 & 1 ? 511 : 255;
                int room = place.RoomAt(ScreenWidth / 2, number);
                bool withLevel = room < OutsideMap && ((line[LayerScrollAcross + layer * 2] - line[LayerScrollAcross + 2]) & width) == 0;
                // A shaking screen can show a second column past the end.
                int outside = 0;
                while (outside < 3 && (PastLayer(loaded, line, layer, edge + inward * outside, number) || (withLevel && place.PastSide(room, place.RoomAt(edge + inward * outside, number))))) outside++;
                if (outside == 3) continue;
                const WORD* cell = MapCell(video, line, layer, edge, number);
                const WORD* beside = MapCell(video, line, layer, edge + inward, number);
                int why = outside > 0 ? 1 : *cell == UnfilledCell && *beside != UnfilledCell ? 2 : stops ? 4 : !ready ? 8 : 0;
                if (why == 0) continue;
                if (outside == 0) outside = 1;
                for (int i = 0; i < outside; i++)
                {
                    MirrorCell(video, MapCell(video, line, layer, edge + inward * i, number), MapCell(video, line, layer, edge + inward * (outside * 2 - 1 - i), number), FlipAcross);
                }
                filled |= why << right * 4;
            }
        }
    }
    if (measured) levelTravel = 0;

    if ((filled & ~logged) == 0) return;
    logged |= filled;
    static const char* const reasons[] = { "the room or a layer ends", "the background has unfilled tiles", "the background picture ends", "the next part of the level has tiles that aren't loaded" };
    char sides[2][256] = {};
    for (int i = 0; i < 8; i++)
    {
        char* side = sides[i / 4];
        if (!(logged >> i & 1)) continue;
        if (side[0] != 0) strcat_s(side, sizeof(sides[0]), ", ");
        strcat_s(side, sizeof(sides[0]), reasons[i % 4]);
    }
    Log("Game %d, room %d at %d,%d: filled the outer 8 columns with a mirror of the ones beside them. Left: %s. Right: %s",
        game, place.room, place.x, place.y, sides[0][0] != 0 ? sides[0] : "nothing", sides[1][0] != 0 ? sides[1] : "nothing");
}

// Where the room ends above or below the picture. The camera stops where a block of the level does.
struct RoomEnd
{
    int last;        // the room's last line on the screen
    bool inView;     // it is in the 16 added lines, or a screen shake away from them
    bool ends;       // the room ends for the whole width
};

// Water and clouds are a see-through layer in front of the level.
static bool SeeThrough(const WORD* line, int layer)
{
    bool mixed = (line[LayerMixing] & 0xC0) == 0x40 && (line[LayerMixing] & 1 << layer) != 0;
    return mixed && (line[LayerControl + layer] & 3) < (line[LayerControl + 1] & 3);
}

// True when no layer has anything at a place on the screen. See-through ones don't count.
static bool EmptyPlace(void* chip, BYTE* video, int across, int number)
{
    const WORD* line = ScreenLine(chip, number);
    for (int layer = 1; layer < 4; layer++)
    {
        if (LayerOn(line, layer) && !SeeThrough(line, layer) && !EmptyCell(video, line, layer, *MapCell(video, line, layer, across, number))) return false;
    }
    return true;
}

// The same from here to the edge of the screen.
static bool EmptyColumn(void* chip, BYTE* video, int across, int number, int step)
{
    for (; number >= 0 && number < ScreenHeight; number += step * 8)
    {
        if (!EmptyPlace(chip, video, across, number)) return false;
    }
    return true;
}

// The picture furthest back can run out below the original view, with nothing but empty tiles from there on.
// It has when the view's last line had nothing empty. Otherwise the empty tiles are part of the scenery.
static bool BackEnds(void* chip, BYTE* video, int layer, int edge, int number)
{
    const WORD* line = ScreenLine(chip, number);
    const WORD* last = ScreenLine(chip, edge);
    if (layer != 3 || (line[LayerControl + layer] & 3) != 3) return false;
    bool started = false;
    for (int across = 0; across < ScreenWidth; across += 8)
    {
        if (!EmptyCell(video, line, layer, *MapCell(video, line, layer, across, number)) || EmptyPlace(chip, video, across, edge)) return false;
        started |= !EmptyCell(video, last, layer, *MapCell(video, last, layer, across, edge));
    }
    return started;
}

static RoomEnd FindEnd(void* chip, BYTE* video, const Place& place, bool below)
{
    int step = below ? 1 : -1;
    int edge = below ? ScreenHeight - 1 - BarLines : BarLines;
    int down = (place.y + BlockHeight * 1000) % BlockHeight - BlockHeight / 2;
    int beyond = below ? -down : down;
    RoomEnd end = { edge + step * beyond, beyond >= -LongestShake && beyond < BarLines, false };
    if (!end.inView || place.room >= place.rooms.open) return end;
    // Two rooms can have numbers next to each other with nothing between them. The camera stops there too.
    int empty = 0;
    for (int across = 4; across < ScreenWidth; across += 8) empty += EmptyColumn(chip, video, across, end.last + step * 4, step);
    end.ends = empty >= ScreenWidth / 8 * 3 / 4 || !place.Joined(place.room, place.RoomAt(ScreenWidth / 2, end.last + step));
    return end;
}

// The room above or below can end for part of the width only. Each column of tiles past the end then mirrors
// the ones on the other side of it.
static int FillColumns(void* chip, BYTE* video, const Place& place, const RoomEnd& end, bool below)
{
    if (end.ends || !end.inView) return 0;
    int step = below ? 1 : -1;
    const WORD* last = ScreenLine(chip, end.last);
    int shift = last[LayerScrollAcross + 2] & 7;
    bool past[ScreenWidth / 8 + 1];
    int count = 0;
    for (int i = 0; i < _countof(past); i++)
    {
        int across = min(max(i * 8 + 4 - shift, 0), ScreenWidth - 1);
        int inside = place.RoomAt(across, end.last);
        int outside = place.RoomAt(across, end.last + step);
        // A tall boss room can have walls that stop where the camera does, with nothing above them.
        bool stops = outside >= place.rooms.open || (LayerOn(last, 1) && !EmptyCell(video, last, 1, *MapCell(video, last, 1, across, end.last)));
        past[i] = inside < place.rooms.open && (!place.Joined(inside, outside) || (stops && EmptyColumn(chip, video, across, end.last + step * 4, step)));
        count += past[i];
    }
    if (count == 0) return 0;
    for (int number = end.last + step * 4; number > -4 && number < ScreenHeight + 4; number += step * 8)
    {
        const WORD* line = ScreenLine(chip, min(max(number, 0), ScreenHeight - 1));
        for (int layer = 1; layer < 4; layer++)
        {
            if (!LayerOn(line, layer) || (line[LayerScrollDown + layer * 2] + end.last + below) % 8 != 0) continue;
            for (int across = 4 - (line[LayerScrollAcross + layer * 2] & 7); across < ScreenWidth + 4; across += 8)
            {
                if (!past[min(max((across + shift) / 8, 0), ScreenWidth / 8)]) continue;
                MirrorCell(video, MapCell(video, line, layer, across, number), MapCell(video, line, layer, across, end.last * 2 + step - number), FlipDown);
            }
        }
    }
    return count;
}

// Clouds and water scroll differently on every line, and the game only sets that for the original view. The
// hidden lines are left at 0,0, so they carry on from the nearest line that was set.
static void CarryScrollOn(void* chip)
{
    for (int number = 0; number < ScreenHeight; number++)
    {
        if (number == BarLines) number = ScreenHeight - BarLines;
        WORD* line = ScreenLine(chip, number);
        const WORD* edge = ScreenLine(chip, number < BarLines ? BarLines : ScreenHeight - 1 - BarLines);
        for (int layer = 1; layer < 4; layer++)
        {
            WORD* scroll = line + LayerScrollAcross + layer * 2;
            if (scroll[0] == 0 && scroll[1] == 0) memcpy(scroll, edge + LayerScrollAcross + layer * 2, 2 * sizeof(WORD));
        }
    }
}

// Shows the hidden lines by giving them the picture's brightness. Past the end of the room they mirror the
// room's own last lines, and a layer that ends does the same. Sprites are never mirrored. The text layer has
// leftovers around its 160 lines. Text that scrolls through the picture has none and stays.
static void ShowHiddenLines(void* chip, BYTE* video, int game, const Place& place, const RoomEnd (&ends)[2], const int (&columns)[2])
{
    const WORD* middle = ScreenLine(chip, MiddleLine);
    const LoadedLayer* loaded[4] = {};
    bool sky[4] = {};
    for (int layer = 1; layer < 4; layer++)
    {
        loaded[layer] = FindLoaded(video, middle, layer);
        sky[layer] = LayerOn(middle, layer) && SkyLayer(chip, loaded[layer], layer);
    }
    int outside[2] = {};
    int mirrored[2] = {};
    for (int below = 0; below < 2; below++)
    {
        int step = below ? 1 : -1;
        int edge = below ? ScreenHeight - 1 - BarLines : BarLines;
        const RoomEnd& end = ends[below];
        int lastInside = end.ends && (end.last - edge) * step < 0 ? end.last : edge;
        // From the picture outwards, because a line can mirror one that is mirrored itself.
        for (int number = lastInside + step; number >= 0 && number < ScreenHeight; number += step)
        {
            if (place.room < place.rooms.open && outside[below] == 0)
            {
                if (end.ends ? (number - end.last) * step <= 0 : place.Joined(place.room, place.RoomAt(ScreenWidth / 2, number))) lastInside = number;
                else outside[below] = abs((below ? ScreenHeight : -1) - number);
            }

            WORD* line = ScreenLine(chip, number);
            bool hidden = (number - edge) * step > 0;
            if (hidden)
            {
                line[Brightness] = ScreenLine(chip, edge)[Brightness];
                if (LayerDown(line, 0) == TextAtRest) line[LayersOn] &= ~FirstLayerOn;
            }
            bool ended = false;
            for (int layer = 1; layer < 4; layer++)
            {
                if (!LayerOn(line, layer)) continue;
                int last = outside[below] != 0 ? lastInside : number;
                bool withLevel = memcmp(line + LayerScrollAcross + layer * 2, line + LayerScrollAcross + 2, 2 * sizeof(WORD)) == 0;
                while ((last - edge) * step > 0 && ((withLevel && !place.SameTiles(0, last - edge)) || PastLayer(loaded[layer], line, layer, ScreenWidth / 2, last) || UnfilledLine(video, line, layer, last) || (loaded[layer] == nullptr && OtherPicture(video, line, layer, edge, last)) || (sky[layer] && SkyEnds(line, layer, edge, last)) || (below && BackEnds(chip, video, layer, edge, last)))) last -= step;
                if (last == number && hidden && PictureEnds(loaded[layer])) last = edge;
                if (last == number) continue;
                // The line as far inside the end as this one is outside it.
                int inside = last * 2 + step - number;
                const WORD* from = ScreenLine(chip, inside);
                line[LayerScrollAcross + layer * 2] = from[LayerScrollAcross + layer * 2];
                line[LayerScrollDown + layer * 2] = (from[LayerScrollDown + layer * 2] + inside - number) & 511;
                if (outside[below] == 0 || last != lastInside) ended = true;
            }
            if (ended) mirrored[below]++;
        }
    }

    static int lastGame, lastRoom = -1;
    if (game == lastGame && place.room == lastRoom) return;
    lastGame = game;
    lastRoom = place.room;
    Log("Game %d, room %d at %d,%d: 16 more lines above and below. %d above and %d below are past the end of the room and mirror its last lines. A background ends before %d above and %d below, so they mirror its last lines. The room ends above %d and below %d of the 33 columns of tiles",
        game, place.room, place.x, place.y, outside[0], outside[1], mirrored[0], mirrored[1], columns[0], columns[1]);
    for (int layer = 1; layer < 4; layer++)
    {
        if (loaded[layer] == nullptr || !LayerOn(middle, layer)) continue;
        Log("Layer %d is %d wide, now at %d,%d", layer, loaded[layer]->width, loaded[layer]->layer[0], loaded[layer]->layer[1]);
    }
}

// A laser is a hole cut in the level, moved on every line, that shows the screen's empty colour. The text
// layer stays on inside it.
static bool HoleInLevel(const WORD* line)
{
    int layers = line[LayersOn] >> 8 & 14;
    int boxes = line[LayersOn] >> 13;
    return (boxes & 1 && !(line[InsideBoxes] & layers)) || (boxes & 2 && !(line[InsideBoxes] >> 8 & layers)) || (boxes != 0 && !(line[OutsideBoxes] & layers));
}

// Zero 3 leaves the magenta of a boss's laser behind as the empty colour. The original view never shows an
// empty spot after that, but the wider ones do at the ends of some rooms. Fades can change its strength.
static void HideLaserColour(const WORD* line, int game)
{
    WORD* empty = (WORD*)ChipMemory(ChipPalette);
    if (empty == nullptr) return;
    static WORD hidden;
    if (HoleInLevel(line))
    {
        if (hidden != 0 && *empty == 0) *empty = hidden;
        hidden = 0;
        return;
    }
    int red = *empty & 31;
    int green = *empty >> 5 & 31;
    int blue = *empty >> 10 & 31;
    if (red != blue || green >= red) return;
    static int lastGame;
    if (game != lastGame) Log("Game %d: a laser's magenta (0x%04X) is still the empty colour of this level, now black", game, *empty);
    lastGame = game;
    hidden = *empty;
    *empty = 0;
}

static __int64 ScreenLinesHook(void* chip, BYTE secondPlayer)
{
    __int64 result = g_screenLines(chip, secondPlayer);
    if (secondPlayer) return result;
    g_filledCount = 0;
    if (g_manager == nullptr || g_framed || g_zeroView == OriginalView) return result;
    int game = At<int>(g_manager, GameNumber);
    if (game < 1 || game > 4) return result;
    const WORD* middle = ScreenLine(chip, MiddleLine);
    bool level = LevelOnScreen(middle, game);
    if (level != g_level)
    {
        g_level = level;
        PictureSizeHook(g_manager);
    }
    if (!FullWidthZero()) return result;
    HideLaserColour(middle, game);
    if (!g_roomsReady) return result;
    Place place = FindPlace(middle, g_rooms[game - 1]);
    BYTE* video = ChipMemory(ChipVideo);
    if (video == nullptr) return result;
    if (!FullHeightZero())
    {
        FillSides(chip, video, game, place);
        PutCellsBack(video);
        return result;
    }
    CarryScrollOn(chip);
    RoomEnd ends[2] = { FindEnd(chip, video, place, false), FindEnd(chip, video, place, true) };
    int columns[2] = { FillColumns(chip, video, place, ends[0], false), FillColumns(chip, video, place, ends[1], true) };
    FillSides(chip, video, game, place);
    ShowHiddenLines(chip, video, game, place, ends, columns);
    PutCellsBack(video);
    return result;
}

// Zero 1's first room has two scraps of unfinished art in its first column, on the bright green the artists
// used for "nothing here". The original view never showed that column.
static const WORD ScrapCells[2] = { 0x803F, 0x8054 };
static const BYTE ScrapTile[4] = { 0xBB, 0xCB, 0x19, 0x52 };
static const int ScrapGreen = 139;

static void HideScraps()
{
    if (At<int>(g_manager, GameNumber) != 1) return;
    BYTE* registers = ChipMemory(ChipRegisters);
    const WORD* palette = (const WORD*)ChipMemory(ChipPalette);
    BYTE* video = ChipMemory(ChipVideo);
    if (registers == nullptr || palette == nullptr || video == nullptr || palette[ScrapGreen] != 0x03E0) return;

    // The level is layer 2, a map 64 tiles wide.
    DWORD control = At<DWORD>(registers, 0);
    WORD layer = At<WORD>(registers, 12);
    if (layer >> 14 != 1) return;
    BYTE* tiles = video + ((control >> 24 & 7) << 16) + (layer >> 2 & 15) * 0x4000;
    if (memcmp(tiles + (ScrapCells[0] & 0x3FF) * 32, ScrapTile, sizeof(ScrapTile)) != 0) return;
    int column = (At<WORD>(registers, 24) & 511) / 8;
    WORD* map = (WORD*)(video + ((control >> 27 & 7) << 16) + (layer >> 8 & 31) * 0x800 + column / 32 * 0x800) + column % 32;
    for (int row = 0; row < 32; row++)
    {
        WORD& top = map[row * 32];
        WORD& bottom = map[(row + 1) % 32 * 32];
        if (top != ScrapCells[0] || bottom != ScrapCells[1]) continue;
        top = bottom = 0;
        Log("Mega Man Zero: hid two unfinished tiles at the left of the room");
    }
}

// The Zero games cover the 8 columns at each side of the DS screen with six black sprites, three
// down each side. The wider views leave them out.
typedef __int64 (*SpriteDrawFn)(void* sprite, void* draw);
static SpriteDrawFn g_spriteDraw;
static const int SpriteEntry = 168;
static const int SpriteTable = 176;
static const int SpriteCount = 128;

static bool CoverSprite(const WORD* entry)
{
    // 32x64 in 256 colours, in front of everything, at x 0 or 248 and y 0, 64 or 128.
    return (entry[0] & 0xFF3F) == 0xA000 && (entry[1] == 0xC000 || entry[1] == 0xC0F8) && (entry[2] & 0xFC00) == 0;
}

static __int64 SpriteDrawHook(void* sprite, void* draw)
{
    const WORD* entry = At<const WORD*>(sprite, SpriteEntry);
    const WORD* table = At<const WORD*>(sprite, SpriteTable);
    if (entry == nullptr || table == nullptr || !FullWidthZero() || !CoverSprite(entry)) return g_spriteDraw(sprite, draw);
    int game = At<int>(g_manager, GameNumber);

    int covers = 0;
    for (int i = 0; i < SpriteCount; i++)
    {
        if (CoverSprite(table + i * 4) && table[i * 4 + 2] == entry[2]) covers++;
    }
    // Zero 2 sometimes lists them twice in one frame.
    bool leaveOut = covers >= 6;
    static int lastGame;
    static bool lastLeftOut;
    if (game != lastGame || leaveOut != lastLeftOut)
    {
        lastGame = game;
        lastLeftOut = leaveOut;
        Log("Game %d: %d black sprites at the sides of the picture, %s", game, covers, leaveOut ? "left out" : "at least 6 expected, left alone");
    }
    if (!leaveOut) return g_spriteDraw(sprite, draw);
    HideScraps();
    return 0;
}

// The Zero games drop a piece of a sprite once it starts past column 248, the right side of the original
// view, so in the wide view things coming in from the right would miss their first columns. The code that
// builds the sprite list is in the game twice, with 9 of these checks in each copy. Turning sprites are
// measured 8 further to the left.
static const int SpriteLimit = 0x171;
static const int EdgeChecks[2] = { 14, 4 };
static BYTE* g_edgeChecks[2][16];

// Goes through every "is it below this limit, or else jump past" in the game's code.
template<class Look>
static void EachCheck(int limit, Look look)
{
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(headers);
    for (int i = 0; i < headers->FileHeader.NumberOfSections; i++, section++)
    {
        DWORD size = section->Misc.VirtualSize;
        if (!(section->Characteristics & IMAGE_SCN_MEM_EXECUTE) || size < 32 || !ReadableImageRange(section->VirtualAddress, size)) continue;
        BYTE* start = g_base + section->VirtualAddress;
        BYTE* end = start + size - 8;
        for (BYTE* at = start + 8; at < end && (at = (BYTE*)memchr(at, limit & 0xFF, end - at)) != nullptr; at++)
        {
            if (*(int*)at != limit) continue;
            // cmp eax or cmp ecx, then a jump past the piece.
            BYTE* before = at[-1] == 0x3D ? at - 1 : at[-2] == 0x81 && at[-1] == 0xF9 ? at - 2 : nullptr;
            if (before != nullptr && (at[4] == 0x73 || (at[4] == 0x0F && at[5] == 0x83))) look(before, at);
        }
    }
}

static bool FindEdgeChecks()
{
    int found[2] = {};
    EachCheck(SpriteLimit, [&found](BYTE* before, BYTE* at)
    {
        // The number added first is 120, or 128 for turning sprites.
        int turning = *(int*)(before - 4) == 128 ? 1 : 0;
        if (!turning && before[-1] != 120) return;
        if (found[turning] < _countof(g_edgeChecks[0])) g_edgeChecks[turning][found[turning]] = at;
        found[turning]++;
    });
    Log("Right edge checks for sprites: %d plain and %d turning found, %d and %d expected", found[0], found[1], EdgeChecks[0], EdgeChecks[1]);
    return found[0] == EdgeChecks[0] && found[1] == EdgeChecks[1];
}

static bool SetEdgeChecks(bool wide)
{
    for (int turning = 0; turning < 2; turning++)
    {
        int limit = wide ? 256 + (turning ? 128 : 120) : SpriteLimit;
        for (int i = 0; i < EdgeChecks[turning]; i++)
        {
            BYTE* at = g_edgeChecks[turning][i];
            DWORD protection;
            if (!VirtualProtect(at, 1, PAGE_EXECUTE_READWRITE, &protection))
            {
                Log("Sprite check at +0x%llX could not be changed (Windows error %lu)", (unsigned long long)(at - g_base), GetLastError());
                return false;
            }
            // Only the lowest byte differs, so the game never sees half a change.
            int old = *(int*)at;
            *at = (BYTE)limit;
            VirtualProtect(at, 1, protection, &protection);
            FlushInstructionCache(GetCurrentProcess(), at, 1);
            Log("Sprite check at +0x%llX: limit %d to %d", (unsigned long long)(at - g_base), old, *(int*)at);
        }
    }
    return true;
}

static bool MoveSpriteEdge(void*)
{
    if (SetEdgeChecks(true)) return true;
    SetEdgeChecks(false);
    return false;
}

static bool RestoreSpriteEdge(void*)
{
    return SetEdgeChecks(false);
}

// The same code drops a piece that starts below line 176 or is more than 48 lines above the screen. The full
// view needs everything that touches the DS screen's 192 lines. Only 128 pieces fit in a frame, so the
// other views keep the game's own numbers.
struct LowCheck
{
    BYTE* add;
    int* limit;
    BYTE ownAdd;
};
static const int LowLimit = 0xE0;
static const int LowChecks = 18;
static const BYTE FullAdd = 64;
static const int FullLimit = 256;
static LowCheck g_lowChecks[LowChecks];
static bool g_lowReady;

static bool FindLowChecks()
{
    int found = 0;
    EachCheck(LowLimit, [&found](BYTE* before, BYTE* at)
    {
        // lea with 48 or 64 added to the line, right before the compare.
        if (before[-3] != 0x8D || before[-2] >> 6 != 1 || (before[-1] != 48 && before[-1] != 64)) return;
        if (found < LowChecks) g_lowChecks[found] = { before - 1, (int*)at, before[-1] };
        found++;
    });
    Log("Top and bottom checks for sprites: %d found, %d expected", found, LowChecks);
    return found == LowChecks;
}

static void SetLowChecks(bool full)
{
    static LONG now;
    if (!g_lowReady || InterlockedExchange(&now, full) == (LONG)full) return;
    for (const LowCheck& check : g_lowChecks)
    {
        DWORD protection;
        SIZE_T size = (BYTE*)(check.limit + 1) - check.add;
        if (!VirtualProtect(check.add, size, PAGE_EXECUTE_READWRITE, &protection))
        {
            Log("Sprite check at +0x%llX could not be changed (Windows error %lu)", (unsigned long long)(check.add - g_base), GetLastError());
            continue;
        }
        *check.add = full ? FullAdd : check.ownAdd;
        *check.limit = full ? FullLimit : LowLimit;
        VirtualProtect(check.add, size, protection, &protection);
        FlushInstructionCache(GetCurrentProcess(), check.add, size);
    }
    Log("Sprites are now kept %s", full ? "on all 192 lines, for the full view" : "to the game's own lines, 16 to 175");
}

// Levels show or hide layers inside a box: clouds above a certain height, a boss's laser. A box over the
// whole screen can only end at 255, one column short, and others stop at the sides of the original view,
// 8 and 248. The wide view takes both out to its own sides.
typedef __int64 (*LayerBoxesFn)(void* layer);
typedef __int64 (*SpriteBoxesFn)(void* sprites, unsigned __int16 line);
static LayerBoxesFn g_layerBoxes;
static SpriteBoxesFn g_spriteBoxes;
static int LayerBoxRight[2];
static int SpriteBoxRight[2];

// Each new edge has its own number, because the game compares its next box with the last one and has to
// find what it left there.
static const float BoxEdges[][2] = { { 255, 256 }, { 248, 257 }, { 8, -1 } };
// The full view does the same with a box that stops at the top or bottom of the original view.
static const float BoxTop[2] = { 16, -1 };
static const float BoxBottom[2] = { 176, 193 };

static void RestoreBoxes(void* owner, const int (&rights)[2])
{
    for (int edge : rights)
    {
        float& left = At<float>(owner, edge - 8);
        float& right = At<float>(owner, edge);
        if (left == BoxEdges[2][1]) left = BoxEdges[2][0];
        if (right == BoxEdges[0][1]) right = BoxEdges[0][0];
        if (right == BoxEdges[1][1]) right = BoxEdges[1][0];
        float& top = At<float>(owner, edge + 8);
        float& bottom = At<float>(owner, edge + 16);
        if (top == BoxTop[1]) top = BoxTop[0];
        if (bottom == BoxBottom[1]) bottom = BoxBottom[0];
    }
}

static void WidenBoxes(void* owner, const int (&rights)[2])
{
    for (int edge : rights)
    {
        float& left = At<float>(owner, edge - 8);
        float& right = At<float>(owner, edge);
        float& top = At<float>(owner, edge + 8);
        float& bottom = At<float>(owner, edge + 16);
        if (left >= right) continue;
        if (FullHeightZero() && top < bottom)
        {
            if (top == BoxTop[0]) top = BoxTop[1];
            if (bottom == BoxBottom[0]) bottom = BoxBottom[1];
        }
        if (left == BoxEdges[2][0]) left = BoxEdges[2][1];
        if (right == BoxEdges[0][0]) right = BoxEdges[0][1];
        if (right == BoxEdges[1][0]) right = BoxEdges[1][1];
    }
}

static void LogBox(void* layer, int box)
{
    static struct { int game; float left, right; } seen[32];
    static int count;
    float left = At<float>(layer, LayerBoxRight[box] - 8), right = At<float>(layer, LayerBoxRight[box]);
    if (!At<bool>(layer, LayerBoxRight[0] - 24 + box) || left >= right || (left != 8 && right != 248 && right != 255)) return;
    // A moving box has too many shapes to list, so note each kind of edge once.
    if (left != 8) left = 0;
    if (right != 248 && right != 255) right = 0;
    int game = At<int>(g_manager, GameNumber);
    for (int i = 0; i < count; i++)
    {
        if (seen[i].game == game && seen[i].left == left && seen[i].right == right) return;
    }
    if (count == _countof(seen)) return;
    seen[count++] = { game, left, right };
    Log("Game %d: a box over the level with its %s%s%s, now out to the wide view's", game, left == 8 ? "left at 8" : "",
        left == 8 && right != 0 ? " and " : "", right == 248 ? "right at 248" : right == 255 ? "right at 255" : "");
}

static __int64 LayerBoxesHook(void* layer)
{
    if (!FullWidthZero()) return g_layerBoxes(layer);
    RestoreBoxes(layer, LayerBoxRight);
    __int64 result = g_layerBoxes(layer);
    LogBox(layer, 0);
    LogBox(layer, 1);
    WidenBoxes(layer, LayerBoxRight);
    return result;
}

static __int64 SpriteBoxesHook(void* sprites, unsigned __int16 line)
{
    if (!FullWidthZero()) return g_spriteBoxes(sprites, line);
    RestoreBoxes(sprites, SpriteBoxRight);
    __int64 result = g_spriteBoxes(sprites, line);
    WidenBoxes(sprites, SpriteBoxRight);
    return result;
}

// ---- Where the two DS screens go ----

typedef __int64 (*ScreenLayoutFn)(void* scene);
static ScreenLayoutFn g_screenLayout;
static const int SceneFlags = 16;
static const int SceneShown = 0x800;
static const int SceneLeft = 136;
static const int SceneTop = 140;
static const int SceneRight = 144;
static const int SceneBottom = 148;
static const int SceneWidth = 152;
static const int SceneHeight = 156;
static const int SceneScreen = 160;
static const int SceneLayout = 172;
static const int SceneOriginal = 200;

static bool Whole(float scale)
{
    return scale >= 1 && fabsf(scale - roundf(scale)) < 0.001f;
}

// Side by side, the second screen takes all the width that is left with no regard for its height.
// On a wide screen that makes it taller than the window. It stops at the window's height here and
// the two screens sit together in the middle. When something has already picked a whole number
// scale (the MMZXC Integer Scaling mod does), a whole number is kept.
static void PairScreens(void* scene)
{
    int layout = At<int>(scene, SceneLayout);
    if (layout != 1 && layout != 2 && layout != 8 && layout != 9) return;

    bool second = layout == 8 || layout == 9;
    float screenWidth = (float)At<int>(scene, SceneScreen);
    float screenHeight = (float)At<int>(scene, SceneScreen + 4);
    float width = (float)At<int>(scene, SceneOriginal);
    float height = (float)At<int>(scene, SceneOriginal + 4);
    float scale = At<float>(scene, SceneWidth) / width;
    if (width <= 0 || height <= 0 || screenWidth <= 0 || screenHeight <= 0 || !(scale > 0)) return;

    float middle = (At<int>(scene, SceneLeft) + At<int>(scene, SceneRight)) / 2.0f;
    float mainWidth = !second ? width * scale : layout == 9 ? middle * 2 - screenWidth : screenWidth - middle * 2;
    float secondScale = second ? scale : (screenWidth - mainWidth) / width;
    float most = screenHeight / height;
    if (secondScale <= most) return;

    secondScale = Whole(mainWidth / width) && Whole(floorf(most)) && Whole(second ? scale : mainWidth / width) ? floorf(most) : most;
    float secondWidth = width * secondScale;
    float left = (screenWidth - mainWidth - secondWidth) / 2;
    bool first = (layout == 1) || (layout == 8);
    float ownWidth = second ? secondWidth : mainWidth;
    float ownHeight = second ? height * secondScale : At<float>(scene, SceneHeight);
    float x = first ? left : left + (second ? mainWidth : secondWidth);

    static int logged[4];
    int state = (int)screenWidth * 10000 + (int)screenHeight;
    int slot = layout < 8 ? layout - 1 : layout - 6;
    if (logged[slot] != state)
    {
        logged[slot] = state;
        Log("%s screen at %.0fx%.0f: game had %.0fx%.0f at %d,%d, now %.0fx%.0f at %.0f", second ? "Second" : "Main", screenWidth, screenHeight,
            At<float>(scene, SceneWidth), At<float>(scene, SceneHeight), At<int>(scene, SceneLeft), At<int>(scene, SceneTop), ownWidth, ownHeight, x);
    }

    At<int>(scene, SceneLeft) = (int)x;
    At<int>(scene, SceneRight) = (int)(x + ownWidth);
    if (second)
    {
        At<float>(scene, SceneWidth) = ownWidth;
        At<float>(scene, SceneHeight) = ownHeight;
        At<int>(scene, SceneTop) = (int)((screenHeight - ownHeight) / 2);
        At<int>(scene, SceneBottom) = (int)((screenHeight + ownHeight) / 2);
    }
}

// Z Chaser places its pictures in parts of the window's width, but its frames are a menu and stay
// in the middle 16:9 area. The pictures go there too.
static void PlaceChaser(void* scene)
{
    int layout = At<int>(scene, SceneLayout);
    if ((At<int>(scene, SceneFlags) & SceneShown) == 0) return;

    float screenWidth = (float)At<int>(scene, SceneScreen);
    float screenHeight = (float)At<int>(scene, SceneScreen + 4);
    float width = (float)At<int>(scene, SceneOriginal);
    float height = (float)At<int>(scene, SceneOriginal + 4);
    float ownHeight = At<float>(scene, SceneHeight);
    bool chaser = layout == 14 || layout == 15;
    bool framed = chaser && ownHeight < screenHeight * 0.9f;
    if (framed != g_framed)
    {
        g_framed = framed;
        if (g_manager != nullptr && g_pictureSize != nullptr) PictureSizeHook(g_manager);
    }
    if (!chaser || width <= 0 || height <= 0 || screenWidth <= 0 || screenHeight <= 0) return;

    float area = min(screenWidth, screenHeight * 16 / 9);
    float oldWidth = At<float>(scene, SceneWidth);
    float left = (float)At<int>(scene, SceneLeft);
    float newWidth = framed ? oldWidth * area / screenWidth : ownHeight * width / height * min(1.0f, screenWidth * 9 / (screenHeight * 16));
    float x = framed ? (screenWidth - area) / 2 + left * area / screenWidth : (screenWidth - newWidth) / 2;
    if (fabsf(newWidth - oldWidth) < 1 && fabsf(x - left) < 1) return;

    At<float>(scene, SceneWidth) = newWidth;
    At<int>(scene, SceneLeft) = (int)x;
    At<int>(scene, SceneRight) = (int)(x + newWidth);

    static float logged[4];
    float& last = logged[(layout - 14) * 2 + framed];
    if (last != newWidth)
    {
        last = newWidth;
        Log("Z Chaser %s %d at %.0fx%.0f: game had %.0f wide at %.0f, now %.0f at %.0f", framed ? "framed picture" : "single picture", layout - 13,
            screenWidth, screenHeight, oldWidth, left, newWidth, x);
    }
}

static __int64 ScreenLayoutHook(void* scene)
{
    __int64 result = g_screenLayout(scene);
    PairScreens(scene);
    PlaceChaser(scene);
    return result;
}

// ---- Menus ----

typedef __int64 (*MenuDrawFn)(void* menu, void* draw);
static MenuDrawFn g_menuDraw;
static const int MenuX = 80;
static const int MenuScaleX = 112;
static const int MenuScaleY = 116;
static const int MenuLayout = 256;
static const int LayoutSize = 136;
static const int MenuFlags = 416;
static const int StretchToArea = 4;
static const int DrawArea = 308;
static const int RenderSize = 224;
static void** g_renderer;

// Engine objects can say what class they are: the fifth function gives a record whose second
// field is the name.
static const char* ClassName(void* object)
{
    typedef void* (*ClassFn)(void* object);
    void** record = (void**)(*(ClassFn**)object)[4](object);
    return record != nullptr && record[1] != nullptr ? (const char*)record[1] : "unnamed";
}

// Each kind of menu is logged once per window size.
static void LogMenu(void* menu, int width, int height, const char* what, float stretchX, float stretchY, float scale)
{
    static struct { void* kind; int width, height; } seen[512];
    static SRWLOCK lock = SRWLOCK_INIT;
    void* kind = *(void**)menu;
    int start = (int)(((size_t)kind >> 4) % _countof(seen));
    bool isNew = false;
    AcquireSRWLockExclusive(&lock);
    for (int i = 0; i < _countof(seen); i++)
    {
        auto& slot = seen[(start + i) % _countof(seen)];
        if (slot.kind == kind && slot.width == width && slot.height == height) break;
        if (slot.kind != nullptr) continue;
        slot = { kind, width, height };
        isNew = true;
        break;
    }
    ReleaseSRWLockExclusive(&lock);
    if (isNew)
    {
        Log("Menu %s on %dx%d: game scale %.3f by %.3f, now %.3f, %s", ClassName(menu), width, height, stretchX, stretchY, scale, what);
    }
}

// While a menu is kept in the middle: how much wider than that the window is, and the menu's width.
static thread_local float t_widen;
static thread_local float t_menuWidth;
static thread_local bool t_chaserFrame;

typedef __int64 (*RectangleDrawFn)(void* rectangle, void* draw);
static RectangleDrawFn g_rectangleDraw;
static RectangleDrawFn g_pictureDraw;
static const int MatrixScaleX = 16;
static const int MatrixX = 64;
static const int CornerColours = 208;

static __int64 DrawAcross(void* rectangle, void* draw, RectangleDrawFn drawIt, const char* kind)
{
    typedef void* (*BoundsFn)(void* object, float* bounds);
    alignas(16) float bounds[8] = {};
    (*(BoundsFn**)rectangle)[6](rectangle, bounds);
    if (bounds[0] > 1 || bounds[4] < t_menuWidth - 1) return drawIt(rectangle, draw);

    float& scale = At<float>(rectangle, MatrixScaleX);
    float& x = At<float>(rectangle, MatrixX);
    float oldScale = scale, oldX = x;
    scale = oldScale * t_widen;
    x = t_menuWidth / 2 + (oldX - t_menuWidth / 2) * t_widen;
    __int64 result = drawIt(rectangle, draw);
    scale = oldScale;
    x = oldX;

    static float logged[2];
    float& last = logged[drawIt == g_pictureDraw];
    if (last != t_widen)
    {
        last = t_widen;
        Log("%s from %.0f to %.0f across a menu %.0f wide: made %.2f times wider to reach the window's edges", kind, bounds[0], bounds[4], t_menuWidth, t_widen);
    }
    return result;
}

// Shading and strips that go right across a menu still go right across the window.
static __int64 RectangleDrawHook(void* rectangle, void* draw)
{
    return t_widen > 1 ? DrawAcross(rectangle, draw, g_rectangleDraw, "Rectangle") : g_rectangleDraw(rectangle, draw);
}

// Two backdrops are pictures: the gallery's, coloured black, and the streaks behind Z Chaser's
// frames. Other pictures keep their shape.
static __int64 PictureDrawHook(void* picture, void* draw)
{
    const DWORD* colours = &At<DWORD>(picture, CornerColours);
    bool black = ((colours[0] | colours[1] | colours[2] | colours[3]) & 0xFFFFFF) == 0;
    return t_widen > 1 && (black || t_chaserFrame) ? DrawAcross(picture, draw, g_pictureDraw, black ? "Black picture" : "Z Chaser backdrop") : g_pictureDraw(picture, draw);
}

// Some shapes are drawn as a row of pieces, each a box in the shape's own units.
struct Piece
{
    float left, top, right, bottom;
};

static RectangleDrawFn g_pieceDraw;
static const int MatrixSkewX = 32;
static const int PieceCount = 368;
static const int PieceList = 376;
static const int FirstPoint = 384;
static const int PointsPerPiece = 6;

// The colour bands behind Z Chaser's stage intro are wider than the menu, with a plain piece at
// the outer end and a slanted one at the inner end. Only the outer piece is stretched, so the
// slant keeps its angle.
static __int64 PieceDrawHook(void* shape, void* draw)
{
    int& count = At<int>(shape, PieceCount);
    const Piece* pieces = At<const Piece*>(shape, PieceList);
    float& scale = At<float>(shape, MatrixScaleX);
    float& x = At<float>(shape, MatrixX);
    if (t_widen <= 1 || count < 2 || count > 64 || pieces == nullptr || fabsf(At<float>(shape, MatrixSkewX)) > 0.001f)
    {
        return g_pieceDraw(shape, draw);
    }

    float left = FLT_MAX, right = -FLT_MAX;
    for (int i = 0; i < count; i++)
    {
        float a = x + scale * pieces[i].left, b = x + scale * pieces[i].right;
        left = min(left, min(a, b));
        right = max(right, max(a, b));
    }
    float past = t_menuWidth / 2 * (t_widen - 1);
    bool toLeft = left <= 1 && left > -past;
    bool toRight = right >= t_menuWidth - 1 && right < t_menuWidth + past;
    if (right - left < t_menuWidth - 1 || (!toLeft && !toRight)) return g_pieceDraw(shape, draw);

    int& first = At<int>(shape, FirstPoint);
    int oldCount = count, oldFirst = first;
    float oldScale = scale, oldX = x;
    __int64 result = 0;
    count = 1;
    for (int i = 0; i < oldCount; i++)
    {
        float a = oldX + oldScale * pieces[i].left, b = oldX + oldScale * pieces[i].right;
        float inner = 0, stretch = 1;
        if (toLeft && min(a, b) < left + 1)
        {
            inner = max(a, b);
            stretch = (inner + past) / (inner - min(a, b));
        }
        else if (toRight && max(a, b) > right - 1)
        {
            inner = min(a, b);
            stretch = (t_menuWidth + past - inner) / (max(a, b) - inner);
        }
        first = oldFirst + i * PointsPerPiece;
        scale = oldScale * stretch;
        x = inner + (oldX - inner) * stretch;
        result = g_pieceDraw(shape, draw);
    }
    count = oldCount;
    first = oldFirst;
    scale = oldScale;
    x = oldX;

    static float logged;
    if (logged != t_widen)
    {
        logged = t_widen;
        Log("Shape of %d pieces from %.0f to %.0f in a menu %.0f wide: outer pieces stretched to reach %.0f to %.0f", oldCount, left, right, t_menuWidth, -past, t_menuWidth + past);
    }
    return result;
}

// Menus are laid out for 1920x1080 and stretched to the window as the last step. On a wider
// window they keep their shape in the middle instead.
static __int64 MenuDrawHook(void* menu, void* draw)
{
    int* area = &At<int>(draw, DrawArea);
    int width = area[2] - area[0];
    int height = area[3] - area[1];
    float& scaleX = At<float>(menu, MenuScaleX);
    float& scaleY = At<float>(menu, MenuScaleY);
    float layoutWidth = 1920, layoutHeight = 1080;
    float stretchX = scaleX, stretchY = scaleY;
    bool stretched = fabsf(scaleX - width / layoutWidth) < 0.001f && fabsf(scaleY - height / layoutHeight) < 0.001f;
    void* layout = At<void*>(menu, MenuLayout);
    if (layout != nullptr && (At<int>(menu, MenuFlags) & StretchToArea))
    {
        layoutWidth = (float)At<int>(layout, LayoutSize);
        layoutHeight = (float)At<int>(layout, LayoutSize + 4);
        stretched = layoutWidth > 0 && layoutHeight > 0;
        stretchX = width / layoutWidth;
        stretchY = height / layoutHeight;
    }

    SIZE screen = At<SIZE>(*g_renderer, RenderSize);
    const char* why = screen.cx != width || screen.cy != height ? "not drawn on the window, left alone"
        : !stretched ? "not stretched by the game, left alone"
        : stretchX < stretchY * 1.001f ? "the window is no wider than the menu, left alone" : nullptr;
    if (why != nullptr)
    {
        LogMenu(menu, width, height, why, stretchX, stretchY, stretchX);
        return g_menuDraw(menu, draw);
    }

    float& x = At<float>(menu, MenuX);
    float oldX = x, oldScale = scaleX;
    float narrower = stretchY / stretchX;
    scaleX = oldScale * narrower;
    x = oldX * narrower + (width - layoutWidth * stretchY) / 2;
    LogMenu(menu, width, height, "kept in shape in the middle", stretchX, stretchY, stretchY);
    t_widen = 1 / narrower;
    t_menuWidth = layoutWidth;
    t_chaserFrame = strcmp(ClassName(menu), "uGUIZChaserGame") == 0;
    __int64 result = g_menuDraw(menu, draw);
    t_widen = 0;
    t_chaserFrame = false;
    scaleX = oldScale;
    x = oldX;
    return result;
}

// ---- Side art and the menu background ----

static const int DrawWidth = 372;
static const int DrawHeight = 374;

struct Vertex
{
    float x, y, u, v;
};
typedef void (*SideArtFn)(void* art, void* draw);
typedef void* (*AllocateBufferFn)(int size, int align);
typedef void* (*CreateBufferFn)(void* memory, int size, int kind, const void* data);
static SideArtFn g_sideArt;
static AllocateBufferFn g_allocateBuffer;
static CreateBufferFn g_createBuffer;
static const int SideArtCorners = 112;
static const int BufferObject = 56;

// The game draws the art from corners 0, 1, 6 and 7 of an eight corner buffer.
static void* PartOfArt(float left, float right, float u0, float u1, float v0, float v1)
{
    const Vertex leftTop = { left, 1, u0, v0 }, leftBottom = { left, -1, u0, v1 };
    const Vertex rightTop = { right, 1, u1, v0 }, rightBottom = { right, -1, u1, v1 };
    const Vertex corners[8] = { leftTop, leftBottom, leftTop, leftBottom, rightTop, rightBottom, rightTop, rightBottom };
    void* memory = g_allocateBuffer(BufferObject, 16);
    return memory != nullptr ? g_createBuffer(memory, sizeof(corners), 0, corners) : nullptr;
}

// The game keeps a freed buffer until the frames using it are finished.
static void FreeBuffer(void*& buffer)
{
    typedef void (*FreeFn)(void* buffer);
    if (buffer != nullptr) (*(FreeFn**)buffer)[5](buffer);
    buffer = nullptr;
}

// The art is one picture stretched over the whole window. Each half keeps its shape at its own
// edge of the window here. What is left over in the middle is behind the game's picture. Past
// about 3:1 the halves would not reach the picture, so they grow and lose some of their top and bottom.
static void SideArtHook(void* art, void* draw)
{
    static void* parts[3];
    static float lastWidth, lastHeight;
    float width = At<WORD>(draw, DrawWidth);
    float height = At<WORD>(draw, DrawHeight);
    bool sameShape = height > 0 && fabsf(width * 9 - height * 16) <= 16;
    if (width != lastWidth || height != lastHeight)
    {
        lastWidth = width;
        lastHeight = height;
        for (void*& part : parts) FreeBuffer(part);
        if (width > 0 && height > 0 && !sameShape)
        {
            const float narrowest = 4 / 3.0f;
            float half = height * 8 / 9;
            float zoom = max(1.0f, (width - height * narrowest) / 2 / half);
            float part = min(width / 2, half * zoom);
            float u = part / (half * zoom * 2);
            float edge = part / width * 2;
            float shown = 1 / zoom;
            float top = (1 - shown) * 0.2f;
            parts[0] = PartOfArt(-1, edge - 1, 0, u, top, top + shown);
            parts[1] = PartOfArt(1 - edge, 1, 1 - u, 1, top, top + shown);
            if (part < width / 2) parts[2] = PartOfArt(edge - 1, 1 - edge, u, 1 - u, top, top + shown);
            Log("Side art at %.0fx%.0f: was one picture stretched over the window, now each half is %.0f wide at its own edge, zoom %.2f",
                width, height, part, zoom);
        }
        else
        {
            Log("Side art at %.0fx%.0f: same shape as the picture, left alone", width, height);
        }
    }
    if (parts[0] == nullptr || parts[1] == nullptr)
    {
        g_sideArt(art, draw);
        return;
    }

    void*& corners = At<void*>(art, SideArtCorners);
    void* own = corners;
    for (void* part : parts)
    {
        if (part == nullptr) continue;
        corners = part;
        g_sideArt(art, draw);
    }
    corners = own;
}

typedef __int64 (*MovieDrawFn)(void* movie, void* draw);
static MovieDrawFn g_movieDraw;
static const int MovieWidth = 80;
static const int MovieHeight = 84;
static const int MovieFit = 92;
static const BYTE FitToHeight = 1;
static const BYTE AsGiven = 0;

// The moving background behind the menus is fitted to the window's height. On a wider window it
// is fitted to the width. ZX's story movies don't use this fit and are left alone.
static __int64 MovieDrawHook(void* movie, void* draw)
{
    int width = At<WORD>(draw, DrawWidth);
    int height = At<WORD>(draw, DrawHeight);
    int movieWidth = At<int>(movie, MovieWidth);
    int movieHeight = At<int>(movie, MovieHeight);
    BYTE fit = At<BYTE>(movie, MovieFit);
    bool wide = fit == FitToHeight && movieHeight > 0 && width * movieHeight > height * movieWidth;

    static int lastWidth, lastHeight, lastFit = -1;
    if (width != lastWidth || height != lastHeight || fit != lastFit)
    {
        lastWidth = width;
        lastHeight = height;
        lastFit = fit;
        Log("Movie %dx%d on %dx%d, fit %d: %s", movieWidth, movieHeight, width, height, fit, wide ? "now covers the width" : "left alone");
    }
    if (!wide) return g_movieDraw(movie, draw);

    At<int>(movie, MovieWidth) = width;
    At<int>(movie, MovieHeight) = width * movieHeight / movieWidth;
    At<BYTE>(movie, MovieFit) = AsGiven;
    __int64 result = g_movieDraw(movie, draw);
    At<int>(movie, MovieWidth) = movieWidth;
    At<int>(movie, MovieHeight) = movieHeight;
    At<BYTE>(movie, MovieFit) = fit;
    return result;
}

// ---- Resolutions ----

struct Resolution
{
    float width, height;
};
static const int ListRoom = 4;
static int ListCount;
static int ListEntries;

typedef __int64 (*ResolutionListFn)(void* renderer);
static ResolutionListFn g_resolutionList;

static void LogList(const char* when, const Resolution* list, int count)
{
    char text[128] = {};
    for (int i = 0; i < count && i < ListRoom; i++)
    {
        sprintf_s(text + strlen(text), sizeof(text) - strlen(text), "%s%.0fx%.0f", i ? ", " : "", list[i].width, list[i].height);
    }
    Log("Resolutions %s: %s", when, count ? text : "none");
}

// The game only offers 16:9 sizes, four at most. The monitor's own size goes in by width. With no
// room left, a size too big for the monitor makes way, or else the smallest.
static __int64 ResolutionListHook(void* renderer)
{
    __int64 result = g_resolutionList(renderer);
    int& count = At<int>(renderer, ListCount);
    Resolution* list = &At<Resolution>(renderer, ListEntries);
    if (count < 0 || count > ListRoom)
    {
        Log("Resolution list has %d entries, 0 to %d expected, left alone", count, ListRoom);
        return result;
    }

    LogList("from the game", list, count);
    SIZE monitor = MonitorSize();
    if (monitor.cx <= 0 || monitor.cy <= 0)
    {
        Log("The monitor's size is unknown, resolution list left alone");
        return result;
    }
    Resolution own = { (float)monitor.cx, (float)monitor.cy };
    for (int i = 0; i < count; i++)
    {
        if (list[i].width == own.width && list[i].height == own.height)
        {
            Log("The monitor's %ldx%ld is already in the list", monitor.cx, monitor.cy);
            return result;
        }
    }

    if (count == ListRoom)
    {
        int out = 0;
        for (int i = 0; i < count; i++)
        {
            if (list[i].width > own.width || list[i].height > own.height) out = i;
        }
        Log("No room in the list, %.0fx%.0f makes way", list[out].width, list[out].height);
        memmove(list + out, list + out + 1, (count - out - 1) * sizeof(Resolution));
        count--;
    }
    int at = 0;
    while (at < count && (list[at].width < own.width || (list[at].width == own.width && list[at].height < own.height))) at++;
    memmove(list + at + 1, list + at, (count - at) * sizeof(Resolution));
    list[at] = own;
    count++;
    LogList("now", list, count);
    return result;
}

enum WindowMode { Windowed, Borderless, Fullscreen };
typedef unsigned __int64 (*ApplyResolutionFn)(void* renderer, unsigned int mode, SIZE* size, char force);
static ApplyResolutionFn g_applyResolution;
static bool g_booted;
static unsigned int g_mode;

static void NativeResolutionDone(const char* why)
{
    if (g_nativeDone) return;
    g_nativeDone = true;
    BOOL saved = WritePrivateProfileStringW(L"Internal", L"NativeResolutionSet", L"1", g_iniPath);
    Log("Native resolution is not set again after this: %s%s", why, saved ? "" : " (the ini could not be written)");
}

// Borderless always covers the monitor, but the game draws at the chosen size and stretches it.
// It gets the monitor's size instead. Fullscreen becomes borderless.
static unsigned __int64 ApplyResolutionHook(void* renderer, unsigned int mode, SIZE* size, char force)
{
    static const char* const names[] = { "window", "borderless", "fullscreen" };
    SIZE wanted = *size;
    unsigned int wantedMode = mode == Fullscreen ? Borderless : mode;
    if (wantedMode == Borderless)
    {
        SIZE monitor = MonitorSize();
        if (monitor.cx > 0 && monitor.cy > 0) wanted = monitor;
    }
    Log("Game sets %ldx%ld %s, used %ldx%ld %s", size->cx, size->cy, mode < 3 ? names[mode] : "unknown mode",
        wanted.cx, wanted.cy, wantedMode < 3 ? names[wantedMode] : "unknown mode");
    g_mode = wantedMode;
    if (g_booted) NativeResolutionDone("the player changed the display settings");
    return g_applyResolution(renderer, wantedMode, &wanted, force);
}

typedef __int64 (*BootSettingsFn)(void* boot);
typedef void (*SaveSizeFn)(void* settings, int width, int height);
typedef void (*SaveModeFn)(void* settings, int mode);
static BootSettingsFn g_bootSettings;
static SaveSizeFn g_saveSize;
static SaveModeFn g_saveMode;
static void** g_settings;
static int SavedWidth;
static int SavedMode;
static const int SavedFullscreen = 1;
static const int SavedBorderless = 2;

// The game puts its saved size and window mode to use here. The first time with the fix, that is
// the monitor's size without borders.
static __int64 BootSettingsHook(void* boot)
{
    void* settings = *g_settings;
    if (settings != nullptr && At<int>(settings, SavedMode) == SavedFullscreen)
    {
        // Fullscreen was made borderless when it was picked. The game would open a window over the mismatch.
        Log("Saved window mode is fullscreen, now borderless");
        g_saveMode(settings, SavedBorderless);
    }
    __int64 result = g_bootSettings(boot);
    void* renderer = *g_renderer;
    SIZE monitor = MonitorSize();
    if (settings != nullptr && renderer != nullptr && monitor.cx > 0 && monitor.cy > 0)
    {
        SIZE saved = At<SIZE>(settings, SavedWidth);
        int mode = At<int>(settings, SavedMode);
        Log("Saved display settings: %ldx%ld, window mode %d", saved.cx, saved.cy, mode);
        // The game also keeps the mode in config.ini, and the two can differ. Go by what it really opened.
        if (!g_nativeDone && saved.cx == monitor.cx && saved.cy == monitor.cy && mode == SavedBorderless && g_mode == Borderless)
        {
            NativeResolutionDone("the game has saved it");
        }
        else if (!g_nativeDone)
        {
            Log("First start with the fix: %ldx%ld borderless", monitor.cx, monitor.cy);
            g_saveSize(settings, monitor.cx, monitor.cy);
            g_saveMode(settings, SavedBorderless);
            ApplyResolutionHook(renderer, Borderless, &monitor, 0);
        }
    }
    g_booted = true;
    return result;
}

// ---- Logos ----

typedef __int64 (*BootLogosFn)(void* boot);
static BootLogosFn g_bootLogos;
static const void** g_noScreen;
static const int BootStep = 8;
static const int BootScreen = 104;
static const BYTE LogosNotStarted = 0;
static const BYTE LogosFinished = 100;

// The same two values the game writes itself once the logo screen has gone.
static __int64 BootLogosHook(void* boot)
{
    if (At<BYTE>(boot, BootStep) == LogosNotStarted)
    {
        At<const void*>(boot, BootScreen) = *g_noScreen;
        At<BYTE>(boot, BootStep) = LogosFinished;
        Log("Start-up logos skipped");
    }
    return g_bootLogos(boot);
}

// ---- Setting up ----

static bool Field(const Target& code, int offset, int low, int high, int& field)
{
    if (!Found(code)) return false;
    field = *(int*)(code.at + offset);
    bool valid = field >= low && field <= high;
    Log("\"%s\" field +0x%X: %s", code.name, field, valid ? "as expected" : "out of range");
    return valid;
}

static bool FindGameCode()
{
    FindTargets(Targets, _countof(Targets));
    if (!Found(PictureSize) && !Found(MenuDraw) && !Found(ApplyResolution)) return false;
    LogTargets(Targets, _countof(Targets));

    g_zeroSize = (int*)AddressIn(PictureTable, 40, sizeof(ViewSizes[OriginalView]));
    bool table = g_zeroSize != nullptr && AddressIn(PictureTable, 52, sizeof(int)) == (BYTE*)(g_zeroSize + 1)
        && memcmp(g_zeroSize, ViewSizes[OriginalView], sizeof(ViewSizes[OriginalView])) == 0;
    if (g_zeroSize != nullptr && !table) Log("Zero picture size is %dx%d, 240x160 expected", g_zeroSize[0], g_zeroSize[1]);
    g_zeroCrop = (float*)AddressIn(PictureCrop, 33, 2 * sizeof(float));
    bool crop = g_zeroCrop != nullptr && fabsf(g_zeroCrop[0] - ViewCrops[OriginalView][0]) < 0.001f && fabsf(g_zeroCrop[1] - ViewCrops[OriginalView][1]) < 0.001f;
    if (g_zeroCrop != nullptr && !crop) Log("Zero picture is drawn %.3f by %.3f times its box, 1.07 by 1.2 expected", g_zeroCrop[0], g_zeroCrop[1]);
    InstallFeature("Zero view", { Require(PictureTable), Require("a 240x160 entry", table), Require("a 1.07x1.2 crop", crop), Detour(PictureSize, &PictureSizeHook, &g_pictureSize),
        Detour(SpriteDraw, &SpriteDrawHook, &g_spriteDraw) });
    g_chip = (void**)AddressIn(ChipLookup, 3, sizeof(void*));
    if (g_chip == nullptr) Log("DS memory not found: the green scrap in Mega Man Zero's first room, magenta at the ends of some rooms and the wrong pictures behind some levels stay");
    InstallFeature("Level boxes", { Require("layer edges", Field(LayerBoxes, 0x44E, 0x100, 0x180, LayerBoxRight[0]) && Field(LayerBoxes, 0x47B, 0x100, 0x180, LayerBoxRight[1])),
        Require("sprite edges", Field(SpriteBoxes, 0x23A, 0x180, 0x200, SpriteBoxRight[0]) && Field(SpriteBoxes, 0x25A, 0x180, 0x200, SpriteBoxRight[1])),
        Detour(LayerBoxes, &LayerBoxesHook, &g_layerBoxes), Detour(SpriteBoxes, &SpriteBoxesHook, &g_spriteBoxes) });
    InstallFeature("Sprites at the right edge", { Require("all 18 checks", FindEdgeChecks()), NativeChange{ "column 256 as the limit", true, nullptr, &MoveSpriteEdge, &RestoreSpriteEdge } });
    g_lowReady = FindLowChecks();
    bool lines = InstallFeature("Screen lines", { Require("place and size of a line", Field(ScreenLines, 0x3F, 0x9000, 0xA000, LinesStart) && Field(ScreenLines, 0xE2, 0x1120, 0x1120, LineSize)),
        Detour(ScreenLines, &ScreenLinesHook, &g_screenLines), Detour(LayerDraw, &LayerDrawHook, &g_layerDraw) });
    bool layers = InstallFeature("Level layers", { Detour(LayerStep, &LayerStepHook, &g_layerStep), Detour(LayerFill, &LayerFillHook, &g_layerFill) });
    g_roomsReady = FindRooms();
    if (!g_roomsReady) Log("Room lookups not found: empty columns at the sides of some rooms stay");
    g_fullReady = g_roomsReady && g_lowReady && lines && layers;
    Log(g_fullReady ? "The Full view is ready" : "The Full view is missing a part, so it shows the same as Wide");
    InstallFeature("DS screens", { Detour(ScreenLayout, &ScreenLayoutHook, &g_screenLayout) });
    g_renderer = (void**)AddressIn(Renderer, 3, sizeof(void*));
    InstallFeature("Menus", { Require("renderer", g_renderer != nullptr), Detour(MenuDraw, &MenuDrawHook, &g_menuDraw) });
    InstallFeature("Menu shading", { Detour(RectangleDraw, &RectangleDrawHook, &g_rectangleDraw) });
    InstallFeature("Menu backdrops", { Detour(PictureDraw, &PictureDrawHook, &g_pictureDraw) });
    InstallFeature("Menu colour bands", { Detour(PieceDraw, &PieceDrawHook, &g_pieceDraw) });
    g_allocateBuffer = (AllocateBufferFn)AddressIn(SideArtSetup, 13);
    g_createBuffer = (CreateBufferFn)AddressIn(SideArtSetup, 41);
    InstallFeature("Side art", { Require(SideArtSetup), Require("buffer code", g_allocateBuffer && g_createBuffer), Detour(SideArt, &SideArtHook, &g_sideArt) });
    InstallFeature("Menu background", { Detour(MovieDraw, &MovieDrawHook, &g_movieDraw) });

    bool list = Field(ResolutionList, 24, 0x800000, 0xA00000, ListCount) && Field(ResolutionLookup, 22, 0x800000, 0xA00000, ListEntries)
        && ListCount == ListEntries + ListRoom * (int)sizeof(Resolution) && *(int*)(ResolutionLookup.at + 3) == ListCount;
    InstallFeature("Resolution list", { Require("the list's size and place", list), Detour(ResolutionList, &ResolutionListHook, &g_resolutionList) });
    bool window = InstallFeature("Window mode", { Detour(ApplyResolution, &ApplyResolutionHook, &g_applyResolution) });

    int savedHeight = 0;
    g_settings = (void**)AddressIn(SavedSettings, 3, sizeof(void*));
    g_saveSize = (SaveSizeFn)SaveSize.at;
    g_saveMode = (SaveModeFn)SaveMode.at;
    bool saved = Field(SaveSize, 2, 0x1000, 0x2000, SavedWidth) && Field(SaveSize, 9, 0x1000, 0x2000, savedHeight) && savedHeight == SavedWidth + 4
        && Field(SaveMode, 2, 0x1000, 0x2000, SavedMode) && CallsTarget(SavedSettings, 13, SaveSize);
    InstallFeature("Native resolution", { Require("window mode change", window), Require("saved settings", saved && g_settings && g_renderer),
        Detour(BootSettings, &BootSettingsHook, &g_bootSettings) });

    g_noScreen = (const void**)AddressIn(BootLogos, 62, sizeof(void*));
    InstallFeature("Skip intro", { Require("empty screen handle", g_noScreen != nullptr), Detour(BootLogos, &BootLogosHook, &g_bootLogos) });
    return true;
}

// Ctrl+V takes the Zero games to the next view and saves the choice.
static void CheckViewKey()
{
    static bool wasDown;
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState('V') & 0x8000);
    bool pressed = down && !wasDown;
    wasDown = down;
    if (!pressed) return;
    WritePrivateProfileStringW(L"Display", L"ZeroView", ViewNames[(g_zeroView + 1) % ViewCount], g_iniPath);
    Log("Ctrl+V pressed");
}

static void CheckIni()
{
    static FILETIME saved;
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExW(g_iniPath, GetFileExInfoStandard, &info) || CompareFileTime(&info.ftLastWriteTime, &saved) == 0) return;
    bool first = saved.dwLowDateTime == 0 && saved.dwHighDateTime == 0;
    saved = info.ftLastWriteTime;
    if (first) return;
    int view = g_zeroView;
    ReadSettings();
    if (view != g_zeroView && g_manager != nullptr && g_pictureSize != nullptr) PictureSizeHook(g_manager);
}
