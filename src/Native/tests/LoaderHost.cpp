#include "../../MVCI/minhook/include/MinHook.h"
#include "../NativeFix.h"
#include "WaitForHashes.h"

static_assert(sizeof(void*) * 8 == EXPECT_BITS, "Wrong host architecture");

static int LoadFixture(const char* name, const char* mode)
{
    if (GetModuleHandleA(name)) return 1;
    if (strcmp(mode, "unloaded") != 0)
    {
        char folder[MAX_PATH] = {};
        bool systemCopy = strcmp(mode, "system") == 0;
        DWORD length = systemCopy ? GetSystemDirectoryA(folder, MAX_PATH) : GetCurrentDirectoryA(MAX_PATH, folder);
        if (!length || length >= MAX_PATH) return 2;
        if (strcmp(mode, "other") == 0) strcat_s(folder, "\\other");

        char path[MAX_PATH] = {};
        sprintf_s(path, "%s\\%s", folder, name);
        if (systemCopy && GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND)
            return 10;
        HMODULE module = LoadLibraryExA(path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module) return 3;
        char actual[MAX_PATH] = {};
        if (!GetModuleFileNameA(module, actual, MAX_PATH) || _stricmp(path, actual)) return 4;
    }

    return 0;
}

int main(int argc, char** argv)
{
    if (argc < 3) return 1;
    int result = LoadFixture(argv[1], argv[2]);
    if (result) return result;
    for (int i = 3; i < argc; ++i)
    {
        result = LoadFixture(argv[i], "adjacent");
        if (result) return result;
    }

    if (!strcmp(argv[2], "adjacent") && !LoadLibraryW(L"Other.asi")) return 9;
    HMODULE fix = LoadLibraryW(L"Empty.asi");
    if (!fix || !StartLog(fix) || !g_sessionLog) return 5;
    if (!strcmp(argv[2], "graphics-mods"))
    {
        for (int i = 0; i < 5000 && NativeGraphicsMods::snapshots < 1; ++i) Sleep(1);
        if (NativeGraphicsMods::snapshots != 1 || !LoadLibraryW(L"Late.addon")) return 12;
        for (int i = 0; i < 5000 && NativeGraphicsMods::snapshots < 2; ++i) Sleep(1);
        if (NativeGraphicsMods::snapshots != 2 || !LoadLibraryW(L"GameOverlayRenderer64.dll")) return 13;
        for (int i = 0; i < 10000 && NativeGraphicsMods::snapshots < 3; ++i) Sleep(1);
        if (NativeGraphicsMods::snapshots != 3) return 14;
    }
    if (!WaitForHashes()) return 6;
    Log("Window opened");
    LogWhatIsLoaded();
    wchar_t missing[MAX_PATH];
    if (!GetFullPathNameW(L"Missing.dll", MAX_PATH, missing, nullptr)) return 7;
    NativeFileHashes::Queue(missing);
    if (!GetFullPathNameW(L"\u65e5\u672c.dll", MAX_PATH, missing, nullptr)) return 11;
    NativeFileHashes::Queue(missing);
    if (!WaitForHashes()) return 8;
    LogGraphicsLibraries(); // A second callback must not duplicate the snapshot.
}
