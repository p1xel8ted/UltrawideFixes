#include <MinHook.h>
#include <NativeFix.h>
#include <NativeMidHook.h>
#include <NativeDisplay.h>

#define FIX_VERSION "0.1.0"

static NativeDisplay::MonitorTimer monitor;

#include "Game.h"
#include "Backdrop.h"
#include "Scenery.h"
#include "Hud.h"
#include "Frames.h"

static Target* const Targets[] = { &PictureSetup, &FitShape, &WindowArea, &TextureArea, &PassArea,
    &WindowDraw, &ShadowLayer, &Overlay, &LayoutPlace, &CameraView, &ResetGame, &StartupReset, &FrameTimer, &FrameWait, &LevelStep,
    &ObjectStep, &DrawStart, &DrawDone, &LayoutStep,
    &PiecePlace, &GroupType, &PlayerRow, &PlayerArrow, &ParkedSlot,
    &PieceDraw, &PieceDone, &MovingPieceDraw, &MovingPieceDone, &DrawerCall, &SceneryName };

// Steam unpacks the code in one go, but give a half finished scan a few more tries before
// settling for the parts that were found.
static bool FindGameCode()
{
    static int partial;
    FindTargets(Targets, _countof(Targets));
    size_t found = 0;
    for (const Target* target : Targets)
    {
        if (Found(*target)) found++;
    }
    if (!found || (found < _countof(Targets) && ++partial < 8)) return false;
    LogTargets(Targets, _countof(Targets));
    InstallGameFeatures();
    InstallBackdrops();
    InstallScenery();
    InstallHud();
    InstallFrameRate();
    return true;
}

static DWORD WINAPI Start(void* module)
{
    if (!StartLog((HMODULE)module)) return 0;
    Log("Streets of Rage 4 ultrawide fix " FIX_VERSION ", release x64 build of " __DATE__);
    g_base = (BYTE*)GetModuleHandleA(nullptr);
    LogGameAndSystem();
    LogWhatIsLoaded();
    monitor.start((HMODULE)module, nullptr, Log);
    MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
    {
        Log("Fix off, MinHook failed: %s", MH_StatusToString(status));
        return 0;
    }
    GetModuleFileNameA((HMODULE)module, g_iniPath, MAX_PATH);
    if (char* end = strrchr(g_iniPath, '.')) strcpy_s(end, MAX_PATH - (end - g_iniPath), ".ini");
    ReadSettings();
    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
    WatchSettings();
    return 0;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && !reserved) monitor.stop();
    if (reason == DLL_PROCESS_ATTACH)
    {
        char exe[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(FileName(exe), "SOR4.exe") != 0) return FALSE;
        HANDLE thread = CreateThread(nullptr, 0, Start, module, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}
