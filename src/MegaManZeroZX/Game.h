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
    &PictureSize, &PictureTable, &PictureCrop, &SpriteDraw, &LayerBoxes, &SpriteBoxes, &ChipLookup, &ScreenLines, &LayerStep, &LayerFill, &ScreenLayout, &MenuDraw, &RectangleDraw, &PictureDraw, &PieceDraw, &SideArt, &SideArtSetup, &MovieDraw, &ResolutionList, &ResolutionLookup,
    &ApplyResolution, &BootSettings, &SavedSettings, &Renderer, &SaveSize, &SaveMode, &BootLogos
};

template<class T>
static T& At(void* object, int offset)
{
    return *(T*)((BYTE*)object + offset);
}

// ---- Settings ----

static char g_iniPath[MAX_PATH];
enum ZeroView { OriginalView, WideView, FullView, ViewCount };
static const char* const ViewNames[ViewCount] = { "Original", "Wide", "Full" };
static const int ViewSizes[ViewCount][2] = { { 240, 160 }, { 256, 160 }, { 256, 192 } };
static int g_zeroView = WideView;
static bool g_skipIntro = true;
static bool g_nativeDone;

static void ReadSettings()
{
    char view[32];
    GetPrivateProfileStringA("Display", "ZeroView", "Wide", view, sizeof(view), g_iniPath);
    g_zeroView = WideView;
    for (int i = 0; i < ViewCount; i++)
    {
        if (_stricmp(view, ViewNames[i]) == 0) g_zeroView = i;
    }
    g_skipIntro = GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0;
    g_nativeDone = GetPrivateProfileIntA("Internal", "NativeResolutionSet", 0, g_iniPath) != 0;
    Log("Settings: Zero view %s (%dx%d), skip intro %s, native resolution %s", ViewNames[g_zeroView], ViewSizes[g_zeroView][0], ViewSizes[g_zeroView][1],
        g_skipIntro ? "on" : "off", g_nativeDone ? "already set on an earlier start" : "not set yet");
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

static bool g_fullReady;
static void SetLowChecks(bool full);

// Z Chaser's two displays sit in frames drawn for the original size.
static void SetZeroSize()
{
    int view = g_framed ? OriginalView : g_zeroView == FullView && !g_fullReady ? WideView : g_zeroView;
    memcpy(g_zeroSize, ViewSizes[view], sizeof(ViewSizes[view]));
    memcpy(g_zeroCrop, ViewCrops[view], sizeof(ViewCrops[view]));
    SetLowChecks(view == FullView);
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
        mode, width, height, game < 1 || game > 4 ? "" : width == ViewSizes[WideView][0] ? ", the game's own is 240x160" : g_framed ? ", to fit Z Chaser's frames" : "");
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
};
struct Rooms
{
    RoomAtFn at;
    const int* camera;    // the middle of the picture, in 1/256 pixels
    int open;             // numbers from here to 14 are open space around a room
};
static RoomLookup RoomLookups[] = {
    { { "Zero 1 rooms", "85 C9 0F 88 ? ? ? ? 85 D2 0F 88 ? ? ? ? 81 F9 00 10 77 00 0F 8D ? ? ? ? 81 FA 00 60 4F 00 0F 8D ? ? ? ? 4C 8D 1D ? ? ? ? 48 63 C1 48 C1 F8 0C 46 0F B6 94 18 ? ? ? ? 48 63 C2 48 C1 F8 0C 46 0F B6 8C 18 ? ? ? ? 41 8B C1 48 C1 E0 07 49 03 C2 42 0F B6 8C 18 ? ? ? ? 0F B6 C1 24 F0 3C F0 74 ? 8B 15" }, { 1 }, 109 },
    { { "Zero 2 and 3 rooms", "4C 63 C9 85 C9 78 ? 85 D2 78 ? 41 81 F9 00 10 77 00 7D ? 81 FA 00 60 4F 00 7D ? 48 8B 05 ? ? ? ? 4C 8D 15 ? ? ? ? 83 E0 7F 49 8B 84 C2" }, { 2, 3 }, 31 },
    { { "Zero 4 rooms", "4C 63 D1 0F B7 0D ? ? ? ? 0F B6 C1 4C 63 CA 24 7F 3C 04 0F 85" }, { 4 }, 6 }
};
static Rooms g_rooms[4] = { { nullptr, nullptr, 15 }, { nullptr, nullptr, 14 }, { nullptr, nullptr, 14 }, { nullptr, nullptr, 13 } };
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
            Log("Game %d: room lookup at +0x%llX, camera at +0x%llX", lookup.games[i], (unsigned long long)(at - g_base), (unsigned long long)((BYTE*)rooms.camera - g_base));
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
static const int BlockHeight = 160;
static const int LayerPlaceDown = 10;
static struct { const int* layer; const BYTE* cells; bool moves; } g_loaded[16];

// Remembers where each layer's tiles are, and whether it has moved up or down in this room.
static void NoteLayer(const int* layer, const BYTE* cells, int moved)
{
    int free = -1;
    for (int i = _countof(g_loaded) - 1; i >= 0; i--)
    {
        auto& loaded = g_loaded[i];
        if (loaded.layer == layer && loaded.cells == cells)
        {
            if (moved != 0) loaded.moves = abs(moved) < RowHeight;
            return;
        }
        if (loaded.layer == layer || loaded.cells == cells) loaded = {};
        if (loaded.layer == nullptr) free = i;
    }
    if (free >= 0) g_loaded[free] = { layer, cells, false };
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
static const int ScreenHeight = 192;
static const int MiddleLine = 96;
static const int BarLines = 16;
// Words in a line's settings. Each layer has its own control, then its own scroll across and down.
static const int LayersOn = 0;
static const int CellBank = 1;
static const int LayerControl = 4;
static const int LayerScrollAcross = 8;
static const int LayerScrollDown = 9;
static const int InsideBoxes = 36;
static const int OutsideBoxes = 37;
static const int Brightness = 54;
static const int Whiter = 1;    // the top two bits of the brightness
static const int Darker = 2;
static const int FullBrightness = 16;
static const WORD FirstLayerOn = 0x100;
static const WORD FirstBoxOn = 0x2000;
static const int TextAtRest = 256 - BarLines;
static const WORD UnfilledCell = 0x1111;
// The DS memory belongs to a different object than the lines.
static void** g_chip;
static const int ChipRegisters = 64;
static const int ChipPalette = 72;
static const int ChipVideo = 80;
// True until the lines say otherwise, so the side sprites still work without them.
static bool g_level = true;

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

// Levels are always on layer 1, set up the same way in all four games. Title screens, story pictures and
// status screens use other settings. They are drawn for the original view, with leftovers around them.
static bool LevelOnScreen(const WORD* line, int game)
{
    WORD control = line[LayerControl + 1];
    bool on = (line[LayersOn] & FirstLayerOn << 1) != 0;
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
    if (!on) Log("Game %d: layer 1 is off, so this is not a level and keeps the original view's black edges", game);
    else Log("Game %d: layer 1 is set to 0x%04X, %s", game, control, level ? "a level" : "not a level, so it keeps the original view's black edges");
    return level;
}

// Many backgrounds are pictures exactly as tall as the original view. Above and below one there is some other
// picture, or tiles that were never filled in.
static bool PictureEnds(const WORD* line, int number, int layer, const BYTE* video)
{
    const BYTE* cells = video + ((line[CellBank] >> 11 & 7) << 16) + (line[LayerControl + layer] >> 8 & 31) * 0x800;
    for (const auto& loaded : g_loaded)
    {
        if (loaded.layer != nullptr && loaded.cells == cells) return !loaded.moves && (loaded.layer[1] + BarLines) % BlockHeight == 0;
    }
    const WORD* row = (const WORD*)(cells + ((LayerDown(line, layer) + number) & 255) / 8 * 64);
    return row[0] == UnfilledCell && row[31] == UnfilledCell;
}

// Shows the hidden lines by giving them the picture's brightness. Lines in another room stay black, and the
// text layer has leftovers around its 160 lines. Text that scrolls through the picture has none and stays.
static void ShowHiddenLines(void* chip, int game)
{
    const Rooms& rooms = g_rooms[game - 1];
    const WORD* middle = ScreenLine(chip, MiddleLine);
    int x = rooms.camera[0];
    int y = rooms.camera[1] >> 8;
    // The camera can be a frame ahead of the picture. Go by where the level is really drawn. Some levels are
    // drawn whole blocks away from where the camera counts, and any number of blocks is a multiple of 32 lines.
    y += ((LayerDown(middle, 1) + MiddleLine - y + BarLines) & 31) - BarLines;
    int here = rooms.at(x, y << 8);
    const BYTE* video = ChipMemory(ChipVideo);
    int outside[2] = {};
    int mirrored[2] = {};
    for (int i = 0; i < BarLines * 2; i++)
    {
        bool below = i >= BarLines;
        int number = below ? ScreenHeight - 1 - (i - BarLines) : i;
        int there = rooms.at(x, (y - MiddleLine + number) << 8);
        // The game joins rooms whose numbers are next to each other.
        bool joined = (BYTE)(there - here + 1) <= 2 || (there >= rooms.open && there < OutsideMap);
        if (here < rooms.open && !joined)
        {
            outside[below]++;
            continue;
        }

        WORD* line = ScreenLine(chip, number);
        line[Brightness] = ScreenLine(chip, below ? ScreenHeight - 1 - BarLines : BarLines)[Brightness];
        if (LayerDown(line, 0) == TextAtRest) line[LayersOn] &= ~FirstLayerOn;
        // The line as far inside the picture as this one is outside it.
        int inside = (below ? ScreenHeight - BarLines : BarLines) * 2 - 1 - number;
        const WORD* from = ScreenLine(chip, inside);
        bool ended = false;
        for (int layer = 1; layer < 4; layer++)
        {
            if (video == nullptr || !(line[LayersOn] & FirstLayerOn << layer) || !PictureEnds(line, number, layer, video)) continue;
            line[LayerScrollAcross + layer * 2] = from[LayerScrollAcross + layer * 2];
            line[LayerScrollDown + layer * 2] = (from[LayerScrollDown + layer * 2] + inside - number) & 511;
            ended = true;
        }
        if (ended) mirrored[below]++;
    }

    static int lastGame, lastRoom = -1;
    if (game == lastGame && here == lastRoom) return;
    lastGame = game;
    lastRoom = here;
    Log("Game %d, room %d at %d,%d: 16 more lines above and below. %d above and %d below are outside the room and stay black. A background picture ends before %d above and %d below, so they mirror its last lines",
        game, here, x >> 8, y, outside[0], outside[1], mirrored[0], mirrored[1]);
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

// A white flash only brightens the picture's own lines. The ones that stay black above and below brighten with it.
static void BrightenBlackLines(void* chip, int game)
{
    WORD flash = ScreenLine(chip, MiddleLine)[Brightness];
    const WORD* empty = (const WORD*)ChipMemory(ChipPalette);
    if (flash >> 14 != Whiter || empty == nullptr) return;
    // With nothing on it a line shows the screen's empty colour. The game often whitens that too, so the line only
    // gets the part of the flash that is still missing.
    int strength = min(flash & 31, FullBrightness);
    int grey = *empty & 31;
    bool usable = (*empty & 0x7FFF) == grey * 0x421 && (grey - 2) * FullBrightness <= strength * 31;
    int missing = grey == 31 ? 0 : max(0, (strength * 31 - grey * FullBrightness + (31 - grey) / 2) / (31 - grey));
    int count = 0;
    for (int i = 0; i < BarLines * 2; i++)
    {
        WORD* line = ScreenLine(chip, i < BarLines ? i : ScreenHeight - BarLines * 2 + i);
        if (line[Brightness] >> 14 != Darker) continue;
        count++;
        if (!usable) continue;
        // Sprites are only kept off a line by a box that lets nothing through.
        line[LayersOn] = (WORD)((line[LayersOn] & 0xFF) | FirstBoxOn);
        line[InsideBoxes] = 0;
        line[OutsideBoxes] = 0;
        line[Brightness] = (WORD)(Whiter << 14 | missing);
    }
    static int lastGame[2];
    if (count == 0 || game == lastGame[usable]) return;
    lastGame[usable] = game;
    if (usable) Log("Game %d: a white flash, now on the %d black lines above and below the picture too", game, count);
    else Log("Game %d: a white flash, but the %d lines above and below stay black because the empty colour is 0x%04X", game, count, *empty);
}

static __int64 ScreenLinesHook(void* chip, BYTE secondPlayer)
{
    __int64 result = g_screenLines(chip, secondPlayer);
    if (secondPlayer || !FullWidthZero()) return result;
    int game = At<int>(g_manager, GameNumber);
    g_level = LevelOnScreen(ScreenLine(chip, MiddleLine), game);
    if (g_level) HideLaserColour(ScreenLine(chip, MiddleLine), game);
    if (!FullHeightZero()) return result;
    if (g_level) ShowHiddenLines(chip, game);
    BrightenBlackLines(chip, game);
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
// down each side. The wide view leaves them out in a level. Other screens keep them, because what is under
// them was never meant to be seen.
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
    bool leaveOut = covers >= 6 && g_level;
    static int lastGame;
    static bool lastLeftOut;
    if (game != lastGame || leaveOut != lastLeftOut)
    {
        lastGame = game;
        lastLeftOut = leaveOut;
        Log("Game %d: %d black sprites at the sides of the picture, %s", game, covers, leaveOut ? "left out" : covers >= 6 ? "kept because this is not a level" : "at least 6 expected, left alone");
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
    BOOL saved = WritePrivateProfileStringA("Internal", "NativeResolutionSet", "1", g_iniPath);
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
    if (g_skipIntro && At<BYTE>(boot, BootStep) == LogosNotStarted)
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
        Detour(ScreenLines, &ScreenLinesHook, &g_screenLines) });
    bool layers = InstallFeature("Level layers", { Detour(LayerStep, &LayerStepHook, &g_layerStep), Detour(LayerFill, &LayerFillHook, &g_layerFill) });
    g_fullReady = FindRooms() && g_lowReady && lines && layers;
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
    WritePrivateProfileStringA("Display", "ZeroView", ViewNames[(g_zeroView + 1) % ViewCount], g_iniPath);
    Log("Ctrl+V pressed");
}

static void CheckIni()
{
    static FILETIME saved;
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info) || CompareFileTime(&info.ftLastWriteTime, &saved) == 0) return;
    bool first = saved.dwLowDateTime == 0 && saved.dwHighDateTime == 0;
    saved = info.ftLastWriteTime;
    if (first) return;
    int view = g_zeroView;
    ReadSettings();
    if (view != g_zeroView && g_manager != nullptr && g_pictureSize != nullptr) PictureSizeHook(g_manager);
}
