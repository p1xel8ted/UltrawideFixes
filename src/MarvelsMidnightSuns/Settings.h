#pragma once
#include <atomic>
#include <cwchar>

static wchar_t ini[MAX_PATH];
static constexpr wchar_t displaySection[] = L"01. Display";
static constexpr wchar_t generalSection[] = L"02. General";
static constexpr wchar_t cameraSection[] = L"03. Camera";
static constexpr wchar_t effectsSection[] = L"04. Post-Processing";
static constexpr const wchar_t* aspects[] = { L"Auto", L"16:9", L"21:9", L"32:9" };
static constexpr float shapes[] = { 0, 16 / 9.f, 21 / 9.f, 32 / 9.f };

// The size the game last drew its picture at. Menus are laid out on a second thread while loading.
static std::atomic<int> screenWidth, screenHeight;
static std::atomic<bool> lensInstalled;

struct Settings
{
    std::atomic<int> hud, ui, fov{100};
    std::atomic<bool> bars{true}, skip{true};
    std::atomic<bool> disableFringe{true}, disableVignette{true};
    bool enableConsole = true;  // Only read at startup.

    static int ReadAspect(const wchar_t* key)
    {
        wchar_t text[32]{};
        GetPrivateProfileStringW(displaySection, key, L"Auto", text, _countof(text), ini);
        for (int i = 1; i < _countof(aspects); ++i)
        {
            if (!_wcsicmp(text, aspects[i])) return i;
        }
        return 0;
    }

    // Called from the game's thread only.
    void Read(bool force = false)
    {
        static ULONGLONG next;
        if (!force && GetTickCount64() < next) return;
        const bool first = !next;
        next = GetTickCount64() + 500;
        wchar_t text[32]{}, *end{};
        GetPrivateProfileStringW(cameraSection, L"FOVMultiplier", L"1.00", text, _countof(text), ini);
        const double value = wcstod(text, &end);
        const int percent = end != text && !*end && value >= .5 && value <= 2 ? int(value * 100 + .5) : 100;
        const int h = ReadAspect(L"HUDAspect"), u = ReadAspect(L"UIAspect");
        const bool remove = GetPrivateProfileIntW(displaySection, L"RemoveCutsceneBars", 1, ini) != 0;
        const bool intro = GetPrivateProfileIntW(generalSection, L"SkipIntro", 1, ini) != 0;
        if (first) enableConsole = GetPrivateProfileIntW(generalSection, L"EnableConsole", 1, ini) != 0;
        const bool noFringe = GetPrivateProfileIntW(effectsSection, L"DisableChromaticAberration", 1, ini) != 0;
        const bool noVignette = GetPrivateProfileIntW(effectsSection, L"DisableVignette", 1, ini) != 0;
        if (!first && h == hud && u == ui && percent == fov && remove == bars && intro == skip &&
            noFringe == disableFringe && noVignette == disableVignette) return;
        hud = h;
        ui = u;
        fov = percent;
        bars = remove;
        skip = intro;
        disableFringe = noFringe;
        disableVignette = noVignette;
        Log("Settings: HUD %ls, menus %ls, gameplay view %d%%, cutscene bars %s, intro skip %s.", aspects[h], aspects[u], percent,
            remove ? "removed" : "kept", intro ? "on" : "off");
    }

    // Auto centres menus at 32:9 and wider. HUD Auto always uses the full window.
    static float InsetForChoice(bool menu, int choice, int width, int height)
    {
        if (width <= 0 || height <= 0) return 0;
        if (!choice && menu && width * 9 >= height * 32) choice = 1;
        const float space = (width - height * shapes[choice]) * .5f;
        return choice && space > 1 ? space : 0;
    }

    float Inset(bool menu) const
    {
        return InsetForChoice(menu, menu ? ui : hud, screenWidth, screenHeight);
    }
};
static Settings settings;

// Left Ctrl zooms the Abbey view and steps through filters. Right Ctrl is free.
static thread_local bool rightCtrl, held[256];

static LRESULT CALLBACK FocusChanged(int code, WPARAM operation, LPARAM data)
{
    if (code == HC_ACTION)
    {
        const auto& msg = *reinterpret_cast<const CWPSTRUCT*>(data);
        if (msg.message == WM_KILLFOCUS || (msg.message == WM_ACTIVATEAPP && !msg.wParam))
        {
            rightCtrl = false;
            ZeroMemory(held, sizeof(held));
        }
    }
    return CallNextHookEx(nullptr, code, operation, data);
}

static int NextAspect(bool menu, int index, int width, int height)
{
    const float automatic = Settings::InsetForChoice(menu, 0, width, height);
    const float current = Settings::InsetForChoice(menu, index, width, height);
    // After a resize a saved width may now look like Auto. Start from there.
    if (current == automatic) index = 0;
    for (int i = index + 1; i < _countof(shapes); ++i)
    {
        if (height * shapes[i] > width) break;
        if (Settings::InsetForChoice(menu, i, width, height) != automatic) return i;
    }
    return 0;
}

static LRESULT CALLBACK Shortcuts(int code, WPARAM operation, LPARAM data)
{
    if (code != HC_ACTION || operation != PM_REMOVE) return CallNextHookEx(nullptr, code, operation, data);
    MSG& msg = *reinterpret_cast<MSG*>(data);
    const WPARAM key = msg.wParam;
    const bool down = msg.message == WM_KEYDOWN, up = msg.message == WM_KEYUP;
    if ((!down && !up) || key >= _countof(held) || !msg.hwnd || msg.hwnd != GetFocus())
        return CallNextHookEx(nullptr, code, operation, data);

    const bool repeat = down && (msg.lParam & (1L << 30));
    if (held[key] && (up || repeat))
    {
        // The game never saw this key go down, so it must not see it repeat or come up.
        if (up) held[key] = false;
        msg.message = WM_NULL;
        return CallNextHookEx(nullptr, code, operation, data);
    }
    if (key == VK_CONTROL && (msg.lParam & (1 << 24))) rightCtrl = down;
    if (!down || repeat || !rightCtrl || (GetKeyState(VK_MENU) & 0x8000) || (GetKeyState(VK_SHIFT) & 0x8000))
        return CallNextHookEx(nullptr, code, operation, data);

    const bool plus = key == VK_OEM_PLUS || key == VK_ADD, minus = key == VK_OEM_MINUS || key == VK_SUBTRACT;
    // With Num Lock off the keypad's 0 arrives as Insert without the extended bit.
    const bool reset = key == '0' || key == VK_NUMPAD0 || (key == VK_INSERT && !(msg.lParam & (1 << 24)));
    const bool effect = (key == 'J' || key == 'K') && lensInstalled;
    if (key != 'U' && key != 'I' && !effect && !plus && !minus && !reset) return CallNextHookEx(nullptr, code, operation, data);

    settings.Read(true);
    BOOL saved;
    if (key == 'U' || key == 'I')
    {
        const bool menu = key == 'I';
        const int next = NextAspect(menu, menu ? settings.ui : settings.hud, screenWidth, screenHeight);
        saved = WritePrivateProfileStringW(displaySection, menu ? L"UIAspect" : L"HUDAspect", aspects[next], ini);
    }
    else if (effect)
    {
        const bool fringe = key == 'J';
        const bool disabled = fringe ? settings.disableFringe.load() : settings.disableVignette.load();
        saved = WritePrivateProfileStringW(effectsSection, fringe ? L"DisableChromaticAberration" : L"DisableVignette",
            disabled ? L"0" : L"1", ini);
    }
    else
    {
        const int value = reset ? 100 : min(200, max(50, settings.fov + (plus ? 5 : -5)));
        wchar_t text[16];
        swprintf_s(text, L"%d.%02d", value / 100, value % 100);
        saved = WritePrivateProfileStringW(cameraSection, L"FOVMultiplier", text, ini);
    }
    if (!saved) Log("Could not save the setting (Windows error %lu).", GetLastError());
    settings.Read(true);
    held[key] = true;
    msg.message = WM_NULL;
    return CallNextHookEx(nullptr, code, operation, data);
}

// The hooks have to sit on the thread that owns the game's window.
static void StartShortcuts()
{
    static bool started;
    if (started || !GetActiveWindow()) return;
    started = true;
    const bool focus = SetWindowsHookExW(WH_CALLWNDPROC, FocusChanged, nullptr, GetCurrentThreadId()) != nullptr;
    const bool keys = SetWindowsHookExW(WH_GETMESSAGE, Shortcuts, nullptr, GetCurrentThreadId()) != nullptr;
    Log("Right Ctrl shortcuts (U, I, J, K, plus, minus, 0): %s.", focus && keys ? "ready" : "could not be added");
}
