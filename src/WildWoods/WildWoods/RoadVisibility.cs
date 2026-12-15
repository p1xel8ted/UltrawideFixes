using OctofoxGames.Core.Manager;
using OctofoxGames.WildWoods.Managers;
using OctofoxGames.WildWoods.Module.ModuleTypes;
using OctofoxGames.WildWoods.Module.Spawning;
using OctofoxGames.WildWoods.Objects.Wagon;
using OctofoxGames.WildWoods.Systems.BiomeSystem;
using OctofoxGames.WildWoods.Utils.Despawn;

namespace WildWoods;

[HarmonyPatch]
internal static class RoadVisibility
{
    // Use the live ground footprint, including the camera's offset from the wagon.
    // Leave a margin for the half-second spawn interval and staged scenery creation.
    private const float Margin = 8f;
    private const float MaxReach = 150f;
    private static Vector3? lastSpawn;
    private static Vector3? lastHeld;

    private static float Reach(Vector3 wagon, Vector3 direction)
    {
        if (!GlobalGameCamera.TryGet(out var provider)) return 0f;
        var camera = provider.Camera;
        if (!camera || camera.aspect <= Plugin.NativeAspect + 0.01f) return 0f;

        var plane = new Plane(Vector3.up, wagon);
        var reach = 0f;
        for (var i = 0; i < 4; i++)
        {
            var ray = camera.ViewportPointToRay(new Vector3(i & 1, i >> 1, 0));
            if (!plane.Raycast(ray, out var distance)) return 0f;
            reach = Mathf.Max(reach, Vector3.Dot(ray.GetPoint(distance) - wagon, direction));
        }
        return Mathf.Min(reach + Margin, MaxReach);
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(GlobalWorldGenerator), nameof(GlobalWorldGenerator.IsWagonNearNextModuleSpawnLocation))]
    private static void LoadAhead(GlobalWorldGenerator __instance, float offset, ref bool __result)
    {
        // CrossroadSignpost uses a separate -25 check to prepare the branch choices.
        if (__result || offset != 0f || !__instance.Runner.IsSinglePlayer ||
            !GlobalNetworkBehaviour<GlobalWagonManager>.TryGet(out var wagon)) return;

        var origin = wagon.WagonPathPosition;
        var next = __instance.SpawnPosition;
        var reach = Reach(origin, __instance.SpawnRotation * Vector3.forward);
        if (reach <= 0f || (next - origin).sqrMagnitude > reach * reach) return;

        // Leave scripted lists and progression transitions on the original schedule.
        // CampStatus.Spawned already counts as IsAhead for WagonConfig.GetSpeed.
        var config = __instance.Config;
        if (config.isModuleDataListEnabled && GlobalBiomeManager.TryGet(out var biome) &&
            config.TryGetModuleDataList(biome.GetCurrentBiomeType(), __instance.Runner, out _)) return;
        var sequence = __instance.ModuleSequence;
        var index = __instance.ModuleCategoryIndex;
        if (!sequence || index < 0 || index >= sequence.ModuleCategoryCount()) return;
        if (index == sequence.ModuleCategoryCount() - 1 && config.CanBossSpawn(__instance.Runner)) return;
        if (!sequence.TryGetModuleCategory(index, out var category) || !category ||
            category.moduleType is ModuleType.Camp or ModuleType.Boss or ModuleType.BossEntry or ModuleType.BossTutorial) return;

        __result = true;
        if (lastSpawn == next) return;
        lastSpawn = next;
        Plugin.LogLine($"Road ahead: allowing section at {next} within {reach:F1} units (game {__instance.Config.moduleSpawnDistance:F1}).");
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(DespawnModuleBehindWagon), nameof(DespawnModuleBehindWagon.IsOutOfDistance), MethodType.Getter)]
    private static void KeepBehind(DespawnModuleBehindWagon __instance, ref bool __result)
    {
        // A rejected branch is marked dirty. Let the game clear it immediately.
        if (!__result || !__instance.Runner.IsSinglePlayer || __instance.module.IsDirty) return;
        var origin = __instance.wagonManager.WagonPathPosition;
        var start = __instance.transform;
        var reach = Reach(origin, -start.forward);
        if (reach <= 0f) return;

        // Despawn is measured from the beginning of the section, not its nearer end.
        var type = __instance.module.ConfigData.moduleType;
        var length = __instance.worldGenerator.ModuleDatabase.GetModuleAndWidthOffset(type).Item1.position.magnitude;
        if ((start.position - origin).sqrMagnitude > (reach + length) * (reach + length)) return;
        __result = false;
        if (lastHeld == start.position) return;
        lastHeld = start.position;
        Plugin.LogLine($"Road behind: retaining {type} at {start.position} within {reach + length:F1} units (game {__instance.DespawnDistance:F1}).");
    }
}
