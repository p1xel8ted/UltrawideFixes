#include <windows.h>
#include <winternl.h>
#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>

static NativeDisplay::MonitorTimer monitor;
static HMODULE monitorModule;

#include "Game.h"
#include "Settings.h"
#include "Layout.h"

// ---- Resolution list and window mode ----

struct Resolution
{
    int width;
    int height;
    unsigned int refresh;
    unsigned int refreshDivisor;
};

static const MethodInfo* g_mainDisplay;
static const MethodInfo* g_monitorWidth;
static const MethodInfo* g_monitorHeight;
static Il2CppClass* g_resolutionClass;

static Il2CppObject* (*g_getResolutions)(const MethodInfo* method);

// The options screen builds its list from this one.
static Il2CppObject* ResolutionsHook(const MethodInfo* method)
{
    Il2CppObject* list = g_getResolutions(method);
    void* display = Call(g_mainDisplay, nullptr);
    if (list == nullptr || display == nullptr) return list;

    Resolution monitorSize = { CallValue<int>(g_monitorWidth, display), CallValue<int>(g_monitorHeight, display), 60, 1 };
#ifdef PROBE
    char pretend[32];
    GetPrivateProfileStringA("Probe", "Monitor", "", pretend, sizeof(pretend), g_iniPath);
    sscanf_s(pretend, "%dx%d", &monitorSize.width, &monitorSize.height);
#endif
    int count = ArrayLength(list);
    Resolution* sizes = (Resolution*)((char*)list + 0x20);
    bool listed = monitorSize.width <= 0 || monitorSize.height <= 0;
    for (int i = 0; i < count; i++)
    {
        listed = listed || (sizes[i].width == monitorSize.width && sizes[i].height == monitorSize.height);
    }

    static int logged;
    if (logged != monitorSize.width)
    {
        logged = monitorSize.width;
        Log("Resolution list: %d entries, the monitor's %dx%d is %s.", count, monitorSize.width, monitorSize.height, listed ? "already there" : "added");
    }

    if (listed) return list;
    Il2CppObject* longer = il2cpp_array_new(g_resolutionClass, count + 1);
    if (longer == nullptr) return list;
    if (count > 0)
    {
        monitorSize.refresh = sizes[count - 1].refresh;
        monitorSize.refreshDivisor = sizes[count - 1].refreshDivisor;
    }

    Resolution* copy = (Resolution*)((char*)longer + 0x20);
    memcpy(copy, sizes, count * sizeof(Resolution));
    copy[count] = monitorSize;
    return longer;
}

static const char* ModeName(int mode)
{
    const char* const names[] = { "exclusive fullscreen", "borderless", "maximized window", "window" };
    return mode >= 0 && mode < 4 ? names[mode] : "unknown mode";
}

static void (*g_setResolution)(int width, int height, int mode, void* refresh);

static void SetResolutionHook(int width, int height, int mode, void* refresh)
{
    if (mode == 0)
    {
        Log("Resolution: the game asked for %dx%d %s, changed to %s.", width, height, ModeName(0), ModeName(1));
        mode = 1;
    }
    else
    {
        Log("Resolution: the game asked for %dx%d %s.", width, height, ModeName(mode));
    }

    g_setResolution(width, height, mode, refresh);
}

// ---- Frame rate ----

static int g_gameFrameRate = NoLimit;

static void (*g_setFrameRate)(int limit);

static void SetFrameRateHook(int limit)
{
    g_gameFrameRate = limit;
    int wanted = g_settings.frameRate == GameLimit ? limit : g_settings.frameRate;
    static int lastLimit;
    static int lastWanted;
    if (limit != lastLimit || wanted != lastWanted)
    {
        lastLimit = limit;
        lastWanted = wanted;
        Log("Frame rate limit: the game's is %d, set to %d (-1 is no limit).", limit, wanted);
    }

    g_setFrameRate(wanted);
}

static void (*g_setVSync)(int count);

static void SetVSyncHook(int count)
{
    static int last = -1;
    if (count != last)
    {
        last = count;
        Log("VSync: turned %s by the game%s.", count != 0 ? "on" : "off", count != 0 ? ", so the frame rate limit is not used" : "");
    }

    g_setVSync(count);
}

static bool g_engineOn;

// These sit in the engine itself, because the game's code calls them directly from many places.
static void InstallEngine()
{
    void* setResolution = il2cpp_resolve_icall("UnityEngine.Screen::SetResolution_Injected(System.Int32,System.Int32,UnityEngine.FullScreenMode,UnityEngine.RefreshRate&)");
    void* setFrameRate = il2cpp_resolve_icall("UnityEngine.Application::set_targetFrameRate(System.Int32)");
    void* setVSync = il2cpp_resolve_icall("UnityEngine.QualitySettings::set_vSyncCount(System.Int32)");
    static int attempts;
    if (attempts++ == 0 && (setResolution == nullptr || setFrameRate == nullptr))
    {
        Log("The engine's display functions are not ready yet. Trying again on the first frame.");
        return;
    }

    g_engineOn = true;
    BYTE* game = g_base;
    HMODULE engine = GetModuleHandleA("UnityPlayer.dll");
    g_base = engine != nullptr ? (BYTE*)engine : game;
    InstallFeature("Borderless instead of exclusive fullscreen", { Detour(At("Screen.SetResolution", setResolution), &SetResolutionHook, &g_setResolution) });
    InstallFeature("Frame rate limit", { Detour(At("Application.targetFrameRate", setFrameRate), &SetFrameRateHook, &g_setFrameRate) });
    InstallFeature("VSync log", { Detour(At("QualitySettings.vSyncCount", setVSync), &SetVSyncHook, &g_setVSync) });
    g_base = game;
}

// ---- Play area ----

static Il2CppObject* g_stageType;
static const MethodInfo* g_refreshSpawnRects;
static const MethodInfo* g_mainCamera;
static const MethodInfo* g_cameraSize;
static bool g_playOn;
static ULONGLONG g_playRefreshAt;

static Point (*g_playSize)(const MethodInfo* method);

// The game caps its play area at 16:10. Enemy spawns, weapon reach and pickups all work from this size.
static Point PlaySizeHook(const MethodInfo* method)
{
    Point size = g_playSize(method);
    bool widen = g_wide && g_settings.widePlay;
    float width = widen ? size.y * g_shape : size.x;
    static float logged;
    if (fabsf(logged - width) > 0.01f)
    {
        logged = width;
        if (widen)
        {
            Log("Play area: %.2fx%.2f widened to %.2fx%.2f.", size.x, size.y, width, size.y);
        }
        else
        {
            Log("Play area: left at the game's %.2fx%.2f, %s.", size.x, size.y, g_wide ? "ExpandSpawnZone is off" : "the window is not wider than 16:10");
        }
    }

    size.x = width;
    return size;
}

struct Box
{
    float x, y, width, height;
};

static const MethodInfo* g_makeSpawnRing;
static int g_spawnRing;
static int g_ringOuter;
static int g_ringInner;
static bool g_ringOn;

static void (*g_spawnRingMade)(void* self, const MethodInfo* method);

// Il Molise grows its plants on a ring of fixed places just outside a 16:10 view. The ring is moved out to the
// edges of the window.
static void SpawnRingHook(void* self, const MethodInfo* method)
{
    const float cell = 0.32f;
    g_spawnRingMade(self, method);
    Il2CppObject* list = Field<Il2CppObject*>(self, g_spawnRing);
    if (!g_wide || !g_settings.widePlay || list == nullptr) return;

    Il2CppClass* listClass = *(Il2CppClass**)list;
    const MethodInfo* clear = il2cpp_class_get_method_from_name(listClass, "Clear", 0);
    const MethodInfo* add = il2cpp_class_get_method_from_name(listClass, "Add", 1);
    if (clear == nullptr || add == nullptr)
    {
        Log("Spawn ring: the game's list could not be changed, so it stays at its own size.");
        return;
    }

    const Box& outer = Field<Box>(self, g_ringOuter);
    const Box& inner = Field<Box>(self, g_ringInner);
    float viewHeight = CallValue<float>(g_cameraSize, Call(g_mainCamera, nullptr)) * 2;
    int extra = (int)ceilf(viewHeight * (g_shape - GameShape) / 2 / cell);
    if (viewHeight <= 0 || extra <= 0) return;

    int columns = (int)roundf(outer.width / cell) + extra * 2;
    int rows = (int)roundf(outer.height / cell);
    int before = Field<int>(list, 0x18);
    Call(clear, list);
    for (int column = 0; column <= columns; column++)
    {
        for (int row = 0; row <= rows; row++)
        {
            Point place = { outer.x + (column - extra) * cell, outer.y + row * cell };
            bool inside = place.x > inner.x - extra * cell && place.x < inner.x + inner.width + extra * cell && place.y > inner.y && place.y < inner.y + inner.height;
            if (!inside) Call(add, list, &place);
        }
    }

    Log("Spawn ring: %d places around the game's view became %d around the window, %.2f further out on each side.", before, Field<int>(list, 0x18), extra * cell);
}

// The stage works out its spawn areas once, so it is told to do it again after a change.
static void RefreshPlayArea()
{
    Il2CppObject* stages = FindAllOfType(g_stageType);
    int count = ArrayLength(stages);
    for (int i = 0; i < count; i++)
    {
        Call(g_refreshSpawnRects, ArrayItem(stages, i));
        if (g_ringOn && Field<void*>(ArrayItem(stages, i), g_spawnRing) != nullptr) Call(g_makeSpawnRing, ArrayItem(stages, i));
    }

    if (count > 0)
    {
        Log("Play area: spawn areas worked out again for the %s.", g_wide && g_settings.widePlay ? "whole window" : "game's own size");
    }
}

static void InstallPlayArea()
{
    g_stageType = TypeOf("VampireSurvivors.Objects", "Stage");
    g_refreshSpawnRects = FindMethod("VampireSurvivors.Objects", "Stage", "RefreshSpawnRects", 0);
    g_playOn = InstallFeature("Play area", {
        Require("the stage's spawn area code", g_stageType != nullptr && g_refreshSpawnRects != nullptr && g_findAllOfType != nullptr),
        Detour(At("RenderingHelper.UpdateRendererForLandscape", FindMethod("PhaserPort", "RenderingHelper", "UpdateRendererForLandscape", 0)), &PlaySizeHook, &g_playSize),
    });

    g_mainCamera = FindMethod("UnityEngine", "Camera", "get_main", 0);
    g_cameraSize = FindMethod("UnityEngine", "Camera", "get_orthographicSize", 0);
    g_makeSpawnRing = FindMethod("VampireSurvivors.Objects", "Stage", "InitTiledPositions", 0);
    g_spawnRing = FieldOffset("VampireSurvivors.Objects", "Stage", "_tiledPositions");
    g_ringOuter = FieldOffset("VampireSurvivors.Objects", "Stage", "_tiledOuterRect");
    g_ringInner = FieldOffset("VampireSurvivors.Objects", "Stage", "_tiledInnerRect");
    g_ringOn = InstallFeature("Il Molise spawn ring", {
        Require("the ring", g_spawnRing > 0 && g_ringOuter > 0 && g_ringInner > 0 && g_mainCamera != nullptr && g_cameraSize != nullptr),
        Detour(At("Stage.InitTiledPositions", g_makeSpawnRing), &SpawnRingHook, &g_spawnRingMade),
    });
}

// ---- Repeating stage maps ----

struct Area
{
    float x, y, z;
    float halfWidth, halfHeight, halfDepth;
};

struct Position
{
    float x, y, z;
};

// Enemies appear up to this far outside the view, so the map has to reach that far as well.
static const float SpawnMargin = 0.75f;

static int g_maps;
static int g_mapAreas;
static const MethodInfo* g_updateMapWalls;
static const MethodInfo* g_getWorldPosition;
static const MethodInfo* g_setWorldPosition;

static Il2CppObject* g_tilemapType;
static const MethodInfo* g_getTile;
static const MethodInfo* g_setTile;
static const MethodInfo* g_getTileTurn;
static const MethodInfo* g_setTileTurn;
static bool g_columnsOn;

struct Cell
{
    int x, y, z;
};

// Gallo Tower has a side room on tall columns. The map stops drawing them partway down, which only a wide window
// shows. They are continued to the bottom of the map, where the roof of the next side room starts.
static void ExtendTowerColumns(void* maps, int count)
{
    const int left = 55, right = 60, lastRow = -24, bottomRow = -63;
    char name[64];
    TextOf(Call(g_getName, ArrayItem(Field<Il2CppObject*>(maps, 0x10), 0)), name, sizeof(name));
    if (strcmp(name, "Tower") != 0 && strncmp(name, "Tower(", 6) != 0) return;

    int added = 0;
    for (int i = 0; i < count; i++)
    {
        void* map = Call(g_getTransform, ArrayItem(Field<Il2CppObject*>(maps, 0x10), i));
        for (const char* path : { "Grid/Walls", "Grid/FloorOverlay" })
        {
            void* layer = ChildAt(map, path);
            void* tiles = layer != nullptr ? Call(g_getComponent, layer, g_tilemapType) : nullptr;
            for (int x = left; tiles != nullptr && x <= right; x++)
            {
                Cell cell = { x, lastRow, 0 };
                void* tile = Call(g_getTile, tiles, &cell);
                Il2CppObject* turn = Call(g_getTileTurn, tiles, &cell);
                cell.y = lastRow + 1;
                if (tile == nullptr || turn == nullptr || Call(g_getTile, tiles, &cell) != tile) continue;
                for (cell.y = lastRow - 1; cell.y >= bottomRow; cell.y--)
                {
                    Call(g_setTile, tiles, &cell, tile);
                    Call(g_setTileTurn, tiles, &cell, (char*)turn + 0x10);
                    added++;
                }
            }
        }
    }

    Log("Gallo Tower: the side room's columns are continued to the bottom of the map with %d tiles.", added);
}

struct Tint
{
    float r, g, b, a;
};

struct ExtraMap
{
    void* object;
    void* transform;
    Il2CppObject* layers;
    void* kept[2];
    bool shown;
};

static const int MaxExtraMaps = 8;
// How far past the edge of the view the map is kept filled.
static const float FillMargin = 0.5f;
static const int MaxLayers = 32;

static ExtraMap g_extraMaps[MaxExtraMaps];
static int g_extraCount;
static void* g_extraOf;
static void* g_extraOfKept[2];
static Il2CppObject* g_extraLayers;
static Tint g_layerTints[MaxLayers];
static bool g_extraOn;

static Il2CppClass* g_objectClass;
static Il2CppObject* g_wallsType;
static Il2CppObject* g_wallBoxesType;
static const MethodInfo* g_newObject;
static const MethodInfo* g_objectTransform;
static const MethodInfo* g_componentObject;
static const MethodInfo* g_partsBelow;
static const MethodInfo* g_destroyNow;
static const MethodInfo* g_getParent;
static const MethodInfo* g_setParent;
static const MethodInfo* g_getLayerTint;
static const MethodInfo* g_setLayerTint;

// Makes a copy of the map that is only a picture. It is made switched off, so its walls are gone before the game
// can notice them.
static bool AddExtraMap(void* map)
{
    bool on = true, off = false;
    void* holder = il2cpp_object_new(g_objectClass);
    Call(g_newObject, holder);
    Call(g_setActive, holder, &off);
    void* object = Call(g_instantiate, nullptr, Call(g_componentObject, map), Call(g_objectTransform, holder));
    if (!Exists(object))
    {
        Call(g_destroyNow, nullptr, holder);
        return false;
    }

    for (Il2CppObject* type : { g_wallBoxesType, g_wallsType })
    {
        Il2CppObject* parts = Call(g_partsBelow, object, type, &on);
        for (int i = 0; i < ArrayLength(parts); i++)
        {
            Call(g_destroyNow, nullptr, ArrayItem(parts, i));
        }
    }

    ExtraMap& extra = g_extraMaps[g_extraCount++];
    extra.object = object;
    extra.transform = Call(g_objectTransform, object);
    extra.layers = Call(g_partsBelow, object, g_tilemapType, &on);
    extra.kept[0] = il2cpp_gchandle_new(object, false);
    extra.kept[1] = il2cpp_gchandle_new(extra.layers, false);
    extra.shown = false;
    Call(g_setActive, object, &off);
    Call(g_setParent, extra.transform, Call(g_getParent, Call(g_getTransform, map)));
    Call(g_destroyNow, nullptr, holder);
    memset(g_layerTints, 0, sizeof(g_layerTints));
    return true;
}

static void StartExtraMaps(void* map)
{
    bool on = true;
    for (int i = 0; i < g_extraCount; i++)
    {
        if (Exists(g_extraMaps[i].object)) Call(g_destroyNow, nullptr, g_extraMaps[i].object);
        il2cpp_gchandle_free(g_extraMaps[i].kept[0]);
        il2cpp_gchandle_free(g_extraMaps[i].kept[1]);
    }

    if (g_extraOf != nullptr)
    {
        il2cpp_gchandle_free(g_extraOfKept[0]);
        il2cpp_gchandle_free(g_extraOfKept[1]);
    }

    g_extraCount = 0;
    g_extraOf = map;
    g_extraLayers = Call(g_partsBelow, Call(g_componentObject, map), g_tilemapType, &on);
    g_extraOfKept[0] = il2cpp_gchandle_new(map, false);
    g_extraOfKept[1] = il2cpp_gchandle_new(g_extraLayers, false);
}

// Four copies cannot fill a very wide window while it also looks across the edge between two rows of the map.
// Neither can the two copies of a map that only repeats sideways. The places left empty get a picture of the map.
static void FillView(void* map, const Area* areas, int count, const Position& view, float halfWidth, float halfHeight)
{
    float width = areas[0].halfWidth * 2, height = areas[0].halfHeight * 2;
    if (g_wide && map != g_extraOf) StartExtraMaps(map);
    if (map != g_extraOf) return;

    int used = 0;
    if (g_wide)
    {
        int rows = count == 2 ? 1 : (int)ceilf((halfHeight + FillMargin) * 2 / height) + 1;
        int needed = ((int)ceilf((halfWidth + FillMargin) * 2 / width) + 1) * rows - count;
        if (needed > MaxExtraMaps) needed = MaxExtraMaps;
        int before = g_extraCount;
        while (g_extraCount < needed)
        {
            if (!AddExtraMap(map))
            {
                Log("Stage map: the game would not copy its map. A strip can stay empty at one side in some places.");
                g_extraOn = false;
                break;
            }
        }

        if (g_extraCount > before) Log("Stage map: %d picture-only copies added for a view %.2f wide.", g_extraCount - before, halfWidth * 2);

        Position corner = CallValue<Position>(g_getWorldPosition, Call(g_getTransform, map));
        int left = (int)floorf((view.x - halfWidth - FillMargin - areas[0].x) / width + 0.5f);
        int right = (int)floorf((view.x + halfWidth + FillMargin - areas[0].x) / width + 0.5f);
        int bottom = (int)floorf((view.y - halfHeight - FillMargin - areas[0].y) / height + 0.5f);
        int top = (int)floorf((view.y + halfHeight + FillMargin - areas[0].y) / height + 0.5f);
        if (count == 2) bottom = top = 0;
        for (int row = bottom; row <= top; row++)
        {
            for (int column = left; column <= right; column++)
            {
                bool covered = false;
                for (int i = 0; i < count; i++)
                {
                    covered |= fabsf(areas[i].x - areas[0].x - column * width) < 0.1f && fabsf(areas[i].y - areas[0].y - row * height) < 0.1f;
                }

                if (covered || used == g_extraCount) continue;
                ExtraMap& extra = g_extraMaps[used++];
                Position place = { corner.x + column * width, corner.y + row * height, corner.z };
                Call(g_setWorldPosition, extra.transform, &place);
            }
        }
    }

    for (int i = 0; i < g_extraCount; i++)
    {
        bool show = i < used;
        if (g_extraMaps[i].shown == show) continue;
        g_extraMaps[i].shown = show;
        Call(g_setActive, g_extraMaps[i].object, &show);
    }

    // The game darkens, colours and fades its maps during some events.
    int layers = ArrayLength(g_extraLayers);
    for (int i = 0; used > 0 && i < layers && i < MaxLayers; i++)
    {
        Tint tint = CallValue<Tint>(g_getLayerTint, ArrayItem(g_extraLayers, i));
        if (memcmp(&tint, &g_layerTints[i], sizeof(tint)) == 0) continue;
        g_layerTints[i] = tint;
        for (int k = 0; k < g_extraCount; k++)
        {
            if (i < ArrayLength(g_extraMaps[k].layers)) Call(g_setLayerTint, ArrayItem(g_extraMaps[k].layers, i), &tint);
        }
    }
}

static void* g_stageMaps;
static void* g_stageMapsKept;
static bool g_mapsPlaced;

// On most stages the game keeps four copies of the map: the one the player is on, the nearer one beside it, and
// the two above or below those. A window wider than the map can then see past its other side. Usually nothing
// above or below is in view, so one of those copies is moved there. The game puts all four back every frame.
static void PlaceCopies(void* self)
{
    g_mapsPlaced = true;
    if (self != g_stageMaps)
    {
        if (g_stageMaps != nullptr) il2cpp_gchandle_free(g_stageMapsKept);
        g_stageMaps = self;
        g_stageMapsKept = il2cpp_gchandle_new(self, false);
    }

    void* maps = Field<void*>(self, g_maps);
    void* list = Field<void*>(self, g_mapAreas);
    void* camera = Call(g_mainCamera, nullptr);
    if (maps == nullptr || list == nullptr || camera == nullptr) return;

    int count = Field<int>(maps, 0x18);
    if (count == 0 || Field<int>(list, 0x18) < count) return;

    void* first = ArrayItem(Field<Il2CppObject*>(maps, 0x10), 0);
    if (!Exists(first)) return;

    Area* areas = (Area*)((char*)Field<void*>(list, 0x10) + 0x20);
    const Area& current = areas[0];
    float halfHeight = CallValue<float>(g_cameraSize, camera);
    float halfWidth = halfHeight * g_shape;
    static float logged[4];
    float state[4] = { current.halfWidth, current.halfHeight, halfWidth, (float)count };
    if (memcmp(logged, state, sizeof(state)) != 0)
    {
        memcpy(logged, state, sizeof(state));
        Log("Stage map: %d of %.2fx%.2f, the view is %.2f wide. %s", count, current.halfWidth * 2, current.halfHeight * 2, halfWidth * 2,
            count == 1 ? "This stage does not repeat, so its map is left alone."
            : count == 2 && halfWidth + FillMargin > current.halfWidth ? "It repeats sideways, and picture-only copies go where the view reaches past both."
            : count == 4 && halfWidth + SpawnMargin > current.halfWidth ? "A copy is moved to the far side when the view reaches past it."
            : "The game's own copies fill it.");
    }

    static void* extended;
    if (g_wide && first != extended && g_columnsOn)
    {
        extended = first;
        ExtendTowerColumns(maps, count);
    }

    static bool moved;
    static Area last[2];
    bool wasMoved = moved;
    moved = false;
    Position view = CallValue<Position>(g_getWorldPosition, Call(g_getTransform, camera));
    if (count == 4 && g_wide)
    {
        float side = areas[1].x > current.x ? -1.0f : 1.0f;
        bool pastFarSide = (view.x - current.x) * side + halfWidth + SpawnMargin > current.halfWidth;
        bool insideRow = fabsf(view.y - current.y) + halfHeight + SpawnMargin < current.halfHeight;
        moved = pastFarSide && insideRow;
        if (moved)
        {
            areas[2].x = current.x + side * current.halfWidth * 2;
            areas[2].y = current.y;
            Position corner = { areas[2].x - current.halfWidth, areas[2].y + current.halfHeight, areas[2].z };
            Call(g_setWorldPosition, Call(g_getTransform, ArrayItem(Field<Il2CppObject*>(maps, 0x10), 2)), &corner);
        }
    }

    // The walls only follow their map when told to.
    if ((moved || wasMoved) && (moved != wasMoved || memcmp(last, &areas[2], sizeof(last)) != 0))
    {
        Call(g_updateMapWalls, self);
    }

    memcpy(last, &areas[2], sizeof(last));
    if ((count == 2 || count == 4) && g_extraOn) FillView(first, areas, count, view, halfWidth, halfHeight);
}

static void (*g_placeMaps)(void* self, const MethodInfo* method);

static void PlaceMapsHook(void* self, const MethodInfo* method)
{
    g_placeMaps(self, method);
    PlaceCopies(self);
}

static void (*g_moveRoad)(void* self, float speed, const MethodInfo* method);

// The driving stages scroll their map after it has been placed.
static void MoveRoadHook(void* self, float speed, const MethodInfo* method)
{
    g_moveRoad(self, speed, method);
    PlaceCopies(self);
}

static void InstallMaps()
{
    g_maps = FieldOffset("VampireSurvivors.Objects", "TilingTileset", "_maps");
    g_mapAreas = FieldOffset("VampireSurvivors.Objects", "TilingTileset", "_bounds");
    g_updateMapWalls = FindMethod("VampireSurvivors.Objects", "TilingTileset", "UpdatePhaserTilemapBounds", 0);
    g_getWorldPosition = FindMethod("UnityEngine", "Transform", "get_position", 0);
    g_setWorldPosition = FindMethod("UnityEngine", "Transform", "set_position", 1);
    g_tilemapType = TypeOf("UnityEngine.Tilemaps", "Tilemap");
    g_getTile = FindMethod("UnityEngine.Tilemaps", "Tilemap", "GetTileAsset", 1);
    g_setTile = FindMethod("UnityEngine.Tilemaps", "Tilemap", "SetTileAsset", 2);
    g_getTileTurn = FindMethod("UnityEngine.Tilemaps", "Tilemap", "GetTransformMatrix", 1);
    g_setTileTurn = FindMethod("UnityEngine.Tilemaps", "Tilemap", "SetTransformMatrix", 2);
    g_columnsOn = g_getName != nullptr && g_childCount != nullptr && g_getChild != nullptr && g_getComponent != nullptr && g_tilemapType != nullptr
        && g_getTile != nullptr && g_setTile != nullptr && g_getTileTurn != nullptr && g_setTileTurn != nullptr;
    Log("Gallo Tower columns: %s.", g_columnsOn ? "tile functions found" : "a tile function is missing, so they are left alone");

    g_objectClass = FindClass("UnityEngine", "GameObject");
    g_wallsType = TypeOf("", "PhaserTilemap");
    g_wallBoxesType = TypeOf("", "PhaserTilemapBoundingBoxes");
    g_newObject = FindMethod("UnityEngine", "GameObject", ".ctor", 0);
    g_objectTransform = FindMethod("UnityEngine", "GameObject", "get_transform", 0);
    g_componentObject = FindMethod("UnityEngine", "Component", "get_gameObject", 0);
    g_partsBelow = FindMethodTaking("UnityEngine", "GameObject", "GetComponentsInChildren", 2, 0, "System.Type");
    g_destroyNow = FindMethod("UnityEngine", "Object", "DestroyImmediate", 1);
    g_getParent = FindMethod("UnityEngine", "Transform", "get_parent", 0);
    g_setParent = FindMethod("UnityEngine", "Transform", "SetParent", 1);
    g_getLayerTint = FindMethod("UnityEngine.Tilemaps", "Tilemap", "get_color", 0);
    g_setLayerTint = FindMethod("UnityEngine.Tilemaps", "Tilemap", "set_color", 1);
    g_extraOn = g_objectClass != nullptr && g_wallsType != nullptr && g_wallBoxesType != nullptr && g_tilemapType != nullptr && g_newObject != nullptr
        && g_objectTransform != nullptr && g_componentObject != nullptr && g_partsBelow != nullptr && g_destroyNow != nullptr && g_getParent != nullptr
        && g_setParent != nullptr && g_getLayerTint != nullptr && g_setLayerTint != nullptr && g_instantiate != nullptr && g_setActive != nullptr;
    Log("Extra map copies: %s.", g_extraOn ? "everything needed was found" : "something needed is missing, so only the game's own copies are used");
    InstallFeature("Repeating stage maps", {
        Require("the map copies", g_maps > 0 && g_mapAreas > 0 && g_updateMapWalls != nullptr),
        Require("the camera", g_getTransform != nullptr && g_mainCamera != nullptr && g_cameraSize != nullptr && g_getWorldPosition != nullptr && g_setWorldPosition != nullptr),
        Detour(At("TilingTileset.ProcessTiling", FindMethod("VampireSurvivors.Objects", "TilingTileset", "ProcessTiling", 0)), &PlaceMapsHook, &g_placeMaps),
    });
    InstallFeature("Driving stage maps", {
        Detour(At("TilingTileset.MoveTilesetForHorizontalRoad", FindMethod("VampireSurvivors.Objects", "TilingTileset", "MoveTilesetForHorizontalRoad", 1)), &MoveRoadHook, &g_moveRoad),
    });
}

// ---- Startup screens ----

static FieldInfo* g_warningShown;
static const MethodInfo* g_leaveLanding;
static const MethodInfo* g_setAnimatorSpeed;
static const MethodInfo* g_playAnimation;
static const MethodInfo* g_titleProceed;
static const MethodInfo* g_titleComplete;
static int g_titleAnimatorOffset;

static void (*g_warningEnter)(void* self, const MethodInfo* method);

// The game goes straight past its photosensitivity warning once it has been shown.
static void WarningEnterHook(void* self, const MethodInfo* method)
{
    bool shown = true;
    il2cpp_field_static_set_value(g_warningShown, &shown);
    Log("Startup: warning screen skipped.");
    g_warningEnter(self, method);
}

static void (*g_landingUpdate)(void* self, const MethodInfo* method);

// "Press any key" does nothing but wait for a key and then call this.
static void LandingUpdateHook(void* self, const MethodInfo* method)
{
    static void* left;
    if (left != self)
    {
        left = self;
        Log("Startup: press any key screen skipped.");
        Call(g_leaveLanding, self);
        return;
    }

    g_landingUpdate(self, method);
}

static void* g_titlePage;
static int g_titleFrames;

static void (*g_titleSound)(void* self, const MethodInfo* method);

// The title zooms in for nearly two seconds before the menu opens. This is called as the zoom starts, so the
// animation is moved to its end and held there. Speeding it up instead can leave the artwork zoomed in: the
// animation's last step switches it off before that frame is drawn.
static void TitleSoundHook(void* self, const MethodInfo* method)
{
    g_titleSound(self, method);
    static bool done;
    void* animator = Field<void*>(self, g_titleAnimatorOffset);
    if (done || !Exists(animator)) return;
    done = true;
    float speed = 0;
    int layer = 0;
    float end = 0.99f;
    Call(g_setAnimatorSpeed, animator, &speed);
    Call(g_playAnimation, animator, il2cpp_string_new("AwakeAnim"), &layer, &end);
    g_titlePage = self;
    g_titleFrames = 0;
}

// Once the end of the zoom has been drawn, does what the animation does when it finishes.
static void FinishTitle()
{
    if (g_titlePage == nullptr || ++g_titleFrames < 3) return;
    void* page = g_titlePage;
    g_titlePage = nullptr;
    if (!Exists(page)) return;

    float speed = 1;
    Call(g_setAnimatorSpeed, Field<void*>(page, g_titleAnimatorOffset), &speed);
    Call(g_titleProceed, page);
    Call(g_titleComplete, page);
    Log("Startup: title zoom skipped.");
}

static void InstallIntroSkip()
{
    Il2CppClass* warning = FindClass("VampireSurvivors", "AppWarningState");
    g_warningShown = warning != nullptr ? il2cpp_class_get_field_from_name(warning, "HasShown") : nullptr;
    g_leaveLanding = FindMethod("VampireSurvivors.UI", "LandingScreenPage", "MoveToNextView", 0);
    g_setAnimatorSpeed = FindMethod("UnityEngine", "Animator", "set_speed", 1);
    g_playAnimation = FindMethodTaking("UnityEngine", "Animator", "Play", 3, 0, "System.String");
    g_titleProceed = FindMethod("VampireSurvivors.UI", "BackgroundPage", "ProceedToNextPage", 0);
    g_titleComplete = FindMethod("VampireSurvivors.UI", "BackgroundPage", "CompleteIntroAnimation", 0);
    g_titleAnimatorOffset = FieldOffset("VampireSurvivors.UI", "BackgroundPage", "_Animator");

    InstallFeature("Warning screen skip", {
        Require("AppWarningState.HasShown", g_warningShown != nullptr),
        Detour(At("AppWarningState.OnEnter", FindMethod("VampireSurvivors", "AppWarningState", "OnEnter", 0)), &WarningEnterHook, &g_warningEnter),
    });
    InstallFeature("Press any key skip", {
        Require("LandingScreenPage.MoveToNextView", g_leaveLanding != nullptr),
        Detour(At("LandingScreenPage.Update", FindMethod("VampireSurvivors.UI", "LandingScreenPage", "Update", 0)), &LandingUpdateHook, &g_landingUpdate),
    });
    InstallFeature("Title zoom skip", {
        Require("the title animation", g_setAnimatorSpeed != nullptr && g_playAnimation != nullptr && g_titleProceed != nullptr && g_titleComplete != nullptr && g_titleAnimatorOffset >= 0),
        Detour(At("BackgroundPage.PlayIntroSound", FindMethod("VampireSurvivors.UI", "BackgroundPage", "PlayIntroSound", 0)), &TitleSoundHook, &g_titleSound),
    });
}

// ---- Every frame ----

static const MethodInfo* g_width;
static const MethodInfo* g_height;
static const MethodInfo* g_windowMode;
static const MethodInfo* g_activeScene;
static const MethodInfo* g_sceneName;

static int EngineNumber(const MethodInfo* method)
{
    return ((int (*)(const MethodInfo*))method->code)(method);
}

static void CheckScreen()
{
    static int lastMode = -1;
    int width = EngineNumber(g_width);
    int height = EngineNumber(g_height);
    int mode = g_windowMode != nullptr ? EngineNumber(g_windowMode) : -1;
    if (width <= 0 || height <= 0 || (width == g_screenWidth && height == g_screenHeight && mode == lastMode)) return;

    lastMode = mode;
    g_screenWidth = width;
    g_screenHeight = height;
    g_shape = (float)width / height;
    g_wide = g_shape > GameShape + 0.001f;
    Log("Screen: %dx%d %s, %.3f:1. %s", width, height, ModeName(mode), g_shape,
        g_wide ? "Wider than 16:10, so menus, HUD and play area are fitted to it." : "Not wider than 16:10, so the game's own layout is used.");
    FitAll();
    // The game's camera takes a moment to settle after a resize.
    g_playRefreshAt = GetTickCount64() + 700;
}

static void LogScene()
{
    static char last[64];
    Il2CppObject* scene = Call(g_activeScene, nullptr);
    if (scene == nullptr) return;
    char name[64];
    TextOf(Call(g_sceneName, (char*)scene + 0x10), name, sizeof(name));
    if (strcmp(name, last) == 0) return;
    strcpy_s(last, name);
    Log("Scene: %s", name);
}

static void ApplySettings()
{
    ReadSettings();
    if (g_setFrameRate != nullptr)
    {
        SetFrameRateHook(g_gameFrameRate);
    }

    FitAll();
    g_playRefreshAt = GetTickCount64();
}

static void CheckPlayKey()
{
    static bool wasDown;
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    bool pressed = down && !wasDown;
    wasDown = down;
    if (!pressed) return;

    Log("F9 pressed.");
    WritePrivateProfileStringA(GameplaySection, "ExpandSpawnZone", g_settings.widePlay ? "0" : "1", g_iniPath);
    SettingsSaved();
    ApplySettings();
}

static void LogVersions()
{
    char game[64];
    char unity[64];
    TextOf(Call(FindMethod("UnityEngine", "Application", "get_version", 0), nullptr), game, sizeof(game));
    TextOf(Call(FindMethod("UnityEngine", "Application", "get_unityVersion", 0), nullptr), unity, sizeof(unity));
    Log("Game version %s, Unity %s", game, unity);
}

static void (*g_frame)(const MethodInfo* method);

static void FrameHook(const MethodInfo* method)
{
    static int frames;
    if (frames++ == 0)
    {
        LogVersions();
        if (!g_engineOn)
        {
            InstallEngine();
        }

        if (g_setFrameRate != nullptr)
        {
            SetFrameRateHook(g_gameFrameRate);
        }
    }

    CheckScreen();
    FinishTitle();

    // The game leaves its maps alone while a run is stopped, but the window can still be resized then.
    if (!g_mapsPlaced && Exists(g_stageMaps)) PlaceCopies(g_stageMaps);
    g_mapsPlaced = false;

    // Pages come and go with each scene, so they are looked at twice a second at 60 fps.
    if (frames % 30 == 0)
    {
        LogScene();
        if (SettingsSaved())
        {
            Log("Settings file saved, reading it again.");
            ApplySettings();
        }
        else
        {
            FitAll();
        }
    }

    if (g_playOn)
    {
        CheckPlayKey();
        if (g_playRefreshAt != 0 && GetTickCount64() >= g_playRefreshAt)
        {
            g_playRefreshAt = 0;
            RefreshPlayArea();
        }
    }

    g_frame(method);
}

// ---- Start-up ----

typedef int (*InitFn)(const char* domainName);
static InitFn g_il2cppInit;

// Runs once the game's code is loaded and before any of it has run.
static int InitHook(const char* domainName)
{
    int result = g_il2cppInit(domainName);
    g_base = (BYTE*)GetModuleHandleA(nullptr);
    LogGameAndSystem();
    LogWhatIsLoaded();
    monitor.start(monitorModule, L"UnityWndClass", Log);
    SettingsSaved();
    ReadSettings();

    g_base = (BYTE*)g_gameAssembly;
    if (!LoadApi()) return result;

    g_width = FindMethod("UnityEngine", "Screen", "get_width", 0);
    g_height = FindMethod("UnityEngine", "Screen", "get_height", 0);
    g_windowMode = FindMethod("UnityEngine", "Screen", "get_fullScreenMode", 0);
    g_activeScene = FindMethod("UnityEngine.SceneManagement", "SceneManager", "GetActiveScene", 0);
    g_sceneName = FindMethod("UnityEngine.SceneManagement", "Scene", "get_name", 0);
    g_findAllOfType = FindMethod("UnityEngine", "Object", "FindObjectsByType", 3);
    if (!InstallFeature("Frame check", {
        Require("Screen.width and Screen.height", g_width != nullptr && g_height != nullptr),
        Detour(At("Canvas.SendWillRenderCanvases", FindMethod("UnityEngine", "Canvas", "SendWillRenderCanvases", 0)), &FrameHook, &g_frame),
    }))
    {
        return result;
    }

    g_mainDisplay = FindMethod("UnityEngine", "Display", "get_main", 0);
    g_monitorWidth = FindMethod("UnityEngine", "Display", "get_systemWidth", 0);
    g_monitorHeight = FindMethod("UnityEngine", "Display", "get_systemHeight", 0);
    g_resolutionClass = FindClass("UnityEngine", "Resolution");
    InstallFeature("Monitor size in the resolution list", {
        Require("the monitor's size", g_mainDisplay != nullptr && g_monitorWidth != nullptr && g_monitorHeight != nullptr && g_resolutionClass != nullptr),
        Detour(At("Screen.resolutions", FindMethod("UnityEngine", "Screen", "get_resolutions", 0)), &ResolutionsHook, &g_getResolutions),
    });

    InstallEngine();
    InstallLayout();
    InstallPlayArea();
    InstallMaps();
    InstallIntroSkip();
    return result;
}

static void HookInit(HMODULE gameAssembly)
{
    g_gameAssembly = gameAssembly;
    g_base = (BYTE*)gameAssembly;
    Hook(At("il2cpp_init", (void*)GetProcAddress(gameAssembly, "il2cpp_init")), &InitHook, &g_il2cppInit);
}

struct DllLoaded
{
    ULONG flags;
    const UNICODE_STRING* fullName;
    const UNICODE_STRING* baseName;
    void* base;
    ULONG size;
};

static void CALLBACK OnDllLoaded(ULONG reason, const DllLoaded* data, void*)
{
    if (reason == 1 && g_gameAssembly == nullptr && _wcsnicmp(data->baseName->Buffer, L"GameAssembly.dll", data->baseName->Length / sizeof(wchar_t)) == 0)
    {
        HookInit((HMODULE)data->base);
    }
}

static void Install(HMODULE self)
{
    if (!StartLog(self)) return;
    monitorModule = self;
    Log("Vampire Survivors Ultrawide 0.2.6 " __DATE__ " " __TIME__);
    GetModuleFileNameA(self, g_iniPath, MAX_PATH);
    strcpy_s(strrchr(g_iniPath, '\\') + 1, 40, "VampireSurvivors.Ultrawide.ini");

    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("MinHook failed: %s. Nothing in the game was changed.", MH_StatusToString(status));
        return;
    }

    HMODULE gameAssembly = GetModuleHandleA("GameAssembly.dll");
    if (gameAssembly != nullptr)
    {
        HookInit(gameAssembly);
        return;
    }

    // The game's code is not loaded yet, so ask Windows to say when it is.
    typedef NTSTATUS(NTAPI* RegisterFn)(ULONG flags, void* callback, void* context, void** cookie);
    RegisterFn registerNotification = (RegisterFn)GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification");
    void* cookie = nullptr;
    if (registerNotification == nullptr || registerNotification(0, (void*)&OnDllLoaded, nullptr, &cookie) != 0)
    {
        Log("Could not wait for the game's code. Nothing in the game was changed.");
        return;
    }

    Log("Waiting for the game's code.");
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && !reserved) monitor.stop();
    if (reason == DLL_PROCESS_ATTACH)
    {
        // Unity's crash handler sits in the same folder and loads this too.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(FileName(exe), "VampireSurvivors.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
