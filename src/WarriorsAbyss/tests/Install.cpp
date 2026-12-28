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

// Use the same layout code as the real hooks, with a private sheet width
// and two placement tables. No writes to executable game code.
static void CheckDisplay()
{
    std::ofstream(g_logPath).close();
    BYTE owners[2]{};
    float sheet[] = {2560, 1080, 1280, 540};
    int tables[2][10]{};
    auto* site = (DWORD*)VirtualAlloc(nullptr, sizeof(DWORD), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    assert(site);
    *site = 2560;
    g_sheetSites[0] = site;
    g_sheetSiteCount = 1;
    g_wideSheet = sheet;
    g_anchorTableCount = 2;
    g_anchorTables[0] = tables[0];
    g_anchorTables[1] = tables[1];
    const NativeDisplay::Rect wide{0, 0, 3200, 600};
    const NativeDisplay::Rect tall{0, 0, 1920, 1200};
    const NativeDisplay::Rect stock{0, 0, 1920, 1080};
    auto update = [&](float ratio) {
        g_uiAspect = ratio;
        UpdateLayout(NativeSlot, 3200, 600, wide, owners);
    };
    auto logText = []() {
        std::ifstream file(g_logPath);
        return std::string(std::istreambuf_iterator<char>(file), {});
    };

    tables[1][0] = -1;
    update(0);
    assert(!AdjustInterface() && tables[0][0] == 0 && *site == 2560 && sheet[0] == 2560);
    tables[1][0] = 0;
    update(0);
    assert(AdjustInterface() && *site == 5760 && sheet[0] == 5760 && sheet[2] == 2880);
    assert(g_layout.hud.width == 5760 && g_layout.menu.x == 1920);
    const auto initial = logText();
    assert(initial.find("HUD pixels xywh=(0.000 0.000 3200.000 600.000)") != std::string::npos);
    assert(initial.find("Menu pixels xywh=(1066.667 0.000 1066.667 600.000)") != std::string::npos);
    for (int i = 0; i < 1000; ++i) update(0);
    assert(logText() == initial);

    struct Piece
    {
        void* kind;
        DWORD flags;
        float corners[8];
    };
    Piece left{}, right{}, backdrop{};
    PieceFlagsOffset = offsetof(Piece, flags);
    CornersOffset = offsetof(Piece, corners);
    right.flags = InPixels;
    left.corners[0] = 10;
    right.corners[0] = 3190;
    AfterPlace(&left, LeftAnchor);
    AfterPlace(&right, RightAnchor);
    update(16.0f / 9);
    assert(left.corners[0] == 1930 && std::abs(right.corners[0] - 2123.3333f) < .001f);
    for (auto& table : tables)
    {
        const auto* offsets = (float*)(table + 2);
        assert(table[0] == INT_MIN && offsets[0] == 1920 && offsets[2] == 1920 && offsets[6] == 1920);
    }
    backdrop.corners[0] = 1920;
    backdrop.corners[2] = 7680;
    AfterPlace(&backdrop, LeftAnchor);
    assert(backdrop.corners[0] == 0 && backdrop.corners[2] == 5760);
    update(21.0f / 9);
    assert(left.corners[0] == 1630);
    update(32.0f / 9);
    assert(left.corners[0] == 970);
    update(0);
    assert(left.corners[0] == 10 && std::abs(right.corners[0] - 3190) < .001f);
    UpdateLayout(NativeSlot, 3200, 600, {0, 0, 0, 0}, owners);
    assert(!AdjustInterface() && logText().find("Client invalid") != std::string::npos);
    update(0);
    assert(AdjustInterface());
    UpdateLayout(NativeSlot, 1920, 1200, wide, owners);
    const auto pending = logText();
    assert(pending.substr(pending.rfind("Display change")).find("HUD pixels unknown") != std::string::npos);
    UpdateLayout(NativeSlot, 1920, 1200, tall, owners);
    assert(*site == 1728 && g_layout.menu.x == -96 && g_layout.hud.x == 0);
    Piece heading{nullptr, 0, {-96, 10, 80, 10}};
    AfterPlace(&heading, MiddleAnchor);
    assert(heading.corners[0] == 0);
    UpdateLayout(3, 1920, 1080, stock, owners);
    assert(!AdjustInterface() && g_layout.sheet.reference.width == 1920 && *site == 1728);
    update(0);
    update(16.0f / 9);
    assert(left.corners[0] == 10);
    AfterPlace(&left, LeftAnchor);
    UpdateLayout(NativeSlot, 3200, 600, wide, owners + 1);
    assert(logText().find("Display change, widget generation 1") != std::string::npos);
    g_uiAspect = 0;
    UpdateLayout(NativeSlot, 3200, 600, wide, owners + 1);
    assert(left.corners[0] == 10);
    assert(VirtualFree(site, 0, MEM_RELEASE));
    puts("Warriors layout, HUD cycle, backdrop, resize, owner replacement and change-only log: PASS");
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
    CheckDisplay();
}
