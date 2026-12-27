using System.Reflection.Emit;
using System.Text.RegularExpressions;
using UnityEngine.Rendering;

namespace Kodama;

[HarmonyPatch]
internal static class Effects
{
    private static readonly Dictionary<Type, ConfigEntry<bool>> Settings = new();
    private static readonly Dictionary<VolumeComponent, (bool, bool)> Last = new();

    internal static void Clear() => Last.Clear();

    [HarmonyPostfix, HarmonyPatch(typeof(Volume), nameof(Volume.OnEnable))]
    private static void Discover(Volume __instance)
    {
        var profile = __instance.HasInstantiatedProfile() ? __instance.profile : __instance.sharedProfile;
        if (!profile)
        {
            Plugin.LogOnce($"Volume {__instance.name} has no profile. Skipping effect discovery.");
            return;
        }
        Plugin.LogOnce($"Volume {__instance.name} uses {profile.name} with {profile.components.Count} components.");
        foreach (var effect in profile.components)
        {
            if (!effect || Settings.ContainsKey(effect.GetType())) continue;
            var name = Regex.Replace(effect.GetType().Name, "(?<=[a-z])(?=[A-Z])", " ");
            var entry = Plugin.ConfigFile.Bind("04. Post-Processing", name, true, new ConfigDescription(
                $"Allow {name} when the game uses it. The game's Post Processing slider affects all effects.", null,
                new ConfigurationManagerAttributes { Order = Settings.Count + 1 }));
            Settings.Add(effect.GetType(), entry);
            Plugin.Remember(entry);
            Plugin.LogLine($"{profile.name} uses {name}. Setting is {entry.Value}.");
        }
    }

    [HarmonyTranspiler, HarmonyPatch(typeof(VolumeManager), nameof(VolumeManager.OverrideData))]
    private static IEnumerable<CodeInstruction> Filter(IEnumerable<CodeInstruction> instructions)
    {
        var active = AccessTools.Field(typeof(VolumeComponent), nameof(VolumeComponent.active));
        var code = instructions.ToList();
        var matches = code.Where(i => i.LoadsField(active)).ToList();
        Plugin.LogLine($"Found {matches.Count} URP effect checks. Filtering only with one match.");
        if (matches.Count == 1)
        {
            matches[0].opcode = OpCodes.Call;
            matches[0].operand = AccessTools.Method(typeof(Effects), nameof(Allowed));
        }
        return code;
    }

    private static bool Allowed(VolumeComponent effect)
    {
        var type = effect.GetType();
        var allow = !Settings.TryGetValue(type, out var entry) || entry.Value;
        if (!Last.TryGetValue(effect, out var last) || last != (effect.active, allow))
        {
            Last[effect] = (effect.active, allow);
            Plugin.LogLine($"{type.Name} active state goes from {effect.active} to {effect.active && allow}. Allowed by the fix: {allow}.");
        }
        return effect.active && allow;
    }
}
