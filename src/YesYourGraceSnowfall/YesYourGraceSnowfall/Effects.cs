using UnityEngine.Rendering;

namespace YesYourGraceSnowfall;

[HarmonyPatch]
internal static class Effects
{
    private static readonly Dictionary<string, ConfigEntry<bool>> Settings = new();
    private static readonly List<VolumeComponent> Tracked = new();
    private static readonly HashSet<int> Disabled = new();

    internal static void Bind(ConfigFile config)
    {
        string[] names = ["Bloom", "Chromatic Aberration", "Color Adjustments", "Depth Of Field", "Film Grain",
            "Lens Distortion", "Lift Gamma Gain", "Motion Blur", "Shadows Midtones Highlights", "Split Toning",
            "Tonemapping", "Vignette", "White Balance"];
        foreach (var name in names)
        {
            var entry = config.Bind("04. Post-Processing", name, name != "Depth Of Field", $"Allow the game's {name} effect.");
            Settings.Add(name.Replace(" ", ""), entry);
            entry.SettingChanged += (_, _) => Apply();
            Plugin.Logger.LogInfo($"{name} allowed: {entry.Value}.");
        }
    }

    [HarmonyPostfix, HarmonyPatch(typeof(Volume), nameof(Volume.OnEnable))]
    private static void Register(Volume __instance)
    {
        var profile = __instance.profileRef;
        if (!profile) return;
        foreach (var effect in profile.components)
        {
            if (!effect || Tracked.Contains(effect)) continue;
            Tracked.Add(effect);
            Plugin.Logger.LogInfo($"{profile.name} uses {effect.GetIl2CppType().Name}, active {effect.active}.");
        }
        Apply();
    }

    private static void Apply()
    {
        Tracked.RemoveAll(e => !e);
        foreach (var effect in Tracked)
        {
            var name = effect.GetIl2CppType().Name;
            if (!Settings.TryGetValue(name, out var setting)) continue;
            var id = effect.GetInstanceID();
            if (!setting.Value && effect.active)
            {
                Disabled.Add(id);
                effect.active = false;
            }
            else if (setting.Value && Disabled.Remove(id))
            {
                effect.active = true;
            }
            else { continue; }
            Plugin.Logger.LogInfo($"{name} active is now {effect.active}.");
        }
    }
}
