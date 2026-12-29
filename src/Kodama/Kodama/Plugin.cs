namespace Kodama;

internal sealed class ConfigurationManagerAttributes
{
    public int? Order;
    public bool? Browsable;
}

[BepInPlugin(Id, Title, Version)]
public sealed class Plugin : BaseUnityPlugin
{
    private const string Id = "p1xel8ted.kodama.ultrawide";
    private const string Title = "Kodama: Slumber of the Gods Ultra-Wide";
    private const string Version = "0.1.0";
    internal static ConfigFile ConfigFile;
    private static ManualLogSource log;
    internal static ConfigEntry<string> Hud, Ui, Limit;
    internal static ConfigEntry<bool> Skip, Native;
    internal static ConfigEntry<float> Fov;
    internal static ConfigEntry<int> RenderScale;
    private Vector2Int lastSize;
    private FullScreenMode lastMode;

    private static readonly System.Diagnostics.Stopwatch Clock = System.Diagnostics.Stopwatch.StartNew();
    private static readonly HashSet<string> Reported = new();
    internal static void LogLine(string text) => log.LogInfo($"[{Clock.Elapsed.TotalSeconds:F3}s] {text}");

    internal static void LogOnce(string text)
    {
        if (Reported.Add(text)) { LogLine(text); }
    }

    internal static float Ratio(string choice)
    {
        if (choice == "Auto") return float.PositiveInfinity;
        var parts = choice.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / int.Parse(parts[1]);
    }

    private static readonly Dictionary<ConfigDefinition, object> values = new();
    internal static void Remember(ConfigEntryBase entry) => values[entry.Definition] = entry.BoxedValue;

    private void Awake()
    {
        log = Logger;
        ConfigFile = Config;
        const string display = "01. Display";
        var aspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        string[] choices = ["Auto", "16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];
        var widths = new AcceptableValueList<string>(choices.Where(x => x == "Auto" || Ratio(x) <= aspect + 0.01f).ToArray());
        Hud = Config.Bind(display, "HUD Aspect", "Auto", new ConfigDescription("Auto puts health and the minimap at the screen edges. Choose a narrower aspect to move them inward.", widths, new ConfigurationManagerAttributes { Order = 4 }));
        Ui = Config.Bind(display, "UI Aspect", "Auto", new ConfigDescription("Auto centres menus at 16:9 on screens 32:9 or wider. Below 32:9 it uses the full width. Fixed panels stay centred.", widths, new ConfigurationManagerAttributes { Order = 3 }));
        var rates = Screen.resolutions.Select(r => Mathf.RoundToInt((float)r.refreshRateRatio.value)).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString());
        Limit = Config.Bind(display, "Frame Rate Limit", "Unlimited", new ConfigDescription("Replaces the 240 FPS cap. Turn off VSync in the game to use this limit.", new AcceptableValueList<string>(new[] { "Unlimited" }.Concat(rates).ToArray()), new ConfigurationManagerAttributes { Order = 2 }));
        RenderScale = Config.Bind(display, "Render Scale (%)", 100, new ConfigDescription(
            "100 renders at the selected resolution. Lower values improve performance. Higher values smooth edges at additional GPU cost. Independent of FOV and graphics quality.",
            new AcceptableValueRange<int>(50, 200), new ConfigurationManagerAttributes { Order = 1 }));
        Skip = Config.Bind("02. General", "Skip Intro", true, "Skip the startup logos and the saving and controller notices. Takes effect on the next launch.");
        if (Skip.Value) { StartupSplash.Begin(); }
        else { LogLine("Skip Intro is disabled. Unity will show the original startup logos."); }
        Fov = Config.Bind("03. Camera", "FOV Multiplier", 1f, new ConfigDescription("Adjust the gameplay field of view. Values above 1 zoom out. Set to 1 for the original view.", new AcceptableValueRange<float>(0.5f, 2f)));
        Native = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("The game saved the monitor resolution.", null, new ConfigurationManagerAttributes { Browsable = false }));
        foreach (var entry in Config) { Remember(entry.Value); }
        Config.SettingChanged += (_, e) =>
        {
            var key = e.ChangedSetting.Definition;
            var known = values.TryGetValue(key, out var previous);
            values[key] = e.ChangedSetting.BoxedValue;
            LogLine(known
                ? $"[{key.Section}] {key.Key} changed from {previous} to {values[key]}."
                : $"[{key.Section}] {key.Key} was initialized to {values[key]}.");
            if (e.ChangedSetting == Skip) { LogLine("The startup logo setting applies on the next launch."); }
            if (e.ChangedSetting == Hud || e.ChangedSetting == Ui) { Layout.Refresh(); }
            if (e.ChangedSetting == Limit) { Patches.Pace(); }
        };
        SceneManager.sceneLoaded += (scene, mode) =>
        {
            StartupSplash.End();
            LogLine($"Loaded {scene.name} ({mode}).");
            Effects.Clear();
            RenderScaling.Clear();
            Layout.Refresh();
        };
        SceneManager.activeSceneChanged += MenuMouse.SceneChanged;
        MenuMouse.SceneChanged(default, SceneManager.GetActiveScene());
        var harmony = new Harmony(Id);
        foreach (var type in new[] { typeof(Patches), typeof(Layout), typeof(Effects), typeof(MenuMouse), typeof(RenderScaling) })
        {
            try { harmony.CreateClassProcessor(type).Patch(); }
            catch (Exception e) { log.LogError($"[{Clock.Elapsed.TotalSeconds:F3}s] Failed to patch {type.Name}: {e.GetBaseException().Message}"); }
        }
        LogHeader.Write(Title, Version, harmony);
        Patches.Pace();
    }

    private void OnDestroy()
    {
        StartupSplash.End();
        SceneManager.activeSceneChanged -= MenuMouse.SceneChanged;
    }

    private void LateUpdate()
    {
        MenuMouse.Refresh();
        var size = new Vector2Int(Screen.width, Screen.height);
        if (size == lastSize && lastMode == Screen.fullScreenMode) return;
        lastSize = size;
        lastMode = Screen.fullScreenMode;
        LogHeader.WriteDisplay();
        Layout.Refresh();
    }
}
