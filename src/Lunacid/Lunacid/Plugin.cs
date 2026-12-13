namespace Lunacid;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.lunacid.tweaks";
    private const string PluginName = "Lunacid Ultra-Wide";
    private const string PluginVersion = "0.1.2";

    private const string Unlimited = "Unlimited";
    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntroLogo { get; private set; }
    internal static ConfigEntry<bool> MonitorResolutionSet { get; private set; }
    internal static ConfigEntry<PostProcessLayer.Antialiasing> AntiAliasing { get; private set; }
    private static ConfigEntry<string> FrameRateLimit { get; set; }
    private static ConfigEntry<bool> ModifyReticleTransparency { get; set; }
    private static ConfigEntry<float> ReticleTransparency { get; set; }
    private static ConfigEntry<bool> LoadSavePurpleEffect { get; set; }
    private static ConfigEntry<bool> AnisotropicFiltering { get; set; }

    internal static int MonitorWidth { get; private set; }
    internal static int MonitorHeight { get; private set; }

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

        UiAspect = Config.Bind("01. Display", "UI Aspect", "Auto", new ConfigDescription("How wide the HUD is. Auto spreads it to the edges of the screen. Pick 16:9 to keep it in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 100 }));
        UiAspect.SettingChanged += (_, _) => Layout.Refresh();

        // The game's own Frame Rate option has 60, 30, OFF (VSync) and three slow retro choices, but nothing above 60 without VSync.
        var rates = Screen.resolutions.Select(r => r.refreshRate).Where(r => r > 1).Distinct().OrderByDescending(r => r).Select(r => r.ToString()).ToArray();
        FrameRateLimit = Config.Bind("01. Display", "Frame Rate Limit", Unlimited, new ConfigDescription("Takes the place of the 60 choice in the game's own Frame Rate option. The game's other choices (30, OFF which turns on VSync, and the slow retro ones) work as before.", new AcceptableValueList<string>(new[] { Unlimited }.Concat(rates).ToArray()), new ConfigurationManagerAttributes { Order = 99 }));
        FrameRateLimit.SettingChanged += (_, _) =>
        {
            var control = FindObjectOfType<CONTROL>();
            if (control)
            {
                control.SetFPS();
            }
        };

        SkipIntroLogo = Config.Bind("02. General", "Skip Intro Logo", true, new ConfigDescription("Skips the KIRA logo when the game starts.", null, new ConfigurationManagerAttributes { Order = 98 }));

        ModifyReticleTransparency = Config.Bind("03. Reticle", "Modify Reticle Transparency", false, new ConfigDescription("Change how see-through the aiming reticle is.", null, new ConfigurationManagerAttributes { Order = 97 }));
        ModifyReticleTransparency.SettingChanged += (_, _) => UpdateReticle();
        ReticleTransparency = Config.Bind("03. Reticle", "Reticle Transparency", 0.25f, new ConfigDescription("How solid the reticle is. Lower is more see-through.", new AcceptableValueRange<float>(0.10f, 1f), new ConfigurationManagerAttributes { Order = 96 }));
        ReticleTransparency.SettingChanged += (_, _) => UpdateReticle();

        LoadSavePurpleEffect = Config.Bind("04. Effects", "Purple Wave Effect", false, new ConfigDescription("Show the purple wave effect on the load and save screens.", null, new ConfigurationManagerAttributes { Order = 95 }));
        LoadSavePurpleEffect.SettingChanged += (_, _) => TogglePurpleWave();

        AnisotropicFiltering = Config.Bind("05. Quality", "Anisotropic Filtering", true, new ConfigDescription("Keeps textures sharp when seen at an angle.", null, new ConfigurationManagerAttributes { Order = 94 }));
        AnisotropicFiltering.SettingChanged += (_, _) => ApplyAnisotropicFiltering();
        AntiAliasing = Config.Bind("05. Quality", "Anti-Aliasing", PostProcessLayer.Antialiasing.TemporalAntialiasing, new ConfigDescription("Smooths jagged edges.", null, new ConfigurationManagerAttributes { Order = 93 }));

        MonitorResolutionSet = Config.Bind("99. Internal", "Monitor Resolution Set", false, new ConfigDescription("Set once the game has been switched to your monitor's resolution on first launch.", null, new ConfigurationManagerAttributes { Browsable = false }));

        SceneManager.sceneLoaded += OnSceneLoaded;
        Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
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
    private static void ReadTestMonitor()
    {
        var flag = Path.Combine(Paths.BepInExRootPath, "uw-autostart.txt");
        if (!File.Exists(flag)) return;

        var size = System.Text.RegularExpressions.Regex.Match(File.ReadAllText(flag), "monitor ([0-9]+)x([0-9]+)");
        if (!size.Success) return;

        MonitorWidth = int.Parse(size.Groups[1].Value);
        MonitorHeight = int.Parse(size.Groups[2].Value);
        Log.LogInfo($"Test run: pretending the monitor is {MonitorWidth}x{MonitorHeight}");
    }
#endif

    // The UI is laid out again whenever the window changes size.
    private void Update()
    {
        if (Screen.width == _screenWidth && Screen.height == _screenHeight) return;

        _screenWidth = Screen.width;
        _screenHeight = Screen.height;
        Layout.Refresh();
    }

    private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        ApplyAnisotropicFiltering();
        Layout.Refresh();
        TogglePurpleWave();
        HideReadingOverlayEdges();
        UpdateReticle();
    }

    // Used while the game's Frame Rate option is on its first choice (shown in the game as 60).
    internal static void ApplyFrameRate(CONTROL control)
    {
        if (control.CURRENT_SYS_DATA == null || control.CURRENT_SYS_DATA.SETTING_EX7 != 0) return;

        QualitySettings.vSyncCount = 0;
        Application.targetFrameRate = int.TryParse(FrameRateLimit.Value, out var limit) ? limit : -1;
        Log.LogInfo($"Frame rate limit {Application.targetFrameRate}, VSync off.");
    }

    internal static string FrameRateLabel => int.TryParse(FrameRateLimit.Value, out var limit) ? $"[{limit}]" : "[UNLIMITED]";

    private static void ApplyAnisotropicFiltering()
    {
        QualitySettings.anisotropicFiltering = AnisotropicFiltering.Value ? UnityEngine.AnisotropicFiltering.ForceEnable : UnityEngine.AnisotropicFiltering.Disable;
    }

    private static void UpdateReticle()
    {
        var reticles = new[] { "always", "magic", "bow" }.Select(n => GameObject.Find("PLAYER/Canvas/HUD/GAME/REDICLE/" + n)).Where(g => g);
        foreach (var reticle in reticles)
        {
            var image = reticle.GetComponent<Image>();
            if (!image) continue;

            var color = image.color;
            if (color.a <= 0) return;

            // 0.0314 is the game's own value (checked 1 Jan 2024).
            image.color = new Color(color.r, color.g, color.b, ModifyReticleTransparency.Value ? ReticleTransparency.Value : 0.0314f);
        }
    }

    private static void TogglePurpleWave()
    {
        // Found from the HUD down, so a wave that was switched off can be found again.
        var hud = GameObject.Find("PLAYER/Canvas/HUD");
        if (!hud) return;

        foreach (var path in new[] { "QUERY/waves", "ROOT/FILE/waves" })
        {
            var wave = hud.transform.Find(path);
            if (wave)
            {
                wave.gameObject.SetActive(LoadSavePurpleEffect.Value);
            }
        }
    }

    // The dark overlay behind lore text only covers a 16:9 area.
    private static void HideReadingOverlayEdges()
    {
        var overlay = GameObject.Find("PLAYER/Canvas/HUD")?.transform.Find("POP_TEXT/Extra_Effects/OVERLAY");
        if (overlay)
        {
            overlay.transform.localScale = new Vector3(50f, 50f, 1f);
        }
    }
}
