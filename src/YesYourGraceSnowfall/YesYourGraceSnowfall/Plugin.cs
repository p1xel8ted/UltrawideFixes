namespace YesYourGraceSnowfall;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.yesyourgracesnowfall.ultrawide";
    private const string PluginName = "Yes Your Grace Snowfall Ultra-Wide";
    private const string PluginVersion = "0.1.0";
    private static ManualLogSource logger;
    private static readonly System.Diagnostics.Stopwatch Clock = System.Diagnostics.Stopwatch.StartNew();
    internal static void Info(string message) => logger.LogInfo($"[{Clock.Elapsed.TotalSeconds:F2}s] {message}");
    internal static ConfigEntry<string> Ui, Hud, Limit;
    internal static ConfigEntry<bool> Skip, Native;
    internal static ConfigEntry<float> Fov;

    public override void Load()
    {
        logger = Log;
        LogHeader.Write(PluginName, PluginVersion);
        var display = Display.main;
        var ratios = new[] { "Auto", "16:9", "21:9", "32:9", "48:9" }
            .Where(x => x == "Auto" || Layout.Ratio(x) <= (float)display.systemWidth / display.systemHeight + .001f).ToArray();
        Ui = Choice("UI Aspect", "Width of menu controls and dialogue hints. Auto centres them at 16:9 on screens 32:9 or wider and uses the full width below 32:9.", ratios);
        Hud = Choice("HUD Aspect", "Width of gameplay controls. Auto uses the window width.", ratios);
        Limit = Choice("Frame Rate Limit", "Turn VSync off in the game to use this limit.",
            Screen.resolutions.Select(r => (int)Math.Round(r.refreshRateRatio.value)).Where(r => r > 0)
                .Distinct().OrderBy(r => r).Select(r => r.ToString()).Prepend("Unlimited").ToArray());
        Skip = Config.Bind("02. General", "Skip Logos", true, "Shorten the logo sequence on startup.");
        Fov = Config.Bind("03. Camera", "FOV Multiplier", 1f, new ConfigDescription(
            "Adjust the view during free movement. Conversations keep their scripted framing.",
            new AcceptableValueRange<float>(.5f, 2f)));
        Effects.Bind(Config);
        Native = Config.Bind("99. Internal", "Native Resolution Applied", false,
            new ConfigDescription("Turn off to use your monitor resolution on the next launch.", null, "Advanced"));
        foreach (var pair in Config)
        {
            Info($"Setting [{pair.Key.Section}] {pair.Key.Key} is {pair.Value.BoxedValue}.");
        }
        Config.SettingChanged += (_, e) =>
        {
            Info($"{e.ChangedSetting.Definition.Key} changed to {e.ChangedSetting.BoxedValue}.");
            if (e.ChangedSetting == Ui || e.ChangedSetting == Hud || e.ChangedSetting == Skip)
            {
                Layout.Refresh = true;
            }
            if (e.ChangedSetting == Limit) { Patches.ApplyLimit(); }
        };
        AddComponent<Layout>();
        SceneManager.sceneLoaded += (UnityEngine.Events.UnityAction<Scene, LoadSceneMode>)SceneLoaded;
        var harmony = new Harmony(PluginGuid);
        foreach (var type in new[] { typeof(Patches), typeof(Cameras), typeof(Effects) })
        {
            try
            {
                harmony.PatchAll(type);
            }
            catch (Exception e)
            {
                var error = e.GetBaseException();
                Info($"Could not finish installing {type.Name} ({error.GetType().Name}). {error.Message.Replace(Paths.GameRootPath, ".").Replace(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "<profile>")}");
            }
        }
        var hooks = new Ultrawide.HookChecks(harmony, Info);
        Patches.CheckHooks(hooks);
        Cameras.CheckHooks(hooks);
        Effects.CheckHooks(hooks);
    }

    private static void SceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Info($"Loaded scene {scene.name} in {mode} mode.");
        Layout.Refresh = true;
    }

    private ConfigEntry<string> Choice(string key, string help, string[] values) =>
        Config.Bind("01. Display", key, values[0], new ConfigDescription(help, new AcceptableValueList<string>(values)));
}
