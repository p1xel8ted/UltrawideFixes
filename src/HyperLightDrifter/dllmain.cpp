#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "minhook/include/MinHook.h"
#include "../Native/NativeFix.h"

// Hyper Light Drifter ultrawide fix.
// The game is GameMaker compiled to native code. Its scripts, GameMaker's own functions and its
// global variables are all found by name when the game starts, so an update that only moves code
// around does not break this.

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
static uint64_t* FindPair(const char* name, Test test, bool unique = false)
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
static int* FindVariable(const char* name, bool unique = false)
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
    uint64_t strings[4];
    int count = FindStrings(name, strings, 4);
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
                if (g_text.Contains(function)) return (BuiltinFn)function;
            }
        }
    }

    Log("GameMaker function %s not found", name);
    return nullptr;
}

// The object that holds the game's global variables. Compiled code reaches it the same way
// everywhere: mov rcx, [global]; mov edx, [id]; mov rax, [rcx]; call [rax+8].
static void** g_globals;

static bool FindGlobals()
{
    uint8_t* end = g_text.start + g_text.size - 20;
    for (uint8_t* p = g_text.start; p < end; p++)
    {
        if (p[0] == 0x48 && p[1] == 0x8B && p[2] == 0x0D && p[7] == 0x8B && p[8] == 0x15
            && p[13] == 0x48 && p[14] == 0x8B && p[15] == 0x01 && p[16] == 0xFF && p[17] == 0x50 && p[18] == 0x08)
        {
            g_globals = (void**)((uint64_t)p + 7 + Relative(p + 3));
            return true;
        }
    }

    Log("The game's global variables were not found");
    return false;
}

static RValue* Global(int* id)
{
    void* globals = *g_globals;
    if (globals == nullptr || id == nullptr) return nullptr;
    typedef RValue* (*GetFn)(void* self, int id);
    return (*(GetFn**)globals)[1](globals, *id);
}

static double GlobalReal(int* id)
{
    RValue* value = Global(id);
    return value != nullptr && (value->kind & 0xFFFFFF) == KindReal ? value->real : NAN;
}

template <typename T>
static bool Hook(void* target, T replacement, T* original)
{
    return target != nullptr && MH_CreateHook(target, (void*)replacement, (void**)original) == MH_OK && MH_EnableHook(target) == MH_OK;
}

static HWND g_window;

static BOOL CALLBACK FindWindowOfGame(HWND window, LPARAM)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process == GetCurrentProcessId() && IsWindowVisible(window) && GetWindow(window, GW_OWNER) == nullptr)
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
        EnumWindows(&FindWindowOfGame, 0);
    }

    return g_window;
}

static int* g_vw;
static int* g_vh;
static int g_inMenus;
static int* g_mouseXId;
static int* g_mouseYId;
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
    uint8_t* end = g_text.start + g_text.size - 40;
    for (uint8_t* p = g_text.start; p < end && g_roomWidthId; p++)
    {
        if (p[0] != 0x8B || p[1] != 0x15 || (uint64_t)p + 6 + Relative(p + 2) != (uint64_t)g_roomWidthId) continue;
        for (uint8_t* q = p + 6; q < p + 32; q++)
        {
            if (q[0] == 0x41 && q[1] == 0xB8 && q[2] == 0 && q[3] == 0 && q[4] == 0 && q[5] == 0x80 && q[6] == 0xE8)
            {
                g_readBuiltin = (ReadBuiltinFn)((uint64_t)q + 11 + Relative(q + 7));
                return true;
            }
        }
    }

    Log("The reader for GameMaker's own variables was not found");
    return false;
}

static double BuiltinReal(void* self, int* id)
{
    RValue value = {};
    if (g_readBuiltin == nullptr || id == nullptr) return NAN;
    g_readBuiltin(self, *id, (int)0x80000000, &value);
    return (value.kind & 0xFFFFFF) == KindReal ? value.real : NAN;
}

static ScriptFn g_viewSet;
static double g_centredX = NAN;
static bool g_inVideo;

// Leave the game's vertical clamp alone in levels that are taller than the view.
static double ShortRoomY(void* self, double height)
{
    double room = BuiltinReal(self, g_roomHeightId);
    return room > 0 && room < height ? std::floor((room - height) / 2) : NAN;
}

// The game keeps the camera inside the room, which pins a room narrower than the view to one
// side. Those rooms (logos, title, cutscenes) get the camera centred on them.
static RValue* CentredViewSet(void* self, void* other, RValue* result, int argc, RValue** args)
{
    if (argc < 3 || (args[0]->kind & 0xFFFFFF) == KindReal)
        return g_viewSet(self, other, result, argc, args);
    int property;
    memcpy(&property, &args[0]->real, sizeof(property));
    if (property == 1 && TallerView() && args[1]->real == 0 && (args[2]->kind & 0xFFFFFF) == KindReal)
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
        double roomWidth = BuiltinReal(self, g_roomWidthId);
        double viewWidth = GlobalReal(g_vw);
        bool known = (args[2]->kind & 0xFFFFFF) == KindReal;
        g_centredX = NAN;

        // A room, or a stretch of one the camera is held to, can be narrower than the wide
        // view. The game then lines the view's right edge up with the end of it, which puts
        // the left edge past the start by twice what centring needs.
        if (known && args[2]->real < 0)
        {
            g_centredX = std::floor(args[2]->real / 2);
        }
        else if (roomWidth < viewWidth)
        {
            g_centredX = std::floor((roomWidth - viewWidth) / 2);
        }

        if (!std::isnan(g_centredX))
        {
            RValue x = {};
            x.real = g_centredX;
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
static int* g_viewWidth;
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

static double MenuShift()
{
    double wide = GlobalReal(g_vw);
    return std::isnan(wide) || wide <= 480.0 ? 0 : std::floor((wide - 480.0) / 2);
}

static double MenuShiftY()
{
    return g_menuYReady ? std::floor((g_expected.height - NativeSize.height) / 2) : 0;
}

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
        x2 += (float)across;
    }
    if (g_inMenus == 1 && TallerView() && y1 <= 0 && y2 >= 269 && x1 <= 0 && x2 >= 479)
    {
        y1 -= (float)MenuShiftY();
        y2 += (float)(g_expected.height - NativeSize.height - MenuShiftY());
    }

    g_drawRectangle(x1, y1, x2, y2, outline);
}

// GameMaker's own rectangle drawing, as compiled code calls it:
// sub rsp, 58h; movzx eax, byte [rsp+80h]; mov [rsp+40h], al; mov eax, [colour]; ...
static void* FindDrawRectangle()
{
    static const uint8_t start[] = { 0x48, 0x83, 0xEC, 0x58, 0x0F, 0xB6, 0x84, 0x24, 0x80, 0x00, 0x00, 0x00, 0x88, 0x44, 0x24, 0x40, 0x8B, 0x05 };
    static const uint8_t rest[] = { 0x89, 0x44, 0x24, 0x38, 0x89, 0x44, 0x24, 0x30, 0x89, 0x44, 0x24, 0x28, 0x89, 0x44, 0x24, 0x20, 0xE8 };
    uint8_t* end = g_text.start + g_text.size - 48;
    for (uint8_t* p = g_text.start; p < end; p++)
    {
        if (memcmp(p, start, sizeof(start)) == 0 && memcmp(p + sizeof(start) + 4, rest, sizeof(rest)) == 0) return p;
    }

    Log("GameMaker's rectangle drawing was not found");
    return nullptr;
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
    if (IsMenuBackdrop(self, sprite, x, y))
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
}

// Menu text anchored to the far edge (including the build date) already uses
// the expanded picture. Move it back into the menu before applying its matrix.
static BuiltinFn g_drawText;

static void MenuTextHook(RValue* result, void* self, void* other, int argc, RValue* args)
{
    if (g_inMenus == 1 && argc >= 3 && argc <= 8)
    {
        double x = (args[0].kind & 0xFFFFFF) == KindReal && args[0].real > 480 ? MenuShift() * 2 : 0;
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

// GameMaker's own draw_sprite, as compiled code calls it, found by how it starts.
static void* FindDrawSprite()
{
    static const uint8_t start[] = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x0F, 0x29, 0x74, 0x24, 0x30, 0x0F, 0x57, 0xC0, 0x0F, 0x2F, 0xC2, 0x8B, 0xDA, 0x0F, 0x29, 0x7C, 0x24, 0x20, 0x0F, 0x28, 0xF2, 0x0F, 0x28, 0xFB, 0x76, 0x10 };
    uint8_t* end = g_text.start + g_text.size - sizeof(start);
    for (uint8_t* p = g_text.start; p < end; p++)
    {
        if (memcmp(p, start, sizeof(start)) == 0) return p;
    }

    Log("GameMaker's plain sprite drawing was not found");
    return nullptr;
}

// GameMaker's own draw_sprite_ext, as compiled code calls it, found by how it starts.
static void* FindDrawSpriteExt()
{
    static const uint8_t start[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x0F, 0x29, 0x74, 0x24, 0x60, 0x0F, 0x57, 0xC0, 0x0F, 0x2F, 0xC2, 0x8B, 0xDA, 0x48, 0x8B, 0xF9, 0x0F, 0x29, 0x7C, 0x24, 0x50, 0x0F, 0x28, 0xF2, 0x0F, 0x28, 0xFB };
    uint8_t* end = g_text.start + g_text.size - sizeof(start);
    for (uint8_t* p = g_text.start; p < end; p++)
    {
        if (memcmp(p, start, sizeof(start)) == 0) return p;
    }

    Log("GameMaker's sprite drawing was not found");
    return nullptr;
}

static void MenusDrawHook(void* self, void* other)
{
    double across = MenuShift();
    double down = MenuShiftY();
    if ((across == 0 && down == 0) || g_matrixBuild == nullptr || g_matrixSet == nullptr)
    {
        g_menusDraw(self, other);
        return;
    }

    // Edge-anchored items also need the original view extent during this draw.
    RValue* extent = Global(TallerView() ? g_viewHeight : g_viewWidth);
    bool adjust = extent && (extent->kind & 0xFFFFFF) == KindReal;
    double saved = adjust ? extent->real : 0;
    if (adjust) extent->real = TallerView() ? NativeSize.height : NativeSize.width;
    MoveDrawing(self, other, across, down);
    g_inMenus = 1;
    g_menusDraw(self, other);
    g_inMenus = 0;
    MoveDrawing(self, other, 0, 0);
    if (adjust) extent->real = saved;
}

// The menus work out where the mouse is in their End Step. They are told a position moved
// back by as much as their drawing is moved across, so hovering, clicking and the pointer
// they draw all line up with the real mouse.
static bool MenuMouseRead(void* self, int id, int index, RValue* out)
{
    bool read = g_readBuiltin(self, id, index, out);
    if (read && g_inMenus == 2 && (out->kind & 0xFFFFFF) == KindReal)
    {
        if (g_mouseXId && id == *g_mouseXId) out->real -= MenuShift();
        if (g_mouseYId && id == *g_mouseYId) out->real -= MenuShiftY();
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
    g_inMenus = 2;
    g_menusEndStep(self, other);
    g_inMenus = 0;
}

// Camera zoom changes the view height independently of the output viewport.
// Center only a genuinely smaller viewport, then release our offset on recovery.
static void CentrePortY(void* self, void* other)
{
    static bool shifted = false;
    if (!g_getPortHeight || !g_setYport || (!TallerView() && !shifted)) return;
    RValue result = {}, port[2] = {};
    if (TallerView())
    {
        RValue height = {};
        g_getPortHeight(&height, self, other, 1, port);
        double pixels;
        if ((height.kind & 0xFFFFFF) == KindReal) pixels = height.real;
        else if ((height.kind & 0xFFFFFF) == 7)
        {
            int value;
            memcpy(&value, &height.real, sizeof(value));
            pixels = value;
        }
        else return;
        if (!std::isfinite(pixels) || pixels <= 0) return;
        if (pixels < g_expected.height) port[1].real = std::floor((g_expected.height - pixels) / 2);
    }
    if (port[1].real == 0 && !shifted) return;
    g_setYport(&result, self, other, 2, port);
    shifted = port[1].real > 0;
}

// Run after the game has moved the camera each frame.
static void ScreenEndStepHook(void* self, void* other)
{
    g_screenEndStep(self, other);

    CentrePortY(self, other);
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
    double roomWidth = BuiltinReal(self, g_roomWidthId);
    if (std::isnan(wide) || std::isnan(view) || std::isnan(roomWidth)) return;

    // A cutscene that sets its own narrower view is drawn into the middle of the picture.
    if (g_setXport != nullptr)
    {
        RValue result = {};
        RValue port[2] = {};
        port[1].real = view < wide ? std::floor((wide - view) / 2) : 0;
        g_setXport(&result, self, other, 2, port);
    }

    if (roomWidth < view && !std::isnan(g_centredX))
    {
        RValue result = {};
        RValue property = {}, viewIndex = {}, x = {};
        property.kind = 7;
        x.real = g_centredX;
        RValue* args[3] = { &property, &viewIndex, &x };
        g_viewSet(self, other, &result, 3, args);
    }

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
    HMONITOR monitor = MonitorFromWindow(GameWindow(), MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info = { sizeof(info) };
    GetMonitorInfoA(monitor, &info);
    *width = info.rcMonitor.right - info.rcMonitor.left;
    *height = info.rcMonitor.bottom - info.rcMonitor.top;
}

#include "CreateWidth.h"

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
        size.width < 480 || size.height < 270 || (size.width != 480 && size.height != 270)) return false;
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

static bool FindBufferLimit()
{
    // Two adjacent, unflagged GameMaker reals, including their type tags.
    static_assert(sizeof(RValue) == 16 && KindReal == 0);
    Target buffer = { "1920x1080 buffer limit",
        "00 00 00 00 00 00 9E 40 00 00 00 00 00 00 00 00 "
        "00 00 00 00 00 E0 90 40 00 00 00 00 00 00 00 00", true };
    Target* targets[] = { &buffer };
    FindTargets(targets, 1);
    LogTargets(targets, 1);
    g_bufferLimit = nullptr;
    uintptr_t address = (uintptr_t)buffer.at;
    if (!Found(buffer) || address % alignof(RValue) || !g_data.Contains(address) ||
        !g_data.Contains(address + 2 * sizeof(RValue) - 1)) return false;
    g_bufferLimit = (RValue*)buffer.at;
    return true;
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

    // Aspect=21:9 and the like in the ini sets the shape by hand. Auto uses the monitor's.
    char aspect[32];
    int across, down;
    GetPrivateProfileStringA("Display", "Aspect", "Auto", aspect, sizeof(aspect), g_iniPath);
    if (sscanf_s(aspect, "%d:%d", &across, &down) == 2 && across > 0 && down > 0)
    {
        Log("Display Aspect=%d:%d", across, down);
        size = SizeFor(across, down);
    }
    else Log("Display Aspect=Auto");
#ifdef PROBE
    if (!ProbeWiden()) size = NativeSize;
#endif
    if (!SetCreateSize(size)) return g_screenCreate(self, other);
    Log("Screen %dx%d, game drawn at %.0fx%.0f, buffer limit %.0fx%.0f", g_screenWidth, g_screenHeight,
        size.width, size.height, g_bufferLimit[0].real, g_bufferLimit[1].real);
    g_screenCreate(self, other);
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

    g_vh = FindVariable("vh", true);

    void* create = nullptr;
    DimensionTarget width = ResolveWidth(create);
    g_createWidth = width.immediate;
    if (width.error)
    {
        Log("Wide view disabled: %s. Width and buffer unchanged.", width.error);
    }
    else
    {
        DimensionTarget height = SelectDimension(create, true);
        g_createHeight = height.immediate;
        if (height.error) Log("Taller view disabled: %s.", height.error);
        else Log("Verified SCREEN Create vh immediate at RVA 0x%tx.", g_createHeight - g_base);
        Target screen = { "SCREEN Create", nullptr, false, (BYTE*)create, 1 };
        if (InstallFeature("Wide view", { Require("1920x1080 buffer limit", FindBufferLimit()),
            Detour(screen, &ScreenCreateHook, &g_screenCreate) }))
            Log("Wide view ready. Verified SCREEN Create vw immediate at RVA 0x%tx.", g_createWidth - g_base);
    }

    g_viewWidth = FindVariable("WView_0");
    g_viewHeight = FindVariable("HView_0");
    g_setXport = FindBuiltin("view_set_xport");
    g_setYport = FindBuiltin("view_set_yport");
    g_getPortHeight = FindBuiltin("view_get_hport");
    if (!Hook(FindGml("gml_Object_SCREEN_Step_2"), &ScreenEndStepHook, &g_screenEndStep)) Log("SCREEN's End Step not hooked");
    g_matrixBuild = FindBuiltin("matrix_build");
    g_matrixSet = FindBuiltin("matrix_set");
    g_mouseXId = FindVariable("mouse_x");
    g_mouseYId = FindVariable("mouse_y");
    if (!Hook(FindDrawRectangle(), &MenuRectangleHook, &g_drawRectangle)) Log("The menus' dimming box not hooked");
    g_spriteGetWidth = FindBuiltin("sprite_get_width");
    g_spriteGetHeight = FindBuiltin("sprite_get_height");
    g_drawGetAlpha = FindBuiltin("draw_get_alpha");
    if (!Hook(FindDrawSpriteExt(), &MenuSpriteExtHook, &g_drawSpriteExtDirect)) Log("The menus' backdrop (scaled) not hooked");
    if (!Hook(FindDrawSprite(), &MenuSpriteHook, &g_drawSpriteDirect)) Log("The menus' backdrop not hooked");
    if (!Hook(FindBuiltin("draw_text"), &MenuTextHook, &g_drawText)) Log("The menus' text not hooked");
    if (!Hook(FindGml("gml_Script_hld_video_draw"), &VideoDrawHook, &g_videoDraw)) Log("The intro video's drawing not hooked");
    if (!Hook(FindBuiltin("draw_surface_stretched"), &DrawSurfaceStretchedHook, &g_drawSurfaceStretched)) Log("draw_surface_stretched not hooked");
    bool draw = Hook(FindGml("gml_Object_Menus_Draw_64"), &MenusDrawHook, &g_menusDraw);
    bool step = Hook(FindGml("gml_Object_Menus_Step_2"), &MenusEndStepHook, &g_menusEndStep);
    if (!draw) Log("The menus' drawing not hooked");
    if (!step) Log("The menus' End Step not hooked");
    g_roomId = FindVariable("room");
    g_roomWidthId = FindVariable("room_width");
    g_roomHeightId = FindVariable("room_height");
    if (FindBuiltinReader())
    {
        ReadBuiltinFn reader = g_readBuiltin;
        if (!Hook(reader, &MenuMouseRead, &g_readBuiltin)) g_readBuiltin = reader;
        else g_menuYReady = draw && step && g_matrixBuild && g_matrixSet && g_mouseYId && g_viewHeight;
    }
    if (!g_menuYReady) Log("Vertical menu and input adjustment unavailable.");
#ifdef PROBE
    if (!Hook(FindGml("gml_Script_HLD_view_set"), &ViewSetHook, &g_viewSet)) Log("HLD_view_set not hooked");
    InstallProbe();
#else
    if (!Hook(FindGml("gml_Script_HLD_view_set"), &CentredViewSet, &g_viewSet)) Log("HLD_view_set not hooked");
#endif
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        char exe[MAX_PATH];
        DWORD length = GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (!length || length >= MAX_PATH || _stricmp(FileName(exe), "HyperLightDrifter.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
