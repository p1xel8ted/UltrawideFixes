namespace LocoMotive;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.locomotive.uwfixes";
    private const string PluginName = "Loco Motive Ultra-Wide";
    private const string PluginVersion = "0.1.3";

    private const string Unlimited = "Unlimited";
    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    private static ConfigEntry<bool> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }
    internal static ConfigEntry<bool> SkipIntros { get; private set; }
    internal static ConfigEntry<bool> HideErrorPopups { get; private set; }
    private static ConfigEntry<bool> MonitorResolutionSet { get; set; }

    internal static int MonitorWidth { get; private set; }
    internal static int MonitorHeight { get; private set; }

    private static int _screenWidth;
    private static int _screenHeight;

    private void Awake()
    {
        Log = Logger;
        MonitorWidth = Display.main.systemWidth;
        MonitorHeight = Display.main.systemHeight;
#if DEBUG
        ReadTestMonitor();
#endif

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the in-game interface is. Auto spreads it to the edges of the screen. Pick 16:9 to keep it in the middle like the original game. Menus always stay 16:9.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 100 }));
        UiAspect.SettingChanged += (_, _) => Layout.Refresh();

        VSync = Config.Bind("01. Display", "VSync", false, new ConfigDescription("Matches the frame rate to the monitor's refresh rate. While it is on, Frame Rate Limit is ignored.", null, new ConfigurationManagerAttributes { Order = 99 }));
        VSync.SettingChanged += (_, _) => ApplyFrameRate();

        var rates = Screen.resolutions.Select(r => (int)Math.Round(r.refreshRateRatio.value)).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The highest frame rate the game runs at. Has no effect while VSync is on.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray()), new ConfigurationManagerAttributes { Order = 98 }));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        SkipIntros = Config.Bind("02. General", "Skip Intros", true, new ConfigDescription("Skips the studio logos, the autosave notice and the press any button screen when the game starts.", null, new ConfigurationManagerAttributes { Order = 97 }));
        HideErrorPopups = Config.Bind("02. General", "Hide Error Popups", true, new ConfigDescription("Stops the game from showing its error report window over the game.", null, new ConfigurationManagerAttributes { Order = 96 }));

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Set once the game has been switched to your monitor's resolution.", null, new ConfigurationManagerAttributes { Browsable = false }));

        // A game saved in exclusive full screen before the fix starts borderless instead.
        if (Screen.fullScreenMode == FullScreenMode.ExclusiveFullScreen)
        {
            Screen.fullScreenMode = FullScreenMode.FullScreenWindow;
        }

        ApplyFrameRate();
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        Canvas.willRenderCanvases += CheckScreenSize;
        StartCoroutine(SetMonitorResolutionOnce());
        Log.LogInfo($"Plugin {PluginName} is loaded! Monitor {MonitorWidth}x{MonitorHeight}, UI aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = MonitorWidth / (float)MonitorHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    internal static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

#if DEBUG
    private static Vector2Int _testWindow;

    private static void ReadTestMonitor()
    {
        var flag = System.IO.Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!System.IO.File.Exists(flag)) return;

        var text = System.IO.File.ReadAllText(flag);
        var window = System.Text.RegularExpressions.Regex.Match(text, "(?m)^size ([0-9]+)x([0-9]+)");
        if (window.Success)
        {
            _testWindow = new Vector2Int(int.Parse(window.Groups[1].Value), int.Parse(window.Groups[2].Value));
        }

        var size = System.Text.RegularExpressions.Regex.Match(text, "monitor ([0-9]+)x([0-9]+)");
        if (!size.Success) return;

        MonitorWidth = int.Parse(size.Groups[1].Value);
        MonitorHeight = int.Parse(size.Groups[2].Value);
        Log.LogInfo($"Test run: pretending the monitor is {MonitorWidth}x{MonitorHeight}");
    }
#endif

    // Runs before the interface is drawn each frame. The game's pause switches off every script,
    // this plugin included, and the resolution is changed from the settings screen while paused.
    private static void CheckScreenSize()
    {
        // Loading a room puts the interface camera back to its own size.
        Layout.FitGuiCamera();
        if (Screen.width == _screenWidth && Screen.height == _screenHeight) return;

        _screenWidth = Screen.width;
        _screenHeight = Screen.height;
        Layout.Refresh();
    }

    // The game keeps whatever size Unity saved last, which is the desktop size until its own resolution
    // option is used. On first launch it is switched to the monitor's size once; Unity saves it from there.
    private static IEnumerator SetMonitorResolutionOnce()
    {
        if (MonitorResolutionSet.Value) yield break;

        var width = MonitorWidth;
        var height = MonitorHeight;
        var mode = Screen.fullScreenMode;
#if DEBUG
        if (_testWindow.x > 0)
        {
            width = _testWindow.x;
            height = _testWindow.y;
            mode = FullScreenMode.Windowed;
        }
#endif
        Screen.SetResolution(width, height, mode);
        yield return new WaitUntil(() => Screen.width == width && Screen.height == height);
        MonitorResolutionSet.Value = true;
        Log.LogInfo($"First launch: switched to {width}x{height} ({mode}).");
    }

    private static void ApplyFrameRate()
    {
        QualitySettings.vSyncCount = VSync.Value ? 1 : 0;
        Application.targetFrameRate = int.TryParse(FrameRateLimit.Value, out var limit) ? limit : -1;
        Log.LogInfo($"VSync {(VSync.Value ? "on" : "off")}, frame rate limit {Application.targetFrameRate}.");
    }
}
