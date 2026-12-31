#pragma once
#include "LevelEnds.h"

// A level's scenery stops a little way past the edges of a 16:9 screen. Past that point every piece
// of it is drawn a second time, turned over at a fixed line in the level and at its own depth, so
// the street carries on. People, items, shadows and the HUD are drawn elsewhere and are left alone.

static Target PieceDraw{ "scenery piece",
    "55 41 57 41 56 57 56 53 48 81 EC 68 02 00 00 0F 29 B4 24 50 02 00 00" };
static Target PieceDone{ "end of a scenery piece",
    "44 0F 28 A4 24 F0 01 00 00 44 0F 28 AC 24 E0 01 00 00 48 8D 65 D8 5B 5E 5F 41 5E 41 5F 5D C3" };
static Target MovingPieceDraw{ "animated scenery piece",
    "55 41 57 41 56 57 56 53 48 81 EC A8 01 00 00 0F 29 B4 24 90 01 00 00 0F 29 BC 24 80 01 00 00 44 0F 29 84 24 70 01 00 00 48 8D AC 24 D0 01 00 00 48 8B F1" };
static Target MovingPieceDone{ "end of an animated scenery piece",
    "0F 28 B4 24 90 01 00 00 0F 28 BC 24 80 01 00 00 44 0F 28 84 24 70 01 00 00 48 8D 65 D8 5B 5E 5F 41 5E 41 5F 5D C3" };
static Target DrawerCall{ "level drawing state",
    "E8 ? ? ? ? 48 8B D8 48 8B 53 08 8B 92 E0 01 00 00 8B 8D" };
static Target SceneryName{ "scenery of the level",
    "48 8D B0 F0 00 00 00 48 8B CE 48 8D 15 ? ? ? ? E8 ? ? ? ? 48 8B 46 08 48 83 C4 20 5E C3" };

// Shader values as the graphics library keeps them.
struct ShaderValue
{
    const char* name;
    const char* meaning;
    int kind, type, rows, columns, elements, members;
    void* memberList;
    int count;
    float* values;
};
struct ShaderParameter { ShaderValue value; int notes; void* noteList; };
struct ShaderData { int errors; void* errorList; int count; ShaderParameter* parameters; };
struct RasterState { int fill, cull; float bias, slope; unsigned char clip, multisample; };

typedef void (*NewShaderFn)(void*, void*, unsigned, void**, ShaderData**);
typedef void (*CopyShaderFn)(void*, void*, void**, ShaderData**);
typedef void (*DropShaderFn)(void*, void*);
typedef void (*ApplyShaderFn)(void*, void*, unsigned, void*);
typedef void (*SetRasterFn)(void*, RasterState*);
typedef void (*DrawPlainFn)(void*, int, int, int);

static NewShaderFn g_newShader;
static CopyShaderFn g_copyShader;
static DropShaderFn g_dropShader;
static ApplyShaderFn g_applyShader;
static SetRasterFn g_setRaster;
static DrawPlainFn g_drawPlain;

static std::unordered_map<void*, float*> g_shaderMatrix;    // where each shader keeps WorldViewProj
static SRWLOCK g_shaderLock = SRWLOCK_INIT;
static void* g_shader;
static unsigned g_shaderPass;
static void* g_shaderChanges;
static RasterState g_raster;

// What a 16:9 screen shows at the depth the fighters walk at, and how far away that is.
static const float ViewWidth = 19.2f, ViewHeight = 10.8f, ViewDistance = 13.037f;

static BYTE*** g_drawer;            // the static that leads to the object drawing the level
static const LevelEnd* g_level;
static bool g_scenery;
static float g_lines[2][2];         // left, right and bottom, top on screen, before dividing by depth
static float g_farther[2];          // how much further out they are for each unit of depth

static void RememberShader(void* shader, ShaderData* data)
{
    if (!shader || !data || data->count < 1 || data->count > 200) return;
    for (int i = 0; i < data->count; i++)
    {
        const ShaderValue& value = data->parameters[i].value;
        if (value.name && !strcmp(value.name, "WorldViewProj") && value.rows == 4 && value.columns == 4 && value.values)
        {
            AcquireSRWLockExclusive(&g_shaderLock);
            g_shaderMatrix[shader] = value.values;
            ReleaseSRWLockExclusive(&g_shaderLock);
        }
    }
}

static void NewShader(void* device, void* code, unsigned length, void** shader, ShaderData** data)
{
    g_newShader(device, code, length, shader, data);
    if (shader && data) RememberShader(*shader, *data);
}

static void CopyShader(void* device, void* from, void** shader, ShaderData** data)
{
    g_copyShader(device, from, shader, data);
    if (shader && data) RememberShader(*shader, *data);
}

static void DropShader(void* device, void* shader)
{
    AcquireSRWLockExclusive(&g_shaderLock);
    g_shaderMatrix.erase(shader);
    ReleaseSRWLockExclusive(&g_shaderLock);
    if (g_shader == shader) g_shader = nullptr;
    g_dropShader(device, shader);
}

static void ApplyShader(void* device, void* shader, unsigned pass, void* changes)
{
    g_shader = shader;
    g_shaderPass = pass;
    g_shaderChanges = changes;
    g_applyShader(device, shader, pass, changes);
}

static void SetRaster(void* device, RasterState* state)
{
    if (state) g_raster = *state;
    g_setRaster(device, state);
}

static void OnSceneryName(safetyhook::Context& ctx)
{
    BYTE* text = *(BYTE**)ctx.rsi;
    if (!text) return;
    int length = *(int*)(text + 8);
    const wchar_t* name = (const wchar_t*)(text + 12);
    static wchar_t last[160];
    if (length <= 0 || length >= 160 || (!last[length] && !wmemcmp(last, name, length))) return;
    wmemcpy(last, name, length);
    last[length] = 0;
    char plain[160];
    for (int i = 0; i <= length; i++) plain[i] = (char)last[i];
    g_level = nullptr;
    for (const LevelEnd& level : LevelEnds)
    {
        if (!strcmp(level.scenery, plain)) g_level = &level;
    }
    if (g_level) Log("Level scenery \"%s\" carried on past %.1f left, %.1f right, %.1f below and %.1f above", plain, g_level->left, g_level->right, g_level->bottom, g_level->top);
    else Log("Level scenery \"%s\" has no known ends, left alone", plain);
}

static void OnPieceDraw(safetyhook::Context&)
{
    g_scenery = false;
    if (!g_level || (g_target.w <= g_area.w + 1.5f && g_target.h <= g_area.h + 1.5f)) return;
    BYTE* drawer = *(BYTE**)(**g_drawer + 8);
    if (!drawer) return;
    // The camera looks straight ahead, so only scale and offset matter.
    const float* view = (const float*)(drawer + 416);
    if (fabsf(view[4]) > 0.001f || fabsf(view[8]) > 0.001f || fabsf(view[1]) > 0.001f || fabsf(view[9]) > 0.001f)
    {
        static bool logged;
        if (!logged) Log("The camera is turned (%.3f, %.3f, %.3f, %.3f), scenery left alone", view[4], view[8], view[1], view[9]);
        logged = true;
        return;
    }
    g_lines[0][0] = g_level->left * view[0] + view[12];
    g_lines[0][1] = g_level->right * view[0] + view[12];
    g_lines[1][0] = g_level->bottom * view[5] + view[13];
    g_lines[1][1] = g_level->top * view[5] + view[13];
    // A 16:9 camera stopped at the end of the level sees further to the side in the distance. The
    // lines move out by the same amount, so nothing changes inside the original picture.
    g_farther[0] = ViewWidth / 2.0f * view[0] / ViewDistance;
    g_farther[1] = ViewHeight / 2.0f * view[5] / ViewDistance;
    g_scenery = true;
}

static void OnPieceDone(safetyhook::Context&) { g_scenery = false; }

static void DrawPlain(void* device, int type, int start, int count)
{
    float* matrix = nullptr;
    if (g_scenery && g_shader)
    {
        AcquireSRWLockShared(&g_shaderLock);
        auto known = g_shaderMatrix.find(g_shader);
        if (known != g_shaderMatrix.end()) matrix = known->second;
        ReleaseSRWLockShared(&g_shaderLock);
    }
    if (!matrix || matrix[15] < 0.01f || g_view.w <= 0)
    {
        g_drawPlain(device, type, start, count);
        return;
    }

    // Each piece is flat, so a line in the level is one column or row of the screen at that
    // piece's depth. The lines cut the screen into a middle and the parts to turn over.
    int x = g_view.x, y = g_view.y, w = g_view.w, h = g_view.h;
    float depth = matrix[15], extra = depth - ViewDistance, lines[2][2];
    for (int i = 0; i < 4; i++) lines[i / 2][i % 2] = g_lines[i / 2][i % 2] + (i % 2 ? extra : -extra) * g_farther[i / 2];
    auto across = [&](float line) { return min(max(x + (int)lroundf((line / depth * 0.5f + 0.5f) * w), x), x + w); };
    auto down = [&](float line) { return min(max(y + (int)lroundf((0.5f - line / depth * 0.5f) * h), y), y + h); };
    int columns[4] = { x, across(lines[0][0]), across(lines[0][1]), x + w };
    int rows[4] = { y, down(lines[1][1]), down(lines[1][0]), y + h };
    bool whole = columns[1] == x && columns[2] == x + w && rows[1] == y && rows[2] == y + h;
    if (whole || g_raster.clip || columns[1] >= columns[2] || rows[1] >= rows[2])
    {
        g_drawPlain(device, type, start, count);
        return;
    }

    float own[8];
    memcpy(own, matrix, sizeof(own));
    for (int row = 0; row < 3; row++)
    {
        for (int column = 0; column < 3; column++)
        {
            RECT part{ columns[column], rows[row], columns[column + 1] - columns[column], rows[row + 1] - rows[row] };
            if (part.right <= 0 || part.bottom <= 0) continue;
            memcpy(matrix, own, sizeof(own));
            if (column != 1)
            {
                for (int i = 0; i < 4; i++) matrix[i] = -own[i];
                matrix[3] += 2.0f * lines[0][column / 2];
            }
            if (row != 1)
            {
                for (int i = 4; i < 8; i++) matrix[i] = -own[i];
                matrix[7] += 2.0f * lines[1][row ? 0 : 1];
            }
            // Turned over once, a piece shows its back, so the hidden side has to change too.
            RasterState cut = g_raster;
            cut.clip = 1;
            if ((column != 1) != (row != 1) && cut.cull) cut.cull = 3 - cut.cull;
            g_setRaster(device, &cut);
            g_setClip(device, &part);
            g_applyShader(device, g_shader, g_shaderPass, g_shaderChanges);
            g_drawPlain(device, type, start, count);
        }
    }
    memcpy(matrix, own, sizeof(own));
    g_applyShader(device, g_shader, g_shaderPass, g_shaderChanges);
    g_setRaster(device, &g_raster);
    g_setClip(device, &g_clip);

    static const LevelEnd* logged;
    if (logged != g_level)
    {
        logged = g_level;
        Log("End of the level in view, scenery turned over outside columns %d to %d and rows %d to %d of the %dx%d picture",
            columns[1], columns[2], rows[1], rows[2], w, h);
    }
}

static NativeMidHook g_pieceDraw, g_pieceDone, g_movingDraw, g_movingDone, g_sceneryName;

static void InstallScenery()
{
    // The call goes to a small getter that starts by loading the address of the static.
    if (Found(DrawerCall))
    {
        BYTE* getter = DrawerCall.at + 5 + *(int*)(DrawerCall.at + 1);
        static const BYTE start[] = { 0x48, 0x8D, 0x05 };
        static const BYTE loads[] = { 0x48, 0x8B, 0x00, 0x48, 0x8B, 0x00 };
        if (!memcmp(getter, start, 3) && !memcmp(getter + 7, loads, 6)) g_drawer = (BYTE***)(getter + 7 + *(int*)(getter + 3));
    }
    HMODULE library = GetModuleHandleA("FNA3D.dll");
    Target made{ "FNA3D_CreateEffect" }, copied{ "FNA3D_CloneEffect" }, dropped{ "FNA3D_AddDisposeEffect" },
        applied{ "FNA3D_ApplyEffect" }, raster{ "FNA3D_ApplyRasterizerState" },
        draw{ "FNA3D_DrawPrimitives" };
    for (Target* target : { &made, &copied, &dropped, &applied, &raster, &draw })
    {
        target->at = library ? (BYTE*)GetProcAddress(library, target->name) : nullptr;
        target->matches = target->at ? 1 : 0;
    }
    NativeMidChange name{ g_sceneryName, SceneryName, 7, OnSceneryName };
    NativeMidChange piece{ g_pieceDraw, PieceDraw, 0, OnPieceDraw }, done{ g_pieceDone, PieceDone, 9, OnPieceDone };
    NativeMidChange moving{ g_movingDraw, MovingPieceDraw, 0, OnPieceDraw }, stopped{ g_movingDone, MovingPieceDone, 16, OnPieceDone };
    InstallFeature("Scenery past the ends of a level", {
        Require("level drawing state", g_drawer != nullptr), Require("menu clip", g_setClip != nullptr),
        Require("drawing area", g_viewKnown),
        Detour(made, &NewShader, &g_newShader), Detour(copied, &CopyShader, &g_copyShader),
        Detour(dropped, &DropShader, &g_dropShader), Detour(applied, &ApplyShader, &g_applyShader),
        Detour(raster, &SetRaster, &g_setRaster),
        Detour(draw, &DrawPlain, &g_drawPlain),
        Inside(name), Inside(done), Inside(stopped), piece.Change(), moving.Change() });
}
