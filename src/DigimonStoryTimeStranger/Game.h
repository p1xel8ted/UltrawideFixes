#pragma once

static wchar_t ini[MAX_PATH];
static constexpr float standard = 16.f / 9;
static std::atomic<float> hud{standard}, ui{standard};
static std::atomic<int> fov{100}, limit{0};
static std::atomic<bool> removeFringe{true}, removeCorners{true};
static std::atomic<int> clientWidth{0}, clientHeight{0};

static bool ParseAspect(const wchar_t* text, float& result)
{
    if (!_wcsicmp(text, L"Auto")) { result = 0; return true; }
    wchar_t* end;
    const double width = wcstod(text, &end);
    if (*end != L':' || !(width >= .001 && width <= 999999)) { return false; }
    const double height = wcstod(end + 1, &end);
    if (*end || !(height >= .001 && height <= 999999)) { return false; }
    result = float(width / height);
    return true;
}
static constexpr wchar_t displaySection[] = L"01. Display";
static constexpr wchar_t cameraSection[] = L"02. Camera";
static constexpr wchar_t effectSection[] = L"03. Post-Processing";

static float FovMultiplier() { return fov.load() * .01f; }

// The game's renderer. Its picture size changes before the interface is laid out again.
static BYTE** renderer;
static void ReadSize()
{
    const BYTE* game = renderer ? *renderer : nullptr;
    const BYTE* target = game ? *reinterpret_cast<BYTE* const*>(game + 0x19840) : nullptr;
    if (!target) { return; }
    const int w = *reinterpret_cast<const int*>(target + 4), h = *reinterpret_cast<const int*>(target + 8);
    if (w <= 0 || h <= 0 || (w == clientWidth && h == clientHeight)) { return; }
    Log("Picture size changed from %dx%d to %dx%d (%.3f:1).", clientWidth.load(), clientHeight.load(), w, h,
        float(w) / h);
    clientWidth = w;
    clientHeight = h;
}

static float ScreenAspect()
{
    const int height = clientHeight.load();
    return height > 0 ? float(clientWidth.load()) / height : 16.f/9;
}

// The chosen width, or the whole picture when the choice is Auto or no longer fits.
static float EffectiveAspect(float choice)
{
    const float screen = ScreenAspect();
    return choice && choice < screen ? choice : screen;
}

// Interface units are 1000 pixels at 1080p, so the picture is 1.08 tall and 1.92 wide at 16:9.
// This is how far the chosen width reaches past the 16:9 edge on each side.
static float ExtraWidth(bool isHud)
{
    return std::max(0.f, EffectiveAspect(isHud ? hud : ui) * .54f - .96f);
}

static float ReadAspect(const wchar_t* key, float current)
{
    wchar_t value[64];
    if (!GetPrivateProfileStringW(displaySection, key, L"", value, _countof(value), ini)) { return current; }
    if (!ParseAspect(value, current)) { Log("Invalid %ls. Keeping the previous width.", key); }
    return current;
}

static double ReadNumber(const wchar_t* section, const wchar_t* key, double low, double high, double current)
{
    wchar_t value[32];
    if (!GetPrivateProfileStringW(section, key, L"", value, _countof(value), ini)) { return current; }
    wchar_t* end;
    const double number = wcstod(value, &end);
    if (end != value && !*end && number >= low && number <= high) { return number; }
    Log("%ls must be between %g and %g. Keeping %g.", key, low, high, current);
    return current;
}

static FILETIME settingsWrite;
static void ReadView(bool startup)
{
    const float h = ReadAspect(L"HUDAspect", hud);
    const float u = ReadAspect(L"UIAspect", ui);
    const double requested = ReadNumber(displaySection, L"FPSLimit", -2, 1000, limit);
    const int frames = requested == std::floor(requested) ? int(requested) : limit.load();
    const int percent = int(std::lround(ReadNumber(cameraSection, L"FOVMultiplier", .5, 2, fov * .01) * 100));
    const bool noFringe = ReadNumber(effectSection, L"DisableChromaticAberration", 0, 1, removeFringe) != 0;
    const bool noCorners = ReadNumber(effectSection, L"DisableVignette", 0, 1, removeCorners) != 0;
    if (!startup && hud == h && ui == u && fov == percent && limit == frames && removeFringe == noFringe &&
        removeCorners == noCorners)
    {
        return;
    }
    hud = h;
    ui = u;
    fov = percent;
    limit = frames;
    removeFringe = noFringe;
    removeCorners = noCorners;
    Log("Settings %s: HUD width %.5g, menu width %.5g (0 means Auto), frame limit %d%s, gameplay view multiplier %.2f, "
        "coloured outlines %s, dark corners %s.",
        startup ? "at startup" : "changed", h, u, frames,
        frames ? "" : " (no cap)", FovMultiplier(), noFringe ? "removed" : "left on",
        noCorners ? "removed" : "left on");
}

// Called from the game's own frame. Keeps the last good values while an editor replaces the file.
static bool PollSettings()
{
    static ULONGLONG next;
    const ULONGLONG now = GetTickCount64();
    if (!*ini || now < next) { return false; }
    next = now + 500;
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(ini, GetFileExInfoStandard, &data) ||
        !CompareFileTime(&settingsWrite, &data.ftLastWriteTime))
    {
        return false;
    }
    settingsWrite = data.ftLastWriteTime;
    ReadView(false);
    return true;
}

static void ReadSettings(HMODULE module)
{
    const DWORD size = GetModuleFileNameW(module, ini, _countof(ini));
    if (size <= 4 || size >= _countof(ini))
    {
        *ini = 0;
        Log("Could not locate the INI. Using 16:9 for the HUD and menus, no frame cap and the game's own view.");
        return;
    }
    wcscpy_s(ini + size - 4, 5, L".ini");
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (GetFileAttributesExW(ini, GetFileExInfoStandard, &data)) { settingsWrite = data.ftLastWriteTime; }
    else { Log("No INI beside the fix. Using the built-in defaults."); }
    ReadView(true);
}
