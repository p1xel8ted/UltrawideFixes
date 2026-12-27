namespace YesYourGraceSnowfall;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.yesyourgracesnowfall.ultrawide";
    private const string PluginName = "Yes Your Grace Snowfall Ultra-Wide";
    private const string PluginVersion = "0.1.0";
    internal static ManualLogSource Logger;
    internal static ConfigEntry<string> Ui, Hud, Limit;
    internal static ConfigEntry<bool> Skip, Native;
    internal static ConfigEntry<float> Fov;

    public override void Load()
    {
        Logger = Log;
        var display = Display.main;
        Log.LogInfo($"{PluginName} {PluginVersion}, Snowfall {Application.version}, Unity {Application.unityVersion}, {SystemInfo.operatingSystem}, {SystemInfo.graphicsDeviceName}, {SystemInfo.graphicsDeviceType}, {display.systemWidth}x{display.systemHeight}, {Screen.currentResolution}.");
        var ratios = new[] { "Auto", "16:9", "21:9", "32:9", "48:9" }
            .Where(x => x == "Auto" || Layout.Ratio(x) <= (float)display.systemWidth / display.systemHeight + .001f).ToArray();
        Ui = Choice("UI Aspect", "Width of menus and conversations. Auto uses the window width.", ratios);
        Hud = Choice("HUD Aspect", "Width of gameplay controls. Auto uses the window width.", ratios);
        Limit = Choice("Frame Rate Limit", "Turn VSync off in the game to use this limit.",
            Screen.resolutions.Select(r => (int)Math.Round(r.refreshRateRatio.value)).Where(r => r > 0)
                .Distinct().OrderBy(r => r).Select(r => r.ToString()).Prepend("Unlimited").ToArray());
        Skip = Config.Bind("02. General", "Skip Logos", true, "Shorten the logo sequence on startup.");
        Fov = Config.Bind("03. Camera", "FOV Multiplier", 1f, new ConfigDescription(
            "Adjust the view during free movement. Conversations keep their scripted framing.",
            new AcceptableValueRange<float>(.5f, 2f)));
        Log.LogInfo($"Gameplay field of view multiplier is {Fov.Value}.");
        Effects.Bind(Config);
        Native = Config.Bind("99. Internal", "Native Resolution Applied", false, "The monitor resolution was saved.");
        Log.LogInfo($"UI {Ui.Value}, HUD {Hud.Value}, limit {Limit.Value}, skip logos {Skip.Value}, native saved {Native.Value}.");
        Config.SettingChanged += (_, e) =>
        {
            Log.LogInfo($"{e.ChangedSetting.Definition.Key} changed to {e.ChangedSetting.BoxedValue}.");
            Layout.Refresh = true;
            if (e.ChangedSetting == Limit) { Patches.ApplyLimit(); }
        };
        AddComponent<Layout>();
        var harmony = Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        foreach (var method in harmony.GetPatchedMethods())
        {
            Log.LogInfo($"Patched {method.DeclaringType?.Name}.{method.Name}.");
        }
    }

    private ConfigEntry<string> Choice(string key, string help, string[] values) =>
        Config.Bind("01. Display", key, values[0], new ConfigDescription(help, new AcceptableValueList<string>(values)));
}
