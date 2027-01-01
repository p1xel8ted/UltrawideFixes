using Il2CppInterop.Runtime;
using UnityEngine.Rendering;

namespace NinthDawnRemake;

[HarmonyPatch]
internal static class Effects
{
    private static readonly Dictionary<string, ConfigEntry<bool>> Disabled = new();
    private static readonly Dictionary<IntPtr, bool> AllowedByClass = new();

    internal static void Bind(ConfigFile config)
    {
        Add("Vignette", "Remove the dark corners of the screen, including the red edges on death.", true);
        Add("Depth Of Field", "Keep near and distant scenery in focus in both camera modes.");
        Add("Lens Distortion", "Remove the slight bending and magnification in first-person view.");
        Add("Bloom", "Remove the glow around bright areas in the card and survivor games.");
        Add("Color Adjustments", "Remove changes to exposure, contrast and colour, including the loss of colour on death.");
        Add("Lift Gamma Gain", "Remove the colour tints applied to shadows, midtones and highlights.");

        void Add(string name, string description, bool defaultValue = false)
        {
            var entry = config.Bind("03. Post-Processing", $"Disable {name}", defaultValue,
                $"{description} Effects vary by scene. Dungeons and the Low graphics preset already exclude them.");
            Disabled.Add(name.Replace(" ", ""), entry);
            entry.SettingChanged += (_, _) => AllowedByClass.Clear();
        }
    }

    internal static void CheckHooks(Ultrawide.HookChecks hooks) =>
        hooks.Check(typeof(VolumeComponent), nameof(VolumeComponent.Override), HarmonyPatchType.Prefix,
            (Func<VolumeComponent, bool>)Blend, "post-processing controls", typeof(VolumeComponent), typeof(float));

    // URP has already checked the profile and its weight. Leave them intact when skipping a blend.
    [HarmonyPrefix, HarmonyPatch(typeof(VolumeComponent), nameof(VolumeComponent.Override))]
    private static bool Blend(VolumeComponent __instance)
    {
        var type = IL2CPP.il2cpp_object_get_class(__instance.Pointer);
        if (AllowedByClass.TryGetValue(type, out var allowed)) return allowed;

        var name = __instance.GetIl2CppType().Name;
        allowed = !Disabled.TryGetValue(name, out var entry) || !entry.Value;
        AllowedByClass.Add(type, allowed);
        Plugin.Info($"The camera requested {name}. {(allowed ? "Allowing" : "Skipping")} its contribution to the image.");
        return allowed;
    }
}
