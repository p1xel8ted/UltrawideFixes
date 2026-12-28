#pragma once

static wchar_t ini[MAX_PATH];
static bool skipIntro = true;
static std::atomic<int> clientWidth{0}, clientHeight{0};
static std::atomic<int> hud{0}, ui{0}, fov{100};

static int ScreenWidth() { return clientWidth.load(); }
static int ScreenHeight() { return clientHeight.load(); }
static bool SkipIntro() { return skipIntro; }
static float FovMultiplier() { return fov.load() * .01f; }

struct Aspect
{
    const wchar_t* label;
    float ratio;
};
static constexpr Aspect aspects[] = {
    { L"Auto", 0 }, { L"16:9", 16.f/9 }, { L"21:9", 21.f/9 }, { L"21.5:9", 21.5f/9 },
    { L"24:10", 2.4f }, { L"32:10", 3.2f }, { L"32:9", 32.f/9 }, { L"48:9", 48.f/9 }
};
static constexpr wchar_t displaySection[] = L"01. Display";
static constexpr wchar_t cameraSection[] = L"03. Camera";

static float ScreenAspect()
{
    const int height = ScreenHeight();
    return height > 0 ? float(ScreenWidth()) / height : 16.f/9;
}

static float EffectiveAspect(int choice)
{
    const float screen = ScreenAspect();
    return choice && aspects[choice].ratio < screen ? aspects[choice].ratio : screen;
}

static float HudAspect() { return EffectiveAspect(hud); }
static float UiAspect() { return EffectiveAspect(ui); }

static void Save(const wchar_t* section, const wchar_t* key, const wchar_t* value)
{
    if (!*ini || !WritePrivateProfileStringW(section, key, value, ini))
    {
        Log("Could not save %ls to the INI. The current session still uses %ls.", key, value);
    }
}

static void CycleAspect(bool isHud)
{
    auto& setting = isHud ? hud : ui;
    const auto key = isHud ? L"HUDAspect" : L"UIAspect";
    const float ratio = ScreenAspect();
    int next = setting;
    if (aspects[next].ratio >= ratio - .001f) { next = 0; }
    ++next;
    if (next >= int(_countof(aspects)) || aspects[next].ratio >= ratio - .001f) { next = 0; }
    const int old = setting.exchange(next);
    if (old == next)
    {
        Log("%ls stays at Auto. No narrower layout fits %dx%d.", key, ScreenWidth(), ScreenHeight());
        return;
    }
    Log("%ls changed from %ls to %ls at %dx%d.", key, aspects[old].label, aspects[next].label,
        ScreenWidth(), ScreenHeight());
    Save(displaySection, key, aspects[next].label);
}

static void ChangeFov(int direction)
{
    const int previous = fov;
    const int percent = direction ? std::max(50, std::min(200, previous + direction * 5)) : 100;
    fov = percent;
    Log("Gameplay FOV multiplier changed from %.2f to %.2f.", previous * .01, percent * .01);
    wchar_t value[16];
    swprintf_s(value, L"%.2f", percent * .01);
    Save(cameraSection, L"FOVMultiplier", value);
}

static int ReadAspect(const wchar_t* key)
{
    wchar_t value[32];
    GetPrivateProfileStringW(displaySection, key, L"Auto", value, _countof(value), ini);
    for (int i = 0; i < int(_countof(aspects)); ++i)
    {
        if (!_wcsicmp(value, aspects[i].label)) return i;
    }
    Log("Unknown %ls selection. Using Auto.", key);
    return 0;
}

static void ReadSettings(HMODULE module)
{
    const DWORD size = GetModuleFileNameW(module, ini, _countof(ini));
    if (size <= 4 || size >= _countof(ini))
    {
        *ini = 0;
        Log("Could not locate the INI. Using Auto for both layouts, logo skip on and 1.00x FOV.");
        return;
    }
    wcscpy_s(ini + size - 4, 5, L".ini");
    hud = ReadAspect(L"HUDAspect");
    ui = ReadAspect(L"UIAspect");
    skipIntro = GetPrivateProfileIntW(L"02. General", L"SkipIntro", 1, ini) != 0;
    wchar_t value[32];
    GetPrivateProfileStringW(cameraSection, L"FOVMultiplier", L"1.00", value, _countof(value), ini);
    wchar_t* end;
    const double scale = wcstod(value, &end);
    if (!*end && scale >= .5 && scale <= 2.)
    {
        fov = int(std::round(scale * 100));
    }
    else
    {
        Log("FOVMultiplier must be between 0.50 and 2.00. Using 1.00.");
    }
    Log("HUDAspect is %ls. UIAspect is %ls. SkipIntro is %d. FOVMultiplier is %.2f.",
        aspects[hud].label, aspects[ui].label, int(skipIntro), FovMultiplier());
}
