#pragma once
#include <commctrl.h>
#include <cwchar>
#include "Framing.h"
#pragma comment(lib, "comctl32.lib")

namespace Controls
{
    static wchar_t ini[MAX_PATH];
    static constexpr auto display = L"01. Display";
    static constexpr auto camera = L"02. Camera";
    static constexpr const wchar_t* values[] = { L"Auto", L"16:9", L"21:9", L"32:9" };
    static int hud = 1, menu = 1, fov = 100;
    static bool removeFringe = true, removeVignette = true;
    static unsigned ctrl;
    static bool held[256];

    static int ReadChoice(const wchar_t* key)
    {
        wchar_t text[32]{};
        GetPrivateProfileStringW(display, key, values[1], text, _countof(text), ini);
        for (int i = 1; i <= 3; ++i)
        {
            if (!_wcsicmp(text, values[i])) return i;
        }
        return 0;
    }

    static void Read(bool force = false)
    {
        static ULONGLONG next;
        if (!force && GetTickCount64() < next) return;
        next = GetTickCount64() + 500;
        const bool fringe = GetPrivateProfileIntW(L"Post-Processing", L"DisableChromaticAberration", 1, ini) != 0;
        const bool vignette = GetPrivateProfileIntW(L"Post-Processing", L"DisableVignette", 1, ini) != 0;
        if (force || fringe != removeFringe || vignette != removeVignette)
        {
            removeFringe = fringe;
            removeVignette = vignette;
            Log("DisableChromaticAberration=%d, DisableVignette=%d.", fringe, vignette);
        }
        wchar_t text[32]{}, *end{};
        GetPrivateProfileStringW(camera, L"FOVMultiplier", L"1.00", text, _countof(text), ini);
        const double multiplier = wcstod(text, &end);
        const int percent = !*end && multiplier >= .5 && multiplier <= 2. ? int(multiplier * 100 + .5) : 100;
        const int h = ReadChoice(L"HUDAspect"), m = ReadChoice(L"UIAspect");
        if (force || hud != h || menu != m || percent != fov)
        {
            hud = h;
            menu = m;
            fov = percent;
            Log("HUD %ls, title menu %ls, gameplay FOV %d%%.", values[hud], values[menu], fov);
        }
    }

    static void ResetKeys()
    {
        ctrl = 0;
        ZeroMemory(held, sizeof(held));
    }

    static bool HandleKey(WPARAM key, LPARAM flags, bool down, int width, int height, bool extraModifier)
    {
        if (key >= _countof(held)) return false;
        if (key == VK_CONTROL)
        {
            const unsigned side = flags & (1 << 24) ? 2 : 1;
            if (down) ctrl |= side;
            else ctrl &= ~side;
            return false;
        }
        if (!down || (flags & (1 << 30)))
        {
            const bool consumed = held[key];
            if (!down) held[key] = false;
            return consumed;
        }
        held[key] = false;
        if (!ctrl || extraModifier) return false;

        const bool plus = key == VK_OEM_PLUS || key == VK_ADD;
        const bool minus = key == VK_OEM_MINUS || key == VK_SUBTRACT;
        const bool reset = key == '0' || key == VK_NUMPAD0 ||
            (key == VK_INSERT && ((flags >> 16) & 0x1ff) == 0x52);
        if (key != 'H' && key != 'I' && !plus && !minus && !reset) return false;
        Read();
        BOOL saved;
        if (plus || minus || reset)
        {
            const int value = reset ? 100 : max(50, min(200, fov + (plus ? 5 : -5)));
            wchar_t text[16];
            swprintf_s(text, L"%d.%02d", value / 100, value % 100);
            saved = WritePrivateProfileStringW(camera, L"FOVMultiplier", text, ini);
        }
        else
        {
            // U is Fire in FIST.
            const bool title = key == 'I';
            const int choice = Framing::Next(width, height, title ? menu : hud);
            saved = WritePrivateProfileStringW(display, title ? L"UIAspect" : L"HUDAspect", values[choice], ini);
        }
        if (!saved) Log("Saving the shortcut setting failed with Windows error %lu.", GetLastError());
        Read(true);
        held[key] = true;
        return true;
    }

    static LRESULT CALLBACK Keys(HWND window, UINT message, WPARAM key, LPARAM flags, UINT_PTR id, DWORD_PTR)
    {
        if (message == WM_KILLFOCUS || (message == WM_ACTIVATEAPP && !key) || message == WM_NCDESTROY)
        {
            ResetKeys();
            if (message == WM_NCDESTROY) RemoveWindowSubclass(window, Keys, id);
        }
        RECT client{};
        if ((message == WM_KEYUP || message == WM_KEYDOWN) && GetFocus() == window &&
            GetActiveWindow() == window && !IsIconic(window) && GetClientRect(window, &client) &&
            HandleKey(key, flags, message == WM_KEYDOWN, client.right, client.bottom,
                ((GetKeyState(VK_MENU) | GetKeyState(VK_SHIFT) |
                 GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) != 0)) return 0;
        return DefSubclassProc(window, message, key, flags);
    }

    static HWND Window()
    {
        static HWND window;
        if (!NativeDisplay::gameWindow(window, L"UnrealWindow"))
        {
            window = GetActiveWindow();
            if (!NativeDisplay::gameWindow(window, L"UnrealWindow"))
                window = NativeDisplay::findGameWindow(L"UnrealWindow");
            if (window && GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId())
            {
                if (SetWindowSubclass(window, Keys, 1, 0))
                    Log("Shortcuts ready. Ctrl+H HUD, Ctrl+I title, Ctrl+Plus/Minus/0 gameplay FOV.");
                else Log("Window keyboard callback failed with Windows error %lu.", GetLastError());
            }
            else if (window) window = nullptr;
        }
        return window;
    }
}
