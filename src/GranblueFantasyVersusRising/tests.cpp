// clang++ -std=c++17 -I../Native -I../MVCI/minhook/include tests.cpp -o tests.exe -luser32 -ladvapi32 -lversion -lpsapi
#include <cassert>
#include <limits>
#include <thread>
#include "dllmain.cpp"

MH_STATUS WINAPI MH_Initialize() { abort(); }
MH_STATUS WINAPI MH_CreateHook(void*, void*, void**) { abort(); }
MH_STATUS WINAPI MH_EnableHook(void*) { abort(); }
MH_STATUS WINAPI MH_RemoveHook(void*) { abort(); }
const char* WINAPI MH_StatusToString(MH_STATUS) { abort(); }

static int mode;
static int Mode() { return mode; }
static BYTE kind[128], state[0x2580], world[0x600], fight[8192], view[512], actor[0x4500];
static BYTE* FightKind() { return kind; }
static int expected;
static void CheckNetworkCall(int offset)
{
    BYTE image[512] = {};
    g_base = image;
    g_imageSize = sizeof(image);
    NativePattern caller{}, callee{};
    assert(!ParsePattern(BattleNetwork, caller) && !ParsePattern(NetworkMode, callee));
    memcpy(image + offset, caller.bytes, caller.length);
    memcpy(image + 300, callee.bytes, callee.length);
    for (int redirect = 0; redirect <= 1; redirect++)
    {
        int displacement = 300 + redirect - offset - 5;
        memcpy(image + offset + 1, &displacement, 4);
        BattleNetwork.matches = NetworkMode.matches = 0;
        CountMatches(BattleNetwork, image, image + sizeof(image));
        CountMatches(NetworkMode, image, image + sizeof(image));
        assert(Found(BattleNetwork) && Found(NetworkMode));
        assert(CallsTarget(BattleNetwork, 1, NetworkMode) == !redirect);
    }
    memcpy(image + 400, callee.bytes, callee.length);
    NetworkMode.matches = 0;
    CountMatches(NetworkMode, image, image + sizeof(image));
    assert(NetworkMode.matches == 2 && !CallsTarget(BattleNetwork, 1, NetworkMode));
    g_base = nullptr;
}
static void Inspect(BYTE*, int)
{
    assert(*(int*)(view + WalkRight) == expected);
    assert(*(int*)(view + WalkLeft) == -expected);
}

static void Callbacks()
{
    BYTE* w = world;
    World = (BYTE*)&w;
    *(BYTE**)(world + WorldGameState) = state;
    *(BYTE**)(state + ObjectClass) = kind;
    BattleStateClass.at = (BYTE*)FightKind;
    GameMode.at = (BYTE*)Mode + GameModeStart;
    FightView = 0xA68;
    NetworkFlags = 0xB20;
    *(BYTE**)(state + FightView) = view;
    *(BYTE**)(state + 0xA60) = fight;
    *(int*)(view + (WalkLeft = 0x114)) = -768;
    *(int*)(view + (WalkRight = 0x118)) = 768;
    *(int*)(view + (StageLeft = 0x130)) = -1600;
    *(int*)(view + (StageRight = 0x134)) = 1600;
    g_windowWidth = 3200;
    g_windowHeight = 600;
    g_walkPercent = 100;
    g_assist = Inspect;
    actor[0x20] = 1;
    strcpy_s((char*)actor + 0x4050, 32, "AssistAttack");
    for (mode = 0; mode <= 28; mode++)
    {
        for (int net = 0; net <= 1; net++)
        {
            state[NetworkFlags] = (BYTE)net;
            expected = WalkArea::Offline(mode, net != 0) ? 2304 : 768;
            AssistHook(actor, 2);
            expected = 768;
            Inspect(actor, 2);
            AssistHook(actor, 1);
        }
    }

    int script[] = { 21, 13, 2203, 23, 22 };
    *(int*)(fight + 0x1018) = 1;
    *(BYTE**)(fight + 0x14C0) = actor;
    *(int*)(actor + 0x1C8) = 64;
    *(int*)(actor + 0x548) = 24000;
    *(int**)(actor + 0x1530) = script;
    strcpy_s((char*)actor + 0x4050, 32, "SpecialShot");
    int& timer = *(int*)(actor + 0x1558);
    timer = 65;
    ExtendShots(fight, 832);
    assert(timer == 65);
    actor[0x20] = 0;
    script[2] = 0;
    ExtendShots(fight, 832);
    assert(timer == 65);
    script[2] = 2203;
    ExtendShots(fight, 832);
    ExtendShots(fight, 832);
    assert(timer == 135);
}

static void CheckAvatarMovement()
{
    using namespace Lobby;
    alignas(void*) BYTE instance[0x48] = {}, player[0x38] = {}, controller[0x260] = {};
    alignas(void*) BYTE avatar[0x338] = {}, component[0xB08] = {}, remote[0xB08] = {};
    BYTE* methods[0x7A8 / sizeof(void*)] = {};
    BYTE* players[] = { player };
    *(BYTE**)(Lobby::world + 0x180) = instance;
    *(BYTE***)(instance + 0x38) = players;
    int& count = *(int*)(instance + 0x40);
    count = 1;
    *(BYTE**)(player + 0x30) = controller;
    *(BYTE**)(controller + 0x258) = avatar;
    *(BYTE***)avatar = methods;
    *(BYTE**)(avatar + 0x290) = component;
    *(BYTE**)(component + 0x158) = avatar;
    *(BYTE**)(remote + 0x158) = actor;
    methods[0x7A0 / sizeof(void*)] = Jump.at;
    assert(LocalAvatar(component, avatar));
    assert(!LocalAvatar(remote, avatar) && !LocalAvatar(component, actor));
    assert(!LocalAvatar(component, nullptr));

    static int calls;
    static float last;
    move = [](BYTE* self, float dt, int tick, void* task) {
        assert(tick == 7 && task == self);
        ++calls;
        last = dt;
    };
    auto unchanged = [](BYTE* self, float dt) {
        int before = calls;
        MoveHook(self, dt, 7, self);
        assert(calls == before + 1 && last == dt);
    };
    constexpr float delta = 1.f / 120;
    int& action = *(int*)(component + 0xB04);
    avatar[0x330] = 4;
    applied = -1;
    unchanged(component, delta);
    applied = stock;
    unchanged(component, delta);
    applied = 120;
    unchanged(component, 0);
    *(BYTE**)World = kind;
    unchanged(component, delta);
    *(BYTE**)World = Lobby::world;
    count = 2;
    unchanged(component, delta);
    count = 1;
    methods[0x7A0 / sizeof(void*)] = nullptr;
    unchanged(component, delta);
    methods[0x7A0 / sizeof(void*)] = Jump.at;

    // Each motion gets exactly two seconds of simulated time. A remote
    // avatar ticking between local steps must not reset the local clock.
    remote[0x178] = 3;
    for (int fps : { 30, 60, 90, 120, 144, 165, 240, 257 })
    {
        applied = fps == 257 ? 0 : fps;
        const float dt = 1.f / fps;
        for (int motion = 0; motion < 4; ++motion)
        {
            avatar[0x330] = motion == 0 ? 4 : 0;
            component[0x178] = motion == 1 ? 3 : 1;
            action = motion >= 2 ? motion - 1 : 0;
            int steps = 0;
            for (int i = 0; i < fps * 2; ++i)
            {
                int before = calls;
                MoveHook(component, dt, 7, component);
                if (calls != before)
                {
                    assert(calls == before + 1 && last == 1.f / 30);
                    ++steps;
                }
                assert(i != 0 || steps == 1);
                unchanged(remote, dt);
            }
            assert(steps == 60);
            avatar[0x330] = 0;
            component[0x178] = 1;
            action = 0;
            int before = calls;
            MoveHook(component, dt, 7, component);
            assert(calls == before + 1 && fabs(last - dt) < 0.000001);
            assert(!air.component);
            unchanged(component, dt);
        }

        // A one-frame jump gets an immediate 30 Hz step. Its head start
        // must be gone once walking resumes, even after repeated jumps.
        const int walking = (fps + 4) / 5;
        double simulated = 0, elapsed = 0;
        for (int jump = 0; jump < 3; ++jump)
        {
            for (int i = 0; i <= walking; ++i)
            {
                avatar[0x330] = i == 0 ? 4 : 0;
                int before = calls;
                MoveHook(component, dt, 7, component);
                elapsed += dt;
                if (i == 0) assert(calls == before + 1 && last == 1.f / 30);
                if (calls != before)
                {
                    assert(calls == before + 1 && last > 0);
                    if (i > 0) assert(last <= dt);
                    simulated += last;
                }
                if (i == walking) assert(calls == before + 1 && last == dt);
            }
            assert(!air.component && fabs(simulated - elapsed) < 0.0002);
        }
    }
    // At an uneven render rate, landing can fall on either side of a
    // movement step. Check both cases over several jumps without a reset.
    applied = 0;
    const float gaps[] = { 0.006f, 0.018f, 0.010f, 0.005f, 0.013f };
    double elapsed = 0, simulated = 0;
    for (int length = 1; length < 80; ++length)
    {
        for (int i = 0; i < length + 10; ++i)
        {
            component[0x178] = i < length ? 3 : 1;
            float dt = gaps[i % _countof(gaps)];
            int before = calls;
            MoveHook(component, dt, 7, component);
            elapsed += dt;
            if (calls != before)
            {
                assert(calls == before + 1 && last > 0);
                simulated += last;
            }
            assert(fabs(simulated - elapsed) < AirClock::step + 0.0002);
        }
        assert(!air.component && fabs(simulated - elapsed) < 0.0002);
    }
    for (int modeRate : { stock, -1 })
    {
        applied = 120;
        avatar[0x330] = 4;
        MoveHook(component, delta, 7, component);
        assert(air.component == component);
        applied = modeRate;
        avatar[0x330] = 0;
        unchanged(component, delta);
        assert(!air.component);
    }
    AirClock clock{};
    assert(clock.Due(component, delta) && !clock.Due(component, delta));
    assert(clock.Due(remote, delta)); // A new component starts immediately.
    assert(clock.Due(remote, 0.5f) && clock.wait >= 0); // No accumulated debt after a hitch.
    applied = -1;
    *(BYTE**)(Lobby::world + 0x180) = nullptr;
}

static void CheckLobby(int offset)
{
    using namespace Lobby;
    alignas(void*) BYTE image[2048] = {};
    g_base = image;
    g_imageSize = sizeof(image);
    BYTE* current = ::world;
    World = (BYTE*)&current;
    Target* targets[] = { &Start, &Stop, &Update, &Limit, &SelectRate, &Move, &Jump, &Landing };
    constexpr int stride = 96;
    for (int i = 0; i < _countof(targets); ++i)
    {
        NativePattern pattern{};
        assert(!ParsePattern(*targets[i], pattern) && pattern.length <= stride);
        memcpy(image + offset + stride * i, pattern.bytes, pattern.length);
    }
    auto scan = [&](Target& target) {
        target.matches = 0;
        CountMatches(target, image, image + sizeof(image));
    };
    for (Target* target : targets)
    {
        scan(*target);
        assert(Found(*target));
    }
    auto put = [](BYTE* at, DWORD value) { memcpy(at, &value, sizeof(value)); };
    for (Target* target : { &Start, &Stop })
    {
        put(target->at + 3, (DWORD)((image + 2000) - (target->at + 7)));
        put(target->at + 14, 0x7A8);
    }
    put(SelectRate.at + 14, 0x2C8);
    put(SelectRate.at + 20, 0x7A4);
    put(SelectRate.at + 36, 0x7A8);
    assert(Resolve() && (BYTE*)engineSlot == image + 2000);
    for (Target* target : targets)
    {
        BYTE* at = target->at;
        memcpy(image + 1500, at, stride);
        scan(*target);
        assert(target->matches == 2);
        Lobby::Install(); // The MinHook stubs abort if any hook is attempted.
        memset(image + 1500, 0, stride);
        BYTE first = *at;
        *at = 0;
        scan(*target);
        assert(!target->matches);
        Lobby::Install();
        *at = first;
        scan(*target);
        assert(Resolve());
    }
    for (BYTE* operand : { Stop.at + 3, Stop.at + 14, SelectRate.at + 14, SelectRate.at + 20, SelectRate.at + 36 })
    {
        *operand ^= 8;
        assert(!Resolve());
        *operand ^= 8;
    }
    BYTE* select = SelectRate.at;
    SelectRate.at = Update.at + 0x400;
    memcpy(SelectRate.at, select, 64);
    assert(!Resolve());
    SelectRate.at = select;
    assert(Resolve());

    // Simulate the lobby callbacks, including the exit shared with another mode.
    BYTE* methods[0x288 / sizeof(void*)] = {};
    BYTE* clock[0x2D0 / sizeof(void*)] = {};
    alignas(void*) BYTE lobby[0x28] = {}, engine[0x800] = {};
    *(BYTE***)lobby = methods;
    *(BYTE**)(lobby + 0x20) = ::world;
    *(BYTE***)engine = clock;
    *engineSlot = engine;
    methods[0x278 / sizeof(void*)] = Start.at;
    clock[0x2C8 / sizeof(void*)] = Limit.at;
    engine[flags] = useFixed | 0x21;
    start = [](BYTE*, void*) { *(float*)(*engineSlot + fixed) = 30; };
    stop = [](BYTE*) { *(float*)(*engineSlot + fixed) = 60; };
    limit = [](BYTE*, float, bool) { return 75.f; };
    static int want, calls;
    update = [](BYTE* self) {
        ++calls;
        bool changed = want >= 0 && want != stock;
        assert((self[flags] & useFixed) == (changed ? 0 : useFixed));
        assert(LimitHook(self, 0.01f, true) == (changed ? (float)want : 75.f));
        assert(LimitHook(kind, 0.01f, true) == 75.f);
        self[flags] ^= 1; // Keep unrelated engine changes made during the update.
    };
    auto frame = [&](int rate) {
        want = rate;
        int before = calls;
        BYTE bits = engine[flags];
        float hz = *(float*)(engine + fixed);
        UpdateHook(engine);
        assert(calls == before + 1 && applied == rate);
        assert(engine[flags] == (bits ^ 1) && *(float*)(engine + fixed) == hz);
        assert(!timingEngine && LimitHook(engine, 0.01f, true) == 75.f);
    };
    setting = 120;
    StartHook(lobby, nullptr);
    assert(!owner);
    frame(-1);
    methods[0x280 / sizeof(void*)] = Stop.at;
    StartHook(lobby, nullptr);
    assert(owner == lobby && Active(engine) && !Active(kind));
    CheckAvatarMovement();
    frame(120);
    for (int rate : { 60, 144, 240, 0, 30, 165 })
    {
        setting = rate;
        frame(rate);
    }
    current = kind;
    frame(-1);
    current = ::world;
    engine[flags] &= ~useFixed;
    assert(!Active(engine));
    engine[flags] |= useFixed;
    clock[0x2C8 / sizeof(void*)] = nullptr;
    frame(-1);
    clock[0x2C8 / sizeof(void*)] = Limit.at;
    StopHook(kind);
    assert(owner == lobby && *(float*)(engine + fixed) == 60);
    frame(-1);
    StartHook(lobby, nullptr);
    frame(165);
    StopHook(lobby);
    assert(!owner && !Lobby::world && applied == -1 && *(float*)(engine + fixed) == 60);
    frame(-1);
    setting = stock;
    g_base = World = nullptr;
    engineSlot = nullptr;
    for (Target* target : targets)
    {
        target->matches = 0;
        target->at = nullptr;
    }
}

#include "BattleTests.h"
#include "ExtraTests.h"

int main()
{
    using namespace WalkArea;
    assert(Lobby::setting == 30);
    for (const char* value : { "", "0", "29", "-1", "60fps", "120.5", "1001", "9999999999999999" })
        assert(Lobby::Parse(value) == 30);
    assert(Lobby::Parse("Unlimited") == 0 && Lobby::Parse("unlimited") == 0);
    assert(Lobby::Parse("30") == 30 && Lobby::Parse("120") == 120 && Lobby::Parse("1000") == 1000);
    CheckLobby(32);
    CheckLobby(211);
    CheckNetworkCall(32);
    CheckNetworkCall(205);
    Callbacks();
    BattleTests::All();
    ExtraTests::All();
    for (int mode = 0; mode <= 255; ++mode)
    {
        assert(!Offline(mode, true));
        assert(Offline(mode, false) == ((mode >= 2 && mode <= 7) || mode == 24 || mode == 25));
    }
    assert(!Offline(-1, false) && !Offline(262, false));
    assert(!Percent("0", "100") && !Percent("2", "100") && !Percent("1", "101"));
    assert(!Percent("1", "-5") && !Percent("1", "50%") && !Percent("1", "0"));
    assert(Percent("1", "50") == 50 && Percent("1", "100") == 100);

    constexpr Bounds edges{ -768, 768 }, stage{ -1600, 1600 };
    assert(!Extra(edges, stage, 0.9f, 100) && !Extra(edges, stage, 1, 100));
    assert(Extra(edges, stage, 1.34375f, 100) == 264);
    assert(Extra(edges, stage, 2, 100) == 768);
    assert(Extra(edges, stage, 3, 25) == 384);
    assert(Extra(edges, stage, 3, 100) == 1536);
    assert(ShotRoom(1536, 1536, 3200) == 832);
    assert(ShotRoom(264, 1536, 3200) == 264);
    assert(!Extra(stage, stage, 3, 100));
    assert(!Extra({ 100, -100 }, stage, 3, 100));
    assert(!Extra(edges, stage, std::numeric_limits<float>::infinity(), 100));
    int l = -768, r = 768;
    {
        Expanded guard{ &l, &r, 264 };
        assert(l == -1032 && r == 1032);
        r = 600;
    }
    assert(l == -768 && r == 600);

    assert(Expiry(64, 65, 24000, 0, 832) == 135);
    assert(Expiry(64, 65, -32000, 0, 832) == 117);
    assert(Expiry(64, 135, 24000, 0, 832) == 135);
    assert(Expiry(64, 65, 24000, 0, 0) == 65);
    assert(Expiry(64, 65, 24000, 1, 832) == 65);
    assert(Expiry(63, 65, 24000, 0, 832) == 65);
    assert(Expiry(64, 65, 10000, 0, 832) == 65);
}
