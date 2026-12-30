#pragma once

// UGameFlowSystem::GetInstance, IsOnlineTrainingNow and the separate
// UNetworkSync and OSS checks. Never infer local play from the map name.
static Target FlowInstance = { "game flow", "48 8B 05 ? ? ? ? 0F B6 88 B9 00 00 00 FF C9 83 F9 0C 0F 87 ? ? ? ? 48 63 C1" };
static Target LocalMode = { "training mode check", "48 83 EC 28 80 B9 B9 00 00 00 0D 74 ? 32 C0 48 83 C4 28 C3 48 89 5C 24 ? 48 8B 99 E8 00 00 00" };
static Target Replay = { "network replay", "80 3D ? ? ? ? 00 74 ? 83 3D ? ? ? ? 00 7D ? B0 01 C3 32 C0 C3" };
static Target OnlineReplay = { "online replay", "0F B6 05 ? ? ? ? C3 CC CC CC CC CC CC CC CC 48 89 5C 24 ? 48 89 6C 24 ? 57 48 83 EC 30 BD" };
static Target Spectator = { "spectator", "33 C0 39 05 ? ? ? ? 0F 9D C0 C3 CC CC CC CC 48 83 EC 28 E8 ? ? ? ? 48 8B C8 48 85 C0" };
static Target FightStep = { "battle update", "48 89 5C 24 ? 57 48 83 EC 20 48 8B F9 48 8B 0D ? ? ? ? E8 ? ? ? ? 48 8B 0D ? ? ? ? 8B 81 A0 01 00 00 83 F8 FF 74 ?" };
static Target CameraDefaults = { "battle half width", "C7 81 D4 00 00 00 52 03 00 00 C7 81 D8 00 00 00 40 01 00 00 8B 05 ? ? ? ? 89 81 DC 00 00 00" };
static Target FighterEdge = { "fighter edge", "48 8B 81 00 07 00 00 33 DB 38 99 DA 06 00 00 4C 8B D9 44 8B C2 48 8D 48 70 74 ? 48 8D 88 90 00 00 00 44 8B 09 8B 88 DC 00 00 00" };

static Target BattleSettings = { "local team settings", "48 8B 0D ? ? ? ? 8B D3 E8 ? ? ? ? 84 C0 74 03 8D 73 01 FF C3 83 FB 02 7C E4 48 8B 05 ? ? ? ?" };
static Target TeamCPU = { "team CPU check", "83 FA 01 77 1A 48 63 C2 48 6B D0 44 48 8D 41 64 48 03 C2 74 0A 8B 40 40 C1 E8 03 83 E0 01 C3 32 C0 C3" };
static Target AutoMatch = { "fight request check", "48 8B 42 20 45 33 C9 48 85 C0 41 0F 95 C1 4C 03 C8 4C 89 4A 20 80 79 5B 00 0F 95 C0 41 88 00 C3" };

static char walkIni[MAX_PATH];
static volatile LONG requestedHalf = 320;
static BYTE** battleOwner;
static BYTE** gameFlow;
static BYTE** gameSettings;
static void (*battleStep)(void*);

static int WalkWidth(int w, int h, int enabled, int percent)
{
    if (enabled != 1 || h <= 0 || w <= 0 || percent <= 0 || percent > 100) return 320;
    double extra = 320.0 * (9.0 * w / (16.0 * h) - 1) * percent / 100;
    return extra <= 0 ? 320 : extra >= 530 ? 850 : 320 + int(extra + 0.5);
}

static void ReadWalkSettings(int w, int h)
{
    char toggle[16], value[16];
    GetPrivateProfileStringA("Experimental", "WideWalkArea", "0", toggle, sizeof toggle, walkIni);
    GetPrivateProfileStringA("Experimental", "WalkAreaPercent", "100", value, sizeof value, walkIni);
    int enabled = strcmp(toggle, "1") == 0;
    int percent = strlen(value) <= 3 && strspn(value, "0123456789") == strlen(value) ? atoi(value) : 0;
    if (percent > 100) percent = 100;
    int half = WalkWidth(w, h, enabled, percent);
    static int last = -1;
    if (InterlockedExchange(&requestedHalf, half) != half || last != enabled * 101 + percent)
    {
        last = enabled * 101 + percent;
        Log("Experimental WideWalkArea=%d WalkAreaPercent=%d, requested half width %d", enabled, percent, half);
    }
}

static bool LocalFight(int mode, bool spectator, bool replay, bool onlineReplay)
{
    // EGameMode has two local Versus modes (2 and 3), Training (6) and
    // Arcade (7). Network Training (13) has its own mode.
    // The OSS battle flag also turns on in solo Training with Fight Request off.
    return (mode == 2 || mode == 3 || mode == 6 || mode == 7) && !spectator && !replay && !onlineReplay;
}

static int LocalFightMode()
{
    BYTE* flow = *gameFlow;
    BYTE* settings = *gameSettings;
    if (!flow || (uintptr_t(flow) & 7) || !settings || (uintptr_t(settings) & 7)) return 0;
    // Fight Request can run while the underlying fight still has a local
    // mode. Also exclude lobby viewers and pending invitations.
    if (settings[0x5B] || settings[0x59] || flow[0x13F]) return 0;
    int mode = flow[0xB9];
    using Check = bool (*)();
    return LocalFight(mode, Check(Spectator.at)(), Check(Replay.at)(), Check(OnlineReplay.at)()) ? mode : 0;
}

// Battle + 0x10 owns the camera. Follow bounds constrain its centre.
// The fighter edge test uses the same half width in 16.16 coordinates.
struct WalkLimits
{
    int left, right, vertical, stage, half, fixedHalf;

    bool Standard() const
    {
        return left == -530 && right == 530 && stage == 850 && half == 320 && fixedHalf == (320 << 16);
    }
    void Set(int width)
    {
        left = width - stage;
        right = stage - width;
        half = width;
        fixedHalf = width << 16;
    }
};

static WalkLimits* LocalLimits(const char*& reason)
{
    reason = "missing owner";
    BYTE* battle = *battleOwner;
    if (!battle || (uintptr_t(battle) & 7)) return nullptr;
    reason = "mode, spectator or replay";
    if (!LocalFightMode()) return nullptr;
    reason = "special camera or wall";
    BYTE* camera = battle + 0x10;
    if (camera[0xC] != 1 || camera[0xD] || camera[0xE] || battle[0x1AE]) return nullptr;
    auto limits = reinterpret_cast<WalkLimits*>(camera + 0xC8);
    reason = "nonstandard limits";
    if (!limits->Standard()) return nullptr;
    reason = "local";
    return limits;
}

static void BattleHook(void* self)
{
    int half = requestedHalf;
    const char* reason = "stock";
    WalkLimits* limits = half > 320 ? LocalLimits(reason) : nullptr;
    static const char* lastReason;
    static int previous = -1;
    int active = limits ? half : 320;
    if (previous != active || lastReason != reason)
    {
        previous = active;
        lastReason = reason;
        Log("Experimental walk area: %s, half width %d", reason, active);
    }
    if (limits) limits->Set(half);
    battleStep(self);
    // A camera reset or scripted wall can replace individual values during the step.
    if (limits && *battleOwner && (BYTE*)limits == *battleOwner + 0xD8)
    {
        if (limits->left == half - 850) limits->left = -530;
        if (limits->right == 850 - half) limits->right = 530;
        if (limits->half == half) limits->half = 320;
        if (limits->fixedHalf == (half << 16)) limits->fixedHalf = 320 << 16;
    }
}

static void InstallWalkArea()
{
    battleOwner = (BYTE**)AddressIn(FightStep, 16, sizeof(BYTE*));
    gameFlow = (BYTE**)AddressIn(FlowInstance, 3, sizeof(BYTE*));
    gameSettings = (BYTE**)AddressIn(BattleSettings, 3, sizeof(BYTE*));
    if ((BYTE*)gameSettings != AddressIn(BattleSettings, 31, sizeof(BYTE*)) ||
        !CallsTarget(BattleSettings, 10, TeamCPU) || !Found(AutoMatch)) gameSettings = nullptr;
    InstallFeature("Experimental walk area", {
        Require("battle owner", battleOwner && (BYTE*)battleOwner == AddressIn(FightStep, 28, sizeof(BYTE*))),
        Require("game flow", gameFlow != nullptr), Require("battle settings", gameSettings != nullptr),
        Require(LocalMode), Require(Replay),
        Require(OnlineReplay), Require(Spectator), Require(CameraDefaults), Require(FighterEdge),
        Detour(FightStep, &BattleHook, &battleStep)
    });
}
