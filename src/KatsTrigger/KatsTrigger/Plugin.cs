namespace KatsTrigger;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BasePlugin
{
    private const string PluginGuid = "p1xel8ted.katstrigger.ultrawide";
    private const string PluginName = "Kats Trigger Ultra-Wide";
    private const string PluginVersion = "0.1.1";

    private static readonly Dictionary<string, int> VSyncOptions = new()
    {
        { "Disabled (Higher Performance)", 0 },
        { "Enabled (Every Refresh)", 1 },
        { "Enabled (Every 2nd Refresh)", 2 }
    };

    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Logger { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = Display.main.systemWidth / (float)Display.main.systemHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => Patches.AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }
    private static ConfigEntry<string> Resolution { get; set; }
    private static ConfigEntry<FullScreenMode> FullScreenModeSetting { get; set; }
    private static ConfigEntry<string> TargetFramerate { get; set; }

    private const string Unlimited = "Unlimited";
    private static ConfigEntry<string> VSyncSetting { get; set; }

    public override void Load()
    {
        Logger = Log;

        var monitor = $"{Display.main.systemWidth}x{Display.main.systemHeight}";
        var modes = Screen.resolutions;
        var sizes = modes.Select(m => (m.width, m.height)).Append((Display.main.systemWidth, Display.main.systemHeight)).Distinct().OrderBy(s => s.Item1 * s.Item2).Select(s => $"{s.Item1}x{s.Item2}").ToArray();
        var rates = modes.Select(m => Mathf.RoundToInt((float)m.refreshRateRatio.value)).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString());

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the menus are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects())));

        Resolution = Config.Bind("01. Display", "Resolution", monitor, new ConfigDescription("The screen resolution the game runs at. The game has no resolution setting of its own.", new AcceptableValueList<string>(sizes)));
        Resolution.SettingChanged += OnDisplayChanged;

        FullScreenModeSetting = Config.Bind("01. Display", "Full Screen Mode", FullScreenMode.FullScreenWindow, "FullScreenWindow is borderless and the best choice for most people. ExclusiveFullScreen takes over the display. Windowed runs the game in a window.");
        FullScreenModeSetting.SettingChanged += OnDisplayChanged;

        TargetFramerate = Config.Bind("01. Display", "Target Framerate", Unlimited, new ConfigDescription("The most frames a second the game will draw. Only used while VSync is disabled. The game itself is capped at 60.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray())));
        TargetFramerate.SettingChanged += OnFrameRateChanged;

        VSyncSetting = Config.Bind("01. Display", "VSync Setting", "Disabled (Higher Performance)", new ConfigDescription("Matches the game's frame rate to your monitor to stop screen tearing.", new AcceptableValueList<string>(VSyncOptions.Keys.ToArray())));
        VSyncSetting.SettingChanged += OnFrameRateChanged;

        ClassInjector.RegisterTypeInIl2Cpp<Keeper>();
        AddComponent<Keeper>();

        SceneManager.sceneLoaded += (UnityAction<Scene, LoadSceneMode>)OnSceneLoaded;

        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Logger.LogInfo($"Plugin {PluginName} is loaded!");
    }

    private static void OnDisplayChanged(object sender, EventArgs e)
    {
        ApplyResolution();
    }

    private static void OnFrameRateChanged(object sender, EventArgs e)
    {
        ApplyFrameRate();
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Patches.SceneLoaded(scene.name);
        ApplyResolution();
        ApplyFrameRate();
    }

    internal static void ApplyResolution()
    {
        var parts = Resolution.Value.Split('x');
        var width = int.Parse(parts[0]);
        var height = int.Parse(parts[1]);
        if (Screen.width == width && Screen.height == height && Screen.fullScreenMode == FullScreenModeSetting.Value) return;

        Screen.SetResolution(width, height, FullScreenModeSetting.Value);
        Logger.LogInfo($"Resolution set to {width}x{height} {FullScreenModeSetting.Value}.");
    }

    // Unity ignores the frame rate limit whenever vsync is on, so it is only passed on while vsync is off.
    internal static void ApplyFrameRate()
    {
        var vsync = VSyncOptions.TryGetValue(VSyncSetting.Value, out var count) ? count : 1;
        var limit = vsync == 0 && int.TryParse(TargetFramerate.Value, out var chosen) ? chosen : -1;
        if (Patches.WalkOnLock)
        {
            vsync = 0;
            limit = 60;
        }

        if (QualitySettings.vSyncCount == vsync && Application.targetFrameRate == limit) return;

        QualitySettings.vSyncCount = vsync;
        Application.targetFrameRate = limit;
        Logger.LogInfo($"Frame rate limit {limit}, vsync {vsync}.");
    }
}

// Widens the game's cameras every frame, after the game has set them up.
public class Keeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Patches.LateUpdate();
    }
}
