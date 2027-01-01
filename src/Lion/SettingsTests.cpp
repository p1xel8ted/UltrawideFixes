#include "../Native/NativeLog.h"
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (0)

// Use real profile reads and writes on a temporary copy of the shipped INI.
static HWND foreground;
static bool keys[256]{};
static ULONGLONG testTime;
#define GetForegroundWindow() foreground
#define IsIconic(window) false
#define GetAsyncKeyState(key) (keys[key] ? -32768 : 0)
#define GetTickCount64() testTime
#include "MovementSettings.h"
#include "Options.h"
#undef GetForegroundWindow
#undef IsIconic
#undef GetAsyncKeyState
#undef GetTickCount64

int wmain(int argc, wchar_t** argv)
{
    using namespace MovementSettings;
    wchar_t temp[MAX_PATH]{};
    const DWORD length = GetTempPathW(_countof(temp), temp);
    CHECK(argc == 2 && length && length < MAX_PATH - 14);
    CHECK(GetTempFileNameW(temp, L"2KO", 0, path));
    CHECK(CopyFileW(argv[1], path, FALSE));
    auto value = [](const wchar_t* key) { return GetPrivateProfileIntW(L"Gameplay", key, -1, path); };
    auto window = reinterpret_cast<HWND>(1);
    auto poll = [&](bool down) {
        testTime += 500;
        keys[VK_F7] = down;
        Poll(window);
    };
    auto edit = [&](const wchar_t* key, const wchar_t* text) {
        CHECK(WritePrivateProfileStringW(L"Gameplay", key, text, path));
        poll(false);
    };

    CHECK(value(L"WideWalkArea") == 0 && value(L"WalkAreaPercent") == 100);
    poll(false);
    foreground = window;
    poll(true);
    CHECK(!Enabled()); // F7 already held when focus returned.
    poll(false);
    poll(true);
    poll(true);
    CHECK(Enabled() && Percent() == 100 && value(L"WideWalkArea") == 1);
    edit(L"WalkAreaPercent", L"0");
    CHECK(Enabled() && Percent() == 0);
    edit(L"WalkAreaPercent", L"37");
    CHECK(Percent() == 37);
    poll(true);
    CHECK(!Enabled() && Percent() == 0 && value(L"WalkAreaPercent") == 37);
    edit(L"WideWalkArea", L"1");
    CHECK(Enabled() && Percent() == 37);
    edit(L"WalkAreaPercent", L"101");
    CHECK(Percent() == 0);
    edit(L"WalkAreaPercent", L"25%");
    CHECK(Percent() == 0);
    edit(L"WideWalkArea", L"2");
    CHECK(!Enabled());

    auto option = [&](const wchar_t* section, const wchar_t* key, const wchar_t* text) {
        CHECK(WritePrivateProfileStringW(section, key, text, path));
        testTime += 500;
        Options::Poll();
    };
    auto options = [](bool fringe, bool vignette, bool usable) {
        return Options::noFringe == fringe && Options::noVignette == vignette && Options::console == usable;
    };
    Options::noFringe = Options::noVignette = Options::console = false;
    Options::Read();
    CHECK(options(true, true, true));
    option(L"Post-Processing", L"DisableChromaticAberration", L"0");
    CHECK(options(false, true, true));
    option(L"Post-Processing", L"DisableVignette", L"0");
    CHECK(options(false, false, true));
    option(L"General", L"EnableConsole", L"0");
    CHECK(options(false, false, false));
    option(L"Post-Processing", L"DisableChromaticAberration", nullptr);
    option(L"Post-Processing", L"DisableVignette", nullptr);
    option(L"General", L"EnableConsole", nullptr);
    CHECK(options(true, true, true)); // Missing keys count as on.
    CHECK(DeleteFileW(path));
    std::puts("Lion INI, live reload and F7 tests passed.");
}
