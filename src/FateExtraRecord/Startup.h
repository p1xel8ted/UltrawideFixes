#pragma once

static Target logoCheck = { "logo skip check", "48 8B 42 20 45 33 C9 48 85 C0 41 0F 95 C1 4C 03 C8 4C 89 4A 20 0F B6 81 71 03 00 00 41 88 00 C3" };

// The title asks this before it puts up the logos. The game has its own switch for leaving them out.
static void (*checkLogos)(BYTE*, void*, bool*);
static void CheckLogos(BYTE* game, void* stack, bool* skip)
{
    BYTE& flag = At<BYTE>(game, 0x371);
    static bool logged;
    if (!logged) Log("Startup logos: the game's own skip switch was %s, turned on.", flag ? "on" : "off");
    logged = true;
    flag = 1;
    checkLogos(game, stack, skip);
}

static void InstallStartup()
{
    InstallFeature("Startup screen skip", { Detour(logoCheck, &CheckLogos, &checkLogos) });
}
