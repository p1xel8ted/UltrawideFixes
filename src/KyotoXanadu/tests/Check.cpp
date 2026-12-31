#define NOMINMAX
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <windows.h>
#include <MinHook.h>
using std::min;
#include <NativeFix.h>
#include "../Game.h"
#include "../Controls.h"

int main()
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    assert(fopen_s(&g_sessionLog, "settings.log", "w") == 0);
    ReadSettings(nullptr);
    assert(hud == 1 && ui == 1 && fov == 100 && SkipIntro());
    Save(displaySection, L"HUDAspect", L"21:9");
    Save(displaySection, L"UIAspect", L"32:10");
    Save(cameraSection, L"FOVMultiplier", L"1.25");
    Save(L"02. General", L"SkipIntro", L"0");
    BYTE* device = nullptr;
    Controls::input = &device;
    Controls::keyboardTick = [](BYTE*, float) {};
    Controls::Tick(nullptr, 0);
    assert(hud == 2 && ui == 5 && fov == 125 && SkipIntro());
    long logged = ftell(g_sessionLog);
    ULONGLONG now = GetTickCount64();
    PollSettings(now + 500);
    assert(ftell(g_sessionLog) == logged);

    Save(displaySection, L"HUDAspect", L"Unknown");
    Save(displaySection, L"UIAspect", L"Auto");
    Save(cameraSection, L"FOVMultiplier", L"2.01");
    settingsWrite = {};
    PollSettings(now + 501);
    assert(ui == 5);
    PollSettings(now + 1000);
    assert(hud == 2 && !ui && fov == 125 && SkipIntro());
    clientWidth = 3840;
    clientHeight = 1080;
    CycleAspect(true);
    ChangeFov(1);
    PollSettings(now + 1500);
    assert(hud == 3 && fov == 130);
    ReadSettings(nullptr);
    assert(!SkipIntro() && hud == 3 && !ui && fov == 130);
    for (int width : {3839, 3840, 5760, 3839})
    {
        clientWidth = width;
        assert(UiAspect() == width / 1080.f);
        assert(HudAspect() == 21.5f/9);
    }
    clientWidth = 3840;
    for (int choice : {1, 2, 3, 4, 5, 0})
    {
        CycleAspect(false);
        assert(ui == choice && UiAspect() == (choice ? aspects[choice].ratio : 32.f/9));
    }
    hud = 0;
    assert(HudAspect() == 32.f/9 && UiAspect() == 32.f/9);
    CycleAspect(true);
    assert(hud == 1 && !ui);
    clientWidth = 5760;
    ui = 6;
    CycleAspect(false);
    assert(!ui && UiAspect() == 48.f/9);
    puts("PASS live HUD, UI and FOV, invalid values, shortcut saves and startup-only logos");

    Controls::Gameplay game{};
    Controls::Menus menus{};
    Controls::gameplay = &game;
    Controls::menus = &menus;
    Controls::RefreshKeys();
    assert(Controls::modifier->vk == VK_RCONTROL && Controls::actions[0].key->vk == 'U');
    for (size_t i = 0; i < _countof(Controls::modifiers); ++i)
        game.entries[i].main = Controls::modifiers[i].code;
    Controls::RefreshKeys();
    assert(!Controls::modifier && Controls::actions[0].key->vk == VK_F6);
    for (auto& action : Controls::actions) assert(action.key && action.key->vk != VK_F5);
    puts("PASS F5 reserved when all shortcut modifiers are in use");
    fclose(g_sessionLog);
}
