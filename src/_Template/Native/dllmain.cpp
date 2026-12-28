#include <MinHook.h>
#include <NativeFix.h>
#include <NativeDisplay.h>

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
    DWORD length = GetModuleFileNameA((HMODULE)module, g_logPath, MAX_PATH);
    if (!length || length >= MAX_PATH) return 0;
    char* ext = strrchr(g_logPath, '.');
    if (!ext || _stricmp(ext, ".asi")) return 0;
    strcpy_s(ext, MAX_PATH - (ext - g_logPath), ".log");
    DeleteFileA(g_logPath);
    Log("__Name__ development build " __DATE__);
    g_base = (BYTE*)GetModuleHandleA(nullptr);
    LogGameAndSystem();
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
