#pragma once
#include <windows.h>
#include <cstring>

// The small MVCI.exe in the game's top folder only starts this one.
static bool IsMVCIHost()
{
    char exe[MAX_PATH];
    DWORD length = GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    return strstr(exe, "\\Binaries\\Win64\\") && _stricmp(strrchr(exe, '\\') + 1, "MVCI.exe") == 0;
}
