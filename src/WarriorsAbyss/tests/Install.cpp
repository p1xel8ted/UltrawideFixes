// Compile the production installers and NativeFeature.h against a fake MinHook.
// Synthetic addresses only. No game, target scan or real hook installation.
#include <cassert>
#include <fstream>
#include <string>
#include "../dllmain.cpp"

static Target* const entries[] = {
    &Logos, &SlotWidth, &SlotHeight, &IsUltrawide, &Place, &PictureFade, &StartFade,
    &OtherPlaces[0].target, &OtherPlaces[1].target, &OtherPlaces[2].target,
    &OtherPlaces[3].target, &OtherPlaces[4].target, &EdgeOffset, &TextRoom
};
static int Index(const Target& target)
{
    for (int i = 0; i < _countof(entries); ++i)
        if (entries[i] == &target) return i;
    abort();
}
static const int firstLayout = Index(Place);
static BYTE image[_countof(entries)];
struct HookState
{
    void** original;
    bool enabled;
};
static HookState hooks[_countof(entries)];
static int failEnable, failRemove, creates, removes;
static unsigned int OriginalSize(unsigned int) { return 720; }
static float* OriginalEdge(unsigned int) { return nullptr; }

MH_STATUS WINAPI MH_CreateHook(void* at, void* detour, void** original)
{
    int i = int((BYTE*)at - image);
    assert(i >= 0 && i < _countof(entries) && detour && original && !hooks[i].original);
    ++creates;
    hooks[i].original = original;
    *original = at;
    if (at == SlotWidth.at || at == SlotHeight.at) *original = (void*)OriginalSize;
    if (at == EdgeOffset.at) *original = (void*)OriginalEdge;
    return MH_OK;
}

MH_STATUS WINAPI MH_EnableHook(void* at)
{
    int i = int((BYTE*)at - image);
    assert(hooks[i].original && !hooks[i].enabled);
    assert(!g_layoutReady && g_resolutionReady == (i >= firstLayout));
    // Width must not touch the sheet while layout is being installed.
    if (i >= firstLayout) assert(SlotWidthHook(NativeSlot) == 3440);
    if (i == failEnable) return MH_ERROR_MEMORY_PROTECT;
    hooks[i].enabled = true;
    return MH_OK;
}

MH_STATUS WINAPI MH_RemoveHook(void* at)
{
    int i = int((BYTE*)at - image);
    assert(hooks[i].original && i > 0);
    ++removes;
    if (i == failRemove) return MH_ERROR_MEMORY_PROTECT;
    hooks[i].enabled = false;
    return MH_OK;
}

const char* WINAPI MH_StatusToString(MH_STATUS status) { return status == MH_OK ? "ok" : "failed"; }
MH_STATUS WINAPI MH_Initialize() { abort(); }
MH_STATUS WINAPI MH_CreateHookApi(LPCWSTR, LPCSTR, LPVOID, LPVOID*) { abort(); }

static void Reset(int failure = -1, int retained = -1)
{
    std::ofstream(g_logPath).close();
    for (int i = 0; i < _countof(entries); ++i)
    {
        entries[i]->at = image + i;
        entries[i]->matches = 1;
        if (hooks[i].original) *hooks[i].original = nullptr;
        hooks[i] = {};
    }
    failEnable = failure;
    failRemove = retained;
    creates = removes = 0;
    g_nativeWidth = g_nativeHeight = 0;
    g_nativeOn = false;
    g_resolutionReady = false;
    g_layoutReady = false;
    g_sheetSiteCount = g_anchorTableCount = 1;
    assert(Hook(Logos, &LogosHook, &g_logos));
}

static void Check(int failure = -1, int retained = -1)
{
    Reset(failure, retained);
    bool resolution = failure < 0 || failure >= firstLayout;
    assert(InstallResolution(true, 3440, 1440) == resolution);
    if (resolution)
    {
        assert(SlotHeightHook(NativeSlot) == 1440);
        InstallLayout(true);
    }
    assert(g_resolutionReady == resolution && g_nativeOn == resolution);
    assert(g_layoutReady == (failure < 0));
    if (resolution) assert(g_sheetSiteCount == int(failure < 0));
    assert(creates == (failure < 0 ? _countof(entries) : failure + 1));
    assert(removes == (failure < 0 ? 0 : resolution ? failure - firstLayout + 1 : failure));
    for (int i = 0; i < _countof(entries); ++i)
    {
        bool keep = i == 0 || failure < 0 || (resolution && i < firstLayout);
        assert(hooks[i].enabled == (keep || (i == retained && i != failure)));
        assert(bool(hooks[i].original && *hooks[i].original) == (keep || i == retained));
    }

    std::ifstream file(g_logPath);
    std::string log((std::istreambuf_iterator<char>(file)), {});
    assert((log.find("rollback incomplete") != std::string::npos) == (retained >= 0));
    assert((log.find("changes reverted") != std::string::npos) == (failure >= 0 && retained < 0));
    if (retained == Index(SlotWidth)) assert(SlotWidthHook(NativeSlot) == 720);
    if (retained == Index(EdgeOffset))
    {
        g_lastAnchor = 0;
        assert(EdgeOffsetHook(42) == nullptr && g_lastAnchor == 0);
    }
    printf("Enable failure: %s, removal failure: %s, removals: %d, intro preserved: PASS\n",
        failure < 0 ? "none" : entries[failure]->name, retained < 0 ? "none" : entries[retained]->name, removes);
}

int main()
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    g_base = image;
    strcpy_s(g_logPath, "warriors-install.log");
    Check();
    for (int i = 1; i < _countof(entries); ++i) Check(i);
    Check(Index(IsUltrawide), Index(SlotWidth));
    Check(Index(TextRoom), Index(EdgeOffset));
    Check(Index(TextRoom), Index(TextRoom));

    Reset();
    assert(!InstallResolution(false, 3440, 1440) && creates == 1);
    SlotHeight.matches = 2;
    assert(!InstallResolution(true, 3440, 1440) && creates == 1);
    SlotHeight.matches = 1;
    assert(InstallResolution(true, 3440, 1440));
    InstallLayout(false);
    assert(!g_layoutReady && !g_sheetSiteCount && creates == firstLayout);
    g_sheetSiteCount = 1;
    g_anchorTableCount = 0;
    InstallLayout(true);
    assert(!g_layoutReady && !g_sheetSiteCount && creates == firstLayout);
    g_sheetSiteCount = g_anchorTableCount = 1;
    TextRoom.matches = 0;
    InstallLayout(true);
    assert(!g_layoutReady && !g_sheetSiteCount && creates == firstLayout);
    puts("Invalid fields, missing anchor tables, ambiguous resolution and missing layout target: PASS");
}
