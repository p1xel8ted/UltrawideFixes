#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>

static NativeDisplay::MonitorTimer monitor;

#include "Game.h"

static DWORD WINAPI Start(void* module)
{
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, _countof(path));
    if (!length || length >= _countof(path)) return 0;
    const wchar_t* name = wcsrchr(path, L'\\');
    if (!name || _wcsicmp(name + 1, L"ZingangGame-Win64-Shipping.exe")) return 0;
    if (!StartLog((HMODULE)module)) return 0;
#ifdef PROBE
    Log("F.I.S.T. Ultrawide 0.1.0 Debug " __DATE__ " " __TIME__);
#else
    Log("F.I.S.T. Ultrawide 0.1.0 Release " __DATE__ " " __TIME__);
#endif
    g_base = (BYTE*)GetModuleHandleA(nullptr);
    LogGameAndSystem();
    LogWhatIsLoaded();
    monitor.start((HMODULE)module, L"UnrealWindow", Log);
    FindTargets(Targets.begin(), Targets.size());
    LogTargets(Targets.begin(), Targets.size());
    MH_STATUS status = MH_Initialize();
    if (status == MH_OK) InstallGameFeatures((HMODULE)module);
    else Log("MinHook failed: %s", MH_StatusToString(status));
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && !reserved) monitor.stop();
    if (reason == DLL_PROCESS_ATTACH)
    {
        HANDLE thread = CreateThread(nullptr, 0, Start, module, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}
