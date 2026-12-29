#include "../../MVCI/minhook/include/MinHook.h"
#include "../NativeFix.h"

static_assert(sizeof(void*) * 8 == EXPECT_BITS, "Wrong host architecture");

int main(int argc, char** argv)
{
    if (argc != 3 || GetModuleHandleA(argv[1])) return 1;
    if (strcmp(argv[2], "unloaded") != 0)
    {
        char folder[MAX_PATH] = {};
        bool systemCopy = strcmp(argv[2], "system") == 0;
        DWORD length = systemCopy ? GetSystemDirectoryA(folder, MAX_PATH) : GetCurrentDirectoryA(MAX_PATH, folder);
        if (!length || length >= MAX_PATH) return 2;
        if (strcmp(argv[2], "other") == 0) strcat_s(folder, "\\other");

        char path[MAX_PATH] = {};
        sprintf_s(path, "%s\\%s", folder, argv[1]);
        if (systemCopy && GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND)
            return 10;
        HMODULE module = LoadLibraryExA(path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module) return 3;
        char actual[MAX_PATH] = {};
        if (!GetModuleFileNameA(module, actual, MAX_PATH) || _stricmp(path, actual)) return 4;
    }

    HMODULE fix = LoadLibraryW(L"Empty.asi");
    if (!fix || !StartLog(fix) || !g_sessionLog) return 5;
    Log("Window opened");
    LogWhatIsLoaded();
}
