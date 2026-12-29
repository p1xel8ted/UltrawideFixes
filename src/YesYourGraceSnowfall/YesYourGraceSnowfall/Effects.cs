using static HarmonyLib.HarmonyPatchType;
using Il2CppInterop.Runtime;
using UnityEngine.Rendering;

namespace YesYourGraceSnowfall;

[HarmonyPatch]
internal static class Effects
{
    private static readonly Dictionary<string, ConfigEntry<bool>> Settings = new();
    private static readonly Dictionary<IntPtr, ConfigEntry<bool>> ByClass = new();

    internal static void Bind(ConfigFile config)
    {
        // ConfigManager on IL2CPP only lists entries present at startup. Include later chapters.
        string[] names = ["Bloom", "Chromatic Aberration", "Color Adjustments", "Depth Of Field", "Film Grain",
            "Lens Distortion", "Lift Gamma Gain", "Motion Blur", "Shadows Midtones Highlights", "Split Toning",
            "Tonemapping", "Vignette", "White Balance"];
        foreach (var name in names)
        {
            var entry = config.Bind("04. Post-Processing", name, name != "Depth Of Field", $"Allow the game's {name} effect.");
            Settings.Add(name.Replace(" ", ""), entry);
            entry.SettingChanged += (_, _) => ByClass.Clear();
        }
    }

    // URP has already checked the profile's active flag. Skip just this blend into the camera stack.
    internal static void CheckHooks(Ultrawide.HookChecks hooks) =>
        hooks.Check(typeof(VolumeComponent), nameof(VolumeComponent.Override), Prefix,
            (Func<VolumeComponent, bool>)Blend, "post-processing controls", typeof(VolumeComponent), typeof(float));

    [HarmonyPrefix, HarmonyPatch(typeof(VolumeComponent), nameof(VolumeComponent.Override))]
    private static bool Blend(VolumeComponent __instance)
    {
        var type = IL2CPP.il2cpp_object_get_class(__instance.Pointer);
        if (!ByClass.TryGetValue(type, out var setting))
        {
            var name = __instance.GetIl2CppType().Name;
            Settings.TryGetValue(name, out setting);
            ByClass[type] = setting;
            Plugin.Info(setting == null ? $"Leaving unlisted volume effect {name} alone." :
                $"The game requested {name}. {(setting.Value ? "Allowing" : "Skipping")} its contribution to the camera.");
        }
        return setting?.Value ?? true;
    }
}
