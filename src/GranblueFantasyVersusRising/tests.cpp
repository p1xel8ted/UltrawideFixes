// clang++ -std=c++17 -I../Native -I../MVCI/minhook/include tests.cpp -o tests.exe -luser32 -ladvapi32 -lversion -lpsapi
#include <cassert>
#include <limits>
#include "dllmain.cpp"

MH_STATUS WINAPI MH_Initialize() { abort(); }
MH_STATUS WINAPI MH_CreateHook(void*, void*, void**) { abort(); }
MH_STATUS WINAPI MH_EnableHook(void*) { abort(); }
MH_STATUS WINAPI MH_RemoveHook(void*) { abort(); }
const char* WINAPI MH_StatusToString(MH_STATUS) { abort(); }

static int mode;
static int Mode() { return mode; }
static BYTE kind[128], state[0x2580], world[512], fight[8192], view[512], actor[0x4500];
static BYTE* Battle() { return kind; }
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
    BattleStateClass.at = (BYTE*)Battle;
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

int main()
{
    using namespace WalkArea;
    CheckNetworkCall(32);
    CheckNetworkCall(205);
    Callbacks();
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
