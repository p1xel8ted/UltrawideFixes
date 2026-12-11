namespace Farlands;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.farlands.ultrawide";
    private const string PluginName = "Farlands Ultra-Wide";
    private const string PluginVersion = "0.1.2";

    private const string Unlimited = "Unlimited";
    private const string PhysicsGameDefault = "Game Default";
    private const string PhysicsRefreshRate = "Refresh Rate";
    private const string PhysicsLowestSmooth = "Lowest Smooth Rate";
    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    private static ConfigEntry<bool> VSync { get; set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }
    internal static ConfigEntry<bool> SkipIntroLogo { get; private set; }
    internal static ConfigEntry<bool> HideAdBanner { get; private set; }
    internal static ConfigEntry<int> CameraZoom { get; private set; }
    internal static ConfigEntry<int> HudScale { get; private set; }
    internal static ConfigEntry<int> DialogueScale { get; private set; }
    internal static ConfigEntry<int> PickupRange { get; private set; }
    internal static ConfigEntry<int> PickupSpeed { get; private set; }
    internal static ConfigEntry<int> MoveSpeed { get; private set; }
    internal static ConfigEntry<int> EnergyReduction { get; private set; }
    private static ConfigEntry<string> PhysicsRate { get; set; }
    private static ConfigEntry<bool> MonitorResolutionSet { get; set; }

    internal static int MonitorWidth { get; private set; }
    internal static int MonitorHeight { get; private set; }

    private static float _gameFixedDeltaTime;
    private int _screenWidth;
    private int _screenHeight;

    private void Awake()
    {
        Log = Logger;
        MonitorWidth = Display.main.systemWidth;
        MonitorHeight = Display.main.systemHeight;
#if DEBUG
        ReadTestMonitor();
#endif
        _gameFixedDeltaTime = Time.fixedDeltaTime;

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the HUD is. Auto spreads it to the edges of the screen. Pick 16:9 to keep it in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 100 }));
        UiAspect.SettingChanged += (_, _) => Layout.Refresh();

        VSync = Config.Bind("01. Display", "VSync", false, new ConfigDescription("Matches the frame rate to the monitor's refresh rate. While it is on, Frame Rate Limit is ignored.", null, new ConfigurationManagerAttributes { Order = 99 }));
        VSync.SettingChanged += (_, _) => ApplyFrameRate();

        var rates = Screen.resolutions.Select(r => (int)Math.Round(r.refreshRateRatio.value)).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("The highest frame rate the game runs at. Has no effect while VSync is on.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray()), new ConfigurationManagerAttributes { Order = 98 }));
        FrameRateLimit.SettingChanged += (_, _) => ApplyFrameRate();

        SkipIntroLogo = Config.Bind("02. General", "Skip Intro Logo", true, new ConfigDescription("Skips the Jandusoft logo when the game starts.", null, new ConfigurationManagerAttributes { Order = 97 }));
        HideAdBanner = Config.Bind("02. General", "Hide Ad Banner", true, new ConfigDescription("Stops the main menu's banner that advertises the studio's other games.", null, new ConfigurationManagerAttributes { Order = 96 }));

        CameraZoom = Config.Bind("03. Camera", "Camera Zoom Out", 0, new ConfigDescription("How much more of the world the camera shows, in percent. 0 is the game's own view and keeps the pixels sharpest. Above 0 the camera can show past the edge of the map.", new AcceptableValueRange<int>(0, 100), new ConfigurationManagerAttributes { Order = 95 }));
        CameraZoom.SettingChanged += (_, _) => Layout.RefreshCameras();

        HudScale = Config.Bind("04. HUD", "HUD Size", 100, new ConfigDescription("Size of the HUD and toolbar, in percent of the game's own size.", new AcceptableValueRange<int>(50, 150), new ConfigurationManagerAttributes { Order = 94 }));
        HudScale.SettingChanged += (_, _) => Layout.Refresh();
        DialogueScale = Config.Bind("04. HUD", "Dialogue Size", 100, new ConfigDescription("Size of the dialogue boxes, in percent of the game's own size.", new AcceptableValueRange<int>(50, 150), new ConfigurationManagerAttributes { Order = 93 }));
        DialogueScale.SettingChanged += (_, _) => Layout.Refresh();

        PickupRange = Config.Bind("05. Gameplay", "Item Pickup Range", 25, new ConfigDescription("How much further away dropped items are picked up from, in percent.", new AcceptableValueRange<int>(0, 100), new ConfigurationManagerAttributes { Order = 92 }));
        PickupRange.SettingChanged += (_, _) => Patches.UpdateItems();
        PickupSpeed = Config.Bind("05. Gameplay", "Item Pickup Speed", 25, new ConfigDescription("How much faster dropped items fly to you, in percent.", new AcceptableValueRange<int>(0, 100), new ConfigurationManagerAttributes { Order = 91 }));
        PickupSpeed.SettingChanged += (_, _) => Patches.UpdateItems();
        MoveSpeed = Config.Bind("05. Gameplay", "Move Speed", 25, new ConfigDescription("How much faster you walk, in percent. The game's own slowdowns still apply on top.", new AcceptableValueRange<int>(0, 100), new ConfigurationManagerAttributes { Order = 90 }));
        EnergyReduction = Config.Bind("05. Gameplay", "Energy Saving", 25, new ConfigDescription("How much less energy you lose, from tools and from being hit, in percent.", new AcceptableValueRange<int>(0, 75), new ConfigurationManagerAttributes { Order = 89 }));

        PhysicsRate = Config.Bind("06. Performance", "Physics Rate", PhysicsRefreshRate, new ConfigDescription("How often the game moves things each second. Refresh Rate matches your monitor for the smoothest camera. Lowest Smooth Rate uses the smallest even share of your refresh rate above 50, which is lighter on the CPU.", new AcceptableValueList<string>(PhysicsGameDefault, PhysicsRefreshRate, PhysicsLowestSmooth), new ConfigurationManagerAttributes { Order = 88 }));
        PhysicsRate.SettingChanged += (_, _) => ApplyPhysicsRate();

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Set once the game has been switched to your monitor's resolution and saved it.", null, new ConfigurationManagerAttributes { Browsable = false }));

        ApplyFrameRate();
        ApplyPhysicsRate();
        SceneManager.sceneLoaded += OnSceneLoaded;
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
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
        var flag = Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!File.Exists(flag)) return;

        var window = System.Text.RegularExpressions.Regex.Match(File.ReadAllText(flag), "(?m)^size ([0-9]+)x([0-9]+)");
        if (window.Success)
        {
            _testWindow = new Vector2Int(int.Parse(window.Groups[1].Value), int.Parse(window.Groups[2].Value));
        }

        var size = System.Text.RegularExpressions.Regex.Match(File.ReadAllText(flag), "monitor ([0-9]+)x([0-9]+)");
        if (!size.Success) return;

        MonitorWidth = int.Parse(size.Groups[1].Value);
        MonitorHeight = int.Parse(size.Groups[2].Value);
        Log.LogInfo($"Test run: pretending the monitor is {MonitorWidth}x{MonitorHeight}");
    }
#endif

    private void Update()
    {
        if (SkipIntroLogo.Value)
        {
            Patches.SkipLogo();
        }

        if (Screen.width == _screenWidth && Screen.height == _screenHeight) return;

        _screenWidth = Screen.width;
        _screenHeight = Screen.height;
        Layout.Refresh();
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        Layout.Refresh();
    }

    // The game opens at the desktop size until its own resolution option is used. On first launch the
    // monitor's size is saved as the game's setting, so the game applies it itself from then on.
    private static IEnumerator SetMonitorResolutionOnce()
    {
        if (MonitorResolutionSet.Value) yield break;

        yield return new WaitUntil(() => JanduSoft.Singleton<JanduSoft.DataManager>.Instance && JanduSoft.Singleton<JanduSoft.DataManager>.Instance.IsLoaded());
        var data = JanduSoft.Singleton<JanduSoft.DataManager>.Instance;
        var settings = data.m_data.GetComponent<JanduSoftSaveData>().allData.settings;
        var mode = settings.hasCustomResolution ? (FullScreenMode)settings.fullScreenMode : Screen.fullScreenMode;
        var width = MonitorWidth;
        var height = MonitorHeight;
#if DEBUG
        // Test runs save their window instead, since the game puts the saved size back on every scene load.
        if (_testWindow.x > 0)
        {
            width = _testWindow.x;
            height = _testWindow.y;
            mode = FullScreenMode.Windowed;
        }
#endif
        Screen.SetResolution(width, height, mode);
        settings.SetResolution(width, height, mode);
        data.Save();
        MonitorResolutionSet.Value = true;
        Log.LogInfo($"First launch: saved {width}x{height} ({mode}) as the game's resolution.");
    }

    private static void ApplyFrameRate()
    {
        QualitySettings.vSyncCount = VSync.Value ? 1 : 0;
        Application.targetFrameRate = int.TryParse(FrameRateLimit.Value, out var limit) ? limit : -1;
        Log.LogInfo($"VSync {(VSync.Value ? "on" : "off")}, frame rate limit {Application.targetFrameRate}.");
    }

    private static void ApplyPhysicsRate()
    {
        var refresh = (int)Math.Round(Screen.currentResolution.refreshRateRatio.value);
        var rate = PhysicsRate.Value switch
        {
            PhysicsRefreshRate => refresh,
            PhysicsLowestSmooth => LowestShareAbove50(refresh),
            _ => 0
        };

        // Never slower than the game's own rate.
        Time.fixedDeltaTime = rate > 0 ? Mathf.Min(_gameFixedDeltaTime, 1f / rate) : _gameFixedDeltaTime;
        Log.LogInfo($"Physics rate {1f / Time.fixedDeltaTime:F0} per second.");
    }

    // The smallest rate above 50 that divides the refresh rate evenly, so each frame gets the same number of physics steps.
    private static int LowestShareAbove50(int refresh)
    {
        for (var divisor = refresh / 50; divisor > 1; divisor--)
        {
            if (refresh % divisor == 0 && refresh / divisor > 50)
            {
                return refresh / divisor;
            }
        }
        return refresh;
    }
}
