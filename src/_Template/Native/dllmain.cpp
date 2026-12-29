#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>

static NativeDisplay::MonitorTimer monitor;

// Keep one per view on the layout thread. Supply current observations after
// layout, including actual clip/drawn bounds and rebuild generation if known.
struct View
{
    NativeDisplay::Diagnostics diagnostics;

    NativeDisplay::Frame Update(HWND window, NativeDisplay::Frame frame,
        NativeDisplay::Rect hudCanvas, NativeDisplay::Rect menuCanvas,
        NativeDisplay::Point visibleNdc = {})
    {
        RECT client{};
        if (!IsIconic(window) && GetClientRect(window, &client))
            frame.client = { 0, 0, double(client.right), double(client.bottom) };
        else
            frame.client = {};
        frame.hud = NativeDisplay::fitted(frame.client, hudCanvas);
        frame.menu = NativeDisplay::fitted(frame.client, menuCanvas);
        frame.inputReference = frame.menu.toReference(frame.input);
        if (visibleNdc.valid()) frame.projected = NativeDisplay::project(frame.viewport, visibleNdc);
        diagnostics.report(frame, Log);
        return frame;
    }
};

#include "Game.h"

static DWORD WINAPI Start(void* module)
{
    if (!StartLog((HMODULE)module)) return 0;
    Log("__Name__ development build " __DATE__);
    g_base = (BYTE*)GetModuleHandleA(nullptr);
    LogGameAndSystem();
    LogWhatIsLoaded();
    // Use the game's window class when known. Keep just one monitor per ASI.
    monitor.start((HMODULE)module, nullptr, Log);
    if (!Targets.size())
    {
        Log("No verified targets configured. No changes made.");
        return 0;
    }
    FindTargets(Targets.begin(), Targets.size());
    LogTargets(Targets.begin(), Targets.size());
    MH_STATUS status = MH_Initialize();
    if (status == MH_OK) InstallGameFeatures();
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
