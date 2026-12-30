// Exercise the real hook without installing it or starting the game.
#include "../dllmain.cpp"
#include <cstring>

alignas(16) static BYTE view[128];
static BYTE gameView[sizeof view];
static int player, calls;

static void GameCamera(void* owner, BYTE* output, int stereo)
{
    if (owner != &player || output != view || stereo != 17)
    {
        fprintf(stderr, "Camera arguments changed\n");
        exit(1);
    }
    ++calls;
    memcpy(output, gameView, sizeof gameView);
}

static double VerticalDegrees(double horizontal, double aspect)
{
    const double halfDegree = acos(-1.0) / 360.0;
    return atan(tan(horizontal * halfDegree) / aspect) / halfDegree;
}

static void Check(int width, int height, float input, bool held, bool flat, double expected)
{
    g_windowWidth = width;
    g_windowHeight = height;
    g_flatScenes = flat;
    memset(gameView, 0xA4, sizeof gameView);
    memcpy(gameView + ViewAngle, &input, sizeof input);
    if (held) gameView[ViewLockedTo169] |= 1;

    calls = 0;
    ViewPointHook(&player, view, 17);
    float actual;
    memcpy(&actual, view + ViewAngle, sizeof actual);
    printf("Camera %dx%d held=%d flat=%d %.2f -> %.6f (expected %.6f), lock=%d, calls=%d\n",
        width, height, held, flat, input, actual, expected, view[ViewLockedTo169] & 1, calls);

    // The hook clears the lock even before the window has a height.
    if (!flat) gameView[ViewLockedTo169] &= ~1;
    bool framing = actual == input;
    if (expected != input)
    {
        const double before = VerticalDegrees(input, 16.0 / 9.0);
        const double after = VerticalDegrees(actual, double(width) / height);
        framing = fabs(actual - expected) < 0.00005 && fabs(after - before) < 0.00005;
        memcpy(gameView + ViewAngle, &actual, sizeof actual);
    }
    if (calls != 1 || !framing || memcmp(view, gameView, sizeof view))
    {
        fprintf(stderr, "MVCI camera regression at %dx%d\n", width, height);
        exit(1);
    }
}

static int expectedHalf, steps, flags;
static bool Watching() { return (flags & 1) != 0; }
static bool Playback() { return (flags & 2) != 0; }
static bool NetworkPlayback() { return (flags & 4) != 0; }

static void SimulateStep(void* self)
{
    auto& bounds = *(WalkLimits*)self;
    if (bounds.half != expectedHalf || bounds.fixedHalf != expectedHalf << 16 ||
        bounds.left != expectedHalf - 850 || bounds.right != 850 - expectedHalf) exit(1);
    ++steps;
}

static void CheckTransitions()
{
    alignas(16) BYTE flow[256] = {}, battle[512] = {};
    BYTE* owner = battle;
    BYTE* instance = flow;
    battleOwner = &owner;
    gameFlow = &instance;
    battleStep = SimulateStep;
    Replay.at = (BYTE*)Playback;
    OnlineReplay.at = (BYTE*)NetworkPlayback;
    Spectator.at = (BYTE*)Watching;
    auto& bounds = *(WalkLimits*)(battle + 0xD8);
    bounds = {-530, 530, 11, 850, 320, 320 << 16};
    battle[0x1C] = 1;
    requestedHalf = 850;
    auto step = [&](int mode, int half) {
        flow[0xB9] = (BYTE)mode;
        expectedHalf = half;
        int before = steps;
        BattleHook(&bounds);
        if (steps != before + 1 || !bounds.Standard() || bounds.vertical != 11) exit(1);
    };
    step(6, 850);
    step(13, 320);
    step(10, 320);
    step(0, 320);
    step(4, 320);
    step(5, 320);
    step(255, 320);
    for (flags = 1; flags <= 7; ++flags) step(6, 320);
    flags = 0;
    battle[0x1AE] = 1;
    step(6, 320);
    battle[0x1AE] = 0;
    battle[0x1D] = 1;
    step(6, 320);
    battle[0x1D] = 0;
    instance = nullptr;
    step(6, 320);
    instance = flow;
    requestedHalf = 480;
    step(6, 480);
    battleStep = [](void* self) { ((WalkLimits*)self)->left = -75; };
    BattleHook(&bounds);
    if (bounds.left != -75 || bounds.right != 530 || bounds.half != 320 || bounds.fixedHalf != (320 << 16)) exit(1);
    bounds.left = -530;
    battleStep = SimulateStep;
    requestedHalf = 320;
    step(6, 320);
    puts("Walk area: live hook transitions, restore and fallback passed");
}

static void CheckWalk()
{
    for (int mode = 0; mode < 256; ++mode)
    {
        bool offline = mode == 2 || mode == 3 || mode == 6 || mode == 7;
        for (int flags = 0; flags < 8; ++flags)
        {
            if (LocalFight(mode, flags & 1, flags & 2, flags & 4) != (offline && !flags)) exit(1);
        }
    }
    const int sizes[][4] = { {1920,1080,320,320}, {1920,1200,320,320},
        {2560,1080,347,427}, {3200,900,400,640}, {3200,600,480,850} };
    for (auto& s : sizes)
    {
        if (WalkWidth(s[0], s[1], 0, 100) != 320 || WalkWidth(s[0], s[1], 1, 0) != 320 ||
            WalkWidth(s[0], s[1], 1, 25) != s[2] || WalkWidth(s[0], s[1], 1, 100) != s[3]) exit(1);
        WalkLimits limits = {-530, 530, 11, 850, 320, 320 << 16};
        if (!limits.Standard()) exit(1);
        limits.Set(s[3]);
        if (limits.left - limits.half != -850 || limits.right + limits.half != 850 ||
            limits.fixedHalf != s[3] << 16 || limits.vertical != 11) exit(1);
        limits.Set(320);
        if (!limits.Standard()) exit(1);
    }
    puts("Walk area: five sizes, stock, zero, partial, full and mode exclusions passed");
}

int main()
{
    CheckWalk();
    strcpy_s(g_logPath, "Camera.log");
    CheckTransitions();
    g_viewPoint = GameCamera;
    Check(0, 0, 40, true, false, 40);
    Check(1920, 1080, 40, true, false, 40);
    Check(5120, 1440, 40, true, false, 72.10478);
    Check(5120, 1440, 40, true, false, 72.10478);
    Check(5120, 1440, 65, false, false, 103.74732);
    Check(5120, 1440, 40, true, true, 40);
    Check(1920, 1200, 40, false, false, 40);
}
