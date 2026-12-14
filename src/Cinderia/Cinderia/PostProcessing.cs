using System.Reflection.Emit;
using System.Text.RegularExpressions;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

namespace Cinderia;

// One on/off setting for each screen effect the game's maps use, added as each map loads.
// Off stops the effect being used at all. On leaves it to the game, which still switches some
// effects itself (Bloom goes off when the frame rate drops).
[HarmonyPatch]
internal static class PostProcessing
{
    private static readonly Dictionary<Type, ConfigEntry<bool>> Settings = new();
    private static int _order = 80;

    [HarmonyPostfix]
    [HarmonyPatch(typeof(Volume), nameof(Volume.OnEnable))]
    private static void Volume_OnEnable(Volume __instance)
    {
        var profile = __instance.HasInstantiatedProfile() ? __instance.profile : __instance.sharedProfile;
        if (!profile) return;

        foreach (var effect in profile.components)
        {
            if (effect == null || Settings.ContainsKey(effect.GetType())) continue;

            var name = Regex.Replace(effect.GetType().Name, "(?<=[a-z])(?=[A-Z])", " ");
            var description = $"Turn off to remove the game's {name} effect.";
            if (effect is LiftGammaGain)
            {
                description += " The game's Brightness setting works through this effect, so it does nothing while this is off.";
            }

            var entry = Plugin.Instance.Config.Bind("03. Post-Processing", name, true, new ConfigDescription(description, null, new ConfigurationManagerAttributes { Order = _order-- }));
            Settings.Add(effect.GetType(), entry);
            Plugin.Log.LogInfo($"Added a setting for {name}.");
        }
    }

    // Each frame URP adds up every effect that is switched on. The fix's setting is checked there too.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.OverrideData))]
    private static IEnumerable<CodeInstruction> OverrideData_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var active = AccessTools.Field(typeof(VolumeComponent), nameof(VolumeComponent.active));
        var used = AccessTools.Method(typeof(PostProcessing), nameof(Used));
        var found = false;
        foreach (var instruction in instructions)
        {
            if (instruction.LoadsField(active))
            {
                yield return new CodeInstruction(OpCodes.Call, used).MoveLabelsFrom(instruction);
                found = true;
                continue;
            }

            yield return instruction;
        }

        if (!found)
        {
            Plugin.Log.LogWarning("Screen effect check not found; the post-processing settings will do nothing.");
        }
    }

    private static bool Used(VolumeComponent effect)
    {
        return effect.active && (!Settings.TryGetValue(effect.GetType(), out var entry) || entry.Value);
    }
}
