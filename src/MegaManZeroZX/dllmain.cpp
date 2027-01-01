#include <windows.h>
#include <cmath>
#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>
#include <NativeProfile.h>
#include "Game.h"

#define FIX_VERSION "0.1.0"
#ifdef PROBE
#define FIX_BUILD "test build of " __DATE__
#else
#define FIX_BUILD "release build of " __DATE__
#endif

// Logs the window as it changes and picks up the shortcut and changes to the ini.
static DWORD WINAPI Watch(void*)
{
    LogGameAndSystem();
    NativeDisplay::WindowMonitor monitor;
    HWND window = nullptr;
    SIZE size = {};
    for (int turn = 0;; turn++)
    {
        CheckViewKey();
        if (turn % 10 == 0)
        {
            CheckIni();
            if (window == nullptr || !IsWindow(window))
            {
                window = NativeDisplay::findGameWindow(nullptr);
                if (window != nullptr)
                {
                    LogWhatIsLoaded();
                    Log("MMZXC Integer Scaling mod: %s", GetModuleHandleA("MMZXC Integer Scaling.dll") != nullptr ? "loaded" : "not loaded");
                    Log("Windows says the main monitor is %dx%d to this game", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
                }
            }
            monitor.report(window, Log);
            RECT client = {};
            if (window != nullptr && !IsIconic(window) && GetClientRect(window, &client) && (client.right != size.cx || client.bottom != size.cy))
            {
                Log("Game window: %ldx%ld to %ldx%ld", size.cx, size.cy, client.right, client.bottom);
                size = { client.right, client.bottom };
            }
        }
        Sleep(30);
    }
}

static void Install(HMODULE module)
{
    if (!StartLog(module)) return;
    if (!NativeProfile::pathFor(module, g_iniPath)) return;
    Log("Mega Man Zero/ZX Legacy Collection ultrawide fix " FIX_VERSION ", " FIX_BUILD);
    ReadSettings();

    g_base = (BYTE*)GetModuleHandleA(nullptr);
    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("MinHook could not start (%s), nothing changed", MH_StatusToString(status));
        return;
    }
    HANDLE watch = CreateThread(nullptr, 0, &Watch, nullptr, 0, nullptr);
    if (watch != nullptr) CloseHandle(watch);
    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        wchar_t exe[MAX_PATH];
        DWORD length = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        if (!length || length >= MAX_PATH) return FALSE;
        const wchar_t* name = wcsrchr(exe, L'\\');
        if (!name || _wcsicmp(name + 1, L"MZZXLC.exe") != 0) return FALSE;
        DisableThreadLibraryCalls(module);
        Install(module);
    }
    return TRUE;
}
