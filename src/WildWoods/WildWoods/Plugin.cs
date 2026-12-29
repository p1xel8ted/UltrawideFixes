namespace WildWoods;

[BepInPlugin(PluginGuid, PluginName, PluginVersion)]
public class Plugin : BaseUnityPlugin
{
    private const string PluginGuid = "p1xel8ted.wildwoods.ultrawide";
    private const string PluginName = "Wild Woods Ultra-Wide";
    private const string PluginVersion = "0.1.2";
    internal const float NativeAspect = 16f / 9f;
    private static readonly string[] UiAspects = ["16:9", "21:9", "21.5:9", "24:10", "32:10", "32:9", "48:9"];

    internal static ManualLogSource Log { get; private set; }
    internal static ConfigFile ConfigFile { get; private set; }
    internal static ConfigEntry<string> HudAspectSetting { get; private set; }
    internal static ConfigEntry<string> UiAspect { get; private set; }
    internal static ConfigEntry<bool> SkipIntroLogos { get; private set; }
    private static ConfigEntry<bool> RestrictToLocalPlay { get; set; }
    internal static ConfigEntry<bool> MaximumQuality { get; private set; }
    internal static ConfigEntry<int> Msaa { get; private set; }
    internal static ConfigEntry<float> RenderScale { get; private set; }
    internal static ConfigEntry<bool> Notifications { get; private set; }
    internal static readonly ConfigurationManagerAttributes NotificationsOrder = new() { Order = 1 };

    internal static int MonitorWidth { get; private set; }
    internal static int MonitorHeight { get; private set; }
    internal static float ScreenAspect => Screen.width / (float)Screen.height;

    private static bool _wasOnline;
    private static Harmony _harmony;
    private float _nextOnlineCheck;

    private void Awake()
    {
        Log = Logger;
        ConfigFile = Config;
        MonitorWidth = Display.main.systemWidth;
        MonitorHeight = Display.main.systemHeight;

        HudAspectSetting = Config.Bind("01. Display", "HUD Aspect", "Auto", new ConfigDescription("How wide the in-game HUD is. Auto spreads it to the edges of the screen. Pick 16:9 to keep it in the middle like the original game.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 2 }));
        HudAspectSetting.SettingChanged += (_, _) => Patches.RefreshAll();
        UiAspect = Config.Bind("01. Display", "UI Aspect", "16:9", new ConfigDescription("How wide menu screens, chapter intros and tutorial screens are. Fades and backgrounds always cover the whole screen.", new AcceptableValueList<string>(AvailableUiAspects()), new ConfigurationManagerAttributes { Order = 1 }));
        UiAspect.SettingChanged += (_, _) => Patches.RefreshAll();

        SkipIntroLogos = Config.Bind("02. General", "Skip Intro Logos", true, new ConfigDescription("Skips the company logos and the welcome screen when the game starts.", null, new ConfigurationManagerAttributes { Order = 2 }));
        RestrictToLocalPlay = Config.Bind("02. General", "Restrict to Local Play", false, new ConfigDescription("Turns the ultra-wide view off during online games, so you see the same 16:9 picture as other players.", null, new ConfigurationManagerAttributes { Order = 1 }));
        RestrictToLocalPlay.SettingChanged += (_, _) => Patches.RefreshAll();

        MaximumQuality = Config.Bind("03. Graphics", "Maximum Quality", false, new ConfigDescription("Uses the highest quality for shadows, lighting, detail and textures. Can lower performance a lot.", null, new ConfigurationManagerAttributes { Order = 3 }));
        MaximumQuality.SettingChanged += (_, _) => QualSettings.UpdateSettings();
        Msaa = Config.Bind("03. Graphics", "MSAA", 0, new ConfigDescription("Smooths jagged edges. Higher is smoother but slower. 0 is off.", new AcceptableValueList<int>(0, 2, 4, 8), new ConfigurationManagerAttributes { Order = 2 }));
        Msaa.SettingChanged += (_, _) => QualSettings.UpdateSettings();
        RenderScale = Config.Bind("03. Graphics", "Render Scale", 1f, new ConfigDescription("How sharp the picture is drawn before it is shown on screen. Above 1 is sharper but slower, below 1 is faster but blurrier.", new AcceptableValueRange<float>(0.25f, 4f), new ConfigurationManagerAttributes { Order = 1 }));
        RenderScale.SettingChanged += (_, _) =>
        {
            RenderScale.Value = Mathf.Round(RenderScale.Value * 4) / 4;
            QualSettings.UpdateSettings();
        };

        Notifications = Config.Bind("04. Post-Processing", "Post-Process Registration Notifications", true, new ConfigDescription("Shows a message in the corner when a new post-processing effect is added to this list.", null, NotificationsOrder));

        Config.SettingChanged += (_, e) => LogLine($"Setting changed: [{e.ChangedSetting.Definition.Section}] {e.ChangedSetting.Definition.Key} = {e.ChangedSetting.BoxedValue}");
        SceneManager.sceneLoaded += (scene, mode) =>
        {
            LogLine($"Scene loaded: {scene.name} ({mode}).");
            Patches.RefreshAll();
        };
        _harmony = Harmony.CreateAndPatchAll(Assembly.GetExecutingAssembly(), PluginGuid);
        var hooks = new global::Ultrawide.HookChecks(_harmony, LogLine);
        var menu = typeof(UIResolutionDropdown);
        hooks.Check(menu, nameof(UIResolutionDropdown.InitializeOptions), HarmonyPatchType.Postfix,
            (Action<UIResolutionDropdown>)Patches.UIResolutionDropdown_InitializeOptions, "monitor resolution", Type.EmptyTypes);
        hooks.Check(menu, nameof(UIResolutionDropdown.Initialize), HarmonyPatchType.Postfix,
            (Action<UIResolutionDropdown>)Patches.RestoreResolution, "restore resolution", Type.EmptyTypes);
        hooks.Check(menu, nameof(UIResolutionDropdown.OnResolutionValueChanged), HarmonyPatchType.Postfix,
            (Action<UIResolutionDropdown, int>)Patches.RememberResolution, "save resolution", typeof(int));
        hooks.Check(menu, nameof(UIResolutionDropdown.SetScreenValue), HarmonyPatchType.Prefix,
            (Func<UIResolutionDropdown, bool>)Patches.HasResolution, "empty resolution list", Type.EmptyTypes);
        hooks.Check(menu, nameof(UIResolutionDropdown.SetScreenValue), HarmonyPatchType.Postfix,
            (Action)Patches.UIResolutionDropdown_SetScreenValue, "layout after resolution change", Type.EmptyTypes);
    }

    // Written on the first frame, once every other plugin has loaded.
    private void Start()
    {
        LogHeader.Write(PluginName, PluginVersion, _harmony);
        LogLine($"Aspects offered: {string.Join(", ", AvailableUiAspects())}");
    }

    // Every log line starts with the seconds since the game started.
    internal static void LogLine(string text)
    {
        Log.LogInfo($"[{Time.realtimeSinceStartup,7:F1}s] {text}");
    }

    // Only offer aspects that fit the monitor; wider ones would look the same as Auto.
    private static string[] AvailableUiAspects()
    {
        var displayAspect = MonitorWidth / (float)MonitorHeight;
        return new[] { "Auto" }.Concat(UiAspects.Where(a => AspectOf(a) <= displayAspect + 0.01f)).ToArray();
    }

    private static float AspectOf(string aspect)
    {
        var parts = aspect.Split(':');
        return float.Parse(parts[0], System.Globalization.CultureInfo.InvariantCulture) / float.Parse(parts[1], System.Globalization.CultureInfo.InvariantCulture);
    }

    internal static bool WideView => !(RestrictToLocalPlay.Value && _wasOnline);

    // How wide the HUD and the menu screens are, as aspects, never wider than the screen.
    internal static float HudAspect => AspectFor(HudAspectSetting.Value);
    internal static float MenuAspect => AspectFor(UiAspect.Value);

    private static float AspectFor(string setting)
    {
        if (!WideView) return NativeAspect;
        var screen = ScreenAspect;
        return setting == "Auto" ? screen : Mathf.Min(AspectOf(setting), screen);
    }

    // Joining or leaving an online game changes nothing the fix can hook, so check once a second.
    // The screen size is logged again here when it changes.
    private void Update()
    {
        if (Time.unscaledTime < _nextOnlineCheck) return;
        _nextOnlineCheck = Time.unscaledTime + 1f;
        LogHeader.WriteDisplay();

        var online = Fusion.NetworkRunner.Instances.Any(r => r && r.IsRunning && !r.IsSinglePlayer);
        if (online == _wasOnline) return;

        _wasOnline = online;
        LogLine(online ? "Online game started." : "Online game ended.");
        Patches.RefreshAll();
    }
}
