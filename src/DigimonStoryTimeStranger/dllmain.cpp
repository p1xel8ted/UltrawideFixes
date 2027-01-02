#define NOMINMAX
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <windows.h>
#include <MinHook.h>
using std::min;
#include <NativeFix.h>
#include <NativeDisplay.h>
#include "Game.h"
namespace Layout { static void Remember(const void* data, const char* model); }
#include "Files.h"
#include "Layout.h"
#include "Camera.h"
#include "Effects.h"
#include "Display.h"

static NativeDisplay::MonitorTimer monitor;

static DWORD WINAPI Start(void* module)
{
    char exe[MAX_PATH]{};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (_stricmp(FileName(exe), "Digimon Story Time Stranger.exe")) { return 0; }
    if (!StartLog((HMODULE)module)) return 0;
    Log("Digimon Story Time Stranger ultrawide fix 0.1.0, native x64 ASI, built " __DATE__ " " __TIME__ ".");
    g_base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    ReadSettings(static_cast<HMODULE>(module));

    // Hooks first: the game reads its display settings and first files within moments of starting.
    Target* targets[] = {
        DIGIMON_DISPLAY_TARGETS, DIGIMON_FILE_TARGETS, DIGIMON_LAYOUT_TARGETS, DIGIMON_CAMERA_TARGETS,
        DIGIMON_EFFECT_TARGETS
    };
    FindTargets(targets, _countof(targets));
    LogTargets(targets, _countof(targets));
    const MH_STATUS status = MH_Initialize();
    if (status == MH_OK)
    {
        Files::Install();
        if (Files::Ready()) { Display::AddMonitorSize(); }
        Display::Install();
        Layout::Install();
        Camera::Install();
        Effects::Install();
    }
    else { Log("MinHook failed to start: %s.", MH_StatusToString(status)); }
    LogGameAndSystem();
    LogWhatIsLoaded();
    monitor.start(static_cast<HMODULE>(module), L"Digimon Story Time Stranger", Log);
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
