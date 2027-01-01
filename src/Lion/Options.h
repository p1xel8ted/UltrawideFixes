#pragma once
#include "MovementSettings.h"

// The switches for the picture effects and the console. All three are on
// unless the file says otherwise.
namespace Options
{
    static bool noFringe = true, noVignette = true, console = true;

    inline bool Flag(const wchar_t* section, const wchar_t* key)
    {
        return GetPrivateProfileIntW(section, key, 1, MovementSettings::path) != 0;
    }

    inline void Read()
    {
        const bool fringe = Flag(L"Post-Processing", L"DisableChromaticAberration");
        const bool vignette = Flag(L"Post-Processing", L"DisableVignette");
        const bool usable = Flag(L"General", L"EnableConsole");
        static bool first = true;
        if (first || fringe != noFringe || vignette != noVignette)
            Log("DisableChromaticAberration=%d, DisableVignette=%d.", fringe, vignette);
        if (first || usable != console) Log("EnableConsole=%d.", usable);
        first = false;
        noFringe = fringe;
        noVignette = vignette;
        console = usable;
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
