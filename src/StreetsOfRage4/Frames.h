#pragma once
#include <atomic>

// The game moves everything 60 times a second and draws once after each step. Here it keeps those
// steps and draws extra pictures between them. Fighters, objects and the camera are shown part of
// the way from their last place to their new one, and put back before the game runs again.

static Target FrameTimer{ "frame timer",
    "48 89 4B 10 48 89 7B 08 48 8B 03 48 3B C1 7E 2F 48 3B C1 7E 2A" };
static Target FrameWait{ "wait for the next step",
    "48 8D 4C 24 50 E8 ? ? ? ? 48 8B 4C 24 50 48 8B 43 10 48 8B D1 48 2B 53 08 48 03 C2 48 89 43 10 48 89 4B 08 48 39 03 7F D6" };
static Target LevelStep{ "level step",
    "41 57 41 56 57 56 55 53 48 81 EC C8 00 00 00 48 8B F1 48 8D 7C 24 60 B9 1A 00 00 00 33 C0 F3 AB 48 8B CE 48 8B F1 E8" };
static Target ObjectStep{ "object positions",
    "48 8D 57 60 48 8D 4F 70 48 8B 02 48 89 01 8B 42 08 89 41 08 48 8D 57 60 48 8B CF E8" };
static Target DrawStart{ "start of the level picture",
    "48 8B 48 08 83 79 10 00 0F 86 ? ? ? ? 48 8B 49 08 83 79 08 00 0F 86 ? ? ? ? 4C 8B 71 10" };
static Target DrawDone{ "end of the level picture",
    "48 8B 4F 08 39 09 E8 ? ? ? ? E8 ? ? ? ? 4C 8B F0 33 C0 49 89 46 08" };
// The HUD and some menus move their animations on while they are being drawn.
static Target LayoutStep{ "HUD and menu animation step",
    "57 56 48 83 EC 28 48 8B F9 48 8B F2 48 83 3E 00 75 ? 48 8B CF E8 ? ? ? ? 48 8B D0 48 8B CE E8" };

struct StepTimer { long long period, last, saved; };
struct Place { int x, y, z; };

static std::atomic<int> g_frameLimit{ 0 };      // -1 = the game's own 60, 0 = no limit
static std::atomic<bool> g_smooth{ true };
static StepTimer* g_timer;
static long long g_clock;
static long long g_nextFrame;
static BYTE* g_waitAgain;
static BYTE* g_waitLeave;
static BYTE* g_return;
static bool g_extraPicture;

// Set while a step runs, so a paused or frozen level is never moved.
static bool g_levelMoved;
static bool g_objectsMoved;
static Place g_cameraBefore;

static const int MaxPlaces = 1024;
static Place g_places[MaxPlaces];
static BYTE* g_owners[MaxPlaces];
static int g_placeCount;
static Place g_cameraPlace;
static bool g_cameraShifted;

// Sent to the log by the settings thread, so nothing is written to disk mid-frame.
static std::atomic<unsigned> g_steps, g_pictures, g_between, g_lost;

static BYTE* ListItems(BYTE* list, int& count)
{
    count = *(int*)(list + 0x10);
    return *(BYTE**)(list + 8) + 0x10;
}

static int Part(int before, int now, float back)
{
    return now - (int)((now - before) * back);
}

// A jump of more than a step or two is a teleport or a cut, and is shown where it lands.
static bool Near(const Place& a, const Place& b)
{
    const int most = 0x18000;
    return abs(a.x - b.x) < most && abs(a.y - b.y) < most && abs(a.z - b.z) < most;
}

static Place Between(const Place& before, const Place& now, const Place& shown, float back)
{
    return { shown.x + Part(before.x, now.x, back) - now.x,
        shown.y + Part(before.y, now.y, back) - now.y,
        shown.z + Part(before.z, now.z, back) - now.z };
}

static void OnFrameTimer(safetyhook::Context& ctx)
{
    g_timer = (StepTimer*)ctx.rbx;
    g_extraPicture = false;
    if (g_frameLimit < 0) return;
    g_timer->saved = (long long)ctx.rcx;
    g_timer->last = (long long)ctx.rdi;
    ctx.rip = (uintptr_t)g_waitAgain;
}

static void OnFrameWait(safetyhook::Context& ctx)
{
    int limit = g_frameLimit;
    if (limit < 0) return;
    StepTimer* timer = (StepTimer*)ctx.rbx;
    long long now = *(long long*)(ctx.rsp + 0x50);
    if (limit > 0)
    {
        if (now < g_nextFrame)
        {
            ctx.rip = (uintptr_t)g_waitAgain;
            return;
        }
        long long gap = g_clock / limit;
        g_nextFrame = now - g_nextFrame > gap ? now + gap : g_nextFrame + gap;
    }
    g_pictures++;
    long long total = timer->saved + now - timer->last;
    if (total >= timer->period)
    {
        g_steps++;
        g_levelMoved = false;
        g_objectsMoved = false;
        return;
    }
    g_extraPicture = true;
    timer->saved = total;
    timer->last = now;
    ctx.rip = (uintptr_t)g_waitLeave;
}

// Blinking and sliding count calls, so leave them alone on the pictures between steps.
static void OnLayoutStep(safetyhook::Context& ctx)
{
    if (g_extraPicture && *(void**)ctx.rdx) ctx.rip = (uintptr_t)g_return;
}

static void OnLevelStep(safetyhook::Context& ctx)
{
    g_levelMoved = false;
    g_objectsMoved = false;
    int count;
    BYTE* cameras = ListItems(*(BYTE**)(ctx.rcx + 8), count);
    if (count < 1) return;
    g_cameraBefore = *(Place*)(*(BYTE**)cameras + 0x28);
    g_levelMoved = true;
}

static void OnObjectStep(safetyhook::Context&)
{
    g_objectsMoved = true;
}

static void ShiftList(BYTE* list, float back)
{
    int count;
    BYTE** items = (BYTE**)ListItems(list, count);
    for (int i = 0; i < count && g_placeCount < MaxPlaces; i++)
    {
        BYTE* object = items[i];
        BYTE* sprite = object ? *(BYTE**)(object + 8) : nullptr;
        if (!sprite) continue;
        Place& shown = *(Place*)(sprite + 0x40);
        g_places[g_placeCount++] = shown;
        const Place& now = *(Place*)(object + 0x60);
        const Place& before = *(Place*)(object + 0x70);
        if (Near(before, now)) shown = Between(before, now, shown, back);
    }
}

static int RestoreList(BYTE* list, int next)
{
    int count;
    BYTE** items = (BYTE**)ListItems(list, count);
    for (int i = 0; i < count && next < g_placeCount; i++)
    {
        BYTE* object = items[i];
        BYTE* sprite = object ? *(BYTE**)(object + 8) : nullptr;
        if (sprite) *(Place*)(sprite + 0x40) = g_places[next++];
    }
    return next;
}

static void OnDrawStart(safetyhook::Context& ctx)
{
    g_placeCount = 0;
    g_cameraShifted = false;
    if (g_frameLimit < 0 || !g_smooth || !g_timer || !g_levelMoved) return;
    float back = 1.0f - (float)g_timer->saved / (float)g_timer->period;
    if (!(back > 0.0f)) return;
    if (back > 1.0f) back = 1.0f;

    BYTE* level = (BYTE*)ctx.rax;
    int count;
    BYTE* cameras = ListItems(*(BYTE**)(level + 8), count);
    if (count > 0)
    {
        Place& camera = *(Place*)(*(BYTE**)cameras + 0x28);
        if (Near(g_cameraBefore, camera))
        {
            g_cameraPlace = camera;
            camera = Between(g_cameraBefore, camera, camera, back);
            g_cameraShifted = true;
        }
    }
    if (g_objectsMoved)
    {
        ShiftList(*(BYTE**)(level + 0x10), back);
        ShiftList(*(BYTE**)(level + 0x48), back);
    }
    g_between++;
}

static void OnDrawDone(safetyhook::Context& ctx)
{
    if (!g_cameraShifted && !g_placeCount) return;
    // The game's memory can move while it draws, so walk down to the level again from the top.
    BYTE* state = *(BYTE**)(ctx.rax + 8);
    BYTE* levels = state ? *(BYTE**)(state + 0x28) : nullptr;
    int count = 0;
    BYTE** items = levels ? (BYTE**)ListItems(levels, count) : nullptr;
    if (count < 1)
    {
        g_lost++;
        return;
    }
    BYTE* level = items[count - 1];
    BYTE* cameras = ListItems(*(BYTE**)(level + 8), count);
    if (g_cameraShifted && count > 0) *(Place*)(*(BYTE**)cameras + 0x28) = g_cameraPlace;
    if (g_placeCount)
    {
        int next = RestoreList(*(BYTE**)(level + 0x10), 0);
        next = RestoreList(*(BYTE**)(level + 0x48), next);
        if (next != g_placeCount) g_lost++;
    }
    g_placeCount = 0;
    g_cameraShifted = false;
}

static NativeMidHook g_frameTimerHook, g_frameWaitHook, g_levelStepHook, g_objectStepHook, g_drawStartHook, g_drawDoneHook,
    g_layoutStepHook;

static void InstallFrameRate()
{
    LARGE_INTEGER clock;
    QueryPerformanceFrequency(&clock);
    g_clock = clock.QuadPart;
    bool leave = false;
    if (Found(FrameWait))
    {
        g_waitAgain = FrameWait.at;
        g_waitLeave = FrameWait.at + 0x19F;
        static const BYTE end[] = { 0x48, 0x83, 0xC4, 0x60, 0x5B, 0x5D, 0x5E, 0x5F, 0x41, 0x5E, 0xC3 };
        g_return = g_waitLeave + sizeof(end) - 1;
        leave = memcmp(g_waitLeave, end, sizeof(end)) == 0;
    }
    NativeMidChange level{ g_levelStepHook, LevelStep, 0, OnLevelStep };
    NativeMidChange object{ g_objectStepHook, ObjectStep, 0, OnObjectStep };
    NativeMidChange layout{ g_layoutStepHook, LayoutStep, 0, OnLayoutStep };
    NativeMidChange done{ g_drawDoneHook, DrawDone, 19, OnDrawDone };
    NativeMidChange start{ g_drawStartHook, DrawStart, 0, OnDrawStart };
    NativeMidChange wait{ g_frameWaitHook, FrameWait, 15, OnFrameWait };
    NativeMidChange timer{ g_frameTimerHook, FrameTimer, 0, OnFrameTimer };
    InstallFeature("Frame rate", {
        Require("end of the frame timer", leave && Found(FrameTimer) && FrameTimer.at + 0x15 == FrameWait.at),
        level.Change(), Inside(object), layout.Change(), Inside(done), Inside(start), Inside(wait), Inside(timer) });
}

static char g_iniPath[MAX_PATH];

static void ReadSettings()
{
    ReadHudWidth(g_iniPath);
    static bool first = true;
    static int lastLimit;
    static bool lastSmooth;
    char text[32];
    GetPrivateProfileStringA("Display", "FrameRateLimit", "Unlimited", text, sizeof(text), g_iniPath);
    int limit = 0;
    if (_stricmp(text, "Original") == 0) limit = -1;
    else if (_stricmp(text, "Unlimited") != 0)
    {
        limit = atoi(text);
        if (limit < 60 || limit > 1000)
        {
            Log("FrameRateLimit=%s is not Original, Unlimited or 60 to 1000, using Unlimited", text);
            limit = 0;
        }
    }
    bool smooth = GetPrivateProfileIntA("Display", "SmoothMotion", 1, g_iniPath) != 0;
    if (first || limit != lastLimit || smooth != lastSmooth)
    {
        if (limit < 0) Log("Frame rate: original, one picture for each of the game's 60 steps a second");
        else if (!limit) Log("Frame rate: no limit, the game still runs at 60 steps a second");
        else Log("Frame rate: up to %d pictures a second, the game still runs at 60 steps a second", limit);
        Log("Movement between steps: %s", limit < 0 ? "not needed at the original rate" : smooth ? "smoothed" : "off");
    }
    first = false;
    lastLimit = limit;
    lastSmooth = smooth;
    g_frameLimit = limit;
    g_smooth = smooth;
}

// Picks up a saved INI and reports the measured rates when they change.
static void WatchSettings()
{
    FILETIME saved{};
    unsigned steps = g_steps, pictures = g_pictures, between = g_between;
    unsigned lastRate = 0;
    LARGE_INTEGER from, now;
    QueryPerformanceCounter(&from);
    for (int turn = 1;; turn++)
    {
        Sleep(500);
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info)
            && CompareFileTime(&info.ftLastWriteTime, &saved) != 0)
        {
            saved = info.ftLastWriteTime;
            ReadSettings();
        }
        ReportHud();
        if (turn % 10) continue;
        QueryPerformanceCounter(&now);
        double seconds = (double)(now.QuadPart - from.QuadPart) / g_clock;
        from = now;
        unsigned s = g_steps - steps, p = g_pictures - pictures, b = g_between - between;
        steps += s;
        pictures += p;
        between += b;
        unsigned rate = (unsigned)(p / seconds + 0.5);
        if (p && abs((int)rate - (int)lastRate) > (int)(lastRate / 20 + 2))
        {
            lastRate = rate;
            Log("Measured over %.1f s: %.1f pictures a second, %.2f game steps a second, %u pictures smoothed",
                seconds, p / seconds, s / seconds, b);
        }
        if (unsigned lost = g_lost.exchange(0)) Log("Unexpected: %u pictures ended without finding the level again", lost);
    }
}
