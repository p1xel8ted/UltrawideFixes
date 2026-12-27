using BepInEx.Configuration;

namespace Quackstrain;

internal static class Settings
{
    private sealed class ConfigurationManagerAttributes
    {
        public int? Order;
        public bool? Browsable;
    }

    private static readonly Dictionary<string, float> Aspects = new()
    {
        ["Auto"] = 0, ["16:9"] = 16f/9, ["21:9"] = 21f/9, ["21.5:9"] = 21.5f/9,
        ["24:10"] = 2.4f, ["32:10"] = 3.2f, ["32:9"] = 32f/9
    };
    private static readonly Dictionary<Type, ConfigEntry<bool>> Effects = new();
    private static ConfigFile config;
    private static ConfigEntry<string> hud, ui;
    private static ConfigEntry<bool> skip;
    private static ConfigEntry<float> fov;
    internal static ConfigEntry<bool> NativeSaved { get; private set; }
    internal static bool Skip => skip.Value;
    internal static float Fov => fov.Value;
    private static bool Locked => (long)Screen.width * 9 >= (long)Screen.height * 32;
    internal static string Summary => $"HUD {hud.Value}, UI {(Locked ? "locked to 16:9" : ui.Value)}, FOV {Fov:F2}, skip intro {Skip}";

    internal static void Load(ConfigFile file, Action refresh)
    {
        config = file;
        var aspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        var choices = new AcceptableValueList<string>(Aspects.Where(pair => pair.Value <= aspect + .01f).Select(pair => pair.Key).ToArray());
        var initial = aspect >= 16f/9 - .01f ? "16:9" : "Auto";
        hud = config.Bind("01. Display", "HUD Aspect", initial, new ConfigDescription(
            "Width of gameplay indicators. Auto uses the whole screen.", choices, new ConfigurationManagerAttributes { Order = 2 }));
        ui = config.Bind("01. Display", "UI Aspect", initial, new ConfigDescription(
            "Menu width below 32:9. At 32:9 and wider menus stay centred at 16:9.", choices, new ConfigurationManagerAttributes { Order = 1 }));
        hud.SettingChanged += (_, _) => refresh();
        ui.SettingChanged += (_, _) => refresh();
        skip = config.Bind("02. General", "Skip Intro", true, "Skip the Unity splash and the title prompt on startup.");
        fov = config.Bind("03. Camera", "FOV Multiplier", 1f, new ConfigDescription(
            "Scale the gameplay view, including aiming. 1 uses the game's field of view.", new AcceptableValueRange<float>(.5f, 2f)));
        NativeSaved = config.Bind("99. Internal", "Native Resolution Saved", false,
            new ConfigDescription("The game has saved the monitor resolution.", null, new ConfigurationManagerAttributes { Browsable = false }));
        Effects.Clear();
        config.SettingChanged += (_, e) => Log($"{e.ChangedSetting.Definition.Key} changed to {e.ChangedSetting.BoxedValue}.");
        Log($"Loaded {Summary}. Saved UI preference is {ui.Value}. Native resolution saved {NativeSaved.Value}.");
    }

    internal static float Fraction(bool isHud)
    {
        var ratio = !isHud && Locked ? 16f/9 : Aspects[isHud ? hud.Value : ui.Value];
        return ratio == 0 ? 1 : Mathf.Min(1, ratio * Screen.height / Mathf.Max(1, Screen.width));
    }

    internal static bool Enabled(VolumeComponent component)
    {
        if (component is not UnityEngine.Rendering.Universal.IPostProcessComponent) return component.active;
        var type = component.GetType();
        if (!Effects.TryGetValue(type, out var enabled))
        {
            enabled = config.Bind("04. Post-processing", type.Name, true,
                new ConfigDescription($"Allow {type.Name} when the game uses it.", null, new ConfigurationManagerAttributes { Order = Effects.Count + 1 }));
            Effects.Add(type, enabled);
            Log($"Found {type.Name}, game active {component.active}, allowed {enabled.Value}.");
        }
        return component.active && enabled.Value;
    }
}
