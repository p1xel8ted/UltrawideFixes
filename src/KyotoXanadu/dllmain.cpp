#define NOMINMAX
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <windows.h>
#include <MinHook.h>
using std::min;
#include <NativeFix.h>
#include <NativeDisplay.h>
#include "Game.h"
#include "Map.h"
#include "Camera.h"
#include "Layout.h"
#include "Controls.h"
#include "Display.h"

static NativeDisplay::MonitorTimer monitor;

static DWORD WINAPI Start(void* module)
{
    char exe[MAX_PATH]{};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (_stricmp(FileName(exe), "kyoto_xanadu.exe")) return 0;
    if (!StartLog((HMODULE)module)) return 0;
    Log("KYOTO XANADU demo ultrawide fix 0.1.0, native x64 ASI, built " __DATE__ " " __TIME__ ".");
    g_base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    LogGameAndSystem();
    monitor.start(static_cast<HMODULE>(module), L"FDKAppClass", Log);
    ReadSettings(static_cast<HMODULE>(module));

    Target* targets[] = {
        KYOTO_DISPLAY_TARGETS, KYOTO_CAMERA_TARGETS, KYOTO_LAYOUT_TARGETS, KYOTO_CONTROLS_TARGETS, KYOTO_MAP_TARGETS
    };
    FindTargets(targets, _countof(targets));
    LogTargets(targets, _countof(targets));
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("MinHook failed to start: %s.", MH_StatusToString(status));
        return 0;
    }
    Display::InstallMode();
    Controls::Install();
    Map::Install();
    const bool camera = Camera::Install();
    const bool layout = Layout::Install();
    Display::InstallViewport(camera, layout);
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
