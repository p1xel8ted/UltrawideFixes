#pragma once
#include "../Native/NativeLog.h"
#include <atomic>

namespace MovementSettings
{
    static wchar_t path[MAX_PATH]{};
    // Zero percent is a valid choice with the toggle on.
    static std::atomic<int> setting{-1};

    inline bool Enabled()
    {
        return setting.load(std::memory_order_relaxed) >= 0;
    }

    inline int Percent()
    {
        const int value = setting.load(std::memory_order_relaxed);
        return value > 0 ? value : 0;
    }

    inline int ParsePercent(const wchar_t* text)
    {
        if (!*text) return -1;
        int value = 0;
        for (; *text; ++text)
        {
            if (*text < L'0' || *text > L'9') return -1;
            value = value * 10 + (*text - L'0');
            if (value > 100) return -1;
        }
        return value;
    }

    inline void Read()
    {
        wchar_t value[16]{}, amount[16]{};
        GetPrivateProfileStringW(L"Gameplay", L"WideWalkArea", L"0", value, _countof(value), path);
        const auto length = GetPrivateProfileStringW(L"Gameplay", L"WalkAreaPercent", L"100", amount, _countof(amount), path);
        const int percent = length < _countof(amount) - 1 ? ParsePercent(amount) : -1;
        const bool on = wcscmp(value, L"1") == 0;
        const bool valid = on || wcscmp(value, L"0") == 0;
        static int previous = -2;
        static bool wasValid = true;
        if (percent != previous || valid != wasValid || on != Enabled())
        {
            setting.store(on ? (percent < 0 ? 0 : percent) : -1, std::memory_order_relaxed);
            Log("Experimental: WideWalkArea=%d%s, WalkAreaPercent=%d%s", on,
                valid ? "" : " (invalid, using 16:9)", percent < 0 ? 0 : percent,
                percent < 0 ? " (invalid, using 16:9)" : "");
            previous = percent;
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
            Log("Could not locate Lion.Ultrawide.ini. WideWalkArea stays off.");
            return;
        }
        wcscpy_s(slash + 1, _countof(path) - (slash + 1 - path), name);
        Log("Lion.Ultrawide.ini [Gameplay]: F7 toggles WideWalkArea. Both walk settings are experimental.");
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

        if (WritePrivateProfileStringW(L"Gameplay", L"WideWalkArea", Enabled() ? L"0" : L"1", path))
            Read();
        else
            Log("F7: could not save WideWalkArea (error %lu). Setting unchanged.", GetLastError());
    }
}
