#pragma once
#include "../Native/NativeLog.h"
#include <atomic>

namespace MovementSettings
{
    // Init runs before the view callback. Only Poll changes the setting afterwards.
    static wchar_t path[MAX_PATH]{};
    static std::atomic<bool> enabled{false};

    inline bool Enabled()
    {
        return enabled.load(std::memory_order_relaxed);
    }

    inline void Read()
    {
        wchar_t value[16]{};
        GetPrivateProfileStringW(L"Gameplay", L"FullScreenMovement", L"", value, _countof(value), path);
        const bool on = wcscmp(value, L"1") == 0;
        const bool valid = on || wcscmp(value, L"0") == 0;
        static bool first = true;
        static bool wasValid = false;
        if (first || valid != wasValid || on != Enabled())
        {
            enabled.store(on, std::memory_order_relaxed);
            Log("Fighter Movement Bounds: FullScreenMovement=%d%s", on,
                valid ? "" : " (missing or invalid, using 16:9)");
            first = false;
            wasValid = valid;
        }
    }

    inline void Init(HMODULE module)
    {
        constexpr wchar_t name[] = L"Lion.Ultrawide.ini";
        const DWORD length = GetModuleFileNameW(module, path, _countof(path));
        wchar_t* slash = length && length < _countof(path) ? wcsrchr(path, L'\\') : nullptr;
        if (!slash || slash + 1 - path + _countof(name) > _countof(path))
        {
            path[0] = 0;
            Log("Could not locate Lion.Ultrawide.ini. Fighter Movement Bounds stays at 16:9.");
            return;
        }
        wcscpy_s(slash + 1, _countof(path) - (slash + 1 - path), name);
        Log("Lion.Ultrawide.ini [Gameplay]: F7 toggles Fighter Movement Bounds.");
        Read();
    }

    inline void Poll(HWND window)
    {
        if (!path[0]) return;
        static ULONGLONG nextRead = 0;
        const auto now = GetTickCount64();
        if (now >= nextRead)
        {
            nextRead = now + 500;
            Read();
        }

        // Require a release in the focused window, including after an Alt+Tab.
        static bool armed = false;
        if (!window || GetForegroundWindow() != window || IsIconic(window))
        {
            armed = false;
            return;
        }
        if (GetAsyncKeyState(VK_F7) >= 0)
        {
            armed = true;
            return;
        }
        if (!armed) return;
        armed = false;
        if (GetAsyncKeyState(VK_CONTROL) < 0 || GetAsyncKeyState(VK_SHIFT) < 0 ||
            GetAsyncKeyState(VK_MENU) < 0 || GetAsyncKeyState(VK_LWIN) < 0 ||
            GetAsyncKeyState(VK_RWIN) < 0) return;

        if (WritePrivateProfileStringW(L"Gameplay", L"FullScreenMovement", Enabled() ? L"0" : L"1", path))
            Read();
        else
            Log("F7: could not save FullScreenMovement (error %lu). Setting unchanged.", GetLastError());
    }
}
