#include <initializer_list>
#include <intrin.h>
#include "../MVCI/minhook/include/MinHook.h"
#include "../Native/NativeFix.h"
#include "../Native/NativeDisplay.h"

static NativeDisplay::MonitorTimer monitor;

// The SDL launcher and game share an executable. Only the game creates an OpenGL window
// with SDL_WINDOW_FULLSCREEN_DESKTOP. All locations below are instructions in the game.
static Target Sizes = { "drawing size and mouse scale",
    "55 8B EC 56 8B F1 8B 4E ? 8B 41 ? 80 38 00 74 ? 8B 45 08 89 46 ? 8B 45 0C 89 46 ? C7 06 00 00 80 3F C7 46 04 00 00 80 3F EB ? 8B 40 ? 66 0F 6E 45 08 89 46 ? 66 0F 6E 4E ? 0F 5B C9 8B 41 ? 0F 5B C0 8B 40 ? 89 46 ?" };
static Target Window = { "SDL fullscreen creation",
    "68 13 10 00 00 FF 74 24 ? 0F 43 44 24 ? FF 74 24 ? 68 00 00 FF 1F 68 00 00 FF 1F 50 FF 15 ? ? ? ? 8B 0E 89 46 04" };
static Target Handle = { "SDL window pointer",
    "8B 46 08 A3 ? ? ? ? 8B 46 04 A3 ? ? ? ? 72 ? FF 74 24 ?" };
static Target Placement = { "HUD and panel placement",
    "55 8B EC 51 F3 0F 10 41 ? A1 ? ? ? ? 53 56 57 F3 0F 59 40 ? F3 0F 2C F0 F3 0F 10 41 ? F3 0F 59 40 ? 03 71 04 03 75 10" };
static Target Menu = { "title drawing",
    "55 8B EC 83 E4 F8 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 81 EC ? ? ? ? A1 ? ? ? ? 33 C4 89 84 24 ? ? ? ? 53 56 57 A1 ? ? ? ? 33 C4 50 8D 84 24 ? ? ? ? 64 A3 00 00 00 00 8B D9 89 5C 24 ? 8B 43 ? 33 FF 8B 80 ? ? ? ? 8B 70 ? 89 74 24 ? 85 F6 0F 84 ? ? ? ? 8A 46 ? 84 C0" };
static Target Frame = { "title frame dimensions",
    "8B 4B ? 8B 46 ? C7 44 24 ? 00 00 00 00 C7 44 24 ? 0A 00 00 00 8B 49 ? 8B 40 08 C7 44 24 ? 0A 00 00 00 C7 44 24 ? 00 00 00 00 8B 79 ? 66 0F 6E 40 ?" };
static Target Screen = { "title screen bounds",
    "8B 7B ? 8D 04 36 8B 57 ? 8B 4A ? 2B C8 51 FF 72 ? 8D 8C 24 ? ? ? ? 56 6A 00 E8 ? ? ? ?" };
static Target Background = { "title background",
    "89 B4 24 ? ? ? ? 89 B4 24 ? ? ? ? E8 ? ? ? ? 8B 5B ? 6A 00 6A 00 66 C7 44 24 ? 01 01" };
static Target Shadows = { "title shadows and frame",
    "8B 74 24 ? 50 56 E8 ? ? ? ? 8B 7C 24 ? 8D 44 24 ? 6A 00 50 8D 84 24 ? ? ? ? 8B 4F ? 50 56 8B 49 ? E8 ? ? ? ?" };
static Target Sprite = { "sprite renderer",
    "55 8B EC 51 8B 55 08 53 8B D9 56 57 85 D2 0F 84 ? ? ? ? 8B 72 ? 83 FE 01 7E ? 80 7A ? 00" };
static Target SlideStart = { "outgoing menu",
    "80 7B ? 00 0F 84 ? ? ? ? 8B 53 ? F3 0F 10 0D ? ? ? ? 85 D2 74 ? 80 7B ? 00 0F 28 D1" };
static Target SlideIn = { "incoming menu",
    "8B 40 ? 8B 53 ? 89 44 24 ? 8B 48 ? 8B 43 ? 8B 72 ? 8B 40 ? 2B 4E ?" };
static Target Slide = { "menu slide speed",
    "8B 86 ? ? ? ? F3 0F 11 40 ? 8B 46 ? 66 0F 6E 45 08 8B 8E ? ? ? ? 0F 5B C0 5E 66 0F 6E 08" };
static Target FadeIn = { "logo fade in", "66 C7 00 01 00 C7 40 04 D4 03 00 00 C7 40 08 D4 03 00 00 8B 40 ? C7 00 00 00 7F 43" };
static Target Logo = { "logo duration", "C7 47 28 00 00 00 00 C7 47 2C E8 03 00 00 C6 47 30 00 89 77 38" };
static Target FadeOut = { "logo fade out", "8B 4E ? 68 B0 04 00 00 6A 01 6A 01 6A 03 C6 46 ? 00 E8 ? ? ? ?" };
static Target* const Targets[] = { &Sizes, &Window, &Handle, &Placement, &Menu, &Frame, &Screen,
    &Background, &Shadows, &Sprite, &SlideStart, &SlideIn, &Slide, &FadeIn, &Logo, &FadeOut };

static bool Ready(const char* feature, std::initializer_list<Target*> required)
{
    for (const Target* target : required)
    {
        if (!Found(*target))
        {
            Log("%s skipped because %s had %d matches.", feature, target->name, target->matches);
            return false;
        }
    }
    return true;
}

static bool Fields(const char* feature, std::initializer_list<int> offsets)
{
    for (int offset : offsets)
    {
        if (offset <= 0 || offset > 0x400 || offset % 4 != 0)
        {
            Log("%s skipped because field offset %d is out of range or unaligned.", feature, offset);
            return false;
        }
    }
    return true;
}

template<class T> static T& Field(void* object, int offset)
{
    return *reinterpret_cast<T*>(static_cast<BYTE*>(object) + offset);
}

struct Change
{
    BYTE* at;
    int value;
};

// Check access to all parts of a change before writing any of them.
static bool Apply(const char* feature, std::initializer_list<Change> changes)
{
    DWORD saved[8];
    int count = 0;
    for (const Change& change : changes)
    {
        if (count == _countof(saved) || !VirtualProtect(change.at, 4, PAGE_EXECUTE_READWRITE, &saved[count]))
        {
            Log("%s skipped. Could not write +0x%X (Windows error %lu).", feature, change.at - g_base, GetLastError());
            break;
        }
        count++;
    }

    bool ok = count == static_cast<int>(changes.size());
    if (ok)
    {
        for (const Change& change : changes)
        {
            int old = Field<int>(change.at, 0);
            Field<int>(change.at, 0) = change.value;
            FlushInstructionCache(GetCurrentProcess(), change.at, 4);
            Log("%s at +0x%X changed from %d to %d.", feature, change.at - g_base, old, change.value);
        }
    }
    while (count > 0)
    {
        DWORD ignored;
        --count;
        if (!VirtualProtect(changes.begin()[count].at, 4, saved[count], &ignored))
        {
            Log("Could not restore page protection for %s (Windows error %lu).", feature, GetLastError());
        }
    }
    return ok;
}

static void** g_window;
static bool g_borderless;
static bool g_enabled;
static bool g_nativeScale;
using SizeFn = void(__fastcall*)(void*, void*, int, int);
static SizeFn g_setSizes;

static void __fastcall SetSizesHook(void* self, void* edx, int w, int h)
{
    BYTE* s = Sizes.at;
    void* engine = Field<void*>(self, s[8]);
    void* settings = Field<void*>(engine, s[11]);
    int& width = Field<int>(settings, s[46]);
    int& height = Field<int>(settings, s[71]);
    bool windowed = Field<bool>(settings, 0);
    Log("Game requested %s at %dx%d with launcher drawing size %dx%d.", windowed ? "windowed mode" : "fullscreen", w, h, width, height);
    if (!windowed && w > 0 && h > 0 && height > 0 && g_enabled)
    {
        if (g_nativeScale)
        {
            height = h;
        }
        width = g_nativeScale ? w : MulDiv(height, w, h) & ~1;
        Log("Using %s at %dx%d.", g_nativeScale ? "one pixel per display pixel" : "launcher zoom", width, height);
        if (g_borderless && *g_window)
        {
            HMODULE sdl = GetModuleHandleA("SDL2.dll");
            using Setter = void(__cdecl*)(void*, int, int);
            auto resize = reinterpret_cast<Setter>(GetProcAddress(sdl, "SDL_SetWindowSize"));
            auto move = reinterpret_cast<Setter>(GetProcAddress(sdl, "SDL_SetWindowPosition"));
            if (resize && move)
            {
                resize(*g_window, w, h + 1);
                move(*g_window, 0, -1);
                Log("Requested borderless client %dx%d at (0,-1) to hide one row.", w, h + 1);
            }
            else
            {
                Log("SDL window controls unavailable. Skipped the extra row.");
            }
        }
        else
        {
            Log("No extra row requested because the borderless window is inactive or unavailable.");
        }
    }
    else
    {
        Log("Drawing size left unchanged (Enabled=%d, windowed=%d, height=%d).", g_enabled, windowed, height);
    }
    g_setSizes(self, edx, w, h);
    Log("Game applied %dx%d with mouse scale %.4f x %.4f.", Field<int>(self, s[22]), Field<int>(self, s[28]),
        Field<float>(self, 0), Field<float>(self, 4));
}

using MenuFn = void(__fastcall*)(void*);
using SpriteFn = void(__fastcall*)(void*, void*, int*, int*, int*, float*);
static MenuFn g_menuDraw;
static SpriteFn g_drawSprite;
static bool g_menuActive;
static int g_screenWidth;
static int g_panelWidth;
static int g_frameWidth;
static int* g_leftFrame;
static int* g_rightFrame;
static int g_slideOffset;
static BYTE* g_calls[7];

static void __fastcall MenuDrawHook(void* menu)
{
    void* engine = Field<void*>(menu, Menu.at[72]);
    void* screen = Field<void*>(engine, Screen.at[8]);
    int width = Field<int>(screen, Screen.at[17]);
    int height = Field<int>(screen, Screen.at[11]);
    int panel = MulDiv(height, 16, 9) & ~1;
    void* library = Field<void*>(engine, Field<int>(Menu.at, 77));
    void* art = Field<void*>(library, Menu.at[83]);
    bool starting = Field<BYTE>(menu, SlideStart.at[2]) != 0;
    bool wide = panel > 0 && width > panel;
    bool ready = art && Field<BYTE>(art, Menu.at[98]);
    static int lastWidth, lastHeight;
    static bool lastReady;
    if (width != lastWidth || height != lastHeight || ready != lastReady)
    {
        Log("Title screen %dx%d, artwork ready=%d. %s (%d pixels wide).", width, height, ready,
            ready && wide ? "Centred the frame" : "Kept the game's layout", ready && wide ? panel : width);
        lastWidth = width;
        lastHeight = height;
        lastReady = ready;
    }
    if (wide && ready)
    {
        int** pieces = Field<int**>(art, Frame.at[5]);
        g_screenWidth = width;
        g_panelWidth = panel;
        g_rightFrame = pieces[1];
        g_leftFrame = pieces[2];
        // The game uses this sprite's width to calculate the logo and frame heights.
        int& frame = Field<int>(g_leftFrame, Frame.at[51]);
        g_frameWidth = frame;
        frame = MulDiv(frame, width, panel);
        g_menuActive = true;
    }

    g_menuDraw(menu);
    if (g_menuActive)
    {
        Field<int>(g_leftFrame, Frame.at[51]) = g_frameWidth;
        g_menuActive = false;
    }
    if (starting)
    {
        Log("Title menu transition at %dx%d. %s", width, height, wide ? "Scaling the slide speed." : "Keeping the original speed.");
    }
    if (wide && starting)
    {
        const int panels[] = { SlideIn.at[5], SlideStart.at[12] };
        for (int offset : panels)
        {
            void* window = Field<void*>(menu, offset);
            void* slide = window ? Field<void*>(window, g_slideOffset) : nullptr;
            if (slide)
            {
                float& speed = Field<float>(slide, Slide.at[10]);
                float old = speed;
                speed = old * width / panel;
                Log("Title panel +0x%X slide speed changed from %.2f to %.2f for width %d.", offset, old, speed, width);
            }
        }
    }
}

static void __fastcall MenuDrawSpriteHook(void* renderer, void* edx, int* sprite, int* box, int* mirror, float* colour)
{
    if (!g_menuActive)
    {
        g_drawSprite(renderer, edx, sprite, box, mirror, colour);
        return;
    }

    for (BYTE* call : g_calls)
    {
        if (_ReturnAddress() != call + 5) continue;
        Field<int>(g_leftFrame, Frame.at[51]) = g_frameWidth;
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
        g_drawSprite(renderer, edx, sprite, moved, mirror, colour);
        return;
    }
    g_drawSprite(renderer, edx, sprite, box, mirror, colour);
}

static void InstallTitle()
{
    if (!Ready("Title", { &Menu, &Frame, &Screen, &Background, &Shadows, &Sprite, &SlideStart, &SlideIn, &Slide })) return;
    g_slideOffset = Field<int>(Slide.at, 2);
    if (!Fields("Title", { Menu.at[72], Field<int>(Menu.at, 77), Menu.at[83], Menu.at[98], Frame.at[5], Frame.at[51],
        Screen.at[8], Screen.at[11], Screen.at[17], SlideStart.at[2], SlideStart.at[12], SlideIn.at[5], g_slideOffset, Slide.at[10] })) return;
    if (Menu.at[72] != Frame.at[2] || Screen.at[2] != Menu.at[72] || Screen.at[8] != Frame.at[24]
        || Field<int>(Slide.at, 21) != g_slideOffset || Frame.at <= Menu.at || Background.at <= Frame.at
        || Shadows.at <= Background.at || SlideStart.at <= Shadows.at || SlideStart.at - Menu.at > 4096)
    {
        Log("Title skipped because its field references or draw order disagree.");
        return;
    }

    // The shadow pair and four frame calls share a renderer with the background.
    // Check each destination before changing how the frame height is calculated.
    g_calls[0] = Background.at + 14;
    const int offsets[] = { 6, 37, 68, 92, 132, 156 };
    for (int i = 0; i < 6; i++)
    {
        g_calls[i + 1] = Shadows.at + offsets[i];
    }
    for (BYTE* call : g_calls)
    {
        if (call + 5 > SlideStart.at || *call != 0xE8 || call + 5 + Field<int>(call, 1) != Sprite.at)
        {
            Log("Title skipped because +0x%X is not a call to the sprite renderer.", call - g_base);
            return;
        }
        Log("Verified title sprite call at +0x%X.", call - g_base);
    }
    if (!Hook(Sprite, MenuDrawSpriteHook, &g_drawSprite) || !Hook(Menu, MenuDrawHook, &g_menuDraw))
    {
        Log("Title adjustments are inactive because a hook failed.");
    }
}

using PlaceFn = void(__fastcall*)(void*, void*, int*, int, int);
static PlaceFn g_placeWindow;
static void** g_screen;

static void __fastcall PlaceWindowHook(void* anchors, void* edx, int* box, int x, int y)
{
    float& screenWidth = Field<float>(*g_screen, Placement.at[35]);
    float original = screenWidth;
    int height = static_cast<int>(Field<float>(*g_screen, Placement.at[21]));
    int panel = MulDiv(height, 16, 9) & ~1;
    int side = panel > 0 && original > panel ? (static_cast<int>(original) - panel) / 2 : 0;
    // The original function computes the panel and all its click bounds from this width.
    if (side)
    {
        screenWidth = static_cast<float>(panel);
    }
    g_placeWindow(anchors, edx, box, x + side, y);
    screenWidth = original;
    static int lastSide = -1;
    if (lastSide != side)
    {
        Log("HUD at %.0fx%d uses width %d and horizontal inset %d.", original, height, side ? panel : static_cast<int>(original), side);
        lastSide = side;
    }
}

static DWORD WINAPI Install(void* module)
{
    HMODULE self = static_cast<HMODULE>(module);
    if (!StartLog(self)) return 0;
    char path[MAX_PATH];
    GetModuleFileNameA(self, path, MAX_PATH);
    *strrchr(path, '\\') = '\0';
    char ini[MAX_PATH];
    sprintf_s(ini, "%s\\9thDawnII.Ultrawide.ini", path);
    g_base = reinterpret_cast<BYTE*>(GetModuleHandleA(nullptr));
    Log("9th Dawn II Ultrawide 0.1.1, Release x86, built " __DATE__ " " __TIME__ ".");
    LogGameAndSystem();
    LogWhatIsLoaded();
    monitor.start(self, L"SDL_app", Log);
    g_enabled = GetPrivateProfileIntA("Display", "Enabled", 1, ini) != 0;
    g_nativeScale = GetPrivateProfileIntA("Display", "NativeScale", 0, ini) != 0;
    bool hud = GetPrivateProfileIntA("Display", "CentredHud", 0, ini) != 0;
    bool borderless = GetPrivateProfileIntA("Display", "BorderlessWindow", 1, ini) != 0;
    bool skip = GetPrivateProfileIntA("General", "SkipSplash", 1, ini) != 0;
    Log("At launch Enabled=%d, NativeScale=%d, CentredHud=%d, BorderlessWindow=%d, SkipSplash=%d.",
        g_enabled, g_nativeScale, hud, borderless, skip);
    FindTargets(Targets, _countof(Targets));
    LogTargets(Targets, _countof(Targets));

    if (!borderless)
    {
        Log("BorderlessWindow is off. Kept SDL's desktop fullscreen flags.");
    }
    else if (Ready("Borderless window", { &Window, &Handle }))
    {
        g_window = reinterpret_cast<void**>(AddressIn(Handle, 12));
        if (g_window)
        {
            g_borderless = Apply("Borderless window flags and position",
                { { Window.at + 1, 0x12 }, { Window.at + 19, 0 }, { Window.at + 24, 0 } });
        }
    }
    if (!skip)
    {
        Log("SkipSplash is off. Kept the original startup timings.");
    }
    else if (Ready("Logo skip", { &FadeIn, &Logo, &FadeOut }))
    {
        Apply("Logo timing in milliseconds", { { FadeIn.at + 8, 16 }, { FadeIn.at + 15, 16 },
            { Logo.at + 10, 16 }, { FadeOut.at + 4, 16 } });
    }
    if (!g_enabled)
    {
        Log("Enabled is off. Skipped drawing size, NativeScale, title and HUD adjustments.");
        return 0;
    }

    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("Drawing size, title and HUD hooks unavailable. MinHook returned %s.", MH_StatusToString(status));
        return 0;
    }
    if (Ready("Drawing size", { &Sizes }))
    {
        BYTE* s = Sizes.at;
        if (Fields("Drawing size", { s[8], s[11], s[22], s[28], s[46], s[71] }) && s[22] == s[54] && s[22] == s[59]
            && s[28] == s[74] && s[11] == s[65] && s[71] == s[46] + 4)
        {
            Hook(Sizes, SetSizesHook, &g_setSizes);
        }
        else
        {
            Log("Drawing size skipped because windowed and fullscreen field references disagree.");
        }
    }
    InstallTitle();
    if (!hud)
    {
        Log("CentredHud is off. Kept the game's HUD and panel anchors.");
    }
    else if (Ready("HUD", { &Placement }) && Fields("HUD", { Placement.at[21], Placement.at[35] }))
    {
        g_screen = reinterpret_cast<void**>(AddressIn(Placement, 10));
        if (g_screen)
        {
            Hook(Placement, PlaceWindowHook, &g_placeWindow);
        }
    }
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && !reserved) monitor.stop();
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(module);
        HANDLE worker = CreateThread(nullptr, 0, Install, module, 0, nullptr);
        if (!worker) return FALSE;
        CloseHandle(worker);
    }
    return TRUE;
}
