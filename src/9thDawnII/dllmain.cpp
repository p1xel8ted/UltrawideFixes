#include <windows.h>
#include <cstdarg>
#include <cstdio>

// 9th Dawn II ultrawide fix.
// Fullscreen: the game draws at the launcher's resolution and stretches that over the whole
// desktop, so the drawing width is changed to match the monitor's shape.
// Title screen: its frame is sized from the screen width, which squeezes the logo out on wide
// screens, so it is drawn as a centred 16:9 panel.
// Also: an option to keep the HUD in the middle 16:9 area, no flash on alt-tab, no start-up logo.

static const DWORD ExeTimestamp = 0x580E8FC5;

static const DWORD SetSizesCallRva = 0x4BA8E;
static const DWORD SetSizesRva = 0x4BAF0;

static const DWORD MenuStateDrawSlotRva = 0x1C5CF4;
static const DWORD MenuStateDrawRva = 0x16FE90;
static const DWORD MenuDrawRva = 0x10FF90;
static const DWORD DrawSpriteRva = 0x14DF70;
// Background, the two side shadows and the four frame pieces, in the order the game draws them.
static const DWORD MenuDrawCallRvas[] = { 0x110274, 0x110330, 0x11034F, 0x11036E, 0x110386, 0x1103AE, 0x1103C6 };

static const DWORD PlaceWindowRva = 0x4E3F0;
static const DWORD PlaceWindowCallRvas[] = { 0x7466B, 0xD7131, 0xD7194, 0xDBCC1, 0x18EF9B, 0x18F0D5, 0x18F23E, 0x18F3FC, 0x18FCF4, 0x1906A0 };
static const DWORD ScreenSizeRva = 0x1E9B18;

// Fullscreen window: SDL's fullscreen-desktop flags, and the x and y it is created at.
static const DWORD WindowFlagsRva = 0x157795;
static const DWORD WindowXRva = 0x1577AC;
static const DWORD WindowYRva = 0x1577A7;
static const DWORD WindowRva = 0x1E9C10;

// Start-up waits: fade in to the logo (two copies), time the logo stays up, fade to the menu.
struct SplashTime
{
    DWORD rva;
    int milliseconds;
};
static const SplashTime SplashTimes[] = { { 0x10F6EA, 980 }, { 0x10F6F1, 980 }, { 0x16FFEC, 1000 }, { 0x1704A1, 1200 } };

struct DisplaySettings
{
    bool windowed;
    char pad[3];
    int windowWidth;
    int windowHeight;
    int desktopWidth;
    int desktopHeight;
    int chosenWidth;
    int chosenHeight;
};

typedef void(__thiscall* SetSizesFn)(void* self, int windowWidth, int windowHeight);
typedef void(__fastcall* MenuDrawFn)(int* menu);
typedef void(__thiscall* PlaceWindowFn)(void* anchors, int* box, int offsetX, int offsetY);
typedef void(__thiscall* DrawSpriteFn)(void* renderer, int* sprite, int* box, int* mirror, float* colour);

static BYTE* g_base;
static SetSizesFn g_setSizes;
static MenuDrawFn g_menuDraw;
static PlaceWindowFn g_placeWindow;
static DrawSpriteFn g_drawSprite;
static bool g_borderless;
static bool g_nativeScale;
static char g_iniPath[MAX_PATH];
static char g_logPath[MAX_PATH];

// What the title screen is being drawn with this frame.
static bool g_menuActive;
static bool g_menuLogged;
static int g_screenWidth;
static int g_panelWidth;
static int* g_leftFrame;
static int* g_rightFrame;
static int g_leftFrameWidth;
static bool g_frameWidthChanged;

static void Log(const char* format, ...)
{
    FILE* file = nullptr;
    if (fopen_s(&file, g_logPath, "a") != 0)
    {
        return;
    }

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}

static void Write(void* address, const void* data, size_t size)
{
    DWORD oldProtect;
    VirtualProtect(address, size, PAGE_EXECUTE_READWRITE, &oldProtect);
    memcpy(address, data, size);
    VirtualProtect(address, size, oldProtect, &oldProtect);
    FlushInstructionCache(GetCurrentProcess(), address, size);
}

static bool CallGoesTo(DWORD callRva, DWORD targetRva)
{
    BYTE* call = g_base + callRva;
    return call[0] == 0xE8 && call + 5 + *(int*)(call + 1) == g_base + targetRva;
}

static void PointCallAt(DWORD callRva, void* target)
{
    BYTE* call = g_base + callRva;
    int offset = (int)((BYTE*)target - (call + 5));
    Write(call + 1, &offset, sizeof(offset));
}

// Stands in for the game's own call. The extra unused argument takes the place of EDX.
static void __fastcall SetSizesHook(void* self, void*, int windowWidth, int windowHeight)
{
    void* engine = *(void**)((char*)self + 0x28);
    DisplaySettings* settings = *(DisplaySettings**)((char*)engine + 0xC);

    if (!settings->windowed && windowWidth > 0 && windowHeight > 0 && settings->chosenHeight > 0)
    {
        // Normally the launcher's height is kept, which keeps the game's zoom. At 1:1 the drawing
        // size is the screen itself, so nothing is scaled up and more of the world fits.
        int height = g_nativeScale ? windowHeight : settings->chosenHeight;
        int width = g_nativeScale ? windowWidth : MulDiv(height, windowWidth, windowHeight) & ~1;
        Log("Window %dx%d, drawing size %dx%d changed to %dx%d", windowWidth, windowHeight,
            settings->chosenWidth, settings->chosenHeight, width, height);
        settings->chosenWidth = width;
        settings->chosenHeight = height;

        // The graphics driver treats a window exactly the size of the screen as exclusive
        // fullscreen, which flashes on alt-tab. One extra row hidden above the top edge stops that.
        if (g_borderless && windowWidth == settings->desktopWidth && windowHeight == settings->desktopHeight)
        {
            HMODULE sdl = GetModuleHandleA("SDL2.dll");
            void* window = *(void**)(g_base + WindowRva);
            ((void(__cdecl*)(void*, int, int))GetProcAddress(sdl, "SDL_SetWindowSize"))(window, windowWidth, windowHeight + 1);
            ((void(__cdecl*)(void*, int, int))GetProcAddress(sdl, "SDL_SetWindowPosition"))(window, 0, -1);
        }
    }
    else
    {
        Log("Window %dx%d, windowed, left alone", windowWidth, windowHeight);
    }

    g_setSizes(self, windowWidth, windowHeight);
}

static void RestoreFrameWidth()
{
    if (g_frameWidthChanged)
    {
        g_leftFrame[2] = g_leftFrameWidth;
        g_frameWidthChanged = false;
    }
}

// The game sizes the title frame, logo and menu position from the left frame piece's width.
// Making that piece look wider for the sum gives the sizes a 16:9 screen of this height gets.
static void __fastcall MenuStateDrawHook(void* state)
{
    int* menu = *(int**)(*(char**)((char*)state + 0x30) + 0x74);
    char* engine = (char*)menu[0x16];
    int* screen = *(int**)(engine + 0x68);
    char* art = *(char**)(*(char**)(engine + 0x9C) + 0x3C);

    int width = screen[2];
    int panelWidth = MulDiv(screen[3], 16, 9) & ~1;
    bool wide = width > panelWidth;
    bool slideStarting = (char)menu[0x15] != 0;

    if (art != nullptr && art[0x48] != 0 && wide)
    {
        int** pieces = *(int***)(art + 0x38);
        g_screenWidth = width;
        g_panelWidth = panelWidth;
        g_rightFrame = pieces[1];
        g_leftFrame = pieces[2];
        g_leftFrameWidth = g_leftFrame[2];
        g_leftFrame[2] = MulDiv(g_leftFrameWidth, width, panelWidth);
        g_frameWidthChanged = true;
        g_menuActive = true;

        if (!g_menuLogged)
        {
            g_menuLogged = true;
            Log("Title screen drawn %d wide on a %dx%d screen", panelWidth, width, screen[3]);
        }
    }

    g_menuDraw(menu);

    RestoreFrameWidth();
    g_menuActive = false;

    // Menus slide in from the screen edge at a fixed speed, so speed them up to take as long as on 16:9.
    if (wide && slideStarting)
    {
        for (int i = 0x18; i <= 0x19; i++)
        {
            char* window = (char*)menu[i];
            float* slide = window != nullptr ? *(float**)(window + 0x90) : nullptr;
            if (slide != nullptr)
            {
                slide[2] = slide[2] * width / panelWidth;
            }
        }
    }
}

// Moves the title screen's background, side shadows and frame into the centred 16:9 panel.
static void __fastcall MenuDrawSpriteHook(void* renderer, void*, int* sprite, int* box, int* mirror, float* colour)
{
    if (!g_menuActive)
    {
        g_drawSprite(renderer, sprite, box, mirror, colour);
        return;
    }

    // The sizes are worked out before the first draw, so the real width can go back now.
    RestoreFrameWidth();

    int side = (g_screenWidth - g_panelWidth) / 2;
    int moved[4] = { box[0], box[1], box[2], box[3] };

    if (sprite == g_leftFrame || sprite == g_rightFrame)
    {
        if (moved[0] == 0)
        {
            moved[0] = side;
        }

        moved[2] = g_panelWidth / 2;
    }
    else
    {
        moved[0] += side;
        if (moved[2] == g_screenWidth)
        {
            moved[2] = g_panelWidth;
        }
    }

    g_drawSprite(renderer, sprite, moved, mirror, colour);
}

// Windows are placed from an edge or the middle of the screen plus an offset. This places them
// from the edges of a centred 16:9 area instead, which leaves centred windows where they were.
static void __fastcall PlaceWindowHook(void* anchors, void*, int* box, int offsetX, int offsetY)
{
    g_placeWindow(anchors, box, offsetX, offsetY);

    float* screen = *(float**)(g_base + ScreenSizeRva);
    int width = (int)screen[4];
    int panelWidth = MulDiv((int)screen[5], 16, 9) & ~1;
    if (width <= panelWidth) return;

    int* offsets = (int*)anchors;
    float* fractions = (float*)anchors;
    int x = (int)(fractions[4] * panelWidth) + (width - panelWidth) / 2 + offsets[0] + offsetX;
    int boxWidth = (int)(fractions[6] * panelWidth) + offsets[2];

    box[0] = x;
    box[2] = boxWidth;
    box[4] = boxWidth / 2;
    box[8] = x;
    box[9] = x + boxWidth;
    box[10] = x + boxWidth / 2;
}

static void InstallHud()
{
    for (DWORD rva : PlaceWindowCallRvas)
    {
        if (!CallGoesTo(rva, PlaceWindowRva))
        {
            Log("16:9 HUD: code not as expected, left alone");
            return;
        }
    }

    g_placeWindow = (PlaceWindowFn)(g_base + PlaceWindowRva);
    for (DWORD rva : PlaceWindowCallRvas)
    {
        PointCallAt(rva, &PlaceWindowHook);
    }

    Log("16:9 HUD: on");
}

static void InstallDisplay()
{
    if (!CallGoesTo(SetSizesCallRva, SetSizesRva))
    {
        Log("Drawing size: code not as expected, left alone");
        return;
    }

    g_nativeScale = GetPrivateProfileIntA("Display", "NativeScale", 0, g_iniPath) != 0;
    g_setSizes = (SetSizesFn)(g_base + SetSizesRva);
    PointCallAt(SetSizesCallRva, &SetSizesHook);
    Log("Drawing size: on");
}

static void InstallMenu()
{
    void** slot = (void**)(g_base + MenuStateDrawSlotRva);
    bool ok = *slot == g_base + MenuStateDrawRva;
    for (DWORD rva : MenuDrawCallRvas)
    {
        ok = ok && CallGoesTo(rva, DrawSpriteRva);
    }

    if (!ok)
    {
        Log("Title screen: code not as expected, left alone");
        return;
    }

    g_menuDraw = (MenuDrawFn)(g_base + MenuDrawRva);
    g_drawSprite = (DrawSpriteFn)(g_base + DrawSpriteRva);
    for (DWORD rva : MenuDrawCallRvas)
    {
        PointCallAt(rva, &MenuDrawSpriteHook);
    }

    void* hook = &MenuStateDrawHook;
    Write(slot, &hook, sizeof(hook));
    Log("Title screen: on");
}

// Makes the fullscreen window a plain borderless one from the start, placed at the top left.
static void InstallBorderless()
{
    int* flags = (int*)(g_base + WindowFlagsRva);
    int* x = (int*)(g_base + WindowXRva);
    int* y = (int*)(g_base + WindowYRva);
    if (*flags != 0x1013 || *x != 0x1FFF0000 || *y != 0x1FFF0000)
    {
        Log("Borderless window: code not as expected, left alone");
        return;
    }

    int borderless = 0x12;
    int zero = 0;
    Write(flags, &borderless, sizeof(borderless));
    Write(x, &zero, sizeof(zero));
    Write(y, &zero, sizeof(zero));
    g_borderless = true;
    Log("Borderless window: on");
}

static void InstallSplashSkip()
{
    for (const SplashTime& time : SplashTimes)
    {
        if (*(int*)(g_base + time.rva) != time.milliseconds)
        {
            Log("Splash skip: code not as expected, left alone");
            return;
        }
    }

    // One tick each, so the game still goes through its own steps on the way to the menu.
    int ticks = 16;
    for (const SplashTime& time : SplashTimes)
    {
        Write(g_base + time.rva, &ticks, sizeof(ticks));
    }

    Log("Splash skip: on");
}

static void Install(HMODULE self)
{
    char folder[MAX_PATH];
    GetModuleFileNameA(self, folder, MAX_PATH);
    *strrchr(folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\9thDawnII.Ultrawide.ini", folder);
    sprintf_s(g_logPath, "%s\\9thDawnII.Ultrawide.log", folder);
    DeleteFileA(g_logPath);

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);

    // Only patch the build this was written for.
    if (headers->FileHeader.TimeDateStamp != ExeTimestamp)
    {
        Log("Unknown game version, nothing changed");
        return;
    }

    if (GetPrivateProfileIntA("Display", "Enabled", 1, g_iniPath) != 0)
    {
        InstallDisplay();
        InstallMenu();

        if (GetPrivateProfileIntA("Display", "CentredHud", 0, g_iniPath) != 0)
        {
            InstallHud();
        }
    }

    if (GetPrivateProfileIntA("Display", "BorderlessWindow", 1, g_iniPath) != 0)
    {
        InstallBorderless();
    }

    if (GetPrivateProfileIntA("General", "SkipSplash", 1, g_iniPath) != 0)
    {
        InstallSplashSkip();
    }
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
