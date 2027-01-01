#pragma once
#include "Settings.h"
#include "Objects.h"
#include "Camera.h"
#include "PostProcessing.h"
#include "Console.h"
#include "Layout.h"
#include "Videos.h"
#include "Prompts.h"
#include "Display.h"
#include "Startup.h"
#include "Scenery.h"

static Target* const Targets[] = { &projection, &playerView, &viewCall, &framingCall, &finishView, &finishCall,
    &nameTable, &processEvent, &freeLayout, &stackedLayout, &screenHolder, &boxLayout, &enemyLimits, &pointerDistance, &damagePlace,
    &picturePaint, &sizeChange, &monitorSizes, &listGrowth, &logoCheck };

// Steam's wrapper opens the game's code while the game starts, so this is tried until it is there.
static bool FindGameCode()
{
    Target* const first[] = { &projection };
    FindTargets(first, _countof(first));
    if (!Found(projection)) return false;
    FindTargets(Targets, _countof(Targets));
    LogTargets(Targets, _countof(Targets));
    InstallCamera("Wider view");
    InstallLens("Lens effects");
    InstallConsole("Unreal console");
    InstallLayout("HUD and menu width");
    InstallDamage("Damage numbers");
    InstallVideos("Sides of videos");
    InstallMarkers("Enemy markers");
    InstallDetails("Battle details");
    InstallEnemyPicking("Picking enemies by mouse");
    InstallPrompts("Interact key");
    InstallDisplay();
    InstallStartup();
    return true;
}

static void InstallGameFeatures(HMODULE module)
{
    const DWORD length = GetModuleFileNameW(module, ini, MAX_PATH);
    if (length < 4 || length >= MAX_PATH) return;
    wcscpy_s(ini + length - 4, 5, L".ini");
    settings.Read(true);
    WaitForGameCode(&FindGameCode, Targets, _countof(Targets));
}
