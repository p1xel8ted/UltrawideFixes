#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>

#include "Game.h"

static DWORD WINAPI Start(void* module)
{
    char path[MAX_PATH]{};
    if (GetModuleFileNameA(nullptr, path, MAX_PATH) >= MAX_PATH ||
        _stricmp(FileName(path), "LIVEALIVE-Win64-Shipping.exe")) return 0;
    if (!StartLog((HMODULE)module)) return 0;
    Log("LIVE A LIVE Ultrawide 0.1.0 " __DATE__ " " __TIME__);
    g_base = (BYTE*)GetModuleHandleA(nullptr);
    LogGameAndSystem();
    LogWhatIsLoaded();
    FindTargets(Targets.begin(), Targets.size());
    LogTargets(Targets.begin(), Targets.size());
    MH_STATUS status = MH_Initialize();
    if (status == MH_OK) InstallGameFeatures((HMODULE)module);
    else Log("MinHook failed: %s", MH_StatusToString(status));
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        HANDLE thread = CreateThread(nullptr, 0, Start, module, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}
