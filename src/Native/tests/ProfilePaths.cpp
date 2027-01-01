// Run with ProfilePaths.py. Each read starts in a fresh process.
#include "../NativeProfile.h"
#include <cassert>
#include <cstdio>

int main(int argc, char** argv)
{
    if (argc == 2 && !strcmp(argv[1], "mega"))
    {
        assert(LoadLibraryW(L"MegaManZeroZX.Ultrawide.asi"));
        Sleep(1500);
        return 0;
    }
    wchar_t ini[MAX_PATH]{};
    assert(NativeProfile::pathFor(GetModuleHandleW(nullptr), ini));
    if (argc == 1)
        return WritePrivateProfileStringW(L"Display", L"NativeScale", L"1", ini) ? 0 : 1;

    assert(GetPrivateProfileIntW(L"Display", L"NativeScale", 0, ini) == 1);
    char path[MAX_PATH]{};
    DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
    assert(n > 4 && n < MAX_PATH);
    strcpy_s(path + n - 4, 5, ".ini");
    const UINT ansi = GetPrivateProfileIntA("Display", "NativeScale", 0, path);
    assert(ansi == (argv[1][0] == '1' ? 1u : 0u));
    printf("%zu-bit wide=1 ANSI=%u\n", sizeof(void*) * 8, ansi);
    if (argc == 3)
    {
        wcscpy_s(ini + wcslen(ini) - 4, 5, L".asi");
        assert(LoadLibraryW(ini));
        Sleep(1500);
    }
}
