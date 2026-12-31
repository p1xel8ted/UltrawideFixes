// Exercise the real hook without installing it or starting the game.
#include "../dllmain.cpp"
#include <cassert>
#include <cstring>
#include "Pose.h"
#include "Emitters.h"
#include "Particles.h"
#include "Hud.h"
#include "Console.h"
#include "PostProcessing.h"
#include "GpuParticles.h"
#include "MenuBlur.h"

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
    alignas(16) BYTE flow[512] = {}, battle[512] = {}, settings[256] = {};
    BYTE* options = settings;
    gameSettings = &options;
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
    step(2, 850);
    step(3, 850);
    step(7, 850);
    settings[0x5B] = 1;
    step(7, 320);
    settings[0x5B] = 0;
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

static void CheckClock()
{
    // Start at a nonzero render phase so a rounding error at the edge of a
    // tick cannot decide the count. Only 60 updates are due in one second.
    for (int fps : { 90, 120, 144, 240 })
    {
        Interpolation::Clock timer{0., .25};
        int updates = 0;
        for (int i = 1; i <= fps; ++i)
        {
            updates += timer.Advance(double(i) / fps);
            assert(timer.Fraction() >= 0 && timer.Fraction() <= 1);
        }
        assert(updates == 60 && fabs(timer.Fraction() - .25f) < .0001f);
    }

    // A 50 ms frame owes three steps. Recover one per render, with no
    // extrapolation or double input poll, and discard debt over a long pause.
    Interpolation::Clock timer{};
    assert(timer.Advance(.05) && timer.Fraction() == 1);
    assert(timer.Advance(.055) && timer.Fraction() == 1);
    assert(timer.Advance(.060) && fabs(timer.Fraction() - .6f) < .0001f);
    assert(!timer.Advance(.065));
    assert(timer.Advance(.15) && timer.Fraction() == 1);
    assert(timer.Advance(1.) && timer.Fraction() == 0);
    assert(!timer.Advance(1.005));
    puts("Interpolation: 60 Hz battle clock, slow frames, catch-up and pauses passed");
}

static void CheckSamples()
{
    using Interpolation::Position;
    Interpolation::Track track{};
    BYTE key{}, replacement{};
    Position a = {2, 4, 8}, b = {6, 0, 16};
    assert(!track.Sample(&key, a, true, 0).Moving());
    assert(!(track.Sample(&key, b, true, 0) - (a-b)).Moving());
    Position halfway = {-2, 2, -4};
    assert(!(track.Sample(&key, b, false, .5f) - halfway).Moving());
    assert(!track.Sample(&key, b, false, 1).Moving());
    assert(!track.Sample(&key, {110, 0, 0}, true, .5f).Moving());
    assert(!track.Sample(&replacement, {111, 0, 0}, true, .5f).Moving());

    // The engine may query the view twice in one render. Both reads of
    // the original camera should yield the same result with no extra step.
    Interpolation::smooth = Interpolation::sampleCamera = true;
    Interpolation::clock.due = .5;
    alignas(16) BYTE output[128] = {};
    memcpy(output, &a, sizeof a);
    Interpolation::View(&key, output, 0, false);
    Interpolation::sampleCamera = true;
    for (int i = 0; i < 2; ++i)
    {
        memcpy(output, &b, sizeof b);
        Position tilt = {2,0,0};
        memcpy(output + 12, &tilt, sizeof tilt);
        Interpolation::View(&key, output, 0, false);
        assert(Interpolation::Field<float>(output,12)==1);
        Position expected = {4, 2, 12};
        assert(!memcmp(output, &expected, sizeof expected));
    }
    memcpy(output, &b, sizeof b);
    Interpolation::View(&key, output, 0, true);
    Interpolation::View(&key, output, 1, false);
    assert(!memcmp(output, &b, sizeof b));
    Interpolation::smooth = Interpolation::sampleCamera = false;
    Interpolation::camera = {};
    Interpolation::rotation = {};
    Interpolation::clock = {};
    puts("Interpolation: position samples, cuts, replacement, repeated view and flat screens passed");
}

static void CheckInterpolationSettings()
{
    for (const char* text : {"", "0", "60", "30", "501", "-1", "120x", "1e2", "99999"})
        assert(Interpolation::RateSetting(text) == -1);
    assert(Interpolation::RateSetting("Unlimited") == 0 && Interpolation::RateSetting("144") == 144);

    char temp[MAX_PATH];
    DWORD length = GetTempPathA(MAX_PATH, temp);
    if (!length || length >= MAX_PATH || !GetTempFileNameA(temp, "mvc", 0, walkIni)) exit(1);
    auto check = [](const char* enabled, const char* fps, const char* vsync, int expected) {
        assert(WritePrivateProfileStringA("Experimental", "VisualInterpolation", enabled, walkIni));
        assert(WritePrivateProfileStringA("Experimental", "TrainingFPS", fps, walkIni));
        assert(WritePrivateProfileStringA("Experimental", "TrainingVSync", vsync, walkIni));
        Interpolation::ReadSettings();
        assert(Interpolation::request.load() == expected);
    };
    Interpolation::ReadSettings();
    assert(Interpolation::request.load() == 0); // No keys. Unlimited, with VSync off.
    check(nullptr, "120", "0", 120);
    check("0", "Unlimited", "0", -1);
    check("invalid", "120", "0", -1);
    check("1", "120", "0", 120);
    check("1", "Unlimited", "1", 1024);
    check("1", "144", "2", -1);
    check("1", "60", "0", -1);
    check("0", "120", "1", -1);
    assert(WritePrivateProfileStringA("Experimental", "BattleFPS", "144", walkIni));
    assert(WritePrivateProfileStringA("Experimental", "BattleVSync", "1", walkIni));
    check(nullptr, "120", "0", 1168);
    check("0", "120", "0", -1);
    check("1", "120", "0", 1168);
    assert(WritePrivateProfileStringA("Experimental", "BattleFPS", "60", walkIni));
    check("1", "120", "0", -1);
    if (!DeleteFileA(walkIni)) exit(1);
    walkIni[0] = 0;
    puts("Interpolation: on by default, saved off, live FPS settings, VSync and invalid input passed");
}

static void CheckStandby(BYTE* flow, BYTE* battle, BYTE* settings)
{
    namespace ip = Interpolation;
    alignas(16) BYTE visual[0x400]{}, motion[0x800]{}, mesh[0x700]{};
    BYTE* instance = visual;
    BYTE* list[] = {motion};
    ip::Array motions{list,1,1};
    memcpy(visual+0x3B0,&motions,sizeof motions);
    memcpy(motion+0x778,&instance,sizeof instance);
    BYTE* component = mesh;
    memcpy(motion+0x580,&component,sizeof component);
    motion[0x775]=1;
    mesh[0xA8]=3;
    mesh[0x6A0]=mesh[0xE8]=1;
    ip::manager = &instance;
    ip::players = battle;
    auto dirty = +[](BYTE* object) { ++object[0]; };
    ip::Dirty.at = (BYTE*)dirty;
    flow[0xB9]=2;
    for (bool changed : {false,true})
    {
        ip::Configure(flow,battle,2,120);
        ip::fighters[0]={mesh, {1,0,0}, {2,0,0}};
        ip::Frame last{};
        last.Add(mesh,{-1,0,0});
        ip::Publish(last);
        ip::seen=true;
        settings[0x5B]=1;
        if (changed) flow[0xB9]=13;
        assert(ip::Limit(60.f)==60);
        assert(!ip::drawing.load() && !ip::frame.count && ip::sync.load()==-1);
        assert(mesh[0]==1); // exactly one stock submission, only in the same local scene
        settings[0x5B]=0;
    }
    ip::Dirty.at=nullptr;
    ip::manager=nullptr;
    ip::players=nullptr;
}

static void CheckInterpolationModes()
{
    alignas(16) BYTE flow[512] = {}, battle[512] = {}, settings[256] = {};
    BYTE* options = settings;
    gameSettings = &options;
    BYTE *instance = flow, *state = battle;
    gameFlow = &instance;
    battleOwner = &state;
    Replay.at = (BYTE*)Playback;
    OnlineReplay.at = (BYTE*)NetworkPlayback;
    Spectator.at = (BYTE*)Watching;
    Interpolation::engineRate = [](void*, float, bool) { return 60.f; };
    for (int mode = 0; mode < 256; ++mode)
    {
        flow[0xB9] = BYTE(mode);
        for (flags = 0; flags < 8; ++flags)
            assert(LocalFightMode() == ((mode == 2 || mode == 3 || mode == 6 || mode == 7) && !flags ? mode : 0));
    }
    flags = 0;
    for (int start : {2, 3, 6, 7})
    {
        flow[0xB9] = BYTE(start);
        options = nullptr;
        assert(LocalFightMode()==0);
        options = settings;
        for (BYTE* status : {settings+0x59, settings+0x5B, flow+0x13F})
        {
            *status = 1;
            assert(LocalFightMode()==0);
            *status = 0;
            assert(LocalFightMode()==start);
        }
    }
    // Every supported mode must restore timing on a mode change, even
    // if the battle owner is reused for another local match.
    for (int start : {2, 3, 6, 7})
    for (int mode : {0, 2, 3, 4, 5, 6, 7, 9, 10, 12, 13, 14, 255})
    for (int veto : {0, 1, 2, 4})
    {
        if (mode == start && !veto) continue;
        flow[0xB9] = BYTE(start);
        flags = 0;
        Interpolation::owner = state;
        Interpolation::seen = true;
        Interpolation::running = 120;
        Interpolation::activeMode = start;
        Interpolation::sync.store(0);
        assert(Interpolation::Limit(60.f) == 120);
        Interpolation::seen = true;
        flow[0xB9] = BYTE(mode);
        flags = veto;
        assert(Interpolation::Limit(60.f) == 60);
        assert(Interpolation::sync.load() == -1 && Interpolation::running == -1);
        assert(!Interpolation::activeMode);
    }
    flags = 0;
    for (int mode : {2, 3, 6, 7})
    {
        namespace ip = Interpolation;
        flow[0xB9] = BYTE(mode);
        ip::Configure(flow, battle, mode, 120);
        ip::clock = {1., .25};
        ip::stepNumber = 42;
        ip::camera.owner = flow;
        ip::Configure(flow, battle, mode, 144+1024);
        assert(ip::running==1168 && ip::sync.load()==1);
        assert(ip::stepNumber==42 && ip::camera.owner==flow);
        assert(!ip::clock.Advance(1.005));
        assert(ip::clock.Advance(1.013));
        ip::Configure(flow, battle, mode, 0);
        assert(ip::running==0 && ip::sync.load()==0 && !ip::clock.Advance(1.018));
        ip::Configure(settings, battle, mode, 0);
        assert(ip::stepNumber==-1 && !ip::camera.owner && ip::clock.previous==0.);
        ip::StopBattle();
    }
    puts("Interpolation: live cap and VSync preserve battle steps and samples until actor change");
    CheckStandby(flow,battle,settings);
    gameFlow = battleOwner = gameSettings = nullptr;
    puts("Interpolation: mode, spectator, network and replay fallbacks passed");
}

static void CheckVisualCall()
{
    // Real MVCI instruction sequences, with the call displaced in both
    // directions. Redirecting just that operand must leave both hits unique.
    const BYTE visual[] = {0x83,0xe0,0x20,0x89,0x03,0x0f,0xb6,0x52,0x1b,0x48,0x8b,0x0d,
        0,0,0,0,0xe8,0,0,0,0,0x48,0x83,0xc3,0x04,0x49,0x83,0xee,0x01};
    const BYTE motion[] = {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x48,0x89,
        0x74,0x24,0x20,0x41,0x56,0x48,0x83,0xec,0x20,0x48,0x8b,0x81,0xb0,0x03,0,0,
        0x48,0x8b,0xd9,0x4c,0x63,0xf2,0x41,0x8b,0xe8};
    BYTE image[256] = {};
    g_base = image;
    g_imageSize = sizeof image;
    for (bool moved : {false, true})
    {
        memset(image, 0, sizeof image);
        BYTE* from = image + (moved ? 128 : 16);
        BYTE* to = image + (moved ? 32 : 80);
        memcpy(from, visual, sizeof visual);
        memcpy(to, motion, sizeof motion);
        auto check = [&](BYTE* target, int hits) {
            LONG displacement = LONG(target - (from + 21));
            memcpy(from + 17, &displacement, sizeof displacement);
            Target a = Interpolation::Visual, b = Interpolation::Motion;
            CountMatches(a, image, image + sizeof image);
            CountMatches(b, image, image + sizeof image);
            assert(Found(a) && a.at == from && b.matches == hits);
            assert(CallsTarget(a, 17, b) == (hits == 1 && target == to));
        };
        check(to, 1);
        check(to + 1, 1);
        memcpy(image + 192, motion, sizeof motion);
        check(to, 2);
        *to = image[192] = 0;
        check(to, 0);
    }
    g_base = nullptr;
    g_imageSize = 0;
    puts("Interpolation: relocated, redirected, ambiguous and missing visual call targets passed");
}

int main()
{
    CheckWalk();
    strcpy_s(g_logPath, "Camera.log");
    CheckTransitions();
    CheckClock();
    CheckSamples();
    CheckInterpolationSettings();
    CheckInterpolationModes();
    CheckVisualCall();
    CheckPose();
    CheckEmitters();
    CheckParticles();
    CheckHud();
    TestConsole();
    CheckPostProcessing();
    CheckGpuParticles();
    RunMenuBlurTests();
    g_viewPoint = GameCamera;
    Check(0, 0, 40, true, false, 40);
    Check(1920, 1080, 40, true, false, 40);
    Check(5120, 1440, 40, true, false, 72.10478);
    Check(5120, 1440, 40, true, false, 72.10478);
    Check(5120, 1440, 65, false, false, 103.74732);
    Check(5120, 1440, 40, true, true, 40);
    Check(1920, 1200, 40, false, false, 40);
}
