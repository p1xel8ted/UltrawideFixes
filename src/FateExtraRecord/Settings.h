#pragma once
#include <atomic>
#include <cmath>
#include <cwchar>

static wchar_t ini[MAX_PATH];
static constexpr wchar_t displaySection[] = L"01. Display";
static constexpr wchar_t generalSection[] = L"02. General";
static constexpr wchar_t cameraSection[] = L"03. Camera";
static constexpr wchar_t effectsSection[] = L"04. Post-Processing";
static constexpr const wchar_t* aspects[] = { L"Auto", L"16:9", L"21:9", L"32:9" };
static constexpr float shapes[] = { 0, 16 / 9.f, 21 / 9.f, 32 / 9.f };

// The size the game last drew its picture at.
static std::atomic<int> screenWidth, screenHeight;

struct Settings
{
    std::atomic<int> hud{1}, ui{1}, fov{100};
    std::atomic<bool> disableFringe{true}, disableVignette{true};
    bool enableConsole = true;      // only read at startup

    static int ReadAspect(const wchar_t* key)
    {
        wchar_t text[32]{};
        GetPrivateProfileStringW(displaySection, key, L"16:9", text, _countof(text), ini);
        for (int i = 0; i < _countof(aspects); ++i)
        {
            if (!_wcsicmp(text, aspects[i])) return i;
        }
        return 1;
    }

    static bool ReadSwitch(const wchar_t* section, const wchar_t* key)
    {
        return GetPrivateProfileIntW(section, key, 1, ini) != 0;
    }

    static int ReadPercent()
    {
        wchar_t text[32]{}, *end{};
        GetPrivateProfileStringW(cameraSection, L"FOVMultiplier", L"1.00", text, _countof(text), ini);
        const double value = wcstod(text, &end);
        return end != text && !*end && value >= .5 && value <= 2 ? int(value * 100 + .5) : 100;
    }

    // Called from the game's own thread, at most twice a second.
    void Read(bool first = false)
    {
        static ULONGLONG next;
        if (!first && GetTickCount64() < next) return;
        next = GetTickCount64() + 500;
        if (first)
        {
            enableConsole = ReadSwitch(generalSection, L"EnableConsole");
            Log("Settings: Unreal console %s.", enableConsole ? "on" : "off");
        }
        const int h = ReadAspect(L"HUDAspect"), u = ReadAspect(L"UIAspect"), percent = ReadPercent();
        const bool noFringe = ReadSwitch(effectsSection, L"DisableChromaticAberration");
        const bool noVignette = ReadSwitch(effectsSection, L"DisableVignette");
        if (!first && h == hud && u == ui && percent == fov && noFringe == disableFringe && noVignette == disableVignette) return;
        hud = h;
        ui = u;
        fov = percent;
        disableFringe = noFringe;
        disableVignette = noVignette;
        Log("Settings: HUD %ls, menus %ls, gameplay view %d%%, chromatic aberration %s, vignette %s.",
            aspects[h], aspects[u], percent, noFringe ? "removed" : "kept", noVignette ? "removed" : "kept");
    }

    // Space to leave at each side of the screen, in pixels.
    float Inset(bool menu) const
    {
        const int choice = menu ? ui : hud, width = screenWidth, height = screenHeight;
        if (!choice || width <= 0 || height <= 0) return 0;
        const float space = (width - height * shapes[choice]) * .5f;
        return space > 1 ? space : 0;
    }
};
static Settings settings;
