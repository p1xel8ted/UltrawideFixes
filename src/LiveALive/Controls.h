#pragma once

#include <cwchar>
#include <atomic>

// The game thread reads the INI. The renderer checks this for each view.
static std::atomic<bool> disableDepthOfField{false};

static wchar_t ini[MAX_PATH]{};
static constexpr wchar_t displaySection[] = L"01. Display";
static constexpr wchar_t cameraSection[] = L"03. Camera";
static constexpr wchar_t effectsSection[] = L"04. Post-Processing";
static constexpr const wchar_t* aspects[] = { L"Auto", L"16:9", L"21:9", L"32:9" };
static constexpr int units[] = { 0, 1920, 2520, 3840 };

struct Settings
{
    int hud = 1, ui = 1, fov = 100;
    bool removeFringe = true, removeVignette = true;

    static int ReadAspect(const wchar_t* key)
    {
        wchar_t text[32]{};
        GetPrivateProfileStringW(displaySection, key, L"16:9", text, _countof(text), ini);
        for (int i = 1; i < _countof(aspects); ++i)
        {
            if (!_wcsicmp(text, aspects[i])) return i;
        }
        return 0;
    }

    void Read(bool force = false)
    {
        static ULONGLONG next;
        if (!force && GetTickCount64() < next) return;
        next = GetTickCount64() + 500;
        wchar_t text[32]{}, *end{};
        GetPrivateProfileStringW(cameraSection, L"FOVMultiplier", L"1.00", text, _countof(text), ini);
        double value = wcstod(text, &end);
        int percent = !*end && value >= .5 && value <= 2 ? int(value * 100 + .5) : 100;
        int h = ReadAspect(L"HUDAspect"), u = ReadAspect(L"UIAspect");
        removeFringe = GetPrivateProfileIntW(effectsSection, L"DisableChromaticAberration", 1, ini) != 0;
        removeVignette = GetPrivateProfileIntW(effectsSection, L"DisableVignette", 1, ini) != 0;
        bool disabled = GetPrivateProfileIntW(cameraSection, L"DisableDepthOfField", 0, ini) == 1;
        if (force || disabled != disableDepthOfField.load())
        {
            disableDepthOfField.store(disabled);
            Log("Depth of field override: %s.", disabled ? "disabled" : "game default");
        }
        if (force || h != hud || u != ui || percent != fov)
        {
            hud = h;
            ui = u;
            fov = percent;
            Log("HUD %ls, UI %ls, gameplay FOV %d%%.", aspects[hud], aspects[ui], fov);
        }
    }

    static int Width(int choice, int span)
    {
        if (choice && units[choice] <= span) return units[choice];
        return span;
    }

    static int NextAspect(int choice, int span)
    {
        if (Width(choice, span) == span) choice = 0;
        for (int i = choice + 1; i < _countof(units); ++i)
        {
            if (units[i] < span) return i;
        }
        return 0;
    }
};
static Settings settings;
static int available = 1920;
static thread_local unsigned ctrl;
static thread_local bool shortcutHeld[256]{};

// Focus notifications are sent directly, outside the keyboard message queue.
static LRESULT CALLBACK FocusChanged(int code, WPARAM operation, LPARAM data)
{
    if (code == HC_ACTION)
    {
        const auto& msg = *reinterpret_cast<const CWPSTRUCT*>(data);
        if (msg.message == WM_KILLFOCUS || (msg.message == WM_ACTIVATEAPP && !msg.wParam))
        {
            ctrl = 0;
            ZeroMemory(shortcutHeld, sizeof(shortcutHeld));
        }
    }
    return CallNextHookEx(nullptr, code, operation, data);
}

static LRESULT CALLBACK Controls(int code, WPARAM operation, LPARAM data)
{
    if (code == HC_ACTION && operation == PM_REMOVE)
    {
        auto& msg = *reinterpret_cast<MSG*>(data);
        const WPARAM key = msg.wParam;
        const bool down = msg.message == WM_KEYDOWN;
        const bool up = msg.message == WM_KEYUP;
        if ((down || up) && key < _countof(shortcutHeld) && msg.hwnd &&
            msg.hwnd == GetFocus() && msg.hwnd == GetActiveWindow() && !IsIconic(msg.hwnd))
        {
            // Keep a remapped movement key out of the game for this entire press,
            // even if Ctrl is released before the repeating key.
            const bool repeat = down && (msg.lParam & (1L << 30));
            if (shortcutHeld[key] && (up || repeat))
            {
                if (up) shortcutHeld[key] = false;
                msg.message = WM_NULL;
                return CallNextHookEx(nullptr, code, operation, data);
            }
            if (down && !repeat) shortcutHeld[key] = false;
            if (key == VK_CONTROL)
            {
                unsigned side = msg.lParam & (1 << 24) ? 2 : 1;
                if (down) { ctrl |= side; }
                else { ctrl &= ~side; }
            }
            const bool plus = key == VK_OEM_PLUS || key == VK_ADD;
            const bool minus = key == VK_OEM_MINUS || key == VK_SUBTRACT;
            const bool reset = key == '0' || key == VK_NUMPAD0 ||
                (key == VK_INSERT && ((msg.lParam >> 16) & 0x1ff) == 0x52);
            if (down && ctrl && !repeat &&
                !(GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000) &&
                !(GetKeyState(VK_LWIN) & 0x8000) && !(GetKeyState(VK_RWIN) & 0x8000) &&
                (key == 'U' || key == 'I' || key == 'O' || plus || minus || reset))
            {
                settings.Read();
                BOOL saved;
                if (key == 'O')
                {
                    saved = WritePrivateProfileStringW(cameraSection, L"DisableDepthOfField",
                        disableDepthOfField.load() ? L"0" : L"1", ini);
                }
                else if (plus || minus || reset)
                {
                    int value = reset ? 100 : max(50, min(200, settings.fov + (plus ? 5 : -5)));
                    wchar_t text[16];
                    swprintf_s(text, L"%d.%02d", value / 100, value % 100);
                    saved = WritePrivateProfileStringW(cameraSection, L"FOVMultiplier", text, ini);
                }
                else
                {
                    const int index = Settings::NextAspect(key == 'U' ? settings.hud : settings.ui, available);
                    saved = WritePrivateProfileStringW(displaySection, key == 'U' ? L"HUDAspect" : L"UIAspect", aspects[index], ini);
                }
                if (!saved) { Log("Could not save setting (Windows error %lu).", GetLastError()); }
                settings.Read(true);
                shortcutHeld[key] = true;
                msg.message = WM_NULL;
            }
        }
    }
    return CallNextHookEx(nullptr, code, operation, data);
}
