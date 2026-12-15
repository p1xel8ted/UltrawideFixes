static float g_testLastAngle;
// How often each marker position function was asked, since the last count.
static volatile LONG g_testMarkerCalls[3];

// Test builds only (build.ps1 -Test). Removed before a release.
// [Test] in the ini:
//   Windowed=1       whatever Screen Mode the game has saved, it runs in a window
//   Background=1     the window opens behind the others and never takes the keyboard
//   Confirm=30,45    confirm is pressed on the title screen at these seconds
// While the game runs, a line written to SDGundamBA.Ultrawide.do.txt beside the .asi is carried out:
//   A            press a gamepad button for a fifth of a second (A B X Y Start Back Up Down Left
//                Right LB RB LT RT LS RS, and Fwd Bwd StickL StickR LookL LookR for the sticks)
//   Fwd 5        hold it for 5 seconds
//   shot         the engine saves a screenshot
//   say hello    the text goes in the log
//   camera 0     the fix leaves the camera alone, to compare with the unmodified picture (camera 1 puts it back)
//   places 1     the camera's position goes in the log once a second (places 0 stops it)
struct TestString
{
    const wchar_t* letters;
    int count;
    int room;
};

struct PadState
{
    DWORD packet;
    WORD buttons;
    BYTE leftTrigger;
    BYTE rightTrigger;
    SHORT leftX;
    SHORT leftY;
    SHORT rightX;
    SHORT rightY;
};

typedef TestString* (*ConsoleCommandFn)(BYTE* controller, TestString* result, TestString* command, bool log);
typedef DWORD (WINAPI* PadFn)(DWORD user, PadState* state);
typedef BOOL (WINAPI* ShowWindowFn)(HWND window, int how);
typedef BOOL (WINAPI* SetForegroundFn)(HWND window);
typedef HWND (WINAPI* SetActiveFn)(HWND window);

static PadFn g_pad;
static ShowWindowFn g_showWindow;
static SetForegroundFn g_setForeground;
static SetActiveFn g_setActive;
static SetActiveFn g_setFocus;
static bool g_testWindowed;
static volatile bool g_places;
static volatile bool g_testLeaveCamera;
static int g_confirmAt[8];
static char g_doPath[MAX_PATH];
static char g_held[16];
static ULONGLONG g_heldUntil;
static volatile bool g_shotWanted;
static DWORD g_padPacket;
static const ULONGLONG g_testStarted = GetTickCount64();

static unsigned int TestWindowMode(unsigned int mode, char size)
{
    Log("test: game applies screen mode %u, size %d from its list", mode, size);
    return g_testWindowed ? Windowed : mode;
}

static bool IsGameWindow(HWND window)
{
    char name[32] = {};
    GetClassNameA(window, name, sizeof(name));
    return strcmp(name, "UnrealWindow") == 0;
}

static BOOL WINAPI ShowWindowHook(HWND window, int how)
{
    if (!IsGameWindow(window) || how == SW_HIDE || how == SW_MINIMIZE) return g_showWindow(window, how);

    BOOL result = g_showWindow(window, SW_SHOWNOACTIVATE);
    static bool sentBack;
    if (!sentBack)
    {
        sentBack = true;
        SetWindowPos(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    return result;
}

static BOOL WINAPI SetForegroundHook(HWND window)
{
    return TRUE;
}

static HWND WINAPI SetActiveHook(HWND window)
{
    return GetActiveWindow();
}

static HWND WINAPI SetFocusHook(HWND window)
{
    return GetFocus();
}

// Once the game is told it is active it follows the real mouse pointer, which is busy elsewhere.
typedef BOOL (WINAPI* CursorPosFn)(POINT* point);
static CursorPosFn g_cursorPos;

static BOOL WINAPI CursorPosHook(POINT* point)
{
    point->x = -30000;
    point->y = -30000;
    return TRUE;
}

static void ReadWhatToDo()
{
    // Asked from both the gamepad check and the camera, so it works whichever is running.
    static volatile LONG reading;
    static ULONGLONG lastLook;
    ULONGLONG time = GetTickCount64();
    if (time - lastLook < 100 || InterlockedExchange(&reading, 1) != 0) return;

    lastLook = time;
    struct Done { ~Done() { reading = 0; } } done;
    FILE* file = nullptr;
    if (fopen_s(&file, g_doPath, "r") != 0) return;

    char line[128] = {};
    fgets(line, sizeof(line), file);
    fclose(file);
    DeleteFileA(g_doPath);
    line[strcspn(line, "\r\n")] = '\0';

    char word[16] = {};
    float seconds = 0.2f;
    if (sscanf_s(line, "%15s %f", word, (unsigned)sizeof(word), &seconds) < 1) return;

    if (_stricmp(word, "shot") == 0)
    {
        g_shotWanted = true;
    }
    else if (_stricmp(word, "camera") == 0)
    {
        g_testLeaveCamera = seconds < 0.5f;
        Log("test: camera change %s", g_testLeaveCamera ? "off" : "on");
    }
    else if (_stricmp(word, "places") == 0)
    {
        g_places = seconds > 0.5f;
    }
    else if (_stricmp(word, "say") == 0)
    {
        Log("test: %s", line + 3);
    }
    else
    {
        strcpy_s(g_held, word);
        g_heldUntil = GetTickCount64() + (ULONGLONG)(seconds * 1000);
        Log("test: %s held for %.1f s", word, seconds);
    }
}

// The game is told a gamepad is plugged in, with whatever the test is holding down.
static DWORD WINAPI PadHook(DWORD user, PadState* state)
{
    if (user != 0) return ERROR_DEVICE_NOT_CONNECTED;

    ULONGLONG now = GetTickCount64();
    ReadWhatToDo();
    static bool said;
    if (!said)
    {
        said = true;
        Log("test: the game is asking for the gamepad");
    }

    static const struct { const char* name; WORD button; } buttons[] = { { "Up", 1 }, { "Down", 2 }, { "Left", 4 }, { "Right", 8 },
        { "Start", 0x10 }, { "Back", 0x20 }, { "LS", 0x40 }, { "RS", 0x80 }, { "LB", 0x100 }, { "RB", 0x200 }, { "A", 0x1000 },
        { "B", 0x2000 }, { "X", 0x4000 }, { "Y", 0x8000 } };
    PadState pad = {};
    if (now < g_heldUntil)
    {
        for (const auto& button : buttons)
        {
            if (_stricmp(g_held, button.name) == 0) pad.buttons = button.button;
        }

        if (_stricmp(g_held, "LT") == 0) pad.leftTrigger = 255;
        if (_stricmp(g_held, "RT") == 0) pad.rightTrigger = 255;
        if (_stricmp(g_held, "Fwd") == 0) pad.leftY = 32767;
        if (_stricmp(g_held, "Bwd") == 0) pad.leftY = -32767;
        if (_stricmp(g_held, "StickL") == 0) pad.leftX = -32767;
        if (_stricmp(g_held, "StickR") == 0) pad.leftX = 32767;
        if (_stricmp(g_held, "LookL") == 0) pad.rightX = -32767;
        if (_stricmp(g_held, "LookR") == 0) pad.rightX = 32767;
    }

    static PadState last;
    if (memcmp(&pad, &last, sizeof(pad)) != 0)
    {
        last = pad;
        g_padPacket++;
    }

    pad.packet = g_padPacket;
    *state = pad;
    return ERROR_SUCCESS;
}

// Real controllers are kept out, PlayStation ones included: the game reads them even when another
// game is being played with them.
typedef int (*ScePadFn)(int handle, void* data);
static ScePadFn g_scePadRead;

static int ScePadReadHook(int handle, void* data)
{
    return (int)0x80920007;
}

static void TestEachView(BYTE* player, BYTE* view)
{
    ReadWhatToDo();
    static float lastAngle;
    static int lastHeld = -1;
    static ULONGLONG lastSaid;
    ULONGLONG now = GetTickCount64();
    float angle = *(float*)(view + 0x18);
    int held = view[0x30] & 1;
    if ((fabsf(angle - lastAngle) > 0.5f || held != lastHeld) && now - lastSaid >= 1000)
    {
        Log("test: view angle %.2f shape %.4f held %d flat %d", angle, *(float*)(view + 0x2C), held, view[0x34]);
        lastAngle = angle;
        lastHeld = held;
        lastSaid = now;
    }

    // Where the camera is, once a second, to compare how far the player gets at each frame rate.
    // The highest point since the last line shows how high a jump went.
    static ULONGLONG lastPlace;
    static float highest = -1e9f;
    float* place = (float*)view;
    if (place[2] > highest) highest = place[2];
    if (g_places && now - lastPlace >= 1000)
    {
        lastPlace = now;
        Log("test: camera at %.0f %.0f %.0f, highest %.0f", place[0], place[1], place[2], highest);
        highest = -1e9f;
    }

    static ULONGLONG lastCount;
    static int views;
    views++;
    if (now - lastCount >= 5000)
    {
        if (lastCount != 0) Log("test: %.0f views a second", views * 1000.0 / (now - lastCount));
        Log("test: marker places asked for: game %ld in pixels, %ld in menu units, engine %ld", InterlockedExchange(&g_testMarkerCalls[0], 0),
            InterlockedExchange(&g_testMarkerCalls[1], 0), InterlockedExchange(&g_testMarkerCalls[2], 0));
        lastCount = now;
        views = 0;
    }

    BYTE* controller = *(BYTE**)(player + 0x30);
    if (!g_shotWanted || controller == nullptr) return;

    g_shotWanted = false;
    static const wchar_t text[] = L"SCREENSHOT SHOWUI";
    TestString command = { text, _countof(text), _countof(text) };
    TestString result = {};
    (*(ConsoleCommandFn*)(*(BYTE**)controller + 3144))(controller, &result, &command, false);
    Log("test: screenshot");
}

static void TestEachTitleFrame(BYTE* title)
{
    static int last = -1;
    int now = title[560] | (title[1520] << 8) | (title[1616] << 16) | (title[1904] << 24);
    if (now != last)
    {
        Log("test: title step %d, logo step %d (logo %d), notice step %d, movie step %d", title[560], title[1520],
            *(int*)(title + 1524), title[1616], title[1904]);
        last = now;
    }

    int seconds = (int)((GetTickCount64() - g_testStarted) / 1000);
    for (int& at : g_confirmAt)
    {
        if (at > 0 && seconds >= at)
        {
            Log("test: confirm pressed on the title screen");
            title[568] = 1;
            at = 0;
        }
    }
}

template <typename Fn>
static bool TestHook(const char* dll, const char* name, Fn hook, Fn* original)
{
    void* at = (void*)GetProcAddress(LoadLibraryA(dll), name);
    return at != nullptr && MH_CreateHook(at, (void*)hook, (void**)original) == MH_OK && MH_EnableHook(at) == MH_OK;
}

// Runs as soon as the .asi loads, before the game has made its window.
static void InstallEarlyTestHooks()
{
    strcpy_s(g_doPath, g_iniPath);
    strcpy_s(strrchr(g_doPath, '.'), 16, ".do.txt");
    DeleteFileA(g_doPath);
    g_testWindowed = GetPrivateProfileIntA("Test", "Windowed", 0, g_iniPath) != 0;
    bool background = GetPrivateProfileIntA("Test", "Background", 0, g_iniPath) != 0;
    char text[64] = {};
    GetPrivateProfileStringA("Test", "Confirm", "", text, sizeof(text), g_iniPath);
    sscanf_s(text, "%d,%d,%d,%d,%d,%d,%d,%d", &g_confirmAt[0], &g_confirmAt[1], &g_confirmAt[2], &g_confirmAt[3],
        &g_confirmAt[4], &g_confirmAt[5], &g_confirmAt[6], &g_confirmAt[7]);

    bool pad = TestHook("XINPUT1_3.dll", "XInputGetState", &PadHook, &g_pad)
        && TestHook("libScePad.dll", "scePadReadState", &ScePadReadHook, &g_scePadRead);
    bool quiet = !background || (TestHook("user32.dll", "ShowWindow", &ShowWindowHook, &g_showWindow)
        && TestHook("user32.dll", "SetForegroundWindow", &SetForegroundHook, &g_setForeground)
        && TestHook("user32.dll", "SetActiveWindow", &SetActiveHook, &g_setActive)
        && TestHook("user32.dll", "SetFocus", &SetFocusHook, &g_setFocus)
        && TestHook("user32.dll", "GetCursorPos", &CursorPosHook, &g_cursorPos));
    Log("test: windowed %d, background %d (%s), pretend gamepad %s", g_testWindowed, background, quiet ? "ok" : "FAILED",
        pad ? "ok" : "FAILED");
}

// Runs once the game's code is readable.
static void InstallTestHooks()
{

}
