namespace AnodeHeart;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.anodeheart.ultrawide";
    private const string PluginName = "Anode Heart Ultra-Wide";
    private const string PluginVersion = "0.1.2";

    private const string Unlimited = "Unlimited";
    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    private static ConfigEntry<bool> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }
    internal static ConfigEntry<float> Zoom { get; private set; }
    internal static ConfigEntry<bool> SkipIntro { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }

    internal static int MonitorWidth { get; private set; }
    internal static int MonitorHeight { get; private set; }

    private int _screenWidth;
    private int _screenHeight;

    private void Awake()
    {
        Log = Logger;
        MonitorWidth = Display.main.systemWidth;
        MonitorHeight = Display.main.systemHeight;

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto",
            new ConfigDescription("How wide the HUD and menus are. Auto spreads them across the whole screen. Pick 16:9 to keep them in the middle like the original game.",
                new AcceptableValueList<string>(AvailableUiAspects()),
                new ConfigurationManagerAttributes { Order = 3 }));
        UiAspect.SettingChanged += (_, _) => Layout.Refresh();

        VSync = Config.Bind("01. Display", "VSync", false,
            new ConfigDescription("Matches the frame rate to your monitor. While it is on, the frame rate limit below does nothing.", null,
                new ConfigurationManagerAttributes { Order = 2 }));
        VSync.SettingChanged += (_, _) => ApplyFrameRate();

        var rates = Screen.resolutions.Select(r => r.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited,
            new ConfigDescription("The highest frame rate the game runs at while VSync is off.",
                new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray()),
                new ConfigurationManagerAttributes { Order = 1 }));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        Zoom = Config.Bind("02. Camera", "Zoom", 1.25f,
            new ConfigDescription("How far out the camera sits. Higher shows more of the world.",
                new AcceptableValueRange<float>(0.1f, 2f),
                new ConfigurationManagerAttributes { Order = 1 }));
        Zoom.SettingChanged += (_, _) => Patches.ApplyZoom();

        SkipIntro = Config.Bind("03. General", "Skip Intro", true,
            new ConfigDescription("Goes straight to the title screen, skipping the Unity and studio logos.", null,
                new ConfigurationManagerAttributes { Order = 1 }));

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false,
            new ConfigDescription("Set once the game has been switched to your monitor's resolution on the first launch.", null,
                new ConfigurationManagerAttributes { Browsable = false }));

        SceneManager.sceneLoaded += Patches.SmoothScene;
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Log.LogInfo($"Plugin {PluginName} is loaded! Monitor {MonitorWidth}x{MonitorHeight}, UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

    // The UI is laid out again whenever the window changes size.
    private void Update()
    {
        if (Screen.width == _screenWidth && Screen.height == _screenHeight) return;

        _screenWidth = Screen.width;
        _screenHeight = Screen.height;
        Layout.Refresh();
    }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    // Auto goes first so a saved value that no longer fits falls back to it.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = MonitorWidth / (float)MonitorHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    // Turns an option like "21:9" into 2.333.
    internal static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    // The game asks for 60 on the title screen and when a level starts, but leaves VSync on, which overrides it.
    internal static void ApplyFrameRate()
    {
        QualitySettings.vSyncCount = VSync.Value ? 1 : 0;
        Application.targetFrameRate = int.TryParse(FrameRateLimit.Value, out var limit) ? limit : -1;
        Log.LogInfo($"VSync {(VSync.Value ? "on" : "off")}, frame rate limit {Application.targetFrameRate}.");
    }
}
