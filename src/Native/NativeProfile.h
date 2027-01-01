#pragma once
#include <windows.h>
#include <cwchar>

namespace NativeProfile
{
    // Use the same sibling INI as the F5 settings panel.
    inline bool pathFor(HMODULE module, wchar_t (&path)[MAX_PATH])
    {
        DWORD n = GetModuleFileNameW(module, path, MAX_PATH);
        if (n <= 4 || n >= MAX_PATH || path[n - 4] != L'.') return false;
        return wcscpy_s(path + n - 4, 5, L".ini") == 0;
    }
}
