// Compile the actual callbacks with a stand-in for MinHook. The optional PE
// check maps the file as read-only data without running any of its code.
#include <cassert>
#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>
#include "../Game.h"

static void* failAt;
static int hooks;
MH_STATUS WINAPI MH_CreateHook(void* entry, void*, void** original)
{
    *original = entry;
    ++hooks;
    return MH_OK;
}
MH_STATUS WINAPI MH_EnableHook(void* entry) { return entry == failAt ? MH_ERROR_MEMORY_PROTECT : MH_OK; }
MH_STATUS WINAPI MH_RemoveHook(void*) { --hooks; return MH_OK; }
const char* WINAPI MH_StatusToString(MH_STATUS) { return "fixture"; }

static void TestFraming()
{
    using namespace Framing;
    for (int h : {1080, 1200, 600})
    {
        int w = h == 600 ? 3200 : 1920;
        View input{};
        input.fitted = input.full = {0, 0, w, h};
        input.m[0] = 1;
        input.m[5] = float(w) / h;
        input.m[11] = 1;
        assert(Valid(input));
        auto corrected = input;
        Fit(corrected, 1, false, 100);
        assert(Valid(corrected));
        if (h == 600)
        {
            assert(fabsf(corrected.m[0] - 1.f / 3) < 1e-5f);
            assert(fabsf(corrected.m[5] - 16.f / 9) < 1e-5f);
        }
        else assert(!memcmp(&input, &corrected, sizeof(View)));
        for (int value : {50, 95, 100, 105, 200, 100})
        {
            auto fresh = input;
            Fit(fresh, 1, false, value);
            assert(Valid(fresh));
            assert(fabsf(atanf(1 / fresh.m[5]) - atanf(1 / corrected.m[5]) * value / 100) < 1e-5f);
        }
        auto hor = corrected;
        Fit(hor, 0, false, 100);
        assert(!memcmp(&hor, &corrected, sizeof(View)));
        input.fitted.right = input.full.right + 1;
        assert(!Valid(input));
        input.fitted = {0, 0, h == 600 ? 1067 : 1920, h == 600 ? 600 : 1080};
        input.m[5] = 16.f / 9;
        assert(Valid(input));
        Fit(input, 1, true, 100);
        assert(Valid(input) && EqualRect(&input.full, &input.fitted));
        input.m[11] = 0;
        assert(!Valid(input));
    }
    for (int width : {3198, 3200, 4800, 3200, 3198})
    {
        assert(Width(width, 900, 1) == 1600);
        assert(Width(width, 900, 2) == 2100);
        assert(Width(width, 900, 0) == width);
    }
    assert(Next(1920, 1200, 0) == 0 && Next(1920, 1080, 0) == 0);
    assert(Next(3200, 600, 0) == 1 && Next(3200, 600, 1) == 2);
    puts("Framing, FOV and independent menu and HUD widths passed.");
}

static void TestSeparateView()
{
    // The secondary scene view calls the same Unreal function with its own lens.
    BYTE caller[32]{}, view[0x38]{};
    local.at = caller;
    calculate = [](BYTE*, BYTE, void*, Framing::View* data)
    {
        data->full = data->fitted = {0, 0, 3200, 600};
        data->m[0] = data->m[11] = 1.f;
        data->m[5] = 3200.f / 600;
    };
    Framing::View original{}, actual{};
    calculate(view, 1, nullptr, &original);
    Calculate(view, 1, nullptr, &actual);
    assert(!memcmp(&actual, &original, sizeof(actual)));
    local.at = nullptr;
    calculate = nullptr;
    puts("Independent scene projection preserved.");
}

static void TestInput()
{
    using namespace Controls;
    assert(GetFullPathNameW(L"test.ini", MAX_PATH, ini, nullptr));
    Read(true);
    assert(removeFringe && removeVignette && hud == 1 && menu == 1);
    for (int flags = 0; flags < 4; ++flags)
    {
        assert(WritePrivateProfileStringW(L"Post-Processing", L"DisableChromaticAberration",
            flags & 1 ? L"1" : L"0", ini));
        assert(WritePrivateProfileStringW(L"Post-Processing", L"DisableVignette",
            flags & 2 ? L"1" : L"0", ini));
        Read(true);
        alignas(float) BYTE view[0x1200]{};
        float& fringe = *reinterpret_cast<float*>(view + 0x1004);
        float& vignette = *reinterpret_cast<float*>(view + 0x11f0);
        fringe = .5f;
        vignette = 1;
        Lens::Apply(view + 1);
        assert(fringe == .5f && vignette == 1);
        Lens::Apply(view);
        assert(fringe == (flags & 1 ? 0 : .5f) && vignette == (flags & 2 ? 0 : 1));
    }
    for (int side : {0, 1 << 24})
    {
        ResetKeys();
        assert(!HandleKey('H', 0, true, 3200, 600, false));
        assert(!HandleKey(VK_CONTROL, side, true, 3200, 600, false));
        assert(!HandleKey('U', 0, true, 3200, 600, false));
        assert(!HandleKey('H', 0, true, 3200, 600, true));
        auto press = [](int key)
        {
            assert(HandleKey(key, 0, true, 3200, 600, false));
            assert(HandleKey(key, 1 << 30, true, 3200, 600, false));
            assert(HandleKey(key, 0, false, 3200, 600, false));
        };
        for (int key : {VK_ADD, VK_OEM_PLUS}) press(key);
        assert(fov == 110);
        press(VK_OEM_MINUS);
        assert(fov == 105);
        press(VK_NUMPAD0);
        press(VK_SUBTRACT);
        assert(fov == 95);
        press('0');
        assert(fov == 100);
        assert(hud == 1 && menu == 1);
        press('H');
        assert(hud == 2 && menu == 1);
        press('I');
        assert(hud == 2 && menu == 2);
        for (int i : {3, 0, 1}) { press('H'); assert(hud == i); }
        for (int i : {3, 0, 1}) { press('I'); assert(menu == i); }
        assert(!HandleKey(VK_CONTROL, side, false, 3200, 600, false));
        assert(!HandleKey('I', 0, true, 3200, 600, false));
    }
    puts("Keyboard callback and INI round trips passed.");
}

static void TestDisplay()
{
    using namespace Resolution;
    Size sizes[3] = {{1280, 720}, {1920, 1080}};
    Modes m{sizes, 2, 3};
    assert(Valid(m) && Append(m, {1920, 1080}) == 1 && m.count == 2);
    assert(Append(m, {3440, 1440}) == 2 && m.count == 3);
    assert(Append(m, {3440, 1440}) == 2 && m.count == 3);
    m.capacity = 2;
    assert(!Valid(m));
    parse = [](const wchar_t*, int*, int*, int*) { return true; };
    int w = 1920, h = 1080, mode = 0;
    assert(Parse(L"", &w, &h, &mode) && mode == 1);
    mode = 2;
    assert(Parse(L"", &w, &h, &mode) && mode == 2);
    requested = {3200, 600};
    windowed = true;
    loading = true;
    mode = 0;
    assert(Parse(L"", &w, &h, &mode) && mode == 2 && w == 3200 && h == 600);
    loading = false;
    w = 1920;
    h = 1080;
    assert(Parse(L"", &w, &h, &mode) && w == 3200 && h == 600);
    assert(Parse(L"", &w, &h, &mode) && !requested.valid());
    w = 1920;
    h = 1080;
    assert(Parse(L"", &w, &h, &mode) && w == 1920 && h == 1080);
    w = 3198;
    h = 900;
    assert(Parse(L"", &w, &h, &mode) && mode == 2 && w == 3198 && h == 900);
    w = 3200;
    assert(Parse(L"", &w, &h, &mode) && w == 3200 && h == 900);
    puts("Resolution de-duplication, mode, launch override and subsequent resize passed.");
}

static void Place(Target& target, int at)
{
    NativePattern pattern{};
    assert(!ParsePattern(target, pattern));
    memcpy(g_base + at, pattern.bytes, pattern.length);
}

static void TestTranslations()
{
    // Exercise the production widget callback with two independent live objects.
    alignas(8) BYTE items[48]{}, objects[2][0xB8]{};
    BYTE* block = items;
    BYTE** table = &block;
    int count = 2;
    Hud::count = &count;
    Hud::chunks = &table;
    Hud::widgetsReady = true;
    Hud::translate.at = reinterpret_cast<BYTE*>(+[](BYTE* object, UINT64 xy) {
        memcpy(object + 0x90, &xy, sizeof(xy));
    });
    Hud::Shift shift;
    Menu::renderScale.at = reinterpret_cast<BYTE*>(+[](BYTE* object, UINT64 xy) {
        memcpy(object + 0x98, &xy, sizeof(xy));
    });
    for (int i : {0, 1})
    {
        auto* widget = objects[i];
        *reinterpret_cast<BYTE**>(items + 24 * i) = widget;
        *reinterpret_cast<int*>(widget + 12) = i;
        auto& x = *reinterpret_cast<float*>(widget + 0x90);
        auto& y = *reinterpret_cast<float*>(widget + 0x94);
        x = 12;
        y = -3;
        shift.Apply(widget, 100);
        shift.Apply(widget, 100);
        assert(x == 112 && y == -3);
        shift.Apply(widget, 0);
        assert(x == 12);
        shift.Apply(widget, 250);
        x = 34;
        y = 52;
        shift.Apply(widget, 200);
        assert(x == 234 && y == 52);
        shift.Apply(widget, 0);
        assert(x == 34 && y == 52);
        shift.Apply(widget, 78);
        Menu::Movie movie{};
        auto& size = *reinterpret_cast<Menu::Movie::Scale*>(widget + 0x98);
        auto& pivot = *reinterpret_cast<Menu::Movie::Scale*>(widget + 0xAC);
        size = {1, 1};
        movie.Fit(widget, .9f);
        assert(size.x == 1 && size.y == 1);
        pivot = {.5f, .5f};
        movie.Fit(widget, .9f);
        movie.Fit(widget, .9f);
        assert(size.x == .9f && size.y == .9f);
        size.y = .5f;
        movie.Fit(widget, 1.f);
        assert(size.x == 1 && size.y == .5f && !movie.changed);
        *reinterpret_cast<BYTE**>(items + 24 * i) = nullptr;
        shift.Apply(widget, 0);
        assert(x == 112);
    }
    Hud::widgetsReady = false;
    Hud::count = nullptr;
    Hud::chunks = nullptr;
    Hud::translate.at = nullptr;
    Menu::renderScale.at = nullptr;
    puts("Movie fitting, repeat updates and independent axis restoration passed.");
    puts("Widget translation, replacement, outside changes and restoration passed.");
}

static void TestPlayer()
{
    alignas(8) BYTE items[72]{}, objects[3][0x48]{}, pool[24]{}, names[128]{};
    BYTE* block = items;
    BYTE** table = &block;
    int count = 3;
    Hud::count = &count;
    Hud::chunks = &table;
    Hud::names = pool;
    *reinterpret_cast<BYTE**>(pool + 16) = names;
    for (int i = 0; i < count; ++i)
    {
        *reinterpret_cast<BYTE**>(items + i * 24) = objects[i];
        *reinterpret_cast<int*>(objects[i] + 12) = i;
    }
    auto name = [&](int object, int offset, const char* text)
    {
        *reinterpret_cast<int*>(objects[object] + 0x18) = offset / 2;
        *reinterpret_cast<unsigned short*>(names + offset) = static_cast<unsigned short>(strlen(text) << 6);
        strcpy_s(reinterpret_cast<char*>(names + offset + 2), sizeof(names) - offset - 2, text);
    };
    name(1, 0, "BP_Player_C");
    name(2, 32, "ZingangPlayerCharacter");
    auto& type = *reinterpret_cast<BYTE**>(objects[0] + 0x10);
    auto& parent = *reinterpret_cast<BYTE**>(objects[1] + 0x40);
    type = objects[2];
    assert(PlayerCharacter(objects[0]));
    type = objects[1];
    assert(!PlayerCharacter(objects[0]));
    parent = objects[2];
    assert(PlayerCharacter(objects[0]));
    parent = objects[1];
    assert(!PlayerCharacter(objects[0]));
    Hud::count = nullptr;
    Hud::chunks = nullptr;
    Hud::names = nullptr;
    puts("Native and Blueprint players, unrelated classes and a cyclic superclass passed.");
}

static void TestTargets()
{
    static BYTE image[4096];
    g_base = image;
    g_imageSize = sizeof(image);
    for (int pos : {64, 512})
    {
        memset(image, 0xcc, sizeof(image));
        Place(projection, pos);
        Place(bounds, pos + 0x55);
        Place(matrix, pos + 0x260);
        Place(local, pos + 0x400);
        auto scan = []()
        {
            for (auto* t : {&local, &projection, &bounds, &matrix})
            {
                t->matches = 0;
                CountMatches(*t, image, image + sizeof(image));
            }
        };
        LONG offset = -0x400 - 26;
        memcpy(image + pos + 0x400 + 22, &offset, sizeof(offset));
        scan();
        assert(InstallCamera());
        ++offset;
        memcpy(image + pos + 0x400 + 22, &offset, sizeof(offset));
        scan();
        assert(Found(local) && Found(projection) && !InstallCamera());
        Place(projection, 3000);
        scan();
        assert(projection.matches == 2 && !InstallCamera());
        image[pos + 0x55] = 0;
        scan();
        assert(!Found(bounds));
    }
    failAt = matrix.at;
    const int before = hooks;
    auto installed = calculate;
    decltype(calculate) first{}, second{};
    assert(!InstallFeature("partial", { Detour(local, &Calculate, &first), Detour(matrix, &Calculate, &second) }));
    assert(hooks == before && !first && !second && installed && installed == calculate);
    puts("Relocation, redirected call, ambiguous/missing patterns and rollback passed.");
}

static void CheckFile(const wchar_t* path)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(file != INVALID_HANDLE_VALUE);
    HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    assert(mapping);
    g_base = static_cast<BYTE*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0));
    assert(g_base);
    FindTargets(Targets.begin(), Targets.size());
    for (auto t : Targets)
    {
        printf("%s: %d matches, %s\n", t->name, t->matches, t->error ? t->error : "scanned");
        assert(Found(*t));
    }
    failAt = nullptr;
    Hud::Install();
    assert(Startup::Matches() && Lens::Layout() && CallsTarget(Lens::player, 9, Lens::endView));
    assert(Hud::Ready() && Hud::hudReady);
    Menu::Install();
    assert(Menu::movieReady);
    assert(Resolution::FindGrowth());
    Resolution::parse = nullptr;
    Resolution::Install(Controls::ini);
    // An offline image must fail the executable-memory guard. Only the
    // independent parser gets as far as the stand-in hook.
    assert(!Resolution::resize && !Resolution::loadSettings && Resolution::parse);
    assert(InstallCamera());
    UnmapViewOfFile(g_base);
    CloseHandle(mapping);
    CloseHandle(file);
    puts("Installed game target and layout checks passed.");
}

int wmain(int argc, wchar_t** argv)
{
    _set_error_mode(_OUT_TO_STDERR);
    setvbuf(stdout, nullptr, _IONBF, 0);
    TestFraming();
    TestSeparateView();
    TestInput();
    TestDisplay();
    TestTranslations();
    TestPlayer();
    TestTargets();
    if (argc == 2 && argv[1][0]) CheckFile(argv[1]);
}
