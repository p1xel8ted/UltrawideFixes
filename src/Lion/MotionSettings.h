#pragma once
#include "MovementSettings.h"

namespace MotionSettings
{
    constexpr int Off = -1;
    constexpr int VSync = 1024;

    // The frame limit (0 for none), plus 1024 to ask for VSync.
    static std::atomic<int> request{Off};

    inline int Limit(int value) { return value & (VSync - 1); }

    inline int ParseRate(const wchar_t* text)
    {
        if (!_wcsicmp(text, L"Unlimited")) return 0;
        const size_t length = wcslen(text);
        if (!length || length > 3 || wcsspn(text, L"0123456789") != length) return -1;
        const int rate = _wtoi(text);
        return rate > 60 && rate <= 500 ? rate : -1;
    }

    inline int Choose(const wchar_t* smooth, const wchar_t* rate, const wchar_t* vsync)
    {
        const int limit = ParseRate(rate);
        if (wcscmp(smooth, L"1") || limit < 0 || (wcscmp(vsync, L"0") && wcscmp(vsync, L"1"))) return Off;
        return limit + (*vsync == L'1' ? VSync : 0);
    }

    inline void Read()
    {
        wchar_t smooth[16]{}, rate[16]{}, vsync[16]{};
        const auto* path = MovementSettings::path;
        GetPrivateProfileStringW(L"Experimental", L"VisualInterpolation", L"0", smooth, _countof(smooth), path);
        GetPrivateProfileStringW(L"Experimental", L"BattleFPS", L"Unlimited", rate, _countof(rate), path);
        GetPrivateProfileStringW(L"Experimental", L"BattleVSync", L"0", vsync, _countof(vsync), path);
        const int next = Choose(smooth, rate, vsync);
        static wchar_t seen[3][16];
        if (!wcscmp(seen[0], smooth) && !wcscmp(seen[1], rate) && !wcscmp(seen[2], vsync)) return;
        wcscpy_s(seen[0], smooth);
        wcscpy_s(seen[1], rate);
        wcscpy_s(seen[2], vsync);
        request.store(next, std::memory_order_relaxed);
        Log("Experimental: VisualInterpolation=%ls, BattleFPS=%ls, BattleVSync=%ls. %s", smooth, rate, vsync,
            next != Off ? "Motion smoothing is ready for local fights." :
            !wcscmp(smooth, L"0") ? "The game keeps its own frame pacing." :
            "Not a valid combination, so the game keeps its own frame pacing.");
    }

    inline void Poll()
    {
        if (!MovementSettings::path[0]) return;
        static ULONGLONG nextRead = 0;
        const auto now = GetTickCount64();
        if (now < nextRead) return;
        nextRead = now + 500;
        Read();
    }
}
