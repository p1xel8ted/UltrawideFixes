#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "minhook/include/MinHook.h"
#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"
#include <NativeMidHook.h>

// Hyper Light Drifter ultrawide fix.
// The game is GameMaker compiled to native code. Its scripts, GameMaker's own functions and its
// global variables are all found by name when the game starts, so an update that only moves code
// around does not break this.

#include "Assets.h"
static Assets g_assets;
static char g_iniPath[MAX_PATH];

// One GameMaker value: a number, or a pointer to a string or array, with its kind after it.
struct RValue
{
    union
    {
        double real;
        void* pointer;
    };
    unsigned int flags;
    unsigned int kind;
};

static const unsigned int KindReal = 0;

// A GameMaker function such as window_set_size.
typedef void (*BuiltinFn)(RValue* result, void* self, void* other, int argc, RValue* args);
// An object event such as SCREEN's Create.
typedef void (*EventFn)(void* self, void* other);

struct Section
{
    uint8_t* start;
    size_t size;

    bool Contains(uint64_t address) const { return address >= (uint64_t)start && address < (uint64_t)start + size; }
};

static Section g_text, g_rdata, g_data, g_functions;

static bool ReadSections(uint8_t* base = (uint8_t*)GetModuleHandleA(nullptr))
{
    g_base = base;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    const auto& functions = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    g_text = g_rdata = g_data = g_functions = {};
    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
    {
        Section s = { base + section->VirtualAddress, section->Misc.VirtualSize };
        if (strncmp((char*)section->Name, ".pdata", 8) == 0 &&
            functions.VirtualAddress == section->VirtualAddress && functions.Size <= s.size)
        {
            g_functions = { s.start, functions.Size };
        }
        if (strncmp((char*)section->Name, ".text", 8) == 0 && (section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) g_text = s;
        if (strncmp((char*)section->Name, ".rdata", 8) == 0) g_rdata = s;
        if (strncmp((char*)section->Name, ".data", 8) == 0 && (section->Characteristics & IMAGE_SCN_MEM_WRITE)) g_data = s;
    }

    return g_text.start && g_rdata.start && g_data.start;
}

// Each place the exact text is stored as a whole string.
static int FindStrings(const char* text, uint64_t* found, int max)
{
    size_t length = strlen(text) + 1;
    int count = 0;
    for (uint8_t* p = g_rdata.start + 1; p + length <= g_rdata.start + g_rdata.size && count < max; p++)
    {
        if (p[-1] == 0 && *p == (uint8_t)text[0] && memcmp(p, text, length) == 0)
        {
            found[count++] = (uint64_t)p;
        }
    }

    return count;
}

// The game keeps {name, value} pairs in its data. Finds the pair for this name whose value passes the test.
template <typename Test>
static uint64_t* FindPair(const char* name, Test test, bool unique = true)
{
    uint64_t* match = nullptr;
    uint64_t strings[9];
    int count = FindStrings(name, strings, unique ? 9 : 8);
    if (unique && count == 9) return nullptr;
    for (size_t off = 0; off + 2 * sizeof(uint64_t) <= g_data.size; off += sizeof(uint64_t))
    {
        auto p = (uint64_t*)(g_data.start + off);
        for (int i = 0; i < count; i++)
        {
            if (*p == strings[i] && test(p[1]))
            {
                if (!unique) return p;
                if (match) return nullptr;
                match = p;
            }
        }
    }

    return match;
}

// The compiled code of a script or event, e.g. "gml_Object_SCREEN_Create_0".
static void* FindGml(const char* name)
{
    uint64_t* pair = FindPair(name, [](uint64_t value) { return g_text.Contains(value); });
    if (pair == nullptr) Log("%s not found", name);
    return pair ? (void*)pair[1] : nullptr;
}

// Where the game keeps the id of a global variable. The ids are filled in when the game starts.
static int* FindVariable(const char* name, bool unique = true)
{
    uint64_t* pair = FindPair(name, [](uint64_t value) { return (value >> 32) == 0; }, unique);
    if (pair == nullptr) Log("Variable %s not found", name);
    return pair ? (int*)&pair[1] : nullptr;
}

static int32_t Relative(const uint8_t* p) { int32_t value; memcpy(&value, p, 4); return value; }

// One of GameMaker's own functions. The game hands each one over by name at start-up:
// lea rdx, <function>; ... lea rcx, "<name>"; ... call.
static BuiltinFn FindBuiltin(const char* name)
{
    BuiltinFn found = nullptr;
    uint64_t strings[5];
    int count = FindStrings(name, strings, 5);
    if (count == 5) return nullptr;
    uint8_t* end = g_text.start + g_text.size - 16;
    for (uint8_t* p = g_text.start + 24; p < end; p++)
    {
        if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x0D) continue;
        uint64_t target = (uint64_t)p + 7 + Relative(p + 3);
        bool match = false;
        for (int i = 0; i < count; i++) match |= target == strings[i];
        if (!match) continue;
        for (uint8_t* q = p - 7; q > p - 24; q--)
        {
            if (q[0] == 0x48 && q[1] == 0x8D && q[2] == 0x15)
            {
                uint64_t function = (uint64_t)q + 7 + Relative(q + 3);
                if (!g_text.Contains(function) || found) return nullptr;
                found = (BuiltinFn)function;
                break;
            }
        }
    }

    if (!found) Log("GameMaker function %s not found", name);
    return found;
}

// The object that holds the game's global variables. Compiled code reaches it the same way
// everywhere: mov rcx, [global]; mov edx, [id]; mov rax, [rcx]; call [rax+8].
static void** g_globals;

static bool FindGlobals()
{
    g_globals = nullptr;
    uint8_t* end = g_text.start + g_text.size - 20;
    for (uint8_t* p = g_text.start; p < end; p++)
    {
        if (p[0] == 0x48 && p[1] == 0x8B && p[2] == 0x0D && p[7] == 0x8B && p[8] == 0x15
            && p[13] == 0x48 && p[14] == 0x8B && p[15] == 0x01 && p[16] == 0xFF && p[17] == 0x50 && p[18] == 0x08)
        {
            auto address = (uintptr_t)p + 7 + Relative(p + 3);
            if (address % alignof(void*) || !g_data.Contains(address) || !g_data.Contains(address + 7)) continue;
            if (g_globals && (uintptr_t)g_globals != address) return false;
            g_globals = (void**)address;
        }
    }

    return g_globals != nullptr;
}

static RValue* Global(int* id)
{
    void* globals = g_globals ? *g_globals : nullptr;
    if (globals == nullptr || id == nullptr) return nullptr;
    typedef RValue* (*GetFn)(void* self, int id);
    return (*(GetFn**)globals)[1](globals, *id);
}

static double GlobalReal(int* id)
{
    RValue* value = Global(id);
    return value != nullptr && (value->kind & 0xFFFFFF) == KindReal ? value->real : NAN;
}

#ifdef PROBE
template <typename T>
static bool Hook(void* target, T replacement, T* original)
{
    return target != nullptr && MH_CreateHook(target, (void*)replacement, (void**)original) == MH_OK && MH_EnableHook(target) == MH_OK;
}

#endif

static HWND g_window;

static BOOL CALLBACK FindWindowOfGame(HWND window, LPARAM)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    RECT r{};
    if (process == GetCurrentProcessId() && IsWindowVisible(window) && GetClientRect(window, &r) &&
        r.right >= 320 && r.bottom >= 180 && !(GetWindowLongW(window, GWL_STYLE) & WS_CHILD))
    {
        g_window = window;
        return FALSE;
    }

    return TRUE;
}

static HWND GameWindow()
{
    if (g_window == nullptr || !IsWindow(g_window))
    {
        g_window = nullptr;
        if (FindWindowOfGame(GetActiveWindow(), 0))
            EnumDesktopWindows(GetThreadDesktop(GetCurrentThreadId()), &FindWindowOfGame, 0);
    }

    return g_window;
}

static int* g_vw;
static int* g_vh;
static int g_inMenus;
static int* g_mouseXId;
static int* g_mouseYId;
static int* g_viewWidth;
static int* g_viewHeight;
static int* g_roomHeightId;
static BuiltinFn g_setYport;
static BuiltinFn g_getPortHeight;
static bool g_menuYReady;

struct GameSize { double width, height; };
static constexpr GameSize NativeSize{ 480, 270 };
static GameSize g_expected = NativeSize;
static bool TallerView() { return g_expected.height > NativeSize.height; }

// A script such as HLD_view_set.
typedef RValue* (*ScriptFn)(void* self, void* other, RValue* result, int argc, RValue** args);
// Reads one of GameMaker's own variables, such as room_width.
typedef bool (*ReadBuiltinFn)(void* self, int id, int index, RValue* out);

static ReadBuiltinFn g_readBuiltin;
static int* g_roomId;
static int* g_roomWidthId;

// Found from the code that reads room_width: mov edx, [id]; ... mov r8d, 0x80000000; call <reader>.
static bool FindBuiltinReader()
{
    g_readBuiltin = nullptr;
    uint8_t* end = g_text.start + g_text.size - 44;
    for (uint8_t* p = g_text.start; p < end && g_roomWidthId; p++)
    {
        if (p[0] != 0x8B || p[1] != 0x15 || (uint64_t)p + 6 + Relative(p + 2) != (uint64_t)g_roomWidthId) continue;
        for (uint8_t* q = p + 6; q < p + 32; q++)
        {
            if (q[0] == 0x41 && q[1] == 0xB8 && q[2] == 0 && q[3] == 0 && q[4] == 0 && q[5] == 0x80 && q[6] == 0xE8)
            {
                auto address = (uintptr_t)q + 11 + Relative(q + 7);
                if (!g_text.Contains(address) || (g_readBuiltin && address != (uintptr_t)g_readBuiltin)) return false;
                g_readBuiltin = (ReadBuiltinFn)address;
                break;
            }
        }
    }

    return g_readBuiltin != nullptr;
}

static double BuiltinReal(void* self, int* id)
{
    RValue value = {};
    if (g_readBuiltin == nullptr || id == nullptr) return NAN;
    if (!g_readBuiltin(self, *id, INT_MIN, &value)) return NAN;
    return (value.kind & 0xFFFFFF) == KindReal ? value.real : NAN;
}

static ScriptFn g_viewSet;
static int *g_levelWidth, *g_levelHeight;

// LevelLoad replaces the runner's placeholder bounds with the actual map size.
// For example, the central town is 1456 wide in a 1024-wide GameMaker room.
static double LevelExtent(void* self, int* level, int* room)
{
    double value = GlobalReal(level);
    if (value > 0 && std::isfinite(value)) return value;
    return BuiltinReal(self, room);
}
static bool g_inVideo;

// Leave the game's vertical clamp alone in levels that are taller than the view.
static double ShortRoomY(void* self, double height)
{
    double room = LevelExtent(self, g_levelHeight, g_roomHeightId);
    return room > 0 && room < height ? std::floor((room - height) / 2) : NAN;
}

// The game keeps the camera inside the room, which pins a room narrower than the view to one
// side. Those rooms (logos, title, cutscenes) get the camera centred on them.
static RValue* CentredViewSet(void* self, void* other, RValue* result, int argc, RValue** args)
{
    if (argc != 3 || !args || !args[0] || !args[1] || !args[2] || ((args[0]->kind & 0xFFFFFF) != 7 && (args[0]->kind & 0xFFFFFF) != 10) ||
        (args[1]->kind & 0xFFFFFF) != KindReal || args[1]->real != 0 ||
        (args[2]->kind & 0xFFFFFF) != KindReal || !std::isfinite(args[2]->real))
        return g_viewSet(self, other, result, argc, args);
    int property;
    memcpy(&property, &args[0]->real, sizeof(property));
    if (property == 1 && TallerView())
    {
        RValue y = { ShortRoomY(self, GlobalReal(g_viewHeight)) };
        if (std::isfinite(y.real))
        {
            RValue* centred[] = { args[0], args[1], &y };
            return g_viewSet(self, other, result, 3, centred);
        }
    }
    if (property == 0)
    {
        double roomWidth = LevelExtent(self, g_levelWidth, g_roomWidthId);
        double viewWidth = GlobalReal(g_viewWidth);
        if (roomWidth > 0 && roomWidth < viewWidth && std::isfinite(viewWidth))
        {
            RValue x = { std::floor((roomWidth - viewWidth) / 2) };
            RValue* centred[3] = { args[0], args[1], &x };
            return g_viewSet(self, other, result, 3, centred);
        }
    }

    // Keep the whole view while the intro video is drawn at its original aspect.
    if (g_inVideo && (property == 2 || (property == 3 && TallerView())))
    {
        double dimension = GlobalReal(property == 2 ? g_vw : g_vh);
        if (dimension > (property == 2 ? 480.0 : 270.0))
        {
            RValue value = { dimension };
            RValue* wide[3] = { args[0], args[1], &value };
            return g_viewSet(self, other, result, 3, wide);
        }
    }

    return g_viewSet(self, other, result, argc, args);
}

static ScriptFn g_videoDraw;

static RValue* VideoDrawHook(void* self, void* other, RValue* result, int argc, RValue** args)
{
    g_inVideo = true;
    RValue* value = g_videoDraw(self, other, result, argc, args);
    g_inVideo = false;
    return value;
}

static BuiltinFn g_drawSurfaceStretched;

#ifdef PROBE
static void LogDraw(const char* name, void* self, void* other, int argc, RValue* args);
#endif

// Center the video at its original aspect on either axis.
static void DrawSurfaceStretchedHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
#ifdef PROBE
    LogDraw("draw_surface_stretched", self, other, argc, args);
#endif
    if (g_inVideo && argc == 5)
    {
        int axis = TallerView() ? 2 : 1;
        double extent = GlobalReal(TallerView() ? g_vh : g_vw);
        double native = TallerView() ? 270 : 480;
        if (extent > native && (args[axis].kind & 0xFFFFFF) == KindReal && (args[axis+2].kind & 0xFFFFFF) == KindReal)
        {
            RValue centred[5] = { args[0], args[1], args[2], args[3], args[4] };
            centred[axis].real = std::floor((extent - native) / 2);
            centred[axis+2].real = native;
            g_drawSurfaceStretched(result, self, other, 5, centred);
            return;
        }
    }

    g_drawSurfaceStretched(result, self, other, argc, args);
}

static BuiltinFn g_setXport;
static EventFn g_screenEndStep;

#ifdef PROBE
#include "probe.inl"
#endif

// Keep the original 480x270 menus centered inside the enlarged picture.
static BuiltinFn g_matrixBuild;
static BuiltinFn g_matrixSet;
static EventFn g_menusDraw;
static EventFn g_menusEndStep;
// The game clears away arrays nothing of its own points at, so a new one is made each time.
static void MoveDrawing(void* self, void* other, double x, double y)
{
    RValue matrix = {};
    RValue args[9] = {};
    args[0].real = x;
    args[1].real = y;
    args[6].real = args[7].real = args[8].real = 1;
    g_matrixBuild(&matrix, self, other, 9, args);

    RValue result = {};
    RValue world[2] = {};
    world[0].real = 2;
    world[1] = matrix;
    g_matrixSet(&result, self, other, 2, world);
}

static NativeDisplay::Mapping MenuLayout(double width, double height)
{
    NativeDisplay::Rect canvas{ 0, 0, 480, 270 };
    if (!std::isfinite(width) || width < 480) width = 480;
    if (!std::isfinite(height) || height < 270) height = 270;
    return { canvas, { std::floor((width - 480) / 2), std::floor((height - 270) / 2), 480, 270 } };
}

static double MenuShift() { return MenuLayout(GlobalReal(g_vw), 270).pixels.x; }
static double MenuShiftY() { return g_menuYReady ? MenuLayout(480, g_expected.height).pixels.y : 0; }

#ifdef PROBE
// A few lines every 5 seconds.
static bool ProbeMenuLog()
{
    static ULONGLONG next;
    static int left;
    ULONGLONG now = GetTickCount64();
    if (now > next)
    {
        next = now + 5000;
        left = 14;
    }

    return left-- > 0;
}
#endif

// The menus dim the game behind them with a box as wide as the old 480 picture. A box that
// reaches both of its edges is stretched to the edges of the wide one.
typedef void (*DrawRectangleFn)(float x1, float y1, float x2, float y2, bool outline);
static DrawRectangleFn g_drawRectangle;

static void MenuRectangleHook(float x1, float y1, float x2, float y2, bool outline)
{
    double across = g_inMenus == 1 ? MenuShift() : 0;
#ifdef PROBE
    if (g_inMenus == 1 && ProbeMenuLog()) Log("menu rectangle %g,%g to %g,%g outline %d", x1, y1, x2, y2, outline);
#endif
    if (across > 0 && x1 <= 0 && x2 >= 479)
    {
        x1 -= (float)across;
        x2 += (float)(GlobalReal(g_vw) - 480 - across);
    }
    if (g_inMenus == 1 && TallerView() && y1 <= 0 && y2 >= 269 && x1 <= 0 && x2 >= 479)
    {
        y1 -= (float)MenuShiftY();
        y2 += (float)(g_expected.height - NativeSize.height - MenuShiftY());
    }

    g_drawRectangle(x1, y1, x2, y2, outline);
}

// The menus darken the game behind them with a sprite 480 wide. It is stretched to cover
// the whole wide picture.
typedef void (*DrawSpriteExtFn)(void* self, int sprite, float image, float x, float y, float xscale, float yscale, float angle, int colour, float alpha);
typedef void (*DrawSpriteFn)(void* self, int sprite, float image, float x, float y);
static DrawSpriteExtFn g_drawSpriteExtDirect;
static DrawSpriteFn g_drawSpriteDirect;
static BuiltinFn g_spriteGetWidth;
static BuiltinFn g_spriteGetHeight;
static BuiltinFn g_drawGetAlpha;
static BuiltinFn g_drawLineColor;
static int* g_surfaceScale;
static GameSize ApplicationSize(GameSize canvas, double scale);

#include "Aspect.h"
#include "CreateWidth.h"
#include "Bindings.h"
#include "Shortcuts.h"
#include "MenuInput.h"

static bool IsMenuBackdrop(void* self, int sprite, float x, float y)
{
    if (g_inMenus != 1 || (!TallerView() && MenuShift() == 0) || x > 0 || !g_spriteGetWidth) return false;
    RValue width = {};
    RValue id = {};
    id.real = sprite;
    g_spriteGetWidth(&width, self, nullptr, 1, &id);
#ifdef PROBE
    if (ProbeMenuLog()) Log("menu sprite %d, %g wide, at x %g", sprite, width.real, x);
#endif
    if (width.real != 480) return false;
    if (!TallerView()) return true;
    if (y > 0 || !g_spriteGetHeight) return false;
    RValue height = {};
    g_spriteGetHeight(&height, self, nullptr, 1, &id);
    return height.real == 270;
}

static void MenuSpriteExtHook(void* self, int sprite, float image, float x, float y, float xscale, float yscale, float angle, int colour, float alpha)
{
    if (sprite >= 0 && sprite == g_assets.save && !g_inMenus && g_hud.inset)
    {
        double width = GlobalReal(g_appWidth);
        if (width > 0 && std::isfinite(width)) x -= float(g_hud.inset * width / g_expected.width);
    }
    else if (sprite >= 0 && sprite == g_assets.message && !g_inMenus && x == 0 && g_assets.credits >= 0 &&
             BuiltinReal(self, g_roomId) == g_assets.credits)
    {
        // The credits center the unlock text but draw its frame at the left edge.
        double width = GlobalReal(g_viewWidth);
        if (width > 480 && std::isfinite(width)) x = (float)MenuLayout(width, 270).pixels.x;
    }
    else if (sprite >= 0 && sprite == g_assets.hallucination && !g_inMenus && angle == 0)
    {
        // The fade before the movie is drawn in world coordinates at the camera origin.
        double width = GlobalReal(g_viewWidth), height = GlobalReal(g_viewHeight);
        if (width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height))
        {
            xscale *= float(width / NativeSize.width);
            yscale *= float(height / NativeSize.height);
        }
    }
    else if (TallerView() && !g_inMenus && x == 0 && y == 0 && angle == 0 && g_assets.IsPortrait(sprite))
    {
        // Keep the portrait against the bottom and its left-hand insignia in view.
        float scale = float(g_expected.height / NativeSize.height);
        x -= xscale * std::fmin(12.0f, std::round((scale - 1) * 128));
        xscale *= scale;
        yscale *= scale;
    }
    else if (sprite >= 0 && sprite == g_assets.inventory && !g_inMenus && x == 0 && y == 0 && angle == 0)
    {
        static GameSize last{};
        if (last.width != g_expected.width || last.height != g_expected.height)
        {
            Log("Inventory background at %g,%g, scale %g,%g for %gx%g.", x, y, xscale, yscale,
                g_expected.width, g_expected.height);
            last = g_expected;
        }
        xscale *= float(g_expected.width / 480);
        yscale *= float(g_expected.height / 270);
    }
    else if (IsMenuBackdrop(self, sprite, x, y))
    {
        x -= (float)MenuShift();
        y -= (float)MenuShiftY();
        xscale *= (float)(GlobalReal(g_vw) / 480.0);
        yscale *= (float)(g_expected.height / 270.0);
    }

    g_drawSpriteExtDirect(self, sprite, image, x, y, xscale, yscale, angle, colour, alpha);
}

static void MenuSpriteHook(void* self, int sprite, float image, float x, float y)
{
    if (IsMenuBackdrop(self, sprite, x, y) && g_drawSpriteExtDirect != nullptr && g_drawGetAlpha != nullptr)
    {
        RValue alpha = {};
        g_drawGetAlpha(&alpha, self, nullptr, 0, nullptr);
        g_drawSpriteExtDirect(self, sprite, image, x - (float)MenuShift(), y - (float)MenuShiftY(),
            (float)(GlobalReal(g_vw) / 480.0), (float)(g_expected.height / 270.0), 0, 0xFFFFFF, (float)alpha.real);
        return;
    }

    g_drawSpriteDirect(self, sprite, image, x, y);
    if (sprite >= 0 && sprite == g_assets.distortion && !g_inMenus && x == 0 && y == 0 && g_drawLineColor)
    {
        // DistortionSetup draws a 480x270 lookup texture, then changes individual
        // pixels. Its red and green bytes encode the original column number.
        auto size = ApplicationSize(g_expected, GlobalReal(g_surfaceScale));
        RValue result{};
        for (double column = size.height > 270 ? 0 : 480; column < size.width; ++column)
        {
            // Include the last native row because the runner can omit a line's first pixel.
            double top = column < 480 ? 269 : -1;
            RValue line[] = { { column }, { top }, { column }, { size.height }, { column }, { column } };
            g_drawLineColor(&result, self, nullptr, _countof(line), line);
        }
    }
}

// Menu text anchored to the far edge (including the build date) already uses
// the expanded picture. Move it back into the menu before applying its matrix.
static BuiltinFn g_drawText;

static void MenuTextHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    if (g_inMenus == 1 && argc >= 3 && argc <= 8)
    {
        double x = (args[0].kind & 0xFFFFFF) == KindReal && args[0].real > 480 ? g_expected.width - 480 : 0;
        double y = (args[1].kind & 0xFFFFFF) == KindReal && args[1].real > 270 ? g_expected.height - 270 : 0;
        if (x || y)
        {
            RValue moved[8];
            memcpy(moved, args, argc * sizeof(RValue));
            if (x) moved[0].real -= x;
            if (y) moved[1].real -= y;
            return g_drawText(result, self, other, argc, moved);
        }
    }

    g_drawText(result, self, other, argc, args);
}

static void MenusDrawHook(void* self, void* other)
{
    // Sample the new state after menu navigation as well as before input.
    CheckEditing(self);
    double across = MenuShift();
    double down = MenuShiftY();
    if ((across == 0 && down == 0) || g_matrixBuild == nullptr || g_matrixSet == nullptr)
    {
        g_menusDraw(self, other);
        return;
    }

    // Edge-anchored items also need the original view extent during this draw.
    RValue* extent = Global(TallerView() ? g_viewHeight : g_viewWidth);
    bool adjust = extent && extent->kind == KindReal && std::isfinite(extent->real);
    double saved = adjust ? extent->real : 0;
    if (adjust) extent->real = TallerView() ? NativeSize.height : NativeSize.width;
    MoveDrawing(self, other, across, down);
    g_inMenus = 1;
    g_menusDraw(self, other);
    g_inMenus = 0;
    MoveDrawing(self, other, 0, 0);
    if (adjust)
    {
        extent = Global(TallerView() ? g_viewHeight : g_viewWidth);
        if (extent && extent->kind == KindReal && extent->real == (TallerView() ? NativeSize.height : NativeSize.width))
            extent->real = saved;
    }
}

// The menus work out where the mouse is in their End Step. They are told a position moved
// back by as much as their drawing is moved across, so hovering, clicking and the pointer
// they draw all line up with the real mouse.
static bool g_menuInput;
static bool MenuMouseRead(void* self, int id, int index, RValue* out)
{
    bool read = g_readBuiltin(self, id, index, out);
    if (read && g_inMenus == 2 && (out->kind & 0xFFFFFF) == KindReal && std::isfinite(out->real))
    {
        bool x = g_mouseXId && id == *g_mouseXId;
        bool y = g_menuYReady && g_mouseYId && id == *g_mouseYId;
        if (x || y)
        {
            auto layout = MenuLayout(GlobalReal(g_vw), g_menuYReady ? g_expected.height : 270);
            g_menuInput = true;
            auto local = layout.toReference(x ? NativeDisplay::Point{ out->real, 0 } : NativeDisplay::Point{ 0, out->real },
                                            NativeDisplay::Outside::Allow);
            out->real = x ? local.x : local.y;
            if (y) CheckPanelPointer(local.y);
        }
    }
#ifdef PROBE
    // Test runs can park the mouse the menus see, so key presses pick the items.
    static int* mouseY = FindVariable("mouse_y");
    static int parked = GetPrivateProfileIntA("Probe", "MenuMouseY", -1, g_iniPath);
    if (g_inMenus == 2 && parked >= 0 && mouseY != nullptr && id == *mouseY) out->real = parked;
#endif
    return read;
}

static void MenusEndStepHook(void* self, void* other)
{
    g_menuInput = false;
    g_inMenus = 2;
    CheckEditing(self);
    g_confirmName = g_pendingName == self ? self : nullptr;
    g_pendingName = nullptr;
    BeginPanelInput(self);
    g_menusEndStep(self, other);
    EndPanelInput();
    g_confirmName = nullptr;
    g_inMenus = 0;
}

// A zoom changes the view independently of the viewport. Only offset a
// smaller output port and release our offset when it returns to full size.
static BuiltinFn g_portW;
static double Measure(BuiltinFn fn, void* self, void* other, int count = 0, double argument = 0);
static void CentrePort(void* self, void* other, BuiltinFn get, BuiltinFn set, double canvas, bool& shifted)
{
    if (!set || !get) return;
    double pixels = Measure(get, self, other, 1);
    if (!std::isfinite(pixels) || pixels <= 0 || !std::isfinite(canvas)) return;
    double offset = pixels < canvas ? std::floor((canvas - pixels) / 2) : 0;
    if (!offset && !shifted) return;
    RValue result{}, port[] = { {}, { offset } };
    set(&result, self, other, 2, port);
    shifted = offset > 0;
}

static bool g_auto;
static void UpdateDisplay(void* self, void* other);
static void ReportDisplay(void* self, void* other);

// Run after the game has moved the camera each frame.
static void ScreenEndStepHook(void* self, void* other)
{
    if (g_auto) UpdateDisplay(self, other);
    g_screenEndStep(self, other);


    static bool shiftedX, shiftedY;
    if (TallerView() || shiftedY)
        CentrePort(self, other, g_getPortHeight, g_setYport, g_expected.height, shiftedY);
    if (TallerView())
    {
        double height = GlobalReal(g_viewHeight);
        if (std::isfinite(height) && height > 0)
        {
            RValue result = {};
            // Some title rooms reset Y after the camera setter.
            RValue y = { ShortRoomY(self, height) };
            if (g_viewSet && std::isfinite(y.real))
            {
                RValue property = {}, index = {};
                int yProperty = 1;
                property.kind = 7;
                memcpy(&property.real, &yProperty, sizeof(yProperty));
                RValue* args[] = { &property, &index, &y };
                g_viewSet(self, other, &result, 3, args);
            }
        }
    }

    double wide = GlobalReal(g_vw);
    double view = GlobalReal(g_viewWidth);
    double roomWidth = LevelExtent(self, g_levelWidth, g_roomWidthId);
    if (!std::isfinite(wide) || !std::isfinite(view) || !std::isfinite(roomWidth)) return;
    if (wide > NativeSize.width || shiftedX)
        CentrePort(self, other, g_portW, g_setXport, wide, shiftedX);

    // Returning to the title can restore the viewport without an X setter call.
    if (roomWidth > 0 && roomWidth < view)
    {
        RValue result = {};
        RValue property = {}, viewIndex = {}, x = {};
        property.kind = 7;
        x.real = std::floor((roomWidth - view) / 2);
        RValue* args[3] = { &property, &viewIndex, &x };
        g_viewSet(self, other, &result, 3, args);
    }

    if (self) ReportDisplay(self, other);
    g_menuInput = false;
#ifdef PROBE
    ProbeEndStep(self, other);
#endif
}

// The game draws everything at 480x270 and scales that to the window. SCREEN's Create sets
// those two numbers, then sizes its drawing surfaces from them.
// Keep the game's pixel scale on the shorter axis. Never crop the original view.
static GameSize SizeFor(int width, int height)
{
    if (width <= 0 || height <= 0) return NativeSize;
    if (width * NativeSize.height >= height * NativeSize.width)
        return { std::round(NativeSize.height * width / height), NativeSize.height };
    return { NativeSize.width, std::round(NativeSize.width * height / width) };
}

static int g_screenWidth;
static int g_screenHeight;

static void ScreenSize(int* width, int* height)
{
#ifdef PROBE
    if (ProbeSize(width, height)) return;
#endif
    RECT client{};
    if (GetClientRect(GameWindow(), &client) && client.right > 0 && client.bottom > 0)
    {
        *width = client.right;
        *height = client.bottom;
        return;
    }
    *width = 480;
    *height = 270;
}

#include "HudAnchor.h"

static DimensionTarget ResolveWidth(void*& create)
{
    g_vw = FindVariable("vw", true);
    auto pair = FindPair("gml_Object_SCREEN_Create_0", [](uint64_t value) { return g_text.Contains(value); }, true);
    if (!pair) return { nullptr, "missing or ambiguous SCREEN Create event" };
    create = (void*)pair[1];
    return SelectDimension(create, false);
}

static uint8_t* g_createWidth;
static uint8_t* g_createHeight;

// The game scales its picture up into a second, bigger buffer before it reaches the window,
// and never lets that one go past 1920x1080. The two limits sit side by side in its data.
static RValue* g_bufferLimit;
static bool BufferWritable()
{
    MEMORY_BASIC_INFORMATION page;
    return VirtualQuery(g_bufferLimit, &page, sizeof(page)) && page.State == MEM_COMMIT &&
        !(page.Protect & PAGE_GUARD) && (page.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) &&
        (BYTE*)(g_bufferLimit + 2) <= (BYTE*)page.BaseAddress + page.RegionSize;
}

// Validate the last values we own and obtain all write permissions before
// changing a single byte. A missing height target must not disable wide screens.
static bool SetCreateSize(GameSize size)
{
    if (!g_createWidth || !g_bufferLimit || !std::isfinite(size.width) || !std::isfinite(size.height) ||
        size.width < 480 || size.height < 270 || size.width > 4096 || size.height > 4096 || (size.width != 480 && size.height != 270)) return false;
    bool changeWidth = size.width != g_expected.width;
    bool changeHeight = size.height != g_expected.height;
    if (changeHeight && !g_createHeight)
    {
        Log("Cannot verify SCREEN Create height. Keeping the original view.");
        return false;
    }
    if (memcmp(g_createWidth, &g_expected.width, sizeof(double)) ||
        (g_createHeight && memcmp(g_createHeight, &g_expected.height, sizeof(double))) || !BufferWritable() ||
        g_bufferLimit[0].real != g_expected.width * 4 || g_bufferLimit[1].real != g_expected.height * 4 ||
        g_bufferLimit[0].kind != KindReal || g_bufferLimit[1].kind != KindReal ||
        g_bufferLimit[0].flags || g_bufferLimit[1].flags)
    {
        Log("SCREEN Create size or buffer has changed. Skipping all writes.");
        return false;
    }
    DWORD oldWidth = 0, oldHeight = 0;
    auto restore = [](BYTE* address, DWORD old)
    {
        DWORD ignored;
        if (!VirtualProtect(address, sizeof(double), old, &ignored))
            Log("Cannot restore SCREEN Create protection (error %lu).", GetLastError());
        FlushInstructionCache(GetCurrentProcess(), address, sizeof(double));
    };
    if (changeWidth && !VirtualProtect(g_createWidth, sizeof(double), PAGE_EXECUTE_READWRITE, &oldWidth))
    {
        Log("Cannot change SCREEN Create width (error %lu).", GetLastError());
        return false;
    }
    if (changeHeight && !VirtualProtect(g_createHeight, sizeof(double), PAGE_EXECUTE_READWRITE, &oldHeight))
    {
        Log("Cannot change SCREEN Create height (error %lu).", GetLastError());
        if (changeWidth) restore(g_createWidth, oldWidth);
        return false;
    }
    // Restore in reverse order because the two literals can share a page.
    if (changeHeight)
    {
        memcpy(g_createHeight, &size.height, sizeof(double));
        restore(g_createHeight, oldHeight);
        g_bufferLimit[1].real = size.height * 4;
    }
    if (changeWidth)
    {
        memcpy(g_createWidth, &size.width, sizeof(double));
        restore(g_createWidth, oldWidth);
        g_bufferLimit[0].real = size.width * 4;
    }
    g_expected = size;
    return true;
}

static Target rectangle{ "Menu shade", "48 83 EC 58 0F B6 84 24 80 00 00 00 88 44 24 40 8B 05 ?? ?? ?? ?? 89 44 24 38 89 44 24 30 89 44 24 28 89 44 24 20 E8" };
static Target sprite{ "Menu sprite", "40 53 48 83 EC 40 0F 29 74 24 30 0F 57 C0 0F 2F C2 8B DA 0F 29 7C 24 20 0F 28 F2 0F 28 FB 76 ??" };
static Target scaled{ "Scaled menu sprite", "48 89 5C 24 08 57 48 83 EC 70 0F 29 74 24 60 0F 57 C0 0F 2F C2 8B DA 48 8B F9 0F 29 7C 24 50 0F 28 F2 0F 28 FB" };

static bool FindBufferLimit()
{
    // Two adjacent, unflagged GameMaker reals, including their type tags.
    static_assert(sizeof(RValue) == 16 && KindReal == 0);
    Target buffer = { "1920x1080 buffer limit",
        "00 00 00 00 00 00 9E 40 00 00 00 00 00 00 00 00 "
        "00 00 00 00 00 E0 90 40 00 00 00 00 00 00 00 00", true };
    Target* targets[] = { &buffer, &rectangle, &sprite, &scaled };
    FindTargets(targets, _countof(targets));
    LogTargets(targets, _countof(targets));
    g_bufferLimit = nullptr;
    uintptr_t address = (uintptr_t)buffer.at;
    if (!Found(buffer) || address % alignof(RValue) || !g_data.Contains(address) ||
        !g_data.Contains(address + 2 * sizeof(RValue) - 1)) return false;
    g_bufferLimit = (RValue*)buffer.at;
    return true;
}

static int *g_modeId, *g_surface, *g_character, *g_application;
static BuiltinFn g_portX, g_portY, g_guiW, g_guiH, g_surfaceW, g_surfaceH;
static BuiltinFn g_setPortW, g_setPortH, g_resize, g_exists;
static unsigned g_generation;

static double Measure(BuiltinFn fn, void* self, void* other, int count, double argument)
{
    if (!fn || !std::isfinite(argument)) return NAN;
    RValue result{}, arg{ argument };
    fn(&result, self, other, count, &arg);
    switch (result.kind & 0xffffff)
    {
        case 0: case 13: return result.real;
        case 7: return Relative((uint8_t*)&result.real);
        default: return NAN;
    }
}

// The four workshops share a 480x270 floor with a dark vignette. Continue its
// edge rows into the extra height before GameMaker draws the shop controls.
static ScriptFn g_screenDraw;
static BuiltinFn g_surfaceExt, g_surfacePart;
static bool g_workshop;

static RValue* WorkshopDraw(void* self, void* other, RValue* result, int argc, RValue** args)
{
    bool previous = g_workshop;
    g_workshop = false;
    if (TallerView() && GlobalReal(g_viewHeight) == g_expected.height &&
        GlobalReal(g_levelHeight) == NativeSize.height && GlobalReal(g_levelWidth) == NativeSize.width)
    {
        double room = BuiltinReal(self, g_roomId);
        for (int id : g_assets.workshops)
            if (id >= 0 && room == id) g_workshop = true;
    }
    auto output = g_screenDraw(self, other, result, argc, args);
    g_workshop = previous;
    return output;
}

static void WorkshopSurface(RValue* result, void* self, void* other, int argc, RValue* args)
{
#ifdef PROBE
    LogDraw("draw_surface_ext", self, other, argc, args);
#endif
    g_surfaceExt(result, self, other, argc, args);
    if (!g_workshop || argc != 8 || !args) return;
    for (int i = 0; i < argc; ++i)
        if ((args[i].kind & 0xffffff) != KindReal || !std::isfinite(args[i].real)) return;
    if (args[1].real || args[2].real || args[5].real || args[3].real <= 0 || args[4].real <= 0 ||
        args[7].real != 1 || Measure(g_surfaceW, self, other, 1, args[0].real) != g_expected.width ||
        Measure(g_surfaceH, self, other, 1, args[0].real) != g_expected.height) return;
    double top = std::ceil((g_expected.height - NativeSize.height) / 2);
    double end = top + NativeSize.height;
    auto edge = [&](double source, double y, double rows)
    {
        if (rows <= 0) return;
        RValue unused{}, strip[] = { args[0], {}, { source }, { g_expected.width }, { 1 },
            {}, { y * args[4].real }, args[3], { rows * args[4].real }, args[6], args[7] };
        g_surfacePart(&unused, self, other, _countof(strip), strip);
    };
    edge(top, 0, top);
    edge(end - 1, end, g_expected.height - end);
}

// SCREEN Create stores a copy of the initial viewport in each room. On room
// start the runner restores that copy before SCREEN reads the new camera.
static EventFn g_roomStart;
static GameSize g_initial = NativeSize;

static void ResizeCamera(void* self, void* other, GameSize size, bool loading = false)
{
    RValue result{}, index{}, property{}, extent{};
    property.kind = 7;
    RValue* values[] = { &property, &index, &extent };
    for (int axis : { 2, 3 })
    {
        memcpy(&property.real, &axis, sizeof(axis));
        extent.real = axis == 2 ? size.width : size.height;
        g_viewSet(self, other, &result, 3, values);
    }
    RValue args[] = { {}, { size.width } };
    g_setPortW(&result, self, other, 2, args);
    args[1].real = size.height;
    g_setPortH(&result, self, other, 2, args);
    if (loading) return;
    double roomWidth = LevelExtent(self, g_levelWidth, g_roomWidthId);
    double roomHeight = LevelExtent(self, g_levelHeight, g_roomHeightId);
    for (int axis : { 0, 1 })
    {
        double room = axis ? roomHeight : roomWidth;
        double view = axis ? size.height : size.width;
        if (!(room > 0 && room <= view)) continue;
        memcpy(&property.real, &axis, sizeof(axis));
        extent.real = std::floor((room - view) / 2);
        g_viewSet(self, other, &result, 3, values);
    }
}

static void RoomStartHook(void* self, void* other)
{
    ++g_generation;
    if (g_auto && (g_initial.width != g_expected.width || g_initial.height != g_expected.height) &&
        Measure(g_portW, self, other, 1) == g_initial.width && Measure(g_getPortHeight, self, other, 1) == g_initial.height)
    {
        ResizeCamera(self, other, g_expected, true);
        Log("Restored the %gx%g viewport on room entry.", g_expected.width, g_expected.height);
    }
    g_roomStart(self, other);
}

// SCREEN may skip its surface updates at fractional zoom. Follow the
// game's current application scale without changing its camera scale.
static GameSize ApplicationSize(GameSize canvas, double scale)
{
    if (scale != 1 && scale != 2) return {};
    return { canvas.width * scale, canvas.height * scale };
}

static void UpdateDisplay(void* self, void* other)
{
    HWND window = GameWindow();
    RECT r{};
    if (!window || IsIconic(window) || !GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0) return;
    if (r.right == g_screenWidth && r.bottom == g_screenHeight) return;
    GameSize size = SizeFor(r.right, r.bottom);
    if (size.width != g_expected.width || size.height != g_expected.height)
    {
        RValue* width = Global(g_vw);
        RValue* height = Global(g_vh);
        double surface = GlobalReal(g_surface);
        double character = GlobalReal(g_character);
        double application = BuiltinReal(self, g_application);
        GameSize output = ApplicationSize(size, GlobalReal(g_surfaceScale));
        if (!width || !height || width->kind || height->kind || output.width == 0 ||
            width->real != g_expected.width || height->real != g_expected.height ||
            application == surface || Measure(g_exists, self, other, 1, surface) != 1 ||
            Measure(g_exists, self, other, 1, application) != 1) return;
        if (!SetCreateSize(size))
        {
            // Retry only after another resize. An unavailable target will not change between frames.
            g_screenWidth = r.right;
            g_screenHeight = r.bottom;
            return;
        }
        Log("Auto: client %ldx%ld, view %.0fx%.0f to %.0fx%.0f.", r.right, r.bottom,
            width->real, height->real, size.width, size.height);
        width->real = size.width;
        height->real = size.height;
        auto resize = [&](double id, GameSize extent)
        {
            if (Measure(g_surfaceW, self, other, 1, id) == extent.width &&
                Measure(g_surfaceH, self, other, 1, id) == extent.height) return;
            RValue result{}, args[] = { { id }, { extent.width }, { extent.height } };
            g_resize(&result, self, other, 3, args);
        };
        resize(surface, size);
        // The character surface may not exist until the next room.
        if (character != surface && character != application && Measure(g_exists, self, other, 1, character) == 1)
            resize(character, size);
        resize(application, output);
        Log("Application surface requested %gx%g.", output.width, output.height);
        ResizeCamera(self, other, size);
        ++g_generation;
    }
    g_screenWidth = r.right;
    g_screenHeight = r.bottom;
}

template<class ReadCursor>
static void MeasureLayout(NativeDisplay::Frame& frame, void* self, void* other, ReadCursor readCursor)
{
    using namespace NativeDisplay;
    Rect gui{ 0, 0, GlobalReal(g_vw), GlobalReal(g_vh) };
    // The runner reports the previous GUI for one frame after a resize.
    // The viewport and panels use game pixels at either application scale.
    GameSize app = ApplicationSize({ gui.width, gui.height }, GlobalReal(g_surfaceScale));
    if (gui.valid() && app.width && Measure(g_guiW, self, other) == app.width &&
        Measure(g_guiH, self, other) == app.height)
    {
        auto output = fitted(frame.client, gui);
        auto pixels = [&](Rect area)
        {
            Point origin = output.toPixels({ area.x, area.y });
            return Rect{ origin.x, origin.y, area.width * output.pixels.width / gui.width,
                         area.height * output.pixels.height / gui.height };
        };
        frame.viewport = pixels({ Measure(g_portX, self, other, 1), Measure(g_portY, self, other, 1),
            Measure(g_portW, self, other, 1), Measure(g_getPortHeight, self, other, 1) });
        auto menu = MenuLayout(GlobalReal(g_vw), GlobalReal(g_vh));
        frame.menu = { menu.reference, pixels(menu.pixels) };
        if (g_hud.installed)
        {
            Rect hud{ g_hud.inset, 0, gui.width - 2 * g_hud.inset, gui.height };
            frame.hud = { { 0, 0, hud.width, hud.height }, pixels(hud) };
        }
        // mouse_x and mouse_y are world coordinates, including camera motion.
        // Sample the actual client cursor for diagnostics, never a room offset.
        POINT cursor{};
        if (g_menuInput && readCursor(cursor))
        {
            frame.input = { double(cursor.x), double(cursor.y) };
            frame.inputReference = frame.menu.toReference(frame.input, Outside::Allow);
        }
    }
}

static void ReportDisplay(void* self, void* other)
{
    using namespace NativeDisplay;
    static Diagnostics display;
    static double room = -1, mode = -1;
    static GameSize last{};
    RECT r{};
    HWND window = GameWindow();
    static WindowMonitor monitor;
    monitor.report(window, Log);
    if (!window || IsIconic(window) || !GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0) return;
    UpdateShortcuts(window, double(r.right) / r.bottom);
    UpdatePanels(double(r.right) / r.bottom);
    double current = BuiltinReal(self, g_roomId);
    double state = GlobalReal(g_modeId);
    double width = GlobalReal(g_viewWidth), height = GlobalReal(g_viewHeight);
    auto changed = [](double a, double b) { return a != b && (std::isfinite(a) || std::isfinite(b)); };
    if (changed(current, room) || changed(state, mode) || changed(width, last.width) || changed(height, last.height))
    {
        if (changed(current, room)) ++g_generation;
        room = current;
        mode = state;
        last = { width, height };
        Log("Room %g (%gx%g), mode %g, view %gx%g, canvas %gx%g.", room,
            LevelExtent(self, g_levelWidth, g_roomWidthId), LevelExtent(self, g_levelHeight, g_roomHeightId),
            mode, width, height, GlobalReal(g_vw), GlobalReal(g_vh));
    }
    Frame frame{};
    frame.client = { 0, 0, double(r.right), double(r.bottom) };
    frame.rebuild = g_generation;
    double surface = GlobalReal(g_surface);
    if (Measure(g_exists, self, other, 1, surface) == 1)
        frame.render = { 0, 0, Measure(g_surfaceW, self, other, 1, surface), Measure(g_surfaceH, self, other, 1, surface) };
    MeasureLayout(frame, self, other, [&](POINT& cursor)
    {
        return GetCursorPos(&cursor) && ScreenToClient(window, &cursor) && PtInRect(&r, cursor);
    });
    display.report(frame, Log);
}

static ScriptFn g_applyMode;
static RValue* WindowMode(void* self, void* other, RValue* result, int argc, RValue** args)
{
    RValue* mode = Global(g_modeId);
#ifdef PROBE
    int test = GetPrivateProfileIntA("Probe", "ScreenMode", -1, g_iniPath);
    if (mode && !mode->kind && (test == 0 || test == 1)) mode->real = test;
#endif
    // EngageScreenMode sizes both modes to the display. Only mode 2 asks
    // the runner for fullscreen. Keep the selection so cycling still works.
    static bool routed;
    if (!mode || mode->kind != KindReal || mode->real != 2)
    {
        routed = false;
        return g_applyMode(self, other, result, argc, args);
    }
    if (!routed) Log("Routing fullscreen to Window Max.");
    routed = true;
    mode->real = 1;
    auto value = g_applyMode(self, other, result, argc, args);
    mode = Global(g_modeId);
    if (mode && mode->kind == KindReal && mode->real == 1) mode->real = 2;
    return value;
}

static BuiltinFn g_go;
static bool g_starting;
static void StartupRoom(RValue* result, void* self, void* other, int argc, RValue* args)
{
    if (g_starting && argc == 1 && args)
    {
        const unsigned kind = args->kind & 0xffffff;
        double room = kind == KindReal ? args->real : NAN;
        if (kind == 7 || kind == 10) room = Relative((const uint8_t*)args);
        if (room == g_assets.logo)
        {
            RValue title{ double(g_assets.title) };
            Log("Skipping startup rooms. Loading title room %d.", g_assets.title);
            return g_go(result, self, other, 1, &title);
        }
    }
    g_go(result, self, other, argc, args);
}

static EventFn g_screenCreate;

static void ScreenCreateHook(void* self, void* other)
{
    // Collect system and loader information once, outside the loader lock.
    static bool logged = false;
    if (!logged)
    {
        logged = true;
        LogGameAndSystem();
        LogWhatIsLoaded();
    }
    ScreenSize(&g_screenWidth, &g_screenHeight);
    GameSize size = SizeFor(g_screenWidth, g_screenHeight);

    // Aspect=21:9 and the like in the ini sets the shape by hand. Auto follows the client.
    char aspect[32];
    int across, down;
    char extra;
    g_auto = false;
    ++g_generation;
    if (!GetPrivateProfileStringA("01. Display", "Aspect", "", aspect, sizeof(aspect), g_iniPath))
        GetPrivateProfileStringA("Display", "Aspect", "Auto", aspect, sizeof(aspect), g_iniPath);
    if (sscanf_s(aspect, "%6d:%6d%c", &across, &down, &extra, 1u) == 2 && across > 0 && down > 0)
    {
        Log("Display Aspect=%d:%d", across, down);
        size = SizeFor(across, down);
    }
    else
    {
        g_auto = g_portW && g_getPortHeight && g_setPortW && g_setPortH && g_exists && g_surface && g_resize && g_application && g_surfaceScale &&
            g_character && g_surfaceW && g_surfaceH && g_vh;
        Log("Display Aspect=Auto. Live resizing %s.", g_auto ? "available" : "unavailable");
    }
#ifdef PROBE
    if (!ProbeWiden()) { size = NativeSize; g_auto = false; }
#endif
    if (!SetCreateSize(size)) return g_screenCreate(self, other);
    g_initial = size;
    Log("Screen %dx%d, game drawn at %.0fx%.0f, buffer limit %.0fx%.0f", g_screenWidth, g_screenHeight,
        size.width, size.height, g_bufferLimit[0].real, g_bufferLimit[1].real);
    g_starting = GetPrivateProfileIntA("02. General", "Skip Intro Logos", 1, g_iniPath) != 0;
    Log("Skip Intro Logos=%d.", int(g_starting));
    g_screenCreate(self, other);
    g_starting = false;
}

static Target Entry(const char* name, void* address)
{
    return { name, nullptr, false, (BYTE*)address, address ? 1 : 0 };
}

static void Install(HMODULE self)
{
    if (!StartLog(self)) return;
#ifdef PROBE
    Log("Hyper Light Drifter Ultrawide 0.1.0 probe " __DATE__);
#else
    Log("Hyper Light Drifter Ultrawide 0.1.0 " __DATE__);
#endif
    char folder[MAX_PATH];
    DWORD length = GetModuleFileNameA(self, folder, MAX_PATH);
    if (!length || length >= MAX_PATH || !strrchr(folder, '\\')) return;
    *strrchr(folder, '\\') = '\0';
    if (_snprintf_s(g_iniPath, MAX_PATH, _TRUNCATE, "%s\\HyperLightDrifter.Ultrawide.ini", folder) < 0) return;

    if (MH_Initialize() != MH_OK || !ReadSections() || !FindGlobals())
    {
        Log("Could not start, nothing changed");
        return;
    }

    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (n && n < MAX_PATH) g_assets = ReadAssets(exe);
    Log("Assets: inventory %d, startup logo %d, title %d, credits %d, message %d (-1 means unavailable).",
        g_assets.inventory, g_assets.logo, g_assets.title, g_assets.credits, g_assets.message);
    Log("Movie backdrop %d, vendor portraits %d/%d/%d/%d/%d.", g_assets.hallucination,
        g_assets.portraits[0], g_assets.portraits[1], g_assets.portraits[2], g_assets.portraits[3], g_assets.portraits[4]);
    auto event = [](const char* name) { return Entry(name, FindGml(name)); };
    auto builtin = [](const char* name) { return Entry(name, (void*)FindBuiltin(name)); };
    g_modeId = FindVariable("screenMode");
    InstallFeature("Window modes", {
        Require("screen mode", g_modeId != nullptr),
        Detour(event("gml_Script_EngageScreenMode"), &WindowMode, &g_applyMode) });
    InstallFeature("Startup logo", {
        Require("startup and title rooms", g_assets.logo >= 0 && g_assets.title >= 0),
        Detour(builtin("room_goto"), &StartupRoom, &g_go) });
    g_vh = FindVariable("vh", true);
    void* create = nullptr;
    DimensionTarget width = ResolveWidth(create);
    g_createWidth = width.immediate;
    if (width.error)
    {
        Log("Wide view disabled: %s. Width and buffer unchanged.", width.error);
        return;
    }
    DimensionTarget height = SelectDimension(create, true);
    g_createHeight = height.immediate;
    if (height.error) Log("Taller view disabled: %s.", height.error);
    else Log("Verified SCREEN Create vh immediate at RVA 0x%tx.", g_createHeight - g_base);
    if (!FindBufferLimit()) return;

    g_viewWidth = FindVariable("WView_0");
    g_viewHeight = FindVariable("HView_0");
    g_setXport = FindBuiltin("view_set_xport");
    g_setYport = FindBuiltin("view_set_yport");
    g_getPortHeight = FindBuiltin("view_get_hport");
    g_matrixBuild = FindBuiltin("matrix_build");
    g_matrixSet = FindBuiltin("matrix_set");
    g_mouseXId = FindVariable("mouse_x");
    g_mouseYId = FindVariable("mouse_y");
    g_spriteGetWidth = FindBuiltin("sprite_get_width");
    g_spriteGetHeight = FindBuiltin("sprite_get_height");
    g_drawGetAlpha = FindBuiltin("draw_get_alpha");
    g_drawLineColor = FindBuiltin("draw_line_color");
    Log("Distortion lookup sprite %d, column drawing %s.", g_assets.distortion, g_drawLineColor ? "ready" : "unavailable");
    g_application = FindVariable("application_surface");
    g_surfaceScale = FindVariable("appSurfaceScale");
    g_character = FindVariable("charSurface");
    g_surface = FindVariable("app_game_surface");
    g_portW = FindBuiltin("view_get_wport");
    g_portX = FindBuiltin("view_get_xport");
    g_portY = FindBuiltin("view_get_yport");
    g_guiW = FindBuiltin("display_get_gui_width");
    g_guiH = FindBuiltin("display_get_gui_height");
    g_surfaceW = FindBuiltin("surface_get_width");
    g_surfaceH = FindBuiltin("surface_get_height");
    g_setPortW = FindBuiltin("view_set_wport");
    g_setPortH = FindBuiltin("view_set_hport");
    g_resize = FindBuiltin("surface_resize");
    g_exists = FindBuiltin("surface_exists");
    g_roomId = FindVariable("room");
    g_roomWidthId = FindVariable("room_width");
    g_roomHeightId = FindVariable("room_height");
    g_levelWidth = FindVariable("roomWid");
    g_levelHeight = FindVariable("roomHei");
    if (!FindBuiltinReader())
    {
        Log("Cannot verify a unique GameMaker variable reader.");
        return;
    }
#ifdef PROBE
    auto camera = &ViewSetHook;
#else
    auto camera = &CentredViewSet;
#endif
    if (!InstallFeature("Camera", {
        Require("room and view", g_roomWidthId && g_levelWidth && g_viewWidth && g_setXport && g_portW),
        Detour(event("gml_Script_HLD_view_set"), camera, &g_viewSet),
        Detour(event("gml_Object_SCREEN_Other_4"), &RoomStartHook, &g_roomStart),
        Detour(event("gml_Object_SCREEN_Step_2"), &ScreenEndStepHook, &g_screenEndStep) })) return;

    if (!InstallFeature("Menu layout and input", {
        Require("matrix and mouse", g_matrixBuild && g_matrixSet && g_mouseXId),
        Require("sprite dimensions and alpha", g_spriteGetWidth && g_drawGetAlpha),
        Detour(rectangle, &MenuRectangleHook, &g_drawRectangle),
        Detour(scaled, &MenuSpriteExtHook, &g_drawSpriteExtDirect),
        Detour(sprite, &MenuSpriteHook, &g_drawSpriteDirect),
        Detour(builtin("draw_text"), &MenuTextHook, &g_drawText),
        Detour(Entry("GameMaker variable reader", (void*)g_readBuiltin), &MenuMouseRead, &g_readBuiltin),
        Detour(event("gml_Object_Menus_Step_2"), &MenusEndStepHook, &g_menusEndStep),
        Detour(event("gml_Object_Menus_Draw_64"), &MenusDrawHook, &g_menusDraw) })) return;

    g_menuYReady = g_mouseYId && g_viewHeight && g_roomHeightId && g_levelHeight && g_setYport && g_getPortHeight && g_spriteGetHeight;
    if (!g_menuYReady)
    {
        g_createHeight = nullptr;
        Log("Vertical layout unavailable. Leaving height unchanged.");
    }
    if (Hook(Entry("SCREEN Create", create), &ScreenCreateHook, &g_screenCreate))
        Log("Wide view ready. Verified SCREEN Create vw immediate at RVA 0x%tx.", g_createWidth - g_base);

    g_menuState = FindVariable("state");
    g_nameEntry = FindVariable("S_NAME");
    g_setControl = FindVariable("S_SETNEWCONTROL");
    bool bindings = ResolveBindings();
    g_keysReady = g_menuState && g_nameEntry && g_setControl && bindings;
    if (!g_keysReady) Log("Cannot verify keyboard bindings or menu states. Use the INI for aspect changes.");
    g_panelReady = bindings && ResolvePanelInput();
    if (!g_panelReady) Log("Menu row correction unavailable. Using the game's row positions.");
    g_quitTitle = FindVariable("S_QUITTOTITLE");
    g_replace = FindVariable("S_REPLACE");
    g_selectedSave = FindVariable("selectedSave");
    g_mousePressed = FindBuiltin("mouse_check_button_pressed");
    if (!g_quitTitle || !g_replace || !g_selectedSave || !g_mousePressed) Log("Confirmation click targets incomplete.");
    InstallFeature("Menu confirmation", {
        Require("name screen", g_menuState && g_nameEntry),
        Detour(event("gml_Object_Menus_Other_11"), &MenuSelectHook, &g_menuSelect),
        Detour(builtin("keyboard_check_pressed"), &CheckPressedHook, &g_checkPressed) });
    g_appWidth = FindVariable("appW");
    Target anchor = Entry("Player HUD anchor", ResolveHudAnchor(g_anchorX));
    anchor.bytes = HudAnchorBytes;
    NativeMidChange moveHud{ g_hudHook, anchor, 0, &HudAnchor };
    g_hud.installed = InstallFeature("HUD aspect", {
        Require("surface width", g_appWidth != nullptr), moveHud.Change() });
    g_ui.installed = InstallFeature("UI aspect", {
        Require("surface width", g_appWidth != nullptr),
        Detour(event("gml_Script_DrawInvCancelSelect"), &DrawPrompts, &g_prompts) });
    g_surfacePart = FindBuiltin("draw_surface_part_ext");
    InstallFeature("Workshop edges", {
        Require("surface dimensions and drawing", g_surfacePart && g_surfaceW && g_surfaceH && g_roomId),
        Detour(event("gml_Script_ScreenSurfDraw"), &WorkshopDraw, &g_screenDraw),
        Detour(builtin("draw_surface_ext"), &WorkshopSurface, &g_surfaceExt) });
    InstallFeature("Intro video", {
        Detour(event("gml_Script_hld_video_draw"), &VideoDrawHook, &g_videoDraw),
        Detour(builtin("draw_surface_stretched"), &DrawSurfaceStretchedHook, &g_drawSurfaceStretched) });
#ifdef PROBE
    InstallProbe();
#endif
}

static DWORD WINAPI Start(void* module)
{
    Install((HMODULE)module);
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        char exe[MAX_PATH];
        DWORD length = GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (!length || length >= MAX_PATH || _stricmp(FileName(exe), "HyperLightDrifter.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        HANDLE worker = CreateThread(nullptr, 0, &Start, module, 0, nullptr);
        if (!worker) return FALSE;
        CloseHandle(worker);
    }

    return TRUE;
}
