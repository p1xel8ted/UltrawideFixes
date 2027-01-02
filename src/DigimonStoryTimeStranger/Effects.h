#pragma once

#define DIGIMON_EFFECT_TARGETS &Effects::Parameter, &Effects::Fringe, &Effects::Corners, &Effects::SceneCorners

// The game draws each effect in its own step and leaves the step out when a scene has it turned off.
// Removing an effect leaves out the same step.
namespace Effects
{
    static Target Parameter{ "Effect setting lookup",
        "48 83 EC 28 4C 8B 41 70 49 8B C8 49 8B 40 08 80 78 19 00 75 ? 48 39 50 20" };
    static Target Fringe{ "Coloured outline step",
        "40 53 48 83 EC 70 48 8B 05 ? ? ? ? 48 33 C4 48 89 44 24 50 48 8B DA "
        "48 BA 98 C6 25 4B 82 BD 74 5D 48 8B 4B 60 E8 ? ? ? ? 48 8B 08 48 85 C9 0F 84 ? ? ? ? "
        "66 83 39 01 0F 85 ? ? ? ? 80 79 10 00 0F 84 ? ? ? ? 48 8B 4B 60 48 BA D3 96 63 2C 26 4A 5A 4D E8 ? ? ? ?" };
    static Target Corners{ "Dark corner step",
        "48 89 5C 24 20 57 48 83 EC 30 48 8B DA 48 8B F9 48 BA 98 C6 25 4B 82 BD 74 5D 48 8B 4B 60 E8 ? ? ? ? "
        "48 8B 10 48 85 D2 0F 84 ? ? ? ? 66 83 3A 01 0F 85 ? ? ? ? 80 7A 10 00 0F 84 ? ? ? ? 48 8B 4B 60 "
        "48 BA EA 77 81 BE E4 6D 89 98 E8 ? ? ? ?" };
    static Target SceneCorners{ "Scripted dark corner step",
        "48 89 5C 24 20 57 48 83 EC 50 48 8B DA 48 8B F9 48 BA 98 C6 25 4B 82 BD 74 5D 48 8B 4B 60 E8 ? ? ? ? "
        "48 8B 10 48 85 D2 0F 84 ? ? ? ? 66 83 3A 01 0F 85 ? ? ? ? 80 7A 10 00 0F 84 ? ? ? ? 48 8B 4B 60 "
        "48 BA 6B 0E DC EF 59 EB 7D 28 E8 ? ? ? ?" };

    static constexpr uint64_t allEffects = 0x5d74bd824b25c698;

    struct Step
    {
        const char* name;
        uint64_t enabled;
        const std::atomic<bool>* remove;
        void (*original)(void*, void**);
        int last;
    };
    static Step fringe{ "Coloured outlines", 0x4d5a4a262c6396d3, &removeFringe };
    static Step corners{ "Dark corners", 0x98896de4be8177ea, &removeCorners };
    static Step sceneCorners{ "Scripted dark corners", 0x287deb59efdc0e6b, &removeCorners };

    static bool On(void* settings, uint64_t name)
    {
        const auto find = reinterpret_cast<BYTE** (*)(void*, uint64_t)>(Parameter.at);
        const auto entry = settings ? find(settings, name) : nullptr;
        const BYTE* const value = entry ? *entry : nullptr;
        return value && *reinterpret_cast<const short*>(value) == 1 && value[0x10];
    }

    static void Draw(Step& step, void* pass, void** scene)
    {
        const bool used = On(scene[12], allEffects) && On(scene[12], step.enabled);
        const bool removed = *step.remove;
        const int state = used ? removed ? 2 : 1 : 0;
        if (used && state != step.last)
        {
            step.last = state;
            Log("%s: the game turned this effect on. %s.", step.name, removed ? "Removed" : "Left on");
        }
        if (state != 2) { step.original(pass, scene); }
    }

    static void DrawFringe(void* pass, void** scene) { Draw(fringe, pass, scene); }
    static void DrawCorners(void* pass, void** scene) { Draw(corners, pass, scene); }
    static void DrawSceneCorners(void* pass, void** scene) { Draw(sceneCorners, pass, scene); }

    static void Install()
    {
        InstallFeature("Coloured outline removal", {
            Require("Outline lookups", CallsTarget(Fringe, 39, Parameter) && CallsTarget(Fringe, 90, Parameter)),
            Detour(Fringe, &DrawFringe, &fringe.original) });
        InstallFeature("Dark corner removal", {
            Require("Corner lookups", CallsTarget(Corners, 31, Parameter) && CallsTarget(Corners, 82, Parameter)),
            Detour(Corners, &DrawCorners, &corners.original) });
        InstallFeature("Scripted dark corner removal", {
            Require("Scene lookups", CallsTarget(SceneCorners, 31, Parameter) && CallsTarget(SceneCorners, 82, Parameter)),
            Detour(SceneCorners, &DrawSceneCorners, &sceneCorners.original) });
    }
}
