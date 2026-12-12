#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include "minhook/include/MinHook.h"

// Places in the game's code, with the bytes each one starts with. The bytes are checked before
// anything is changed, so a game update leaves the game alone instead of crashing it.
struct Target
{
    DWORD rva;
    BYTE start[8];
};

// Runs every console command the game sends. The game applies its resolution with r.SetRes.
static const Target ConsoleCommand = { 0x17F2600, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x49, 0x8B } };
// The engine's own resolution change (width, height, window mode), used at start-up and by Alt+Enter.
static const Target ResolutionChange = { 0x1A8F490, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74 } };
// Hands the engine the camera's view to build the picture from. The battle HUD reads the camera's
// angle elsewhere and must keep the 16:9 value or it ends up outside the screen.
static const Target ViewPoint = { 0x181BC20, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C } };
// Where that view keeps its angle, and the switch that holds it to 16:9 with bars at the sides
// (menus, loading, cutscenes).
static const DWORD ViewAngle = 0x18;
static const DWORD ViewLockedTo169 = 0x2C;
// The game's map loading. The first map it asks for comes after the logos.
static const Target LoadMap = { 0x3F6180, { 0x4C, 0x8B, 0xDC, 0x55, 0x56, 0x57, 0x41, 0x54 } };

// Hands the engine the screen area a menu widget is stretched over, every frame.
static const Target MenuAnchors = { 0x120F470, { 0x0F, 0x10, 0x81, 0xE0, 0x01, 0x00, 0x00, 0x48 } };

// The engine's text string: the letters, how many are used including the ending zero, and room.
struct FString
{
    wchar_t* letters;
    int count;
    int room;
};

typedef void (*ConsoleCommandFn)(void* world, FString* command, void* player);
typedef void (*ResolutionChangeFn)(unsigned int width, unsigned int height, int mode);
typedef void (*ViewPointFn)(void* player, BYTE* view, int stereo);
typedef bool (*LoadMapFn)(void* flow, FString* name, bool fullPath);
typedef float* (*MenuAnchorsFn)(BYTE* widget, float* anchors);
typedef void (WINAPI* GetTimeFn)(LPFILETIME time);

static BYTE* g_base;
static ConsoleCommandFn g_consoleCommand;
static ResolutionChangeFn g_resolutionChange;
static ViewPointFn g_viewPoint;
static LoadMapFn g_loadMap;
static MenuAnchorsFn g_menuAnchors;
static GetTimeFn g_getTime;
static volatile float g_uiAspect;
static bool g_installed;
static char g_iniPath[MAX_PATH];
static char g_logPath[MAX_PATH];

static bool g_monitorResolution;
static bool g_skipIntro;
static volatile bool g_introOver;
static volatile bool g_flatScenes;
static volatile HWND g_window;
static volatile LONG g_windowWidth;
static volatile LONG g_windowHeight;

static void Log(const char* format, ...)
{
    FILE* file = nullptr;
    if (fopen_s(&file, g_logPath, "a") != 0)
    {
        return;
    }

    // Seconds since the game started.
    static const ULONGLONG started = GetTickCount64();
    fprintf(file, "[%6.1f] ", (GetTickCount64() - started) / 1000.0);

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}

static wchar_t g_command[64];

// Swaps the size in the game's r.SetRes for the monitor's, as the game's own list only offers 16:9
// sizes. Fullscreen ("f") always becomes borderless ("wf"); the game never gets exclusive fullscreen.
static bool ChangedSizeCommand(FString* command, FString& changed)
{
    if (command == nullptr || command->letters == nullptr) return false;
    if (_wcsnicmp(command->letters, L"r.setres ", 9) != 0) return false;

    unsigned int width = 0;
    unsigned int height = 0;
    wchar_t mode[8] = {};
    if (swscanf_s(command->letters + 9, L"%ux%u%7s", &width, &height, mode, (unsigned)_countof(mode)) < 2) return false;

    unsigned int newWidth = width;
    unsigned int newHeight = height;
    HMONITOR monitor = MonitorFromWindow(g_window, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info = { sizeof(info) };
    if (g_monitorResolution && GetMonitorInfoA(monitor, &info))
    {
        newWidth = info.rcMonitor.right - info.rcMonitor.left;
        newHeight = info.rcMonitor.bottom - info.rcMonitor.top;
    }

    bool exclusive = _wcsicmp(mode, L"f") == 0;
    if (newWidth == width && newHeight == height && !exclusive) return false;

    swprintf_s(g_command, L"r.SetRes %ux%u%s", newWidth, newHeight, exclusive ? L"wf" : mode);
    changed.letters = g_command;
    changed.count = (int)wcslen(g_command) + 1;
    changed.room = changed.count;
    Log("Game asked for %ux%u%ls, using %ux%u%ls", width, height, mode, newWidth, newHeight, exclusive ? L"wf" : mode);
    return true;
}

// Window mode 0 is exclusive fullscreen, 1 borderless.
static void ResolutionChangeHook(unsigned int width, unsigned int height, int mode)
{
    if (mode == 0)
    {
        Log("Engine asked for %ux%u fullscreen, using borderless", width, height);
        mode = 1;
    }

    g_resolutionChange(width, height, mode);
}

static void ConsoleCommandHook(void* world, FString* command, void* player)
{
    FString changed = {};
    if (ChangedSizeCommand(command, changed))
    {
        g_consoleCommand(world, &changed, player);
        return;
    }

    g_consoleCommand(world, command, player);
}

// The game's camera angle is a 16:9 width. On a wider screen the picture gets the angle that
// keeps the 16:9 height and shows more at the sides, cutscenes included. Story cutscenes and
// character select keep the game's 16:9: their backdrops are flat pictures whose edges show when
// widened.
static void ViewPointHook(void* player, BYTE* view, int stereo)
{
    g_viewPoint(player, view, stereo);
    if ((view[ViewLockedTo169] & 1) != 0 && g_flatScenes) return;
    view[ViewLockedTo169] &= ~1;

    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    if (height <= 0) return;

    float wider = ((float)width / (float)height) / (16.0f / 9.0f);
    if (wider <= 1.005f) return;

    const float radians = 3.14159265f / 180.0f;
    float* fov = (float*)(view + ViewAngle);
    *fov = 2.0f * atanf(tanf(*fov * radians / 2.0f) * wider) / radians;
}

// The engine's list of names. A game object keeps its class at 0x10 and a name's number at 0x18.
static const DWORD NameList = 0x35CAFD0;

static void ClassName(BYTE* object, char* name, size_t room)
{
    name[0] = '\0';
    BYTE* type = *(BYTE**)(object + 0x10);
    BYTE*** chunks = *(BYTE****)(g_base + NameList);
    if (type == nullptr || chunks == nullptr) return;

    int index = *(int*)(type + 0x18);
    BYTE** chunk = chunks[index / 0x4000];
    BYTE* entry = chunk != nullptr ? chunk[index % 0x4000] : nullptr;
    if (entry == nullptr) return;
    if ((entry[0] & 1) != 0) sprintf_s(name, room, "%ls", (wchar_t*)(entry + 0x10));
    else strncpy_s(name, room, (char*)(entry + 0x10), _TRUNCATE);
}

enum class MenuFit
{
    UiAspect,
    FullWidth,
    Hidden,
    ButtonHints,
};

// Popups and fades darken the whole screen, so they keep the full width.
static const char* const FullWidthMenus[] = { "WD_Fade_C", "WD_OnePoint_C", "WD_WindowBase_C" };
// The start-up logos and the health warning, hidden when the intro is skipped.
static const char* const IntroMenus[] = { "WD_EyeProtect_C", "WD_LogoCapcom_C", "WD_LogoMarvel_C", "WD_UE4_C", "WD_LogoCRIWare_C" };

struct MenuKind
{
    BYTE* type;
    MenuFit fit;
};

static MenuKind g_menuKinds[256];
static int g_menuKindCount;

static BYTE* volatile g_fadeType;
static BYTE* volatile g_mainMenuType;
static volatile ULONGLONG g_titleShownAt;
static volatile bool g_titleOver;

static bool NameIn(const char* name, const char* const* list, size_t count)
{
    for (size_t i = 0; i < count; i++)
    {
        if (strcmp(name, list[i]) == 0) return true;
    }

    return false;
}

// The "press any button" screen is pressed through like the logos, once per launch. Pressing stops
// as soon as the fade or the main menu shows, so no press lands on the menu.
static void WatchTitle(BYTE* widget)
{
    if (!g_skipIntro || g_titleOver || g_titleShownAt == 0) return;

    BYTE* type = *(BYTE**)(widget + 0x10);
    if (type == nullptr || (type != g_fadeType && type != g_mainMenuType)) return;
    g_titleOver = true;
    Log("Title screen over");
}

static MenuFit FitOf(BYTE* widget)
{
    BYTE* type = *(BYTE**)(widget + 0x10);
    for (int i = 0; i < g_menuKindCount; i++)
    {
        if (g_menuKinds[i].type == type) return g_menuKinds[i].fit;
    }

    char name[128];
    ClassName(widget, name, sizeof(name));
    MenuFit fit = MenuFit::UiAspect;
    if (NameIn(name, FullWidthMenus, _countof(FullWidthMenus))) fit = MenuFit::FullWidth;
    if (g_skipIntro && NameIn(name, IntroMenus, _countof(IntroMenus))) fit = MenuFit::Hidden;
    if (strncmp(name, "WD_BtnNavi", 10) == 0) fit = MenuFit::ButtonHints;

    if (strcmp(name, "WD_Fade_C") == 0) g_fadeType = type;
    if (strcmp(name, "WD_MainMenu_C") == 0) g_mainMenuType = type;

    Log("Menu %s: %s", name, fit == MenuFit::Hidden ? "hidden" : fit == MenuFit::FullWidth ? "full width"
        : fit == MenuFit::ButtonHints ? "button hints" : "UI aspect");
    if (g_menuKindCount < _countof(g_menuKinds)) g_menuKinds[g_menuKindCount++] = { type, fit };
    WatchTitle(widget);
    return fit;
}

// Menus added across the whole screen are held to the UI Aspect shape in the middle.
static float* MenuAnchorsHook(BYTE* widget, float* anchors)
{
    g_menuAnchors(widget, anchors);
    WatchTitle(widget);
    LONG width = g_windowWidth;
    LONG height = g_windowHeight;
    bool corner = anchors[0] == 0 && anchors[1] == 0 && anchors[2] == 0 && anchors[3] == 0;
    if (corner)
    {
        // The button hints are laid out in a 16:9 box pinned to the top left of the screen. Moving
        // its corner to the left edge of the 16:9 middle puts them back under the menu.
        if (height <= 0 || FitOf(widget) != MenuFit::ButtonHints) return anchors;
        float screen = (float)width / (float)height;
        if (screen <= 16.0f / 9.0f + 0.01f) return anchors;
        anchors[0] = anchors[2] = (1 - (16.0f / 9.0f) / screen) / 2;
        return anchors;
    }

    if (anchors[0] != 0 || anchors[1] != 0 || anchors[2] != 1 || anchors[3] != 1) return anchors;

    MenuFit fit = FitOf(widget);
    if (fit == MenuFit::Hidden)
    {
        anchors[2] = 0;
        anchors[3] = 0;
        return anchors;
    }

    float shape = g_uiAspect;
    if (fit == MenuFit::FullWidth || fit == MenuFit::ButtonHints || shape <= 0 || height <= 0) return anchors;

    float screen = (float)width / (float)height;
    if (screen <= shape + 0.01f) return anchors;

    float side = (1 - shape / screen) / 2;
    anchors[0] = side;
    anchors[2] = 1 - side;
    return anchors;
}

static void ReadUiAspect()
{
    char text[32] = {};
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA("Display", "UIAspect", "16:9", text, sizeof(text), g_iniPath);
    g_uiAspect = sscanf_s(text, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;
    Log("UI aspect: %s", g_uiAspect > 0 ? text : "Auto");
}

static bool LoadMapHook(void* flow, FString* name, bool fullPath)
{
    if (!g_introOver)
    {
        g_introOver = true;
        if (g_skipIntro) Log("Logos over");
    }

    // The "press any button" screen opens with the Title map.
    if (g_skipIntro && g_titleShownAt == 0 && name != nullptr && name->letters != nullptr && _wcsicmp(name->letters, L"Title") == 0)
    {
        g_titleShownAt = GetTickCount64();
        Log("Title screen");
    }

    // The maps the story cutscenes and character and stage select play in.
    g_flatScenes = name != nullptr && name->letters != nullptr
        && (_wcsicmp(name->letters, L"MoviePlay") == 0 || _wcsicmp(name->letters, L"CharaSelect") == 0);

    return g_loadMap(flow, name, fullPath);
}

static BOOL CALLBACK FindGameWindow(HWND window, LPARAM found)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    char name[32] = {};
    GetClassNameA(window, name, sizeof(name));
    if (process == GetCurrentProcessId() && strcmp(name, "UnrealWindow") == 0 && IsWindowVisible(window))
    {
        *(HWND*)found = window;
        return FALSE;
    }

    return TRUE;
}

// Keeps the window size for the camera, and presses Enter through the logos and the title screen at
// start-up: the game skips each one on a key press. Down and up go on separate passes so the game
// sees the key held.
static DWORD WINAPI WatchWindow(LPVOID)
{
    UINT scan = MapVirtualKeyA(VK_RETURN, MAPVK_VK_TO_VSC);
    int presses = 0;
    FILETIME saved = {};
    for (;;)
    {
        // UI Aspect applies as soon as the ini is saved.
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info) && CompareFileTime(&info.ftLastWriteTime, &saved) != 0)
        {
            if (saved.dwLowDateTime != 0 || saved.dwHighDateTime != 0) ReadUiAspect();
            saved = info.ftLastWriteTime;
        }

        HWND window = g_window;
        if (window == nullptr || !IsWindow(window))
        {
            window = nullptr;
            EnumWindows(&FindGameWindow, (LPARAM)&window);
            g_window = window;
        }

        RECT client = {};
        if (window != nullptr && GetClientRect(window, &client))
        {
            g_windowWidth = client.right;
            g_windowHeight = client.bottom;
        }

        // Gives up on the title screen after 15 seconds in case it ignores the presses.
        ULONGLONG titleShownAt = g_titleShownAt;
        bool onTitle = titleShownAt != 0 && !g_titleOver && GetTickCount64() - titleShownAt < 15000;
        bool pressing = g_skipIntro && (!g_introOver || onTitle);

        // A last key up after pressing stops, so Enter is never left held.
        if (window != nullptr && (pressing || presses % 2 == 1))
        {
            if (presses % 2 == 0) PostMessageA(window, WM_KEYDOWN, VK_RETURN, 1 | (scan << 16));
            else PostMessageA(window, WM_KEYUP, VK_RETURN, 0xC0000001 | (scan << 16));
            presses++;
        }

        Sleep(pressing ? 100 : 250);
    }
}

static bool StartsAsExpected(const Target& target)
{
    return memcmp(g_base + target.rva, target.start, sizeof(target.start)) == 0;
}

static bool CodeIsReadable()
{
    return StartsAsExpected(ConsoleCommand) && StartsAsExpected(ViewPoint) && StartsAsExpected(LoadMap);
}

template <typename T>
static bool Hook(const Target& target, T replacement, T* original)
{
    void* address = g_base + target.rva;
    return MH_CreateHook(address, (void*)replacement, (void**)original) == MH_OK && MH_EnableHook(address) == MH_OK;
}

static void InstallGameHooks()
{
    g_installed = true;
    bool hooked = Hook(ConsoleCommand, &ConsoleCommandHook, &g_consoleCommand) && Hook(ViewPoint, &ViewPointHook, &g_viewPoint)
        && Hook(LoadMap, &LoadMapHook, &g_loadMap);
    Log("Game code hooks: %s", hooked ? "on" : "could not be set up");
    if (!hooked) return;

    ReadUiAspect();
    if (!StartsAsExpected(ResolutionChange) || !Hook(ResolutionChange, &ResolutionChangeHook, &g_resolutionChange)) Log("Borderless: game code not as expected, left alone");
    if (!StartsAsExpected(MenuAnchors) || !Hook(MenuAnchors, &MenuAnchorsHook, &g_menuAnchors)) Log("Menu width: game code not as expected, left alone");

    CreateThread(nullptr, 0, &WatchWindow, nullptr, 0, nullptr);
}

// Steam's wrapper unpacks the game's code as it starts. The first call for the time with the code
// readable is the moment to change it.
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
    sprintf_s(g_iniPath, "%s\\MVCI.Ultrawide.ini", folder);
    sprintf_s(g_logPath, "%s\\MVCI.Ultrawide.log", folder);
    DeleteFileA(g_logPath);

    g_monitorResolution = GetPrivateProfileIntA("Display", "MonitorResolution", 1, g_iniPath) != 0;
    g_skipIntro = GetPrivateProfileIntA("General", "SkipIntro", 1, g_iniPath) != 0;
    Log("Monitor resolution: %s, skip intro: %s", g_monitorResolution ? "on" : "off", g_skipIntro ? "on" : "off");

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
        // The small MVCI.exe in the game's top folder only starts this one.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (strstr(exe, "\\Binaries\\Win64\\") == nullptr || _stricmp(strrchr(exe, '\\') + 1, "MVCI.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
