// Compile the production installers and NativeFeature.h against a fake MinHook.
// Scan only the synthetic image below. Never load the game or install hooks.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <fstream>
#include <new>
#include <string>
#include "../dllmain.cpp"
#include <wrl/client.h>

static Target* const entries[] = {
    &Logos, &SlotWidth, &SlotHeight, &IsUltrawide, &Place, &PictureFade, &StartFade,
    &OtherPlaces[0].target, &OtherPlaces[1].target, &OtherPlaces[2].target,
    &OtherPlaces[3].target, &OtherPlaces[4].target, &EdgeOffset, &TextRoom,
    &ReadSettings, &ChangeMode
};
static int Index(const Target& target)
{
    for (int i = 0; i < _countof(entries); ++i)
        if (entries[i] == &target) return i;
    abort();
}
static const int firstLayout = Index(Place);
static const int firstMode = Index(ReadSettings);
alignas(IMAGE_NT_HEADERS) static BYTE image[4096];
static int HookIndex(void* at)
{
    for (int i = 0; i < _countof(entries); ++i)
        if (entries[i]->at == at) return i;
    abort();
}
struct HookState
{
    void** original;
    bool enabled;
};
static HookState hooks[_countof(entries)];
static int failEnable, failRemove, creates, removes;
static unsigned int OriginalSize(unsigned int) { return 720; }
static float* OriginalEdge(unsigned int) { return nullptr; }
static HRESULT STDMETHODCALLTYPE OriginalContext(ID3D11Device*, UINT, ID3D11DeviceContext**);
static int contextInstalls;

MH_STATUS WINAPI MH_CreateHook(void* at, void* detour, void** original)
{
    if (at == (void*)OriginalContext)
    {
        assert(detour == (void*)SceneContextHook && original == (void**)&g_sceneContext);
        *original = at;
        return MH_OK;
    }
    int i = HookIndex(at);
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
    if (at == (void*)OriginalContext)
    {
        ++contextInstalls;
        SetLastError(789);
        return MH_OK;
    }
    int i = HookIndex(at);
    assert(hooks[i].original && !hooks[i].enabled);
    if (i < firstMode) assert(!g_layoutReady && g_resolutionReady == (i >= firstLayout));
    // Width must not touch the sheet while layout is being installed.
    if (i >= firstLayout && i < firstMode) assert(SlotWidthHook(NativeSlot) == 3440);
    if (i == failEnable) return MH_ERROR_MEMORY_PROTECT;
    hooks[i].enabled = true;
    return MH_OK;
}

MH_STATUS WINAPI MH_RemoveHook(void* at)
{
    int i = HookIndex(at);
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
    assert(creates == (failure < 0 ? firstMode : failure + 1));
    assert(removes == (failure < 0 ? 0 : resolution ? failure - firstLayout + 1 : failure));
    for (int i = 0; i < firstMode; ++i)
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

// Keep this sample independent of the search patterns. Only the instructions and
// data read by LayoutFields need to be present. Reset supplies unrelated targets.
struct LayoutSample
{
    BYTE piece[73] = {
        0x40, 0x53, 0x57, 0x48, 0x81, 0xEC, 0x88, 0, 0, 0, 0x48, 0x89, 0xB4, 0x24, 0x80, 0, 0, 0,
        0x49, 0x8B, 0xF0, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9, 0x45, 0x85, 0xC9, 0x75, 0x16,
        0x48, 0x8B, 0x0D, 0, 0, 0, 0, 0x48, 0x81, 0xC1, 0x80, 0, 0, 0, 0xE8, 0, 0, 0, 0,
        0x44, 0x8B, 0xC8, 0x48, 0x8B, 0x03, 0x41, 0x8B, 0xC9, 0x48, 0x89, 0x84, 0x24, 0xA0, 0, 0, 0, 0xE8, 0, 0, 0, 0
    };
    BYTE anchor[23] = {
        0x48, 0x89, 0x5C, 0x24, 8, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x99, 0x78, 0x0E, 0, 0, 0x48, 0x8B, 3, 0x48, 0x8B, 0xCB
    };
    BYTE edge[43] = {
        0x48, 0x89, 0x7C, 0x24, 0x18, 0x55, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x63, 0xF9, 0xE8, 0, 0, 0, 0,
        0x48, 0xC7, 0x45, 0xF0, 0, 0, 0, 0, 0xC7, 0x45, 0xF8, 0, 1, 1, 1, 0x48, 0x63, 0x50, 0x10, 0x83, 0xFA, 0x0C
    };
    BYTE settings[29] = {
        0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 5, 0, 0, 0, 0, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0, 0, 0, 0, 0x65, 0x48, 0x8B, 4, 0x25, 0x58, 0, 0, 0
    };
    BYTE choice[22] = { 0x48, 0x8B, 5, 0, 0, 0, 0, 0x84, 0xC9, 0x48, 0x0F, 0x45, 5, 0, 0, 0, 0, 0x48, 0x89, 0x44, 0x24, 0x20 };
    BYTE layout[34] = {
        0x8B, 0x47, 8, 0xC1, 0xE8, 0x1C, 0x0F, 0x28, 0xC3, 0x0F, 0x28, 0xCA, 0xF3, 0x0F, 0x58, 6,
        0xF3, 0x0F, 0x58, 0x4E, 4, 0x48, 0x8B, 0xB4, 0x24, 0x80, 0, 0, 0, 0xF3, 0x0F, 0x11, 0x5F, 0x18
    };
    BYTE storage[40] = {
        0x4C, 0x8D, 4, 0x7F, 0x48, 0x89, 0x4B, 8, 0x49, 0xC1, 0xE0, 4, 0x33, 0xD2, 0x89, 0x7B, 0x10, 0x89, 0x7B, 0x14,
        0x88, 0x43, 0x18, 0xE8, 0, 0, 0, 0, 0x48, 0x8B, 0xC3, 0x48, 0x8B, 0x5C, 0x24, 0x50, 0x48, 0x89, 0x46, 0x18
    };
    BYTE pen[22] = { 0x49, 0x8B, 0x40, 8, 0x48, 0x8B, 0xCE, 0xF3, 0x41, 0x0F, 0x10, 0x40, 0x20, 0xF3, 0x41, 0x0F, 0x58, 0x40, 8, 0x49, 0x89, 0 };
    BYTE* owner = nullptr;
    float narrow[4] = {1920, 1080, 960, 540};
    float wide[4] = {2560, 1080, 1280, 540};
};

static void PointTo(BYTE* operand, void* destination)
{
    LONG delta = LONG((BYTE*)destination - (operand + 4));
    memcpy(operand, &delta, sizeof(delta));
}

static void CheckLayoutTargets(LayoutSample& sample, bool redirected)
{
    Reset();
    auto* dos = (IMAGE_DOS_HEADER*)image;
    dos->e_lfanew = 0x80;
    auto* headers = (IMAGE_NT_HEADERS*)(image + dos->e_lfanew);
    headers->OptionalHeader.SizeOfImage = sizeof(image);
    headers->FileHeader.SizeOfOptionalHeader = sizeof(headers->OptionalHeader);
    headers->FileHeader.NumberOfSections = 2;
    auto* sections = IMAGE_FIRST_SECTION(headers);
    sections[0].VirtualAddress = DWORD((BYTE*)&sample - image);
    sections[0].Misc.VirtualSize = offsetof(LayoutSample, owner);
    sections[0].Characteristics = IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_EXECUTE;
    sections[1].VirtualAddress = sections[0].VirtualAddress + sections[0].Misc.VirtualSize;
    sections[1].Misc.VirtualSize = sizeof(sample) - offsetof(LayoutSample, owner);
    sections[1].Characteristics = IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;

    auto& piece = OtherPlaces[0].target;
    Target* fields[] = { &piece, &TopAnchor, &SheetChoice, &PieceLayout, &TextStorage, &PenPosition };
    FindTargets(fields, _countof(fields));
    for (auto* field : fields) assert(Found(*field));
    assert(piece.at == sample.piece && TopAnchor.at == sample.anchor);
    assert(AddressIn(piece, 47) == (redirected ? sample.settings : sample.anchor));
    assert(InstallResolution(true, 3440, 1440));
    bool valid = LayoutFields();
    assert(valid == !redirected);
    if (valid)
    {
        assert(Found(EdgeOffset) && EdgeOffset.at == sample.edge);
        assert(Found(Settings) && Settings.at == sample.settings);
    }
    InstallLayout(valid);
    assert(g_layoutReady == valid && creates == (valid ? firstMode : firstLayout));
    assert(g_resolutionReady && g_nativeOn);
    // Only call the width hook if layout is off. FitSheet would run the sample code.
    if (!valid) assert(SlotWidthHook(NativeSlot) == 3440 && SlotHeightHook(NativeSlot) == 1440);
}

static void CheckAnchorCall()
{
    static_assert(sizeof(LayoutSample) <= 1024, "Leave room for both copies");
    auto* original = new (image + 1024) LayoutSample;
    PointTo(original->piece + 35, &original->owner);
    PointTo(original->piece + 47, original->anchor);
    PointTo(original->piece + 69, original->edge);
    PointTo(original->edge + 17, original->settings);
    PointTo(original->choice + 3, original->narrow);
    PointTo(original->choice + 13, original->wide);
    CheckLayoutTargets(*original, false);
    auto* moved = new (image + 2048) LayoutSample(*original);
    CheckLayoutTargets(*moved, false);
    puts("Layout scan and installation at original and relocated addresses: PASS");

    // The caller and anchor still match once each, but the call now reaches settings.
    PointTo(moved->piece + 47, moved->settings);
    CheckLayoutTargets(*moved, true);
    puts("Unique matches with wrong anchor call, no layout hooks, resolution preserved: PASS");
}

// A made-up mode change: its opening, then the fallback and the settings call it makes.
struct ModeSample
{
    BYTE change[49] = {
        0x48, 0x89, 0x5C, 0x24, 0x20, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x60,
        0x48, 0x8B, 5, 0, 0, 0, 0, 0x48, 0x33, 0xC4, 0x48, 0x89, 0x44, 0x24, 0x58, 0x48, 0x8B, 5, 0, 0, 0, 0,
        0x33, 0xFF, 0x83, 0xB9, 0xC0, 8, 0, 0, 2, 0x8B
    };
    BYTE saveMode = 0xF2;
    BYTE fallback[23] = { 0x41, 0xC7, 0x87, 0xC0, 8, 0, 0, 1, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0xC7, 0x40, 0x18, 1, 0, 0, 0 };
    BYTE settings[29] = {
        0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 5, 0, 0, 0, 0, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0, 0, 0, 0, 0x65, 0x48, 0x8B, 4, 0x25, 0x58, 0, 0, 0
    };
};

static int storedSettings[16], savedMode, appliedMode, storedAtApply;
static void* StoredSettings() { return storedSettings; }
static __int64 OriginalRead(BYTE* settings)
{
    *(int*)(settings + ScreenModeOffset) = savedMode;
    return 77;
}
static __int64 OriginalChange(void* window, int mode)
{
    assert(window == image);
    appliedMode = mode;
    storedAtApply = storedSettings[ScreenModeOffset / 4];
    return 88;
}

static void CheckScreenMode()
{
    memset(image + 1024, 0, sizeof(image) - 1024);
    auto* sample = new (image + 1024) ModeSample;
    PointTo(sample->fallback + 12, sample->settings);
    auto* sections = IMAGE_FIRST_SECTION((IMAGE_NT_HEADERS*)(image + 0x80));
    sections[0].VirtualAddress = 1024;
    sections[0].Misc.VirtualSize = sizeof(*sample);
    sections[1].Misc.VirtualSize = 0;
    Target* targets[] = { &ChangeMode, &ModeFallback };
    auto find = [&] { Reset(); FindTargets(targets, _countof(targets)); return ScreenModeFields(); };
    assert(find() && ScreenModeOffset == 24 && ModeSettings.at == sample->settings);

    // Each broken link leaves the feature out and the intro hook in.
    auto refuse = [&](BYTE* at, BYTE value) {
        BYTE before = *at;
        *at = value;
        bool valid = find();
        assert(!valid && !InstallBorderless(valid) && creates == 1 && hooks[0].enabled);
        *at = before;
    };
    refuse(sample->fallback + 18, 25);
    refuse(sample->fallback + 18, 68);
    refuse(sample->fallback + 3, 0xC4);
    refuse(sample->settings, 0);
    refuse(sample->fallback, 0);
    refuse(sample->change, 0);

    assert(find());
    ReadSettings.matches = 2;
    assert(!InstallBorderless(true) && creates == 1);
    for (int i = firstMode; i < _countof(entries); ++i)
    {
        assert(find());
        failEnable = i;
        assert(!InstallBorderless(true) && !hooks[i].enabled && !hooks[firstMode].enabled && hooks[0].enabled);
    }

    assert(find() && InstallBorderless(true) && creates == 3 && !removes);
    g_readSettings = OriginalRead;
    g_changeMode = OriginalChange;
    ModeSettings.at = (BYTE*)StoredSettings;
    Settings.at = nullptr; // Simulate a failed layout lookup.
    for (int mode = 0; mode < 4; ++mode)
    {
        const int expected = mode == 2 ? 0 : mode;
        for (int& value : storedSettings) value = 1234;
        savedMode = mode;
        assert(ReadSettingsHook((BYTE*)storedSettings) == 77 && storedSettings[6] == expected);
        storedSettings[6] = mode;
        assert(ChangeModeHook(image, mode) == 88 && appliedMode == expected && storedAtApply == expected);
        for (int i = 0; i < 16; ++i) assert(i == 6 ? storedSettings[i] == expected : storedSettings[i] == 1234);
    }
    std::ifstream file(g_logPath);
    std::string log((std::istreambuf_iterator<char>(file)), {});
    assert(log.find("Saved settings: screen mode exclusive fullscreen changed to borderless") != std::string::npos);
    assert(log.find("Mode change: screen mode exclusive fullscreen changed to borderless") != std::string::npos);
    assert(log.find("Mode change: screen mode 1 (window) left alone") != std::string::npos);
    puts("Exclusive fullscreen becomes borderless at start and from Options, other modes kept, broken links and failed hooks left out: PASS");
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
    // An omitted key starts centred. Choosing Auto must still reach both edges.
    strcpy_s(g_iniPath, ".\\warriors-test.ini");
    ReadFixSettings();
    assert(MakeLayout(wide, 5760, g_uiAspect).hud.width == 1920);
    assert(g_removeVignette);
    assert(WritePrivateProfileStringA("Post-Processing", "DisableVignette", "0", g_iniPath));
    ReadFixSettings();
    assert(!g_removeVignette);
    assert(WritePrivateProfileStringA("Post-Processing", "DisableVignette", "1", g_iniPath));
    assert(WritePrivateProfileStringA("Display", "UIAspect", "Auto", g_iniPath));
    ReadFixSettings();
    assert(g_removeVignette);
    assert(MakeLayout(wide, 5760, g_uiAspect).hud.width == 5760);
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

// Exercise the real graphics wrappers with private device and context tables.
// The original calls leave the supplied outputs intact and set a known last error.
static HRESULT graphicsResult;
static unsigned graphicsCalls;
static HRESULT Respond()
{
    ++graphicsCalls;
    SetLastError(123);
    return graphicsResult;
}

static HRESULT WINAPI OriginalDevice(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**)
{
    return Respond();
}
static HRESULT WINAPI OriginalBoth(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL*, UINT, UINT, const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**,
    ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**)
{
    return Respond();
}
static HRESULT STDMETHODCALLTYPE OriginalContext(ID3D11Device*, UINT, ID3D11DeviceContext**)
{
    return Respond();
}
static void STDMETHODCALLTYPE OriginalDraw(ID3D11DeviceContext*, UINT, UINT, INT) { abort(); }

static void CheckGraphics(bool logging)
{
    const char* path = "graphics.log";
    std::ofstream(path).close();
    strcpy_s(g_logPath, logging ? path : "");
    g_createDevice = OriginalDevice;
    g_createBoth = OriginalBoth;
    g_sceneContext = nullptr;
    g_drawListed = nullptr;
    contextInstalls = 0;
    void* deviceEntries[MakeContextEntry + 1]{};
    deviceEntries[MakeContextEntry] = (void*)OriginalContext;
    void** deviceTable = deviceEntries;
    void** draws = (void**)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    assert(draws);
    draws[DrawListedEntry] = (void*)OriginalDraw;
    auto device = (ID3D11Device*)&deviceTable;
    auto context = (ID3D11DeviceContext*)&draws;
    auto run = [&](HRESULT result, bool output)
    {
        graphicsResult = result;
        graphicsCalls = 0;
        auto dev = device;
        auto ctx = context;
        auto chain = (IDXGISwapChain*)device;
        auto level = D3D_FEATURE_LEVEL_11_0;
        assert(CreateDeviceHook(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
            D3D11_SDK_VERSION, output ? &dev : nullptr, &level, &ctx) == result);
        assert(GetLastError() == 123 && dev == device && ctx == context && level == D3D_FEATURE_LEVEL_11_0);
        assert(contextInstalls && g_sceneContext == OriginalContext);
        if (contextInstalls == 1) g_sceneContext = nullptr; // Check setup through both entry points.
        assert(CreateBothHook(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
            D3D11_SDK_VERSION, nullptr, &chain, output ? &dev : nullptr, &level, &ctx) == result);
        assert(GetLastError() == 123 && dev == device && ctx == context && level == D3D_FEATURE_LEVEL_11_0);
        assert(chain == (IDXGISwapChain*)device && contextInstalls == 2 && g_sceneContext == OriginalContext);
        assert(SceneContextHook(device, 0, output ? &ctx : nullptr) == result);
        assert(GetLastError() == 123 && ctx == context && graphicsCalls == 3);
        assert(g_drawListed == OriginalDraw && draws[DrawListedEntry] == (void*)DrawListedHook);
    };
    run(S_OK, true);
    run(S_FALSE, false);
    run(DXGI_STATUS_OCCLUDED, false);
    run(DXGI_STATUS_NO_REDIRECTION, false);
    auto read = [&] {
        std::ifstream file(path);
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    const auto first = read();
    assert((first.find("Low health glow: on") != std::string::npos) == logging);
    assert(first.find("attempt failed") == std::string::npos);
    puts("Warriors graphics normal: both device paths and context set up, no-output query and positive statuses preserved: PASS");
    for (int i = 0; i < 100; ++i) run(DXGI_ERROR_UNSUPPORTED, true);
    run((HRESULT)0x987A0004, true);
    run(S_FALSE, false);
    assert(read().find("succeeded") == std::string::npos);
    run(S_OK, true);
    run(S_OK, true);
    const auto text = read();
    if (!logging) assert(text.empty());
    else
    {
        for (const auto* stage : { "D3D11CreateDevice", "D3D11CreateDeviceAndSwapChain", "D3D11 CreateDeferredContext" })
        {
            for (const auto* suffix : { " attempt failed: DXGI_ERROR_UNSUPPORTED (0x887A0004)",
                " attempt failed: 0x987A0004", " succeeded after an earlier failure" })
            {
                const std::string line = std::string(stage) + suffix + "\n";
                const auto pos = text.find(line);
                assert(pos != std::string::npos && text.find(line, pos + 1) == std::string::npos);
            }
        }
        assert(std::count(text.begin(), text.end(), '\n') == 10);
        printf("%s", text.c_str());
    }
    printf("Warriors graphics adverse: 100 retries, unknown code, no-output and usable retries, outputs and last error preserved, log %s: PASS\n",
        logging ? "enabled" : "unavailable");
    assert(VirtualFree(draws, 0, MEM_RELEASE));
}

struct GlowRecorder
{
    UINT active;
    D3D11_VIEWPORT areas[2];
    D3D11_VIEWPORT writes[2];
    UINT sets;

    void RSGetViewports(UINT* capacity, D3D11_VIEWPORT* area)
    {
        if (*capacity > active) *capacity = active;
        std::copy_n(areas, *capacity, area);
    }

    void RSSetViewports(UINT size, const D3D11_VIEWPORT* area)
    {
        assert(size == 1 && active == 1 && sets < 2);
        writes[sets++] = areas[0] = *area;
    }

    void CheckDraw(UINT count, bool glow, float width = 0, float x = 0)
    {
        D3D11_VIEWPORT before[2];
        memcpy(before, areas, sizeof(areas));
        sets = 0;
        int draws = 0;
        auto record = [&](GlowRecorder* context, UINT indices, UINT start, INT base) {
            ++draws;
            assert(context == this && indices == count && start == 37 && base == -9);
            if (width)
            {
                assert(sets == 1);
                const auto& seen = areas[0];
                assert(memcmp(&seen, &writes[0], sizeof(seen)) == 0);
                assert(std::fabs(seen.Width - width) < 0.001f && std::fabs(seen.TopLeftX - x) < 0.001f);
                assert(seen.Height == before[0].Height && seen.TopLeftY == before[0].TopLeftY);
                assert(seen.MinDepth == before[0].MinDepth && seen.MaxDepth == before[0].MaxDepth);
            }
            else
            {
                assert(!sets && memcmp(before, areas, sizeof(areas)) == 0);
            }
        };
        DrawListed(this, count, 37, -9, [glow](GlowRecorder*) { return glow; }, record);
        assert(draws == 1 && sets == (width ? 2 : 0));
        assert(memcmp(before, areas, sizeof(areas)) == 0);
        if (width) assert(memcmp(&writes[1], before, sizeof(before[0])) == 0);
    }
};

static void CheckGlow()
{
    GlowRecorder scene{ 1, { { 10, 21, 3200, 1000, 0.125f, 0.875f } } };
    scene.CheckDraw(56, true, 4096, -438);
    scene.CheckDraw(12, true);
    puts("Warriors glow normal: x=10 width=3200 -> one draw at x=-438 width=4096 -> restored for next draw: PASS");

    scene.CheckDraw(56, false);
    scene.areas[0].Height = 0;
    scene.CheckDraw(8, true);
    scene.areas[0].Height = 1000;
    scene.active = 2;
    scene.areas[1] = { 17, 33, 640, 480, 0.25f, 0.75f };
    scene.CheckDraw(56, true);
    GlowRecorder fresh{ 1, { { 20, 41, 1920, 1080, 0.2f, 0.9f } } };
    fresh.CheckDraw(8, true);
    fresh.areas[0].Width = 3240;
    fresh.CheckDraw(8, true, 3888, -304);
    puts("Warriors glow adverse: non-glow, zero height, two viewports and new 16:9 context forwarded once without writes; fresh 3240 -> 3888 at x=-304 and restored: PASS");
}

// Exercise the runtime's viewport count and restore semantics without a window or GPU.
static void CheckGlowDevice()
{
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    HRESULT result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &device, nullptr, &context);
    assert(SUCCEEDED(result));
    const D3D11_VIEWPORT areas[] = {
        { 10, 21, 3200, 1000, 0.125f, 0.875f },
        { 17, 33, 640, 480, 0.25f, 0.75f },
        { 42, 18, 320, 240, 0, 1 }
    };
    for (UINT count = 0; count <= _countof(areas); ++count)
    {
        context->RSSetViewports(count, areas);
        auto check = [&](bool during) {
            D3D11_VIEWPORT seen[_countof(areas)];
            UINT size = _countof(seen);
            context->RSGetViewports(&size, seen);
            assert(size == count);
            if (during && count == 1)
            {
                assert(seen[0].Width == 4096 && seen[0].TopLeftX == -438);
            }
            else
                assert(memcmp(areas, seen, count * sizeof(areas[0])) == 0);
        };
        int draws = 0;
        auto draw = [&](ID3D11DeviceContext*, UINT, UINT, INT) { ++draws; check(true); };
        DrawListed(context.Get(), 56, 37, -9, [](ID3D11DeviceContext*) { return true; }, draw);
        assert(draws == 1);
        check(false);
    }
    puts("Warriors glow D3D11 WARP: zero, one, two and three viewports preserved: PASS");
}

static void CheckDarkening()
{
    float frames[4 * EffectCount];
    for (unsigned index = 0; index < 4; ++index)
    {
        for (auto& value : frames) value = 0.75f;
        assert(!RemoveDarkening(frames, index, 0.5f));
        assert(RemoveDarkening(frames, index, 0.75f));
        for (int i = 0; i < _countof(frames); ++i)
            assert(frames[i] == (i == index * EffectCount + Darkening ? 0.f : 0.75f));
    }
    assert(!RemoveDarkening(frames, 4, 0.75f));
    assert(!RemoveDarkening(frames, 0, 0.f));
    assert(!RemoveDarkening(frames, 0, 2.f));
    puts("Only the current frame's matching vignette strength is cleared: PASS");
}

int main()
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    g_base = image;
    strcpy_s(g_logPath, "warriors-install.log");
    Check();
    for (int i = 1; i < firstMode; ++i) Check(i);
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
    CheckAnchorCall();
    CheckScreenMode();
    CheckDarkening();
    CheckDisplay();
    CheckGraphics(false);
    CheckGraphics(true);
    CheckGlow();
    CheckGlowDevice();
}
